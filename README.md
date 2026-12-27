# 4S Lithium-Ion Battery Management System

**Custom PCB | STM32L452 | BQ76952 | Embedded C | EKF | SOC/SOH/SOP | CAN**

[![KiCad 3D render of the populated R4.7 four-layer BMS board](assets/images/pcb_render.png)](assets/images/pcb_render.png)

An end-to-end Battery Management System (BMS) designed for a 4S1P lithium-ion battery pack using Samsung INR21700-50E cells. The project integrates custom PCB design, battery protection, bare-metal embedded firmware, model-based battery state estimation, predictive thermal management, cell balancing and CAN communication.

The firmware incorporates experimentally derived battery parameters and computationally efficient estimation algorithms suitable for resource-constrained microcontrollers.

> [!WARNING]
> **Simulator use only.** Neither firmware image is qualified for live cells. R25 is unpopulated, so the secondary protection IC cannot trigger fuse F3.

[Hardware](hardware/R4/) · [Firmware](firmware/src/) · [SOC replay results](#soc-validation-results) · [Build and test](#13-build-and-testing)

## Key Features

- Custom four-layer PCB designed in KiCad.
- STM32L452RET6 ARM Cortex-M4F microcontroller.
- TI BQ76952 battery monitoring and protection AFE.
- Extended Kalman Filter (EKF) based SOC estimation.
- Online internal resistance estimation.
- Partial-cycle capacity learning for SOH estimation.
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

[KiCad project](hardware/R4/R4.kicad_pro) · [PCB layout](hardware/R4/R4.kicad_pcb) · [Bill of materials](hardware/R4.7-50E-BOM.csv) · [Protection hold list](hardware/R4.7-External-Protection-HOLD.csv)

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

The [board verification report](firmware/evidence/board.txt) documents design checks. Electrical performance still requires bench testing.

## 4. Embedded Firmware Architecture

The firmware is implemented in C11 using a modular, bare-metal architecture targeting the STM32L452RET6 Cortex-M4F microcontroller.

| Module      | Responsibility                                     |
| ----------- | -------------------------------------------------- |
| `bms.c`     | SOC, SOH, SOP, balancing and protection algorithms |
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

The [replay script](firmware/tools/replay/run.py) computes the mean absolute SOC error for each trace in percentage points. The [report](firmware/evidence/replay.txt) gives the average and maximum of those trace means. Starting mid-discharge raised the average by 0.76 percentage points compared with starting after rest. The replay uses wider trip limits to evaluate full discharge cycles.

These are dataset-based replay results. The same cell population contributed to estimator development, so the results do not constitute independent generalization measurements.

## 6. State of Health (SOH) Estimation

The firmware calculates SOH from learned capacity. It tracks internal resistance separately for power estimation.

The implemented algorithm supports partial-cycle capacity learning during both charging and discharging, eliminating the requirement for a complete charge-discharge cycle.

### Capacity Estimation

```math
Q_{estimated}=\frac{|\Delta Ah|}{|\Delta SOC|}
```

Capacity-based SOH

```math
SOH=\frac{Q_{learned}}{Q_{reference}}\times100
```

The reference capacity is 4,900 mAh.

### Capacity Learning Conditions

| Parameter                      | Requirement              |
| ------------------------------ | ------------------------ |
| Minimum SOC difference         | 40 percentage points     |
| Rest duration at each endpoint | 10 minutes               |
| Operating temperature          | 15–35°C                  |
| Maximum learning interval      | 24 hours                 |
| Supported operating modes      | Charging and discharging |

Internal resistance is tracked to support adaptive power estimation and battery performance monitoring.

Capacity learning reference information is currently volatile and is lost following an MCU reset.

### Partial-cycle learning test

[![Synthetic host test with a 4,900 mAh reference and learned capacities of 4,800 and 4,725 mAh](assets/images/soh_learning.png)](assets/images/soh_learning.svg)

The [host test](firmware/test/test.c) simulates 1,800 mAh over a 40-point SOC change, giving a capacity estimate of 4,500 mAh. Each accepted update gives the new estimate 25% weight. Starting from 4,900 mAh, the result moves to 4,800 mAh after discharge and 4,725 mAh after recharge. These steps illustrate how the filter responds to synthetic inputs.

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
- SOH capacity learning during partial charging and discharging.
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

The repository includes ARM emulation tests and associated verification evidence. Some included evidence predates the latest estimator revision.

### Firmware Binary Size

| Firmware image   |   Binary size |
| ---------------- | ------------: |
| Monitor firmware | **13.38 KiB** |
| Bench firmware   | **13.65 KiB** |

The firmware maintains a compact executable footprint while implementing battery estimation, protection and communication functions.

## 12. Repository Structure

| Directory | Contents |
| --- | --- |
| [hardware](hardware/) | R4.7 KiCad project, footprints, BOM and prototype Gerbers |
| [firmware/src](firmware/src/) | Embedded C, peripheral drivers and calibration tables |
| [firmware/test](firmware/test/) | Host tests, ARM emulation and peripheral models |
| [firmware/tools](firmware/tools/) | Calibration, CAN decoding, replay and SOP sweeps |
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
- Experimental verification of SOH capacity estimation and SOP prediction.
- Pack-level thermal characterization.
- Persistent storage of learned battery parameters.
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
