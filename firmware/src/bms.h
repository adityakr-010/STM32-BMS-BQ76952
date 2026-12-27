#pragma once
#include "profile.h"
#include <stdbool.h>
#include <stdint.h>
enum {
    IO = 1,
    CONFIG = 2,
    STALE = 4,
    AFE = 8,
    SENSOR = 16,
    UV = 32,
    OV = 64,
    TEMP = 128,
    OCC = 256,
    OCD = 512,
    // 0x0400 reserved for the retired pulse profile
    IMBALANCE = 2048,
    FET = 4096,
    STOP = 8192,
    BAL = 16384,
    STARTUP = 32768
};
enum mode { WAIT, READY, ACTIVE, TRIPPED };
typedef struct {
    int32_t mv[4], ma, dc[3], stack; // positive charge, tenths Celsius
    uint32_t safety, pf;
    uint16_t alarm, balance;
    uint8_t fets;
} Sample;
typedef struct {
    uint32_t capacity, cycles_milli, events, last_fault;
} History;
typedef struct {
    uint32_t elapsed, idle_ms, mAs, rem, next_mAs, count;
    float filtered_ma, mean_x, mean_y, xx, xy, yy, first_x;
    bool active, specialized;
} HealthWindow;
typedef struct {
    uint32_t stable, duration, mAs, rem;
    int minimum;
    bool armed, running;
} SteadyWindow;
typedef struct {
    History h;
    HealthWindow window;
    SteadyWindow steady;
    uint8_t health_source;
    uint32_t loaded_mAh;
    float var[4], pol[4]; // EKF SOC variance and RC polarization voltage, mV
    float soc[4], r[4], prev_v[4], throughput, delta_mah, start_soc;
    int32_t prev_i;
    uint32_t learn_ms;
    uint32_t faults, now, rest, good, bal_ms, pause_ms, can_drop;
    uint16_t mask;
    enum mode mode;
    bool rested; // a rest anchor exists, so count current instead of filtering
    bool initialized, anchored, learning, baseline, armed;
    int32_t charge_ma, discharge_ma, peak_ma, charge_mw, discharge_mw, peak_mw;
} Bms;
void step(Bms *, const Sample *, uint32_t, bool, bool);
void trip(Bms *, uint32_t);
int soc_permille(const Bms *);
uint32_t reported_capacity(const Bms *);
int soh_permille(const Bms *);
uint16_t select_cell(const Sample *);
