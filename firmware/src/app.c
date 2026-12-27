#include "port.h"
static Bms b;
static Sample s;
static void str(const char *p) {
    while (*p)
        tx(*p++);
}
static void num(int32_t x) {
    char d[11];
    int n = 0;
    uint32_t u = x;
    if (x < 0) {
        tx('-');
        u = 0u - u;
    }
    do {
        d[n++] = '0' + u % 10;
        u /= 10;
    } while (u);
    while (n)
        tx(d[--n]);
}
static void field(int32_t x) {
    tx(',');
    num(x);
}
static void serial(void) {
    num(ms());
    field(b.mode);
    field(b.faults);
    field(failed_reg);
    for (int i = 0; i < 4; i++)
        field(s.mv[i]);
    field(s.stack);
    field(s.ma);
    for (int i = 0; i < 3; i++)
        field(s.dc[i]);
    field(soc_permille(&b));
    field(soh_permille(&b));
    field(reported_capacity(&b));
    field(b.charge_ma);
    field(b.discharge_ma);
    field(b.peak_ma);
    field(b.charge_mw);
    field(b.discharge_mw);
    field(b.peak_mw);
    field(s.safety);
    field(s.pf);
    field(s.alarm);
    field(s.fets);
    field(s.balance);
    field(b.h.cycles_milli);
    field(b.h.events);
    field(b.h.last_fault);
    field(b.can_drop);
    for (int i = 0; i < 4; i++)
        field((int)(b.r[i] * 10));
    field(alert());
    str("\r\n");
}
static void frame(unsigned id, int a, int v, int c, int d) {
    uint8_t m[8] = {(uint8_t)a, (uint16_t)a >> 8, (uint8_t)v, (uint16_t)v >> 8,
                    (uint8_t)c, (uint16_t)c >> 8, (uint8_t)d, (uint16_t)d >> 8};
    if (!can(id, m))
        b.can_drop++;
}
static void report(void) {
    frame(0x510, s.mv[0], s.mv[1], s.mv[2], s.mv[3]);
    frame(0x511, s.stack, s.ma, soc_permille(&b), soh_permille(&b));
    delay_ms(2);
    frame(0x512, s.dc[0], s.dc[1], s.dc[2], s.balance);
    frame(0x513, b.mode, b.faults, s.fets, s.alarm);
    delay_ms(2);
    frame(0x514, b.charge_ma, b.discharge_ma, b.peak_ma, b.loaded_mAh ? b.health_source : (b.h.capacity ? 1 : 0));
    frame(0x515, b.charge_mw / 100, b.discharge_mw / 100, b.peak_mw / 100, reported_capacity(&b));
    delay_ms(2);
    frame(0x516, s.safety, s.safety >> 16, s.pf, s.pf >> 16);
    frame(0x517,failed_reg, b.can_drop, DESIGN, BENCH);
    delay_ms(2);
    frame(0x518,(int)(b.r[0]*10),(int)(b.r[1]*10),(int)(b.r[2]*10),(int)(b.r[3]*10));
    frame(0x519,b.h.cycles_milli,b.h.cycles_milli>>16,b.h.events,b.h.last_fault);
    serial();
}
void app(void) {
    setup();
    restore(&b.h);
    str(BENCH ? "# R4.7 50E BENCH - simulator only\r\n" : "# R4.7 50E MONITOR - outputs inhibited\r\n");
    str("ms,state,fault,reg,c1,c2,c3,c4,stack,mA,t1,t3,board,soc,soh,capacity,chg,dsg,peak,chg_mW,"
        "dsg_mW,peak_mW,safety,pf,alarm,fets,balance,mcycles,events,last_fault,can_drop,r1,r2,r3,"
        "r4,alert\r\n");
    delay_ms(250);
    kick();
    bool configured = configure();
    if (!configured)
        trip(&b, CONFIG);
    kick();
    uint32_t pending=0; bool arm_pending=false;
    uint32_t t0 = ms(), last = t0, read_at = t0, printed = t0, attempt = t0 - 500, stored = t0;
    bool logged = false, ready_button = false, was_alert = false;
    uint16_t applied = 0;
    for (;;) {
        uint32_t t = ms();
        int k = key();
        bool down = button();
        if (!down && b.mode == READY)
            ready_button = true;
        if (BENCH && down && ready_button && k == 65 && b.mode==READY) { pending=t; arm_pending=true; }
        if (arm_pending && t-pending>=250u) arm_pending=false;
        bool request = arm_pending && down && t-pending<250 && b.mode==READY;
        if (k == '!' || k == 'X')
            trip(&b, STOP);
        bool alarm = alert();
        bool due = t - read_at >= 80 || (alarm && !was_alert) || request;
        was_alert = alarm;
        if (configured && !b.faults && b.initialized && t - last > MAX_GAP_MS)
            trip(&b, STALE);
        if (configured && !b.faults && due) {
            read_at = t;
            Sample fresh = {0};
            uint32_t err = acquire(&fresh);
            t = ms();
            if (err == STALE) {
                if (t - last > (b.initialized ? MAX_GAP_MS : 1500u))
                    trip(&b, STALE);
            } else if (err)
                trip(&b, err);
            else {
                s = fresh;
                last = t;
                bool running = b.armed;
                if (running && ((s.fets & 15) != 5))
                    trip(&b, FET);
                if (running && applied != s.balance)
                    trip(&b, BAL);
                step(&b, &s, t, request, false);
                arm_pending=false;
                if (!b.faults && (running != b.armed || b.mask != applied)) {
                    if (!(running ? bleed(b.mask) : outputs(b.armed, b.mask)))
                        trip(&b, IO);
                    else
                        applied = b.mask;
                }
            }
        }
        if (b.faults && ms() - attempt >= 250) {
            attempt = ms();
            if (!inhibit())
                b.faults |= IO;
            else {
                s.fets = 0;
                s.balance = 0;
            }
            if (!logged) {
                save(&b.h);
                logged = true;
                report();
            }
        }
        if (ms() - stored >= 30000) {
            stored = ms();
            save(&b.h);
        }
        if (ms() - printed >= 500 || k == '?') {
            printed = ms();
            report();
        }
        led(b.faults ? (ms() / 125) % 2 : (b.armed || ms() % 1000 < 100));
        kick();
        idle();
    }
}
