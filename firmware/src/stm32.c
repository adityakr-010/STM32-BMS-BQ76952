// STM32L452RET6, R4.7. HSE 8 MHz, fallback HSI16 with CAN disabled.
#include "port.h"
#define R(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define BIT(n) (1u << (n))
#define A 0x48000000u
#define B 0x48000400u
#define C 0x48000800u
#define RCC 0x40021000u
static unsigned mhz;
#define CAN1 0x40006400u
#define IWDG 0x40003000u
#define DWT R(0xe0001004)
static volatile uint32_t ticks;
void systick(void) { ticks++; }
uint32_t ms(void) { return ticks; }
void delay_ms(unsigned n) {
    uint32_t t = ms();
    while (ms() - t < n) {
    }
}
static void usec(unsigned n) {
    uint32_t t = DWT;
    while (DWT - t < mhz * n) {
    }
}
void kick(void) { R(IWDG) = 0xaaaa; }
static void pin(unsigned base, unsigned p, unsigned mode, unsigned af, unsigned pull) {
    unsigned a = base + 32 + (p / 8) * 4, k = 4 * (p % 8);
    R(a) = (R(a) & ~(15u << k)) | (af << k);
    R(base + 12) = (R(base + 12) & ~(3u << (2 * p))) | (pull << (2 * p));
    R(base) = (R(base) & ~(3u << (2 * p))) | (mode << (2 * p));
}
static volatile bool edge;
void alert_irq(void) {
    R(0x40010414) = BIT(13);
    edge = true;
}
bool alert(void) {
    bool was = edge;
    edge = false;
    return was || !(R(C + 16) & BIT(13));
}
// J1 SWD mailbox. SW1 is wired to the AFE only. No control via CAN.
volatile uint32_t service, heartbeat, status_led, log_index;
volatile char debug_log[2048];
void tx(char ch) { debug_log[log_index++ & 2047u]=ch; }
void led(bool on) { status_led=on; }
static bool lease;
static uint32_t stamp, previous;
bool button(void) { return lease; }
int key(void) {
    uint32_t k=service, t=ms(), h=heartbeat;
    service=0;
    if (k==0x53544F50u) return '!';
    if (k==0x3f) return '?';
    if (h!=previous) { previous=h; stamp=t; }
    if (lease && t-stamp>750u) { lease=false; return 'X'; }
    if (BENCH && mhz==8 && k==0x42454E43u && h && t-stamp<250u) {
        lease=true;
        return 'A';
    }
    return -1;
}
static bool can_ok;
static void bus(void) {
    // No CAN receive filters. Automatic bus-off recovery, no automatic retries.
    R(CAN1) = BIT(6) | BIT(4) | 1;
    unsigned t = ms();
    while (!(R(CAN1 + 4) & 1))
        if (ms() - t > 10)
            return;
    R(CAN1 + 28) = (1u << 20) | (12u << 16); // 8MHz / (1 * 16) = 500 kbit/s
    R(CAN1) &= ~1u;
    can_ok = true;
}
bool can(unsigned id, const uint8_t d[8]) {
    if (!can_ok || (R(CAN1 + 4) & 1))
        return false;
    unsigned slots = (R(CAN1 + 8) >> 26) & 7;
    if (!slots)
        return false;
    unsigned i = __builtin_ctz(slots);
    unsigned a = CAN1 + 0x180 + 16 * i;
    R(a + 4) = 8;
    for (int j = 0; j < 2; j++) {
        uint32_t w = 0;
        for (unsigned k = 0; k < 4; k++)
            w |= (uint32_t)d[j * 4 + k] << (k * 8);
        R(a + 8 + j * 4) = w;
    }
    R(a) = (id << 21) | 1;
    return true;
}
#define SCL 6
#define SDA 7
static void line(unsigned p, bool high) {
    R(B + 24) = BIT(p + (high ? 0 : 16));
    usec(5);
}
static bool level(unsigned p) { return (R(B + 16) & BIT(p)) != 0; }
static bool up(void) {
    line(SCL, true);
    uint32_t t = DWT;
    while (!level(SCL))
        if (DWT - t > 2000*mhz)
            return false;
    usec(4);
    return true;
}
static bool start(void) {
    line(SDA, true);
    if (!up() || !level(SDA))
        return false;
    line(SDA, false);
    line(SCL, false);
    return true;
}
static bool stop(void) {
    line(SCL, false);
    line(SDA, false);
    bool ok = up();
    line(SDA, true);
    return ok && level(SDA);
}
static bool byteout(uint8_t x) {
    for (int i = 7; i >= 0; i--) {
        line(SDA, (x >> i) & 1);
        if (!up())
            return false;
        line(SCL, false);
    }
    line(SDA, true);
    if (!up())
        return false;
    bool ack = !level(SDA);
    line(SCL, false);
    return ack;
}
static bool bytein(uint8_t *x, bool last) {
    line(SDA, true);
    unsigned w = 0;
    for (int i = 0; i < 8; i++) {
        if (!up())
            return false;
        w = w * 2 + level(SDA);
        line(SCL, false);
    }
    line(SDA, last);
    if (!up())
        return false;
    line(SCL, false);
    line(SDA, true);
    *x = w;
    return true;
}
bool rd(uint8_t reg, uint8_t *d, unsigned n) {
    bool ok = start() && byteout(0x10) && byteout(reg) && start() && byteout(0x11);
    for (unsigned i = 0; ok && i < n; i++)
        ok = bytein(d + i, i + 1 == n);
    return stop() && ok;
}
bool wr(uint8_t reg, const uint8_t *d, unsigned n) {
    bool ok = start() && byteout(0x10) && byteout(reg);
    for (unsigned i = 0; ok && i < n; i++)
        ok = byteout(d[i]);
    bool done = stop();
    usec(100);
    return done && ok;
}
void setup(void) {
    R(0xe000ed88) |= 15u << 20;
    __asm volatile("dsb; isb");
    R(0xe000ed08)=0x08000000;
    R(RCC+0x4c) |= 7; // GPIOA/B/C
    R(RCC+0x58) |= BIT(28)|BIT(25)|BIT(10); // PWR CAN1 RTCAPB
    R(RCC+0x60) |= 1; // SYSCFG
    (void)R(RCC+0x60);
    R(0x40007000) |= BIT(8);
    R(0x40007004) |= BIT(10); // VDDUSB present
    R(RCC+0x94) |= 1;
    if (!(R(RCC+0x90)&0x300)) R(RCC+0x90)|=BIT(9);
    R(RCC+0x90)|=BIT(15);
    R(RCC)|=BIT(8)|BIT(16);
    for (unsigned i=0;i<400000 && !(R(RCC)&BIT(17));++i) {}
    unsigned sw=(R(RCC)&BIT(17))?2:1;
    R(RCC+8)=(R(RCC+8)&~3u)|sw;
    for(unsigned i=0;i<100000 && ((R(RCC+8)>>2)&3)!=sw;i++) {}
    if (((R(RCC+8)>>2)&3)!=sw) for(;;) {}
    mhz=sw==2?8:16;
    R(0xe000edfc) |= BIT(24);
    R(0xe0001000) |= 1;
    R(0xe000e014) = mhz*1000-1;
    R(0xe000e018) = 0;
    R(0xe000e010) = 7;
    pin(C,13,0,0,1);
    R(0x40010014)=(R(0x40010014)&~0xf0u)|0x20; // EXTICR4 PC13
    R(0x4001040c)|=BIT(13);
    R(0x40010414)=BIT(13);
    R(0x40010400)|=BIT(13);
    R(0xe000e104)=BIT(8); // EXTI15_10 IRQ40
    if (mhz==8) {
        R(A+8)|=3u<<24;
        pin(A,11,2,9,1);
        pin(A,12,2,9,1);
        bus();
    }
    R(B + 4) |= BIT(SDA) | BIT(SCL);
    line(SCL, true);
    line(SDA, true);
    pin(B, SCL, 1, 0, 0);
    pin(B, SDA, 1, 0, 0);
    for (int i = 0; i < 9 && !level(SDA); i++) {
        line(SCL, false);
        if (!up())
            break;
    }
    stop();
    R(IWDG) = 0x5555;
    R(IWDG + 4) = 4;
    R(IWDG + 8) = 1000;
    delay_ms(3);
    kick();
    R(IWDG) = 0xcccc;
}
// Two RTC backup records, committed by writing the signature last.
#define BK(i) R(0x40002850u + 4u * (i))
static uint32_t seq;
static uint32_t crc(unsigned k) {
    uint32_t c = ~0u;
    for (unsigned i = 1; i < 6; i++) {
        c ^= BK(k + i);
        for (int j = 0; j < 32; j++)
            c = (c >> 1) ^ ((c & 1) ? 0xedb88320u : 0);
    }
    return ~c;
}
void restore(History *h) {
    for (unsigned k = 0; k <= 7; k += 7) {
        if (BK(k) != 0x50353045 || BK(k + 6) != crc(k) || BK(k + 1) <= seq)
            continue;
        uint32_t q = BK(k + 2);
        if (q && (q < DESIGN/2 || q > DESIGN))
            continue;
        seq = BK(k + 1);
        h->capacity = q;
        h->cycles_milli = BK(k + 3);
        h->events = BK(k + 4);
        h->last_fault = BK(k + 5);
    }
}
void save(const History *h) {
    unsigned k = (++seq & 1) * 7;
    BK(k) = 0;
    BK(k + 1) = seq;
    BK(k + 2) = h->capacity;
    BK(k + 3) = h->cycles_milli;
    BK(k + 4) = h->events;
    BK(k + 5) = h->last_fault;
    BK(k + 6) = crc(k);
    BK(k) = 0x50353045;
}
void idle(void) { __asm volatile("wfi"); }
