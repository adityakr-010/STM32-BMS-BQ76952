#include "bms.h"
#include "cal.h"

static float clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float ab(float x) { return x < 0 ? -x : x; }
static int min(int a, int b) { return a < b ? a : b; }
static int max(int a, int b) { return a > b ? a : b; }
static const uint16_t bit[] = {1, 2, 4, 0x8000};
// Rest voltage and resistance tables come from the public 50E dataset (cal.h).
// Cell temperature is the mean of the two cell probes, in degrees C.
static float cell_temp(const Sample *s) { return (s->dc[0] + s->dc[1]) * .05f; }
static float ocv_at(int i, float t) {
    int j = t > 23;
    float w = clamp(j ? (t - 23) / 22 : (t - 10) / 13, 0, 1);
    return (1 - w) * OCV_MV[j][i] + w * OCV_MV[j + 1][i];
}
static float ocv(int mv, float t) {
    float lo = ocv_at(0, t);
    if (mv <= lo)
        return 0;
    for (int i = 1; i <= 100; i++) {
        float hi = ocv_at(i, t);
        if (mv <= hi)
            return ((i - 1) + (hi > lo ? (mv - lo) / (hi - lo) : 1)) * .01f;
        lo = hi;
    }
    return 1;
}
static int band(float t) { return (t > 16.5f) + (t > 34); }
static int soc_bin(float z) {
    return (z > .075f) + (z > .2f) + (z > .4f) + (z > .6f) + (z > .8f);
}
// Slow polarization resistance. Before SOC is known, take the largest in the band.
static float r1(const Bms *b, int i, float t) {
    if (b->anchored)
        return R1_MOHM[band(t)][soc_bin(b->soc[i])];
    float r = 0;
    for (int k = 0; k < 6; k++)
        if (R1_MOHM[band(t)][k] > r)
            r = R1_MOHM[band(t)][k];
    return r;
}
// One-state EKF per cell with a known RC polarization branch (1RC model).
// Returns the corrected SOC. cur is in mA, positive charging.
static void ekf(Bms *b, int i, const Sample *s, float dz, uint32_t dt, float mean) {
    float t = cell_temp(s);
    int j = band(t);
    if (!b->anchored) { // first sample: rough start, large uncertainty
        b->soc[i] = ocv((int)(s->mv[i] - s->ma * b->r[i] / 1000), t);
        b->var[i] = .09f;
        b->pol[i] = 0;
        return;
    }
    float z = clamp(b->soc[i] + dz, 0, 1);
    int k = soc_bin(z);
    float a = 1 - clamp(dt / (1000 * TAU_S[j][k]), 0, 1); // backward-safe RC decay
    b->pol[i] = a * b->pol[i] + (1 - a) * R1_MOHM[j][k] * mean / 1000;
    float p = b->var[i] + 1e-8f * dt / 1000;
    int n = (int)(z * 100);
    if (n > 99)
        n = 99;
    float slope = (ocv_at(n + 1, t) - ocv_at(n, t)) * 100; // mV per unit SOC
    float model = ocv_at(n, t) + (z * 100 - n) * slope / 100 + b->pol[i] + s->ma * b->r[i] / 1000;
    // 20 mV per second of data, so the update rate does not change the trust in voltage.
    float noise = 400 * 1000.f / (dt ? dt : 100);
    float gain = p * slope / (slope * slope * p + noise);
    b->soc[i] = clamp(z + gain * (s->mv[i] - model), 0, 1);
    b->var[i] = clamp((1 - gain * slope) * p, 0, 1);
}
static float lowest(const Bms *b) {
    float z = 1;
    for (int i = 0; i < 4; i++)
        if (b->soc[i] < z)
            z = b->soc[i];
    return z;
}
int soc_permille(const Bms *b) { return b->anchored ? (int)(1000 * lowest(b) + .5f) : -1; }
#include "health.inc"
int soh_permille(const Bms *b) {
    uint32_t q = reported_capacity(b);
    return q ? (int)(q * 1000 / DESIGN) : -1;
}
static void zero_limits(Bms *b) {
    b->charge_ma = b->discharge_ma = b->peak_ma = 0;
    b->charge_mw = b->discharge_mw = b->peak_mw = 0;
}
void trip(Bms *b, uint32_t why) {
    if (!b->faults) {
        b->h.events++;
        b->h.last_fault = why;
    }
    b->faults |= why;
    b->window = (HealthWindow){0};
    b->steady = (SteadyWindow){0};
    b->mode = TRIPPED;
    b->mask = 0;
    b->armed = false;
    b->learning = false;
    zero_limits(b);
}
uint16_t select_cell(const Sample *s) {
    int lo = 5000, hi = 0, j = 0;
    for (int i = 0; i < 4; i++) {
        lo = min(lo, s->mv[i]);
        if (s->mv[i] > hi) {
            hi = s->mv[i];
            j = i;
        }
    }
    return lo >= 3800 && hi < 4220 && hi - lo >= 30 ? bit[j] : 0;
}
static void estimate(Bms *b, const Sample *s, uint32_t dt) {
    float cap = b->h.capacity ? b->h.capacity : DESIGN;
    float dq = (s->ma + b->prev_i) * .5f * dt / 3600000.f;
    if (!b->baseline)
        dq = 0;
    float di = s->ma - b->prev_i;
    for (int i = 0; i < 4; i++) {
        if (!b->baseline)
            b->r[i] = R0_MOHM[band(cell_temp(s))][3]; // dataset R0 near 50 % SOC
        if (b->baseline && !s->balance && !b->mask && ab(di) >= 1000 && dt <= 250) {
            float r = (s->mv[i] - b->prev_v[i]) * 1000 / di;
            if (r >= 5 && r <= 250)
                b->r[i] += .15f * (r - b->r[i]);
        }
        b->prev_v[i] = s->mv[i];
        float bleed = (s->balance & bit[i]) ? BLEED_MA * dt / 3600000.f : 0;
        if (b->rested)
            b->soc[i] = clamp(b->soc[i] + (dq - bleed) / cap, 0, 1);
        else
            ekf(b, i, s, (dq - bleed) / cap, dt, (s->ma + b->prev_i) * .5f);
    }
    b->anchored = true;
    b->baseline = true;
    b->prev_i = s->ma;
    b->throughput += ab(dq);
    while (b->throughput >= (DESIGN / 500.f)) {
        b->throughput -= (DESIGN / 500.f);
        b->h.cycles_milli++;
    }
    if (b->learning) {
        b->delta_mah -= dq; // net discharge since the reference rest
        b->learn_ms += dt;
        // Drop the reference if charge was not metered, it got too old, or the cells were hot or cold.
        if (s->balance || b->learn_ms > LEARN_MAX_MS || s->dc[0] < 150 || s->dc[1] < 150 ||
            s->dc[0] > 350 || s->dc[1] > 350)
            b->learning = false;
    }
    if (ab(s->ma) > 30 || s->balance) {
        b->rest = 0;
        return;
    }
    // One capacity-learning point per qualifying rest.
    if (b->rest >= REST_MS)
        return;
    b->rest += dt;
    if (b->rest < REST_MS)
        return;
    float z = 1;
    for (int i = 0; i < 4; i++) {
        float a = ocv(s->mv[i], cell_temp(s));
        if (a < z)
            z = a;
        b->soc[i] = b->rested ? b->soc[i] + .25f * (a - b->soc[i]) : a;
    }
    b->rested = true;
    bool mild = s->dc[0] >= 150 && s->dc[1] >= 150 && s->dc[0] <= 350 && s->dc[1] <= 350;
    float span = b->start_soc - z;
    if (b->learning && ab(span) >= LEARN_SPAN) {
        float q = b->delta_mah / span;
        if (q >= (DESIGN / 2) && q <= (DESIGN * 1.05f)) {
            float old = b->h.capacity ? b->h.capacity : DESIGN;
            b->health_source = 0;
            b->loaded_mAh = 0; // a later valid rested update supersedes the volatile estimate
            b->h.capacity = (uint32_t)clamp(.75f * old + .25f * q + .5f, DESIGN / 2, DESIGN);
        }
        b->learning = false;
    }
    // Keep the older reference until the swing is large enough.
    if (!b->learning && mild) {
        b->learning = true;
        b->delta_mah = 0;
        b->learn_ms = 0;
        b->start_soc = z;
    }
}
// Voltage-limited power at the cell stack. Positive charge current raises terminal voltage.
static void limits(Bms *b, const Sample *s, int cold, int hot) {
    float tc = clamp((cold - 50) / 100.f, 0, 1) * clamp((400 - hot) / 80.f, 0, 1);
    float td = clamp((cold - 50) / 100.f, 0, 1) * clamp((450 - hot) / 100.f, 0, 1);
    float c = MAX_CHG_MA * tc, d = MAX_DSG_MA * td, p = MAX_DSG_MA * td, sum = 0, rs = 0;
    for (int i = 0; i < 4; i++) {
        float r = clamp((b->r[i] + r1(b, i, cell_temp(s))) * 1.25f, 35, 320);
        float e = s->mv[i] - s->ma * b->r[i] / 1000;
        // Keep a 60 s adiabatic temperature rise below 38 C (45 C trip less the 7 K worst model error).
        float room = clamp(380 - hot, 0, 1000) * .1f, ti = 1000 * __builtin_sqrtf(room * CTH_J_K / (r / 1000 * 60));
        c = clamp(ti, 0, c);
        d = clamp(ti, 0, d);
        p = clamp(ti, 0, p);
        sum += e;
        rs += r;
        c = clamp((4200 - e) * 1000 / r, 0, c);
        d = clamp((e - 3100) * 1000 / r, 0, d);
        p = clamp((e - 3100) * 1000 / r, 0, p);
        if (b->anchored) {
            float q = (b->h.capacity ? b->h.capacity : DESIGN) * 3600000.f;
            c = clamp((1 - b->soc[i]) * q / 60000, 0, c);
            d = clamp(b->soc[i] * q / 60000, 0, d);
            p = clamp(b->soc[i] * q / 5000, 0, p);
        }
    }
    if (p > d)
        p = d;
    b->charge_ma = (int)c;
    b->discharge_ma = (int)d;
    b->peak_ma = (int)p;
    b->charge_mw = (int)((sum + c * rs / 1000) * c / 1000);
    b->discharge_mw = (int)((sum - d * rs / 1000) * d / 1000);
    b->peak_mw = (int)((sum - p * rs / 1000) * p / 1000);
}
void step(Bms *b, const Sample *s, uint32_t now, bool start, bool stop) {
    uint32_t dt = b->initialized ? now - b->now : 0;
    b->now = now;
    b->initialized = true;
    if (b->faults)
        return;
    if (stop) {
        trip(b, STOP);
        return;
    }
    if (dt > MAX_GAP_MS) {
        trip(b, STALE);
        return;
    }
    int lo = 5000, hi = 0, sum = 0, cold = 1000, hot = -1000;
    uint32_t f = 0;
    if (s->pf || s->safety)
        f |= AFE;
    for (int i = 0; i < 4; i++) {
        int v = s->mv[i];
        lo = min(lo, v);
        hi = max(hi, v);
        sum += v;
        if (v < 1500 || v > 4600)
            f |= SENSOR;
    }
    if (lo <= 3000)
        f |= UV;
    if (hi >= 4250)
        f |= OV;
    if (hi - lo > 200)
        f |= IMBALANCE;
    if (ab(sum - s->stack) > 150)
        f |= SENSOR;
    for (int i = 0; i < 3; i++) {
        int t = s->dc[i];
        cold = min(t, cold);
        hot = max(t, hot);
        if (t < -300 || t > 900)
            f |= SENSOR;
    }
    if (cold <= 50 || hot >= 450 || (s->ma > 30 && hot >= 400))
        f |= TEMP;
    if (s->ma > MAX_CHG_MA)
        f |= OCC;
    if (s->ma < -MAX_DSG_MA)
        f |= OCD;
    if (!b->armed && (s->fets & 15))
        f |= FET;
    if (s->balance && s->balance != b->mask)
        f |= BAL;
    if (f) {
        trip(b, f);
        return;
    }
    int prior = b->prev_i;
    estimate(b, s, dt);
    if (b->good < 3000)
        b->good += dt;
    if (b->good >= 3000)
        b->mode = b->armed ? ACTIVE : READY;
    if (b->mode == READY && start && ab(s->ma) < 50 && hot < 390 && lo > 3150 && hi < 4220) {
        b->mode = ACTIVE;
        b->armed = true;
    }
    if (b->mode != WAIT)
        limits(b, s, cold, hot);
    if (b->discharge_ma >= -s->ma) {
        steady_health(b, s, dt, prior);
        loaded_health(b, s, dt, prior);
    } else {
        b->window = (HealthWindow){0};
        b->steady = (SteadyWindow){0};
    }
    if (b->pause_ms)
        b->pause_ms = dt >= b->pause_ms ? 0 : b->pause_ms - dt;
    uint16_t want =
        b->armed && !b->pause_ms && hot < 350 && cold >= 150 && s->ma >= 50 && s->ma <= 800
            ? select_cell(s)
            : 0;
    if (b->mask && (want != b->mask || (b->bal_ms += dt) >= 10000)) {
        b->mask = 0;
        b->bal_ms = 0;
        b->pause_ms = 20000;
    } else if (!b->mask)
        b->mask = want;
}
