// Diagnostic only. No feedback into control capacity, protection, SOC or SOP.
#include "discharge.h"

// Samsung 50E, measured 1C reference discharges only. No control feedback.
// First falling crossing from 3950 to 3450 mV under a stable load.
// Aggregate trapezoids in twice-mA-ms, carrying fractions of a coulomb.
static void steady_health(Bms *b, const Sample *s, uint32_t dt, int prior) {
    SteadyWindow *w = &b->steady;
    int lo = s->mv[0], hi = lo;
    for (int j = 1; j < 4; j++) {
        lo = min(lo, s->mv[j]);
        hi = max(hi, s->mv[j]);
    }
    int cold = min(s->dc[0],s->dc[1]), hot = max(s->dc[0],s->dc[1]);
    if (s->ma > -4850 || s->ma < -4950 || hi-lo > 30 || s->balance || b->mask ||
        cold < 200 || hot >= 380 || hot-cold > 30 || !dt || dt > MAX_GAP_MS) {
        *w = (SteadyWindow){0};
        return;
    }
    if (!w->armed) {
        if (lo >= 3980 && cold >= 210 && hot <= 260) {
            w->stable += dt;
            if (w->stable >= 3000) w->armed = true;
        } else w->stable = 0;
        return;
    }
    if (!w->running) {
        if (lo > 3950) return;
        if (lo < 3940) { *w = (SteadyWindow){0}; return; }
        w->running = true;
        w->minimum = lo;
        return;
    }
    if (lo > w->minimum + 20 || lo < w->minimum - 15 ||
        (w->duration += dt) > 3300000u) {
        *w = (SteadyWindow){0};
        return;
    }
    w->minimum = min(lo, w->minimum);
    uint32_t area = w->rem + (uint32_t)(-s->ma - prior) * dt;
    w->mAs += area / 2000u;
    w->rem = area % 2000u;
    if (lo > 3450) return;
    float partial = w->mAs / 3600.f;
    // Linear least squares on four fit cells. Limited to near the observed span.
    if (partial >= 2400.f && partial <= 2800.f) {
        float q = 1.9524f * partial - 25.0533f * cell_temp(s) + 473.1078f;
        b->health_source = 2;
        b->window.specialized = true;
        b->loaded_mAh = (uint32_t)clamp(q+.5f, 0, DESIGN);
    }
    *w = (SteadyWindow){0};
}


static float curve_mv(int k, float f) {
    return slow_mv[k] + f * ((float)fast_mv[k] - slow_mv[k]);
}
// Infer depth independently of the SOC integrator, avoiding circular Q estimation.
static float depth(float mv, float f) {
    int a=0, b=100;
    while (b-a>1) {
        int k=(a+b)/2;
        if (curve_mv(k,f)>mv) a=k;
        else b=k;
    }
    float hi=curve_mv(a,f), lo=curve_mv(b,f);
    if (hi<=lo) return -1;
    return .01f*(a+clamp((hi-mv)/(hi-lo),0,1));
}
// Estimate slope of depth vs discharged Ah, with an unknown starting depth.
// Online centered moments, sampled by charge rather than elapsed seconds.
static void observe(Bms *b, const Sample *s) {
    HealthWindow *w=&b->window;
    float f=clamp((w->filtered_ma-245.f)/4655.f,0,1);
    float mv=(s->mv[0]+s->mv[1]+s->mv[2]+s->mv[3])*.25f;
    float corrected=mv+(-s->ma-w->filtered_ma)*.0193f;
    float y=depth(corrected,f), x=w->mAs/3600000.f;
    if (y<.04f || y>.88f) return;
    if (!w->count) w->first_x=x;
    float dx=x-w->mean_x, dy=y-w->mean_y;
    w->count++;
    w->mean_x+=dx/w->count;
    w->mean_y+=dy/w->count;
    w->xx+=dx*(x-w->mean_x);
    w->xy+=dx*(y-w->mean_y);
    w->yy+=dy*(y-w->mean_y);
    if (w->specialized || y<.70f || w->count<80 || x-w->first_x<2.3f || w->xy<=0 || w->xx<=0) return;
    float slope=w->xy/w->xx;
    float residual=w->yy-slope*w->xy;
    if (slope*(x-w->first_x)<.44f || residual>.000625f*w->count) return;
    float q=1000.f/slope;
    if (q>=.55f*DESIGN && q<=1.10f*DESIGN) {
        b->health_source=3;
        b->loaded_mAh=(uint32_t)clamp(q+.5f,0,DESIGN);
    }
}
static void loaded_health(Bms *b, const Sample *s, uint32_t dt, int prior) {
    HealthWindow *w=&b->window;
    int lo=s->mv[0],hi=lo;
    for (int j=1;j<4;j++) {
        lo=min(lo,s->mv[j]);
        hi=max(hi,s->mv[j]);
    }
    int cold=min(s->dc[0],s->dc[1]),hot=max(s->dc[0],s->dc[1]);
    if (!dt || dt>MAX_GAP_MS || s->ma>0 || s->balance || b->mask ||
        hi-lo>30 || cold<150 || hot>=380 || hot-cold>30 ||
        w->elapsed>=86400000u) {
        *w=(HealthWindow){0};
        return;
    }
    if (!w->active) {
        if (s->ma>-200 || hot>350) return;
        w->active=true;
        w->filtered_ma=-s->ma;
        return;
    }
    w->elapsed+=dt;
    w->idle_ms=s->ma>-100 ? w->idle_ms+dt : 0;
    if (w->idle_ms>120000u) {
        *w=(HealthWindow){0};
        return;
    }
    // Trapezoidal current integral. Carry fractional mA.s to avoid drift.
    uint32_t area=w->rem+(uint32_t)(-s->ma-prior)*dt;
    w->mAs+=area/2000u;
    w->rem=area%2000u;
    w->filtered_ma+=(-s->ma-w->filtered_ma)*((float)dt/(30000.f+dt));
    if (w->elapsed<60000u || w->mAs<w->next_mAs || s->ma>-200) return;
    w->next_mAs=w->mAs+72000u; // every 20 mAh
    observe(b,s);
}
uint32_t reported_capacity(const Bms *b) {
    return b->loaded_mAh ? b->loaded_mAh : b->h.capacity;
}
