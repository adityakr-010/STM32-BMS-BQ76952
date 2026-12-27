#include "afe.h"
#include "cal.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t mem[65536], reg[256], buf[6];
static int len, online = 1, echo_bad, stuck, enables;
static unsigned id, corrupt;
void delay_ms(unsigned n) { (void)n; }
static void set16(uint8_t *p, int x) {
    p[0] = (uint8_t)x;
    p[1] = (uint16_t)x >> 8;
}
bool rd(uint8_t r, uint8_t *d, unsigned n) {
    if (!online)
        return false;
    if (r == 0x3e) {
        assert(n == 2);
        set16(d, id + echo_bad);
    } else if (r == 0x40) {
        memcpy(d, mem + id, n);
        if (corrupt == id)
            d[0] ^= 1;
    } else
        memcpy(d, reg + r, n);
    return true;
}
bool wr(uint8_t r, const uint8_t *d, unsigned n) {
    if (!online)
        return false;
    if (r == 0x3e) {
        id = d[0] + 256 * d[1];
        len = n;
        memcpy(buf, d, n);
        if (n == 2)
            switch (id) {
            case 0x90:
                if (!stuck)
                    reg[0x12] |= 1;
                break;
            case 0x92:
                reg[0x12] &= 254;
                break;
            case 0x22:
                mem[0x57] ^= 16;
                break;
            case 0x95:
                reg[127] = 0;
                break;
            case 0x96:
                assert(mem[0x57] & 16);
                reg[127] = 5;
                enables++;
                break;
            }
    } else if (r == 0x60) {
        assert(n == 2 && d[1] == len + 2);
        unsigned sum = d[0];
        for (int i = 0; i < len; i++)
            sum += buf[i];
        assert((sum & 255) == 255);
        memcpy(mem + id, buf + 2, len - 2);
    } else if (r == 0x62)
        reg[r] &= ~d[0];
    else
        assert(0);
    return true;
}
static Sample normal(void) {
    Sample s = {{3700, 3700, 3700, 3700}, 0, {250, 250, 250}, 14800, 0, 0, 0, 0, 0};
    return s;
}
static void uniform(Sample *s, int v) {
    for (int i = 0; i < 4; i++)
        s->mv[i] = v;
    s->stack = v * 4;
}
static void run(Bms *b, Sample *s, int n) {
    while (n--)
        step(b, s, b->now + 100, false, false);
}
static void fault(Sample s, uint32_t mask) {
    Bms b = {0};
    run(&b, &s, 1);
    assert((b.faults & mask) == mask);
    s = normal();
    run(&b, &s, 40);
    assert(b.mode == TRIPPED && !b.armed && !b.charge_ma && !b.discharge_ma && b.h.events == 1);
}
static void protections(void) {
    Sample s = normal();
    for (int i = 0; i < 4; i++) {
        s = normal();
        s.mv[i] = 3000;
        fault(s, UV);
        s.mv[i] = 4250;
        fault(s, OV);
        s.mv[i] = 0;
        fault(s, SENSOR);
    }
    for (int i = 0; i < 3; i++) {
        s = normal();
        s.dc[i] = 50;
        fault(s, TEMP);
        s.dc[i] = 450;
        fault(s, TEMP);
        s.dc[i] = -2732;
        fault(s, SENSOR);
    }
    s = normal();
    s.ma = 1001;
    fault(s, OCC);
    s.ma = -10001;
    fault(s, OCD);
    s = normal();
    s.pf = 1;
    fault(s, AFE);
    s = normal();
    s.safety = 0x20000;
    fault(s, AFE);
    s = normal();
    s.stack -= 151;
    fault(s, SENSOR);
    s = normal();
    s.fets = 5;
    fault(s, FET);
    s = normal();
    s.balance = 4;
    fault(s, BAL);
    s = normal();
    s.mv[1] += 201;
    fault(s, IMBALANCE);
    Bms b = {0};
    s = normal();
    run(&b, &s, 32);
    assert(b.mode == READY);
    assert(b.charge_ma == 1000 && b.discharge_ma == 5000 && b.peak_ma == 5000);
    step(&b, &s, b.now + 100, true, false);
    assert(b.armed);
    s.ma = -5000;
    run(&b, &s, 60);
    assert(!b.faults && b.peak_ma<=5000);
    s.ma = -5001;
    run(&b, &s, 1);
    assert(b.faults == OCD);
    s.ma = -10000;
    fault(s,OCD);
    b = (Bms){0};
    s = normal();
    step(&b, &s, 0xfffffff0u, false, false);
    run(&b, &s, 1);
    assert(!b.faults);
    step(&b, &s, b.now + 351, false, false);
    assert(b.faults == STALE);
    b = (Bms){0};
    step(&b, &s, 0, false, true);
    assert(b.faults == STOP);
    puts("faults, latches, 50E current cap, timing and clock rollover OK");
}
static void estimates(void) {
    Bms b = {0};
    Sample s = normal();
    assert(soc_permille(&b) == -1 && soh_permille(&b) == -1);
    uniform(&s, OCV_MV[1][92] + (OCV_MV[2][92] - OCV_MV[1][92]) / 11); // 92 % at 25 C
    run(&b, &s, 6001);
    assert(soc_permille(&b) >= 917 && soc_permille(&b) <= 923 && b.learning);
    s.ma = -3920;
    uniform(&s, 3700);
    run(&b, &s, 36000);
    int z = soc_permille(&b);
    printf("1h discharge SOC %d/1000\n", z);
    assert(z >= 117 && z <= 123);
    s.ma = 0;
    uniform(&s, OCV_MV[1][12] + (OCV_MV[2][12] - OCV_MV[1][12]) / 11); // 12 % at 25 C
    run(&b, &s, 6001);
    printf("Learned capacity %u mAh\n", b.h.capacity);
    assert(b.h.capacity >= 4895 && b.h.capacity <= 4900 && soh_permille(&b) >= 998);
    assert(b.h.cycles_milli >= 399 && b.h.cycles_milli <= 401);
    s.ma = 700;
    run(&b, &s, 7200);
    assert(soc_permille(&b) >= 127);
    b = (Bms){0};
    s = normal();
    run(&b, &s, 40);
    int w = b.discharge_mw;
    uniform(&s, 3150);
    run(&b, &s, 1);
    assert(b.discharge_mw < w && b.discharge_ma > 0 && b.discharge_ma < 1200);
    uniform(&s, 4210);
    run(&b, &s, 1);
    assert(!b.charge_ma && !b.faults);
    s.dc[0] = 420;
    run(&b, &s, 1);
    assert(!b.charge_ma && b.discharge_ma < 2000);
    b = (Bms){0};
    s = normal();
    run(&b, &s, 31);
    s.ma = -2000;
    uniform(&s, 3640);
    run(&b, &s, 1);
    float r0 = R0_MOHM[1][3], seen = 60000.f / 2000; // 60 mV step at 2 A
    assert(b.r[0] > r0 + .1f * (seen - r0) && b.r[0] < r0 + .2f * (seen - r0));
    b = (Bms){0};
    s = normal();
    s.dc[1] = 379; // 0.1 K below the predictive ceiling: thermal limit beats the linear taper
    run(&b, &s, 40);
    assert(!b.faults && b.discharge_ma > 0 && b.discharge_ma < 2000);
    s.dc[1] = 380;
    run(&b, &s, 1);
    assert(!b.discharge_ma && !b.charge_ma);
    puts("SOC, SOH, SOP and step resistance OK");
}
static int rest_mv(int pct) { return OCV_MV[1][pct] + (OCV_MV[2][pct] - OCV_MV[1][pct]) / 11; }
static void settle(Bms *b, Sample *s, int pct) {
    s->ma = 0;
    uniform(s, rest_mv(pct));
    run(b, s, 6001);
}
static void move(Bms *b, Sample *s, int ma, int seconds) { // voltage held mid-range, current counted
    s->ma = ma;
    uniform(s, 3700);
    run(b, s, seconds * 10);
}
static void partial_health(void) {
    Bms b = {0};
    Sample s = normal();
    settle(&b, &s, 80);
    move(&b, &s, -3600, 900); // 900 mAh, a swing too small on its own
    settle(&b, &s, 60);
    assert(!b.h.capacity);
    move(&b, &s, -3600, 900);
    settle(&b, &s, 40); // 1800 mAh over 40 %, so 4500 mAh
    printf("Partial discharge capacity %u mAh\n", b.h.capacity);
    assert(b.h.capacity >= 4785 && b.h.capacity <= 4815); // first blend from 4900
    uint32_t before = b.h.capacity;
    move(&b, &s, 900, 3600 * 2); // charge 1800 mAh back
    settle(&b, &s, 80);
    printf("After partial charge %u mAh\n", b.h.capacity);
    assert(b.h.capacity < before && b.h.capacity >= 4695 && b.h.capacity <= 4740 && !b.faults);
}
static void balancing(void) {
    Bms b = {0};
    Sample s = normal();
    uniform(&s, 3900);
    run(&b, &s, 32);
    step(&b, &s, b.now + 100, true, false);
    s.ma = 350;
    s.mv[3] += 40;
    s.stack += 40;
    run(&b, &s, 1);
    assert(b.mask == 0x8000);
    s.balance = b.mask;
    run(&b, &s, 100);
    assert(!b.mask && b.pause_ms);
    s.balance = 0;
    run(&b, &s, 200);
    assert(b.mask == 0x8000);
    s.dc[2] = 360;
    run(&b, &s, 1);
    assert(!b.mask && !b.faults);
    puts("single-cell balancing, physical channel 16, cooldown OK");
}
static void driver(void) {
    Sample s = {0};
    assert(!configure());
    set16(mem + 1, 0x7695);
    stuck = 1;
    assert(!configure());
    stuck = 0;
    corrupt = 0x9304;
    assert(!configure() && failed_reg == 0x9304);
    corrupt = 0;
    assert(configure());
    assert(mem[0x9265] == 0x98 && mem[0x9269] == 0xe4 && mem[0x9266] == 0xd5 &&
           mem[0x926a] == 0xe6);
    assert(mem[0x9304] == 7 && mem[0x9305] == 128 && mem[0x9300] == 15);
    assert(mem[0x9278] == 84 && mem[0x9282]==7 && mem[0x9284]==8);
    assert(acquire(&s) == STALE);
    reg[0x62] = 128;
    set16(reg + 0x14, 3700);
    set16(reg + 0x16, 3701);
    set16(reg + 0x18, 3702);
    set16(reg + 0x32, 3703);
    set16(reg + 0x34, 1481);
    set16(reg + 0x3a, -1350);
    set16(reg + 0x70, 2982);
    set16(reg + 0x74, 2983);
    set16(reg + 0x76, 2984);
    assert(!acquire(&s) && s.ma == -1350 && s.stack == 14810 && s.mv[3] == 3703 && s.dc[2] == 252);
    assert(acquire(&s) == STALE);
    reg[0x62] = 128;
    echo_bad = 1;
    assert(!audit());
    echo_bad = 0;
    mem[0x9304] = 0;
    assert(acquire(&s) == CONFIG);
    online = 0;
    assert(acquire(&s) == IO && !inhibit());
    online = 1;
    assert(configure());
#if BENCH
    assert(outputs(true, 32768) && reg[127] == 5 && mem[0x84] == 128);
    assert(!outputs(true, 3));
    assert(inhibit() && reg[127] == 0 && mem[0x84] == 0);
#else
    assert(!outputs(true, 1) && !enables);
#endif
    puts("BQ transaction model, config corruption, NACK and interlocks OK");
}
// Synthetic tracking and rejection tests. Measured replay lives in validation/.
static void loaded_test(void) {
    Bms b={0},anchor={0};
    Sample s=normal();
    const int amps[]={1000,3000,2000,4000};
    float slow=0;
    for (int k=0;k<44500;k++) {
        int load=amps[(k/300)%4];
        slow+=(load-slow)*.005f;
        s.ma=-load;
        // Deliberately different, linear voltage law and 20 s polarization.
        int mv=(int)(4090.f-945.f*(k/36000.f*2.5f/4.65f)-load*.020f-slow*.016f);
        uniform(&s,mv);
        run(&b,&s,1);
        if (k==10000) anchor=b;
    }
    assert(anchor.window.active && !reported_capacity(&anchor));
    assert(!b.faults && b.health_source==3 && b.loaded_mAh>3500 && b.loaded_mAh<=4900 && !b.h.capacity);
    Bms clean=b;
    clean.loaded_mAh=0;
    run(&clean,&s,1);
    run(&b,&s,1);
    assert(clean.discharge_mw==b.discharge_mw && soc_permille(&clean)==soc_permille(&b));
    for(int k=0;k<8;k++){
        b=anchor; s=normal(); s.ma=-2000;
        if(k==0)s.ma=200;
        if(k==1)s.dc[0]=360;
        if(k==2){s.mv[0]-=40;s.stack-=40;}
        if(k==3)s.balance=1;
        if(k==4)s.dc[0]=s.dc[1]=140;
        if(k==5)s.dc[2]=379;
        if(k==6)s.ma=-5100;
        step(&b,&s,b.now+(k==7?351:100),false,false);
        assert(!b.window.active && !b.loaded_mAh);
        if(k==6)assert(b.faults&OCD);
        if(k==7)assert(b.faults&STALE);
    }
    b=anchor; s=normal(); run(&b,&s,600);
    assert(b.window.active);
    run(&b,&s,601);
    assert(!b.window.active);
    b=(Bms){0};s=normal();s.ma=-3000;run(&b,&s,36000);
    assert(!reported_capacity(&b));
    puts("Variable-load SOH, short pause, flat voltage, interrupted windows and control isolation OK");
}
int main(void) {
    loaded_test();
    protections();
    estimates();
    partial_health();
    balancing();
    driver();
    return 0;
}
