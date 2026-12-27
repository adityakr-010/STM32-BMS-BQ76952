#include "afe.h"
unsigned failed_reg;
static bool word(uint8_t addr, uint16_t *v) {
    uint8_t a[2];
    if (!rd(addr, a, 2))
        return false;
    *v = (uint16_t)(a[0] | a[1] << 8);
    return true;
}
static bool send16(uint8_t reg, uint16_t val) {
    uint8_t a[2] = {val, val >> 8};
    return wr(reg, a, 2);
}
static bool cmd(uint16_t id) {
    if (!send16(0x3e, id))
        return false;
    delay_ms(3);
    return true;
}
static bool get(uint16_t id, uint8_t *data, unsigned n) {
    uint16_t echo;
    return cmd(id) && word(0x3e, &echo) && echo == id && rd(0x40, data, n);
}
static bool sub(uint16_t id, uint16_t *v) {
    uint8_t a[2];
    if (!get(id, a, 2))
        return false;
    *v = (uint16_t)(a[0] | a[1] << 8);
    return true;
}
static bool put(uint16_t id, uint32_t v, unsigned n) {
    uint8_t a[6] = {id, id >> 8, v, v >> 8, v >> 16, v >> 24}, sum = 0;
    for (unsigned i = 0; i < n + 2; i++)
        sum += a[i];
    uint8_t tail[2] = {(uint8_t)~sum, n + 4};
    if (!wr(0x3e, a, n + 2))
        return false;
    delay_ms(2);
    if (!wr(0x60, tail, 2))
        return false;
    delay_ms(4);
    return true;
}
typedef struct {
    uint16_t id;
    uint8_t size;
    uint32_t value;
} Setting;
// Simulator profile only. No OTP, security, shutdown or permanent fuse writes.
static const Setting profile[] = {
    {0x9304, 2, 0x8007}, {0x9303, 1, 5},    {0x92fc, 1, 0x82}, {0x92fd, 1, 7},    {0x92fe, 1, 0},
    {0x92ff, 1, 7},      {0x9300, 1, 15},   {0x9261, 1, 0xfc}, {0x9262, 1, 0xf7}, {0x9263, 1, 2},
    {0x9265, 1, 0x98},   {0x9266, 1, 0xd5}, {0x9267, 1, 2},    {0x9269, 1, 0xe4}, {0x926a, 1, 0xe6},
    {0x926b, 1, 2},      {0x9314, 1, 5},    {0x92b2, 2, 2},    {0x9308, 1, 0x2d}, {0x9309, 1, 1},
    {0x9275, 1, 60},     {0x9276, 2, 30},   {0x9278, 1, 84},   {0x9279, 2, 20},   {0x9280, 1, 2},
    {0x9281, 1, 4},      {0x9282, 1, 7},   {0x9283, 1, 3},    {0x9284, 1, 8},   {0x9285, 1, 2},
    {0x9286, 1, 1},      {0x9287, 1, 3},    {0x929a, 1, 40},   {0x929b, 1, 1},    {0x929c, 1, 35},
    {0x929d, 1, 45},     {0x929e, 1, 1},    {0x929f, 1, 40},   {0x92a0, 1, 45},   {0x92a1, 1, 1},
    {0x92a2, 1, 40},     {0x92a6, 1, 5},    {0x92a7, 1, 1},    {0x92a8, 1, 10},   {0x92a9, 1, 5},
    {0x92aa, 1, 1},      {0x92ab, 1, 10},   {0x9335, 1, 0},    {0x9339, 1, 15},   {0x933a, 1, 1},
    {0x926d, 2, 0xf880}, {0x91a8, 4, 0},    {0x91ac, 4, 0}};
static Setting setting(unsigned i) {
    Setting p = profile[i];
    if (p.size == 4) {
        union {
            float f;
            uint32_t u;
        } gain;
        gain.f = p.id == 0x91a8 ? CC_GAIN : CC_GAIN * 298261.6178f;
        p.value = gain.u;
    }
    return p;
}
static bool matches(Setting p) {
    uint8_t a[4];
    if (!get(p.id, a, p.size))
        return false;
    for (unsigned k = 0; k < p.size; k++)
        if (a[k] != (uint8_t)(p.value >> (8 * k)))
            return false;
    return true;
}
#define COUNT (sizeof profile / sizeof *profile)
static unsigned cursor;
bool audit(void) {
    Setting p = setting(cursor);
    if (!matches(p)) {
        failed_reg = p.id;
        return false;
    }
    cursor = (cursor + 1) % COUNT;
    return true;
}
bool inhibit(void) {
    bool off = cmd(0x95);
    bool bal = put(0x83, 0, 2);
    uint8_t f;
    uint16_t m;
    return off && bal && rd(0x7f, &f, 1) && !(f & 15) && sub(0x83,&m) && m==0;
}
static bool cfg(bool enter) {
    uint16_t v;
    if (!cmd(enter ? 0x90 : 0x92))
        return false;
    for (int i = 0; i < 40; i++) {
        if (word(0x12, &v) && ((v & 1) != 0) == enter)
            return true;
        delay_ms(5);
    }
    return false;
}
bool configure(void) {
    uint16_t id;
    failed_reg = 1;
    if (!sub(1, &id) || id != 0x7695)
        return false;
    failed_reg = 0x95;
    if (!inhibit() || !cmd(0x9a))
        return false;
    failed_reg = 0x90;
    if (!cfg(true))
        return false;
    bool ok = true;
    for (unsigned i = 0; i < COUNT; i++) {
        Setting p = setting(i);
        failed_reg = p.id;
        if (!put(p.id, p.value, p.size) || !matches(p)) {
            ok = false;
            break;
        }
    }
    bool exited = cfg(false);
    if (!ok || !exited || !inhibit())
        return false;
    cursor = 0;
    for (unsigned i = 0; i < COUNT; i++)
        if (!audit())
            return false;
    failed_reg = 0;
    return send16(0x62, 0x80);
}
uint32_t acquire(Sample *s) {
    uint16_t v;
    if (!word(0x12, &v))
        return IO;
    if (v & 0x19)
        return CONFIG;
    if (!word(0x62, &s->alarm))
        return IO;
    if (!(s->alarm & 128))
        return STALE;
    if (!send16(0x62, 128))
        return IO;
    static const uint8_t cell[] = {0x14, 0x16, 0x18, 0x32}, temp[] = {0x70, 0x74, 0x76};
    for (int i = 0; i < 4; i++) {
        if (!word(cell[i], &v))
            return IO;
        s->mv[i] = (int16_t)v;
    }
    if (!word(0x34, &v))
        return IO;
    s->stack = 10 * (int16_t)v;
    if (!word(0x3a, &v))
        return IO;
    s->ma = (int16_t)v - CURRENT_OFFSET_MA;
    for (int i = 0; i < 3; i++) {
        if (!word(temp[i], &v))
            return IO;
        s->dc[i] = (int16_t)v - 2732;
    }
    s->safety = s->pf = 0;
    for (int i = 0; i < 4; i++) {
        uint8_t x;
        if (i < 3) {
            if (!rd(3 + 2 * i, &x, 1))
                return IO;
            s->safety |= (uint32_t)x << (8 * i);
        }
        if (!rd(11 + 2 * i, &x, 1))
            return IO;
        s->pf |= (uint32_t)x << (8 * i);
    }
    if (!rd(0x7f, &s->fets, 1) || !sub(0x83, &s->balance))
        return IO;
    if (!matches(setting(0))) {
        failed_reg = 0x9304;
        return CONFIG;
    }
    if (!audit())
        return CONFIG;
    return 0;
}
bool bleed(uint16_t bal) {
#if BENCH
    if (bal && bal != 1 && bal != 2 && bal != 4 && bal != 32768)
        return false;
    return put(0x83, bal, 2);
#else
    return !bal && put(0x83, 0, 2);
#endif
}
bool outputs(bool run, uint16_t bal) {
    if (!run)
        return inhibit();
#if BENCH
    uint16_t status;
    if (bal && bal != 1 && bal != 2 && bal != 4 && bal != 32768)
        return false;
    if (!sub(0x57, &status))
        return false;
    if (!(status & 16)) {
        if (!cmd(0x95) || !cmd(0x22) || !sub(0x57, &status) || !(status & 16))
            return false;
    }
    return bleed(bal) && cmd(0x96);
#else
    (void)bal;
    return false;
#endif
}
