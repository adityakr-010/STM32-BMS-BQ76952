# 4S Lithium-Ion Battery Management System

**Custom PCB | STM32L452 | BQ76952 | Embedded C | EKF | SOC/SOH/SOP | CAN**

[![KiCad 3D render of the populated R4.7 four-layer BMS board](assets/images/pcb_render.png)](assets/images/pcb_render.png)

An end-to-end Battery Management System (BMS) designed for a 4S1P lithium-ion battery pack using Samsung INR21700-50E cells. The project integrates custom PCB design, battery protection, bare-metal embedded firmware, model-based battery state estimation, predictive thermal management, cell balancing and CAN communication.

The firmware incorporates experimentally derived battery parameters and computationally efficient estimation algorithms suitable for resource-constrained microcontrollers.

> [!WARNING]
> **Simulator use only.** Neither firmware image is qualified for live cells. R25 is unpopulated, so the secondary protection IC cannot trigger fuse F3.

[Hardware](hardware/R4/) · [Firmware](firmware/src/) · [SOC replay results](#soc-validation-results) · [SOH results](#soh-validation) · [Build and test](#13-build-and-testing)

## Key Features

- Custom four-layer PCB designed in KiCad.
- STM32L452RET6 ARM Cortex-M4F microcontroller.
- TI BQ76952 battery monitoring and protection AFE.
- Extended Kalman Filter (EKF) based SOC estimation.
- Online internal resistance estimation.
- Rest-free state-of-health (SOH) estimation under variable discharge loads, with a separate rested capacity learner.
- Predictive, thermally constrained SOP estimation.
- Passive cell balancing.
- Autonomous hardware protection and firmware supervisory control.
- CAN-based battery telemetry.
- Watchdog supervision, communication timeout handling and fault latching.
- Host-based firmware testing, ARM emulation and measured battery-data replay.

## 1. System Specifications

| Parameter                                  | Specification        |
| ------------------------------------------ | -------------------- |
| Battery configuration                      | 4S1P                 |
| Cell                                       | Samsung INR21700-50E |
| Chemistry                                  | Lithium-ion          |
| Typical cell capacity                      | 5,000 mAh            |
| Reference capacity for SOH                 | 4,900 mAh            |
| Nominal pack voltage                       | 14.4 V               |
| Maximum charging voltage                   | 16.8 V               |
| Typical nominal energy                     | 72 Wh                |
| Maximum continuous discharge current       | 5 A                  |
| Maximum charging current                   | 1 A                  |
| Charging voltage target                    | 4.20 V/cell          |
| Configured emergency overvoltage threshold | 4.25 V/cell          |
| Microcontroller                            | STM32L452RET6        |
| Battery monitoring AFE                     | BQ76952              |
| Communication interfaces                   | CAN 2.0, I²C, SWD    |
| CAN bitrate                                | 500 kbit/s           |
| PCB dimensions                             | 96 × 68 mm           |
| PCB stack-up                               | 4 layers             |
| Firmware release | [v5 for R4.7](firmware/README.md) |
| Firmware language                          | C11                  |

## 2. System Architecture

[![BQ76952 measurement and protection paths, STM32L452 supervisory control and CAN telemetry](assets/images/architecture.png)](assets/images/architecture.svg)

The BQ76952 handles battery measurements and autonomous protection functions, while the STM32 implements battery state estimation, supervisory control, fault management and external communication.

## 3. Hardware Design

The custom PCB integrates battery monitoring, power-path control, sensing, communication and embedded processing into a single board.

### Hardware Subsystems

| Subsystem                 | Implementation                                       |
| ------------------------- | ---------------------------------------------------- |
| Battery monitoring        | BQ76952 AFE                                          |
| Embedded processing       | STM32L452RET6                                        |
| Current sensing           | Shunt-based differential measurement                 |
| Voltage sensing           | Individual cell voltage monitoring                   |
| Temperature sensing       | External thermistors                                 |
| Power-path control        | High-side charge/discharge MOSFETs                   |
| Cell balancing            | Passive resistive balancing                          |
| Secondary protection      | Independent protection IC and fuse-trigger circuitry |
| Power supply              | Onboard 3.3 V regulation                             |
| Communication             | CAN transceiver                                      |
| Programming and debugging | SWD                                                  |
| Transient protection      | TVS and ESD protection circuitry                     |

### PCB Design

- Four-layer PCB architecture with dedicated ground and power distribution.
- High-current copper routing.
- Differential current-sense routing.
- Separation of sensitive analog measurements and switching power circuitry.
- Decoupling and transient protection.
- Dedicated programming and diagnostic interfaces.
- Four M3 mounting holes.

[![Four copper layers of the R4.7 board in a two-by-two grid](assets/images/pcb_layers.png)](assets/images/pcb_layers.png)

**Full-resolution layers** · [Layer view 1](assets/images/copper_1.png) · [Layer view 2](assets/images/copper_2.png) · [Layer view 3](assets/images/copper_3.png) · [Layer view 4](assets/images/copper_4.png)

[KiCad project](hardware/R4/R4.kicad_pro) · [PCB layout](hardware/R4/R4.kicad_pcb) · [Bill of materials](hardware/R4.7-50E-BOM.csv)

### PCB Verification

| Verification parameter                              |     Result |
| --------------------------------------------------- | ---------: |
| PCB dimensions                                      | 96 × 68 mm |
| PCB pads                                            |        362 |
| Vias                                                |        266 |
| BOM references checked                              |        116 |
| Schematic pin assignments verified                  |        358 |
| DRC violations                                      |          0 |
| ERC errors                                          |          0 |
| ERC warnings                                        |          0 |
| Unconnected pads                                    |          0 |
| Footprint errors                                    |          0 |
| Unexpected split nets in Gerber connectivity check  |          0 |
| Unexpected merged nets in Gerber connectivity check |          0 |

Verification includes schematic-to-PCB connectivity checks, Gerber copper connectivity analysis, plated-hole connectivity and mounting-hole clearance inspection.

The [R4.7 board verification report](firmware/evidence/board.txt) documents design checks. Electrical performance still requires bench testing.

## 4. Embedded Firmware Architecture

The firmware is implemented in C11 using a modular, bare-metal architecture targeting the STM32L452RET6 Cortex-M4F microcontroller.

| Module      | Responsibility                                     |
| ----------- | -------------------------------------------------- |
| `bms.c`     | SOC, SOH, SOP, balancing and protection algorithms |
| [`health.inc`](firmware/src/health.inc) | Variable-load regression and steady-current SOH calibration |
| [`discharge.h`](firmware/src/discharge.h) | Samsung 50E voltage curves for two discharge rates |
| `afe.c`     | BQ76952 communication and configuration            |
| `app.c`     | Application control and supervisory logic          |
| `stm32.c`   | Register-level MCU peripheral drivers              |
| `start.c`   | Startup and initialization                         |
| `cal.h`     | Dataset-derived battery model parameters           |
| `profile.h` | Battery operating and protection configuration     |
| `port.h`    | Hardware abstraction interface                     |
| `l452.ld`   | MCU linker configuration                           |

The firmware implements register-level peripheral configuration, I²C communication, CAN telemetry, independent watchdog supervision, fault latching, measurement plausibility checks, protection configuration verification and safe-state output control.

## 5. State of Charge (SOC) Estimation

SOC estimation combines a first-order equivalent circuit model, Extended Kalman Filter, coulomb counting and rest-based voltage correction.

### First-Order Equivalent Circuit Model

The battery is represented using open-circuit voltage, ohmic internal resistance and an RC polarization network.

Terminal voltage

```math
V_t=V_{OC}(SOC,T)-IR_0-V_p
```

Polarization voltage

```math
\frac{dV_p}{dt}=-\frac{V_p}{R_1C_1}+\frac{I}{C_1}
```

SOC prediction

```math
SOC_{k+1}=SOC_k-\frac{I_k\Delta t}{3600Q}
```

In these equations, current is positive during discharge. The C firmware uses the opposite sign convention.

- $I$ is the current in amperes.
- Q is the estimated battery capacity in Ah.
- T is the measured temperature.
- Vp is the polarization voltage.

### Estimation Strategy

An independent single-state EKF is implemented for each cell during initialization and operation until the first qualifying rest period. The estimator subsequently transitions to coulomb counting with periodic rest-based voltage correction.

The estimation architecture includes the following features.

- Temperature-dependent pseudo-OCV characteristics.
- Temperature-dependent resistance parameters.
- Online internal resistance estimation.
- RC polarization modelling.
- Cell-balancing current compensation.
- Individual cell SOC tracking.
- Weakest-cell-based pack SOC estimation.

### SOC Validation Results

The estimator was evaluated through offline replay of 34 measured Samsung 50E discharge traces.

| Test scenario                              | Mean SOC error | Worst trace error |
| ------------------------------------------ | -------------: | ----------------: |
| Initialization after rest                  |      **1.88%** |             5.34% |
| After rest with +50 mA current sensor bias |      **2.03%** |             5.83% |
| Mid-discharge initialization without rest  |      **2.64%** |             7.05% |

[![Mean and worst per-trace SOC errors across 34 measured discharges for each of three initialization and bias scenarios](assets/images/soc_replay.png)](assets/images/soc_replay.svg)

The [replay script](firmware/tools/replay/run.py) computes the mean absolute SOC error for each trace in percentage points. The [original v3 SOC report](firmware/evidence/replay.txt) gives the average and maximum of those trace means. Starting mid-discharge raised the average by 0.76 percentage points compared with starting after rest. The replay uses wider trip limits to evaluate full discharge cycles.

These are dataset-based replay results. The same cell population contributed to estimator development, so the results do not constitute independent generalization measurements.

## 6. State of Health (SOH) Estimation

**Firmware v5 can estimate SOH during discharge without waiting for a rest or requiring a fixed current.** It reports estimated capacity as a percentage of the 4,900 mAh reference. The two estimates made under load are diagnostic only. The original rested capacity remains the only learned capacity used by SOC and power calculations.

| Method | When it applies | CAN source |
|---|---|---:|
| Rested capacity | Two 10-minute rests at least 40 SOC percentage points apart, within 24 hours at 15–35 °C | 1 |
| Steady discharge | The v4 calibration for a sustained 4.85–4.95 A discharge from 3.95 to 3.45 V per cell | 2 |
| Variable discharge | Current integration and online regression over a sufficiently long discharge | 3 |

The [variable-current estimator](firmware/src/health.inc) integrates current over time and uses two measured Samsung 50E voltage curves to infer depth of discharge. It fits depth against discharged ampere-hours. The reciprocal of the fitted slope gives capacity in Ah. The intercept accounts for an unknown starting charge.

The estimator needs at least **2.3 Ah between usable observations** and an estimated depth of discharge of 70–88% when it reports. Shallow cycles may yield no update. Charging, balancing, a fault or a current above the advisory limit interrupts learning. A previous estimate may remain visible. The [CAN protocol](firmware/docs/protocol.md) identifies the source in word 3 of frame `0x514`, with zero meaning unavailable.

### SOH validation

The firmware was replayed on a host using Samsung 50E data from four calibration cells and two internal validation cells. Each run started with empty history. The table counts runs that produced an estimate. Errors compare the first estimate with the integrated capacity of the corresponding discharge, in percentage points (pp).

| Measured discharge | v4 coverage | v5 coverage | v5 mean absolute error | Worst error |
|---|---:|---:|---:|---:|
| 4.9 A at 23 °C | 26/26 | 26/26 | 2.56 pp | 5.46 pp |
| 0.245 A at 23 °C | 0/4 | 4/4 | 1.23 pp | 3.39 pp |
| 4.9 A at 10 °C | 0/4 | 4/4 | 2.71 pp | 3.47 pp |
| 0.245 A at 10 °C | 0/4 | 0/4 | — | — |
| Both rates at 45 °C | 0/8 | 0/8 | — | — |

The 4.9 A tests at 23 °C used the steady-current method. The variable-current method added eight estimates. At 10 °C the high-rate cells warmed into the permitted sensor range. The four slow discharges at 23 °C took 12.6–13.9 hours to produce an estimate.

[![Mean absolute SOH error and coverage for measured discharges and modeled changing loads](firmware/evidence/SOH-v5.png)](firmware/evidence/SOH-v5.svg)

### Changing-load simulations

The pilot data lacked long, in-range variable-load discharges. Five simulated schedules reused four pairs of measured voltage curves. **v5 reported SOH in 20 of 20 simulations**, compared with zero for v4. Mean absolute error was **2.20 pp**, with a worst case of **7.46 pp**. The reference was the corresponding measured 4.9 A capacity.

[![Individual absolute SOH errors for four paired checkups under each of five simulated current schedules](firmware/evidence/SOH-spread.png)](firmware/evidence/SOH-spread.svg)

Repeated checkups on two development cells limit generalization. Independent physical variable-load testing remains open.

[Validation method](firmware/VALIDATION.md) · [Per-run results](firmware/evidence/results.csv) · [Sensor and load stress tests](firmware/evidence/stress.csv) · [Replay code](firmware/validation/)

## 7. State of Power (SOP) Estimation

The SOP algorithm dynamically estimates permissible charging and discharging power according to the battery's operating state.

The algorithm considers individual cell voltage limits, internal resistance, polarization resistance, available SOC, measured temperature, predicted heating and configured current limits.

The allowable current is determined by the most restrictive applicable constraint.

```math
I_{allowable}=\min(I_{voltage},I_{SOC},I_{thermal},I_{configured})
```

Available battery power

```math
P_{available}=V_{pack}I_{allowable}
```

The weakest cell determines the pack-level operating limit.

[![Estimated discharge power versus SOC for a synthetic four-cell voltage sweep at 23 °C](assets/images/sop_soc.png)](assets/images/sop_soc.svg)

The firmware estimates discharge power using the predicted pack voltage under load. This synthetic sweep uses four equal cell voltages at 23 °C and zero measured current.

### Predictive Thermal Limiting

A 60-second predictive thermal constraint estimates temperature rise using resistive heat generation and experimentally derived single-cell thermal capacity.

```math
P_{heat}=I^2R
```

Short-horizon adiabatic temperature-rise approximation

```math
\Delta T=\frac{I^2Rt}{C_{th}}
```

| Parameter                   |      Value |
| --------------------------- | ---------: |
| Prediction horizon          | 60 seconds |
| Cell thermal capacitance    |  72.33 J/K |
| Predictive thermal ceiling  |       38°C |
| Maximum charging current    |        1 A |
| Maximum discharging current |        5 A |

[![Firmware current limits for charging and discharging as simulated temperature rises](assets/images/thermal_derating.png)](assets/images/thermal_derating.svg)

The [temperature sweep](firmware/tools/sop_sweep.c) holds each cell at the 23 °C calibration voltage for 50% SOC and varies all three temperature inputs together. Both advisory limits reach zero at 38 °C. The [CSV](firmware/evidence/sop_sweep.csv) contains both synthetic sweeps.

Pack-level thermal behaviour and SOP prediction accuracy remain subject to physical validation.

## 8. Battery Characterization

Battery model parameters are derived from publicly available measured Samsung INR21700-50E cell data.

The characterization pipeline covers six steps.

- Temperature-dependent pseudo-OCV extraction.
- Internal resistance parameter extraction.
- Equivalent circuit parameter identification.
- Thermal parameter estimation.
- Firmware calibration header generation.
- Offline estimator replay.

| Characterization parameter       | Value              |
| -------------------------------- | ------------------ |
| Cell population                  | 6 cells            |
| Cells used for parameter fitting | 4                  |
| Characterization temperatures    | 10°C, 23°C, 45°C   |
| SOC replay discharge traces      | 34                 |
| Equivalent circuit model         | First-order RC     |
| Firmware calibration format      | Generated C header |

The curves below show the [firmware calibration tables](firmware/src/cal.h) at 10, 23 and 45 °C. Select a graph to open its SVG.

| Pseudo-open-circuit voltage | Ohmic resistance |
| --- | --- |
| [![Pseudo-OCV versus SOC at three temperatures](assets/images/ocv_mv.png)](assets/images/ocv_mv.svg) | [![Ohmic resistance R0 versus SOC at three temperatures](assets/images/r0_mohm.png)](assets/images/r0_mohm.svg) |
| **Polarization resistance** | **RC time constant** |
| [![Polarization resistance R1 versus SOC at three temperatures](assets/images/r1_mohm.png)](assets/images/r1_mohm.svg) | [![RC time constant versus SOC at three temperatures](assets/images/tau_s.png)](assets/images/tau_s.svg) |

**Data** — Stroebl et al., *Multi-Stage Lithium Ion Battery Aging Study*, [Figshare 25975315](https://figshare.com/articles/dataset/25975315).

## 9. Battery Protection and Cell Balancing

The protection architecture combines autonomous AFE protection with MCU-based supervisory control.

| Protection mechanism        | Implementation                       |
| --------------------------- | ------------------------------------ |
| Cell overvoltage            | AFE and firmware                     |
| Cell undervoltage           | AFE and firmware                     |
| Charging overcurrent        | AFE and firmware                     |
| Discharging overcurrent     | AFE and firmware                     |
| Short-circuit protection    | AFE                                  |
| Temperature protection      | AFE and firmware                     |
| Communication failure       | Firmware safe-state handling         |
| Watchdog supervision        | MCU                                  |
| Invalid measurements        | Firmware plausibility checks         |
| Configuration corruption    | Firmware verification                |
| Fault recovery              | Latched fault and supervised restart |
| Predictive current derating | SOP algorithm                        |

The firmware continuously evaluates battery operating conditions and requests charge/discharge path shutdown when unsafe conditions are detected.

### Passive Cell Balancing

Cell balancing is implemented through the BQ76952 and supervised by the STM32 using individual cell voltages, voltage imbalance, operating conditions, temperature restrictions, cooldown intervals and fault-state restrictions.

Balancing current is accounted for in individual cell SOC estimation.

## 10. CAN Communication

The BMS supports standard CAN communication at 500 kbit/s for integration with external controllers and monitoring systems.

The transmit-only telemetry interface reports the following values.

- Individual cell voltages and pack voltage.
- Pack current and temperature measurements.
- SOC, SOH and SOP.
- Charging and discharging current limits.
- Protection and fault status.
- Cell-balancing status.

Python utilities are provided for CAN frame decoding and telemetry analysis.

## 11. Firmware Verification and Testing

### Host-Based Testing

The firmware test suite covers the following functions.

- SOC estimation.
- SOH learning under changing loads, interrupted windows and rested partial cycles.
- SOP current limiting.
- Fault detection and latching.
- Cell-balancing control and cooldown.
- Communication failure handling.
- Configuration verification.
- BQ76952 communication modelling.
- Timer rollover handling.
- Protection state transitions.

### ARM Emulation

ARM emulation is used to exercise target firmware execution and peripheral interaction without requiring a connected battery pack.

Both v5 images passed [21 emulated fault scenarios and four clock tests](firmware/evidence/emulation.txt) in total. The [host comparison](firmware/evidence/summary.txt) matched v4 and v5 SOC, current and power limits, control capacity, mode, balancing and fault outputs across 190 measured and modeled runs, including calibration records.

### Firmware Binary Size

| Firmware image   |   Binary size |
| ---------------- | ------------: |
| Monitor firmware | **15.71 KiB** |
| Bench firmware   | **15.97 KiB** |

The firmware maintains a compact executable footprint while implementing battery estimation, protection and communication functions.

## 12. Repository Structure

| Directory | Contents |
| --- | --- |
| [hardware](hardware/) | R4.7 KiCad project, footprints, BOM and prototype Gerbers |
| [firmware/src](firmware/src/) | Embedded C, peripheral drivers and calibration tables |
| [firmware/test](firmware/test/) | Host tests, ARM emulation and peripheral models |
| [firmware/tools](firmware/tools/) | Calibration, CAN decoding, replay and SOP sweeps |
| [firmware/validation](firmware/validation/) | SOH calibration, replay, stress tests and plots |
| [firmware/evidence](firmware/evidence/) | Test logs, replay summary and sweep data |
| [firmware/docs](firmware/docs/) | Protocol and engineering notes |
| [assets/images](assets/images/) | PCB views, system architecture and plots |

## 13. Build and Testing

### Requirements

- Linux or WSL
- Python 3.12
- GCC
- GNU Make
- Binutils
- Zig ARM cross-compilation toolchain
- STM32CubeProgrammer

### Environment Setup

```bash
cd firmware
python3 -m venv .venv
source .venv/bin/activate
python3 -m pip install -r requirements.txt
```

### Build Firmware

```bash
make monitor bench
```

### Run Host Tests

```bash
make test
```

### Run Sanitizer Tests

```bash
ASAN_OPTIONS=detect_leaks=0 make sanitizer
```

### Run ARM Emulation

```bash
make emulate
```

### Firmware Images

| Image         | Purpose                                                               |
| ------------- | --------------------------------------------------------------------- |
| `monitor.hex` | Battery measurement and monitoring with no software enable path       |
| `bench.hex`   | Supervised protection, FET and balancing tests using a cell simulator |
| `.elf`        | Debugging and symbol information                                      |
| `.bin`        | Raw firmware binary                                                   |

## 14. Limitations and Future Work

- Independent SOC validation across additional cells and operating profiles.
- Independent variable-load cell tests for SOH and experimental verification of SOP predictions.
- Pack-level thermal characterization.
- Persistent storage and freshness tracking for estimates made under load.
- Hardware cold-start and power-supply verification.
- Secondary fuse-trigger protection qualification.
- Verification of overvoltage thresholds against cell specifications and hardware measurement tolerances.
- Hardware-in-the-loop protection and fault-response testing.

## Safety Notice

This project is an engineering prototype and is not a certified battery management system.

The supplied firmware images are intended for controlled evaluation using an isolated, independently current-limited battery cell simulator with an external hardware disconnect.

Neither firmware image is currently qualified for live-cell operation.

## License

See the [firmware license](firmware/LICENSE) and [Zig license](firmware/docs/Zig-LICENSE.txt).
