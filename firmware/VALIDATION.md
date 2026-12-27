# Samsung 50E | Firmware v5

This version adds a rest-free, variable-discharge SOH estimate to the STM32L452 prototype. The new estimate is diagnostic only. It never changes the charge or discharge limits, protection logic, or capacity used by the SOC integrator. Use a cell simulator only. The current schedules in this report describe offline replay, not pack operating instructions.

![Validation results](evidence/SOH-v5.png)

## When will it report?

The firmware keeps the v4 method for its calibrated high-current window and the existing rested capacity learner. The new method learns during a discharge with changing current. It does not require a fully charged start, a specific current or any rest. It does require a substantial portion of a discharge. The first minute lets the voltage response settle. After that the estimator samples approximately every 20 mAh. It requires at least 2.3 Ah **between usable observations**, 80 observations, a fitted depth change of at least 44 percentage points and estimated depth of discharge between 70% and 88% at reporting. In practice the initial estimate often arrives near 30% remaining SOC or later. A shallow cycle may yield no update.

The window begins with at least 200 mA discharge and cell probes between 15 and 35 °C. Both must stay at or above 15 and below 38 °C with a difference of at most 3 °C. Idle periods under 100 mA are tolerated up to 120 seconds. A positive measured charging current, excessive imbalance (>30 mV), balancing, fault, excessive gap, 24-hour timeout, or current above the advisory discharge limit clears the unfinished window. A previous estimate can remain visible. No persistent storage was added. Source codes in CAN 0x514 word 3 identify unknown (0), rested (1), specialized steady (2) or variable-current (3). A later successful rested update can replace a loaded result. See docs/protocol.md.

## Estimator

- Integrate current with elapsed time using trapezoids and carry fractional mA·s. A 30 s filtered discharge current interpolates between two monotone median voltage curves measured at 23 °C, roughly 0.245 and 4.9 A. Correct rapid current changes using 19.3 mΩ. This approximates the transient voltage drop. It does not model all polarization or aging effects.
- Infer depth of discharge from mean cell voltage and the current-dependent curve. This avoids estimating capacity from the same SOC integrator that already assumes capacity. Use centered online least squares with an intercept for unknown starting depth. Capacity in Ah is the reciprocal of the slope of depth fraction versus discharged Ah.
- Reject high residuals (RMS above 2.5 percentage points), inadequate span, and capacity outside 55–110% of the reference. Limit reported health to 100% of 4,900 mAh. Short variable sessions are not accumulated across charging or resets. The new curve fit is specific to Samsung 50E cells, not other chemistries.

## Validation design

Source data: Stroebl et al., [Multi-Stage Lithium Ion Battery Aging Study](https://figshare.com/articles/dataset/25975315), CC BY 4.0 per Phase 10 provenance. Analysis uses only the six supplied pilot cells. Generate the curves from fit cells 057, 131, S001 and S019 (44 high-rate and 8 slow traces at 23 °C). Score on 021 and S004. Repeated checkups on the same cells are correlated. These cells have informed design choices, including the later reporting gate and retaining the v4 path. This is internal development evidence.

Host replay invokes the production C step() at 100 ms with no enable request and stops at the first latched fault. Measured timestamps are interpolated across intervals up to 15 seconds. Four copies of the same cell, two copies of its temperature, and a 25 °C board channel emulate a balanced pack. No rest is inserted. Each run starts with no history. Error is the absolute difference in percentage points between the first reported SOH and integrated full discharge capacity divided by 4.9 Ah. The reference includes later observations unavailable to the firmware. Recorded discharges can extend beyond the prototype limits after the estimate. Results measure estimation only, not operating safety. See evidence/results.csv for first and last errors, source and stop reason.

### Measured discharges on two validation cells

| Chamber | Current | v4 reports | v5 reports | v5 mean absolute error | Worst |
|---|---|---:|---:|---:|---:|
| 23 °C | 4.9 A | 26/26 | 26/26 | 2.56 | 5.46 |
| 23 °C | 0.245 A | 0/4 | 4/4 | 1.23 | 3.39 |
| 10 °C | 4.9 A | 0/4 | 4/4 | 2.71 | 3.47 |
| 10 °C | 0.245 A | 0/4 | 0/4 | — | — |
| 45 °C | Both | 0/8 | 0/8 | — | — |

The 23 °C high-rate results use source 2. The new source 3 provided the other eight measured estimates. At 10 °C the high-rate cells warmed into the probe gate. There is no cold calibration. At 23 °C the slow estimate took 12.6–13.9 hours. Its MAE is 1.63 points if scored against the same checkup's high-rate capacity instead of slow capacity. See evidence/slow_comparison.csv. Slow measurements cover initial and final checkups only.

### Modeled variable-current challenges

The pilot's aging cycles exceed host limits and the short pulses do not provide a long in-range variable-current reference discharge. The five challenges below are **simulated**. They use four pairs of measured slow and high-rate curves at equal discharged mAh, modeled voltage transitions with 20 s lag and 22 mΩ, and a blended temperature. They run to 85% of the smaller measured capacity, with 4.9 A reference capacity for scoring. The physical curves overlap the estimator's modeling assumptions. Performance can be optimistic.

| Changing current profile | v5 reports | MAE (pp) | Worst (pp) |
|---|---:|---:|---:|
| Light, 0.35–1.1 A | 4/4 | 1.87 | 5.16 |
| 180 s steps, 0.55–4.1 A | 4/4 | 2.65 | 7.46 |
| 9 s steps, 0.5–3.7 A | 4/4 | 2.55 | 7.16 |
| Start 800 mAh into discharge, 1–4 A | 4/4 | 1.42 | 3.86 |
| 30 s pauses, 0–3.5 A | 4/4 | 2.52 | 7.26 |

v4 produced zero reports here. v5 reported in 20/20 runs with MAE 2.20 pp, median absolute error 1.03 pp and worst 7.46 pp. Cell 021 averaged 3.32 pp and S004 averaged 1.08 pp. The 20 runs are not 20 independent cells. The 36 supplementary simulations in evidence/stress.csv use a different transient approximation, including 1, 2, 3 and 4 A, random current changes, sensor offsets, noise and four short runs. All four 1.4 Ah runs withheld a new result. The worst absolute error under a −50 mA offset was 9.46 pp. Independent variable-load cycler testing remains necessary.

## Regression and reproduction

The first experimental regression alone worsened the steady 4.9 A MAE to 4.37 pp. Final v5 retains the v4 high-rate estimator and waits for more depth before reporting source 3. The host compared SOC, control capacity, fault mask, mode, balancing, current and power limits sample by sample on 130 measured and 60 modeled runs including calibration cells. All matched v4. Host unit tests, sanitizers, 21 ARM fault scenarios and four clock setup tests passed. The dataset replay uses host C. ARM emulation tests startup and faults separately.

From this directory, with the supplied Phase 10 and prior v4 folders extracted separately, run on little-endian Linux with GCC and Python. Use a working copy because these commands regenerate logs and data.

~~~bash
python3 -m pip install -r requirements.txt -r validation/requirements.txt
make test monitor bench
ASAN_OPTIONS=detect_leaks=0 make sanitizer
make emulate
python3 validation/prepare.py /path/to/Phase10
cmp build/generated.h src/discharge.h
python3 validation/run.py /path/to/v4
python3 validation/stress.py
python3 validation/scan.py /path/to/Phase10
python3 validation/plot.py
~~~

The optional scan.csv screens the 49 full validation files and starts new offline segments after faults or invalid data. Its event fields are time, step code, capacity, SOH permille, minimum and maximum current magnitude and source. It is distinct from scored discharge replay. Data archives and v4 are not bundled.
