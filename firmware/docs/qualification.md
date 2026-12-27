# Engineering limits and verification

## Pack

Samsung SDI INR21700-50E V1.0, four cells in series. Design normalization uses 4900 mAh at the standard 0.2 C test, 3.63 V nominal per cell, 14.52 V pack and 71.148 Wh by multiplication. Samsung specifies 4753 mAh minimum at 1 C. Accessible capacity at 5 A and with this narrower voltage window must be measured. Do not assume 5000 mAh or use an old pack history. Cell dimensions reach 21.25 mm diameter and 70.80 mm height. Allow extra mechanical space for insulation, interconnects, strain relief and temperature sensing. Use a professionally assembled pack. No direct soldering to cells.

Samsung lists 4.20 V charge, 2.50 V discharge cutoff, 0–45 °C charge and −20–60 °C discharge ambient. Cell sensing cannot replace an ambient check. Establish the hottest cell surface locations for J2 and J3. The maximum continuous discharge is 9.8 A. The 14.7 A noncontinuous listing does not define a 10 A, five-second pulse duty. This build removes the pulse exception. Target 1 A charge and 5 A discharge, with test setpoints below the actual trip limits to allow tolerance. Use separate regulated CC/CV charging equipment. A 16.8 V pack ceiling is not a charger setpoint for this conservative profile.

## Control

A fresh scan requires FULLSCAN. The host checks the 0x8007 cell mask and rotates through the entire verified RAM profile. U1 ALERT on PC13 signals an edge with periodic polling as backup. PB6 and PB7 implement open-drain I²C. PA11 and PA12 use CAN1 AF9. The independent MCU watchdog and requested two-second U1 host watchdog cannot guarantee isolation on loss of power, failed switches or a stuck bus. No automatic rearming. No shipped low-power or cold-start guarantee. Verify host watchdog recovery and startup defaults on the actual device.

| Check | Prototype setting |
|---|---|
| Host cell trips | ≤3000 or ≥4250 mV, spread >200 mV, stack mismatch >150 mV |
| Host current | Above +1000 mA or below −5000 mA trips on a fresh sample |
| Thermal | Any sensor ≤5 or ≥45 °C, also ≥40 °C with charge over 30 mA |
| U1 voltage | Nominal CUV 3036 mV and COV 4149.2 mV |
| U1 current | 2 mΩ nominal, OCC 4 mV, OCD1 14 mV, OCD2 16 mV. Nominal 2, 7 and 8 A respectively. SCD code 1, delay code 3. Verify thresholds, tolerances, timing and hot switching on the fixture. |
| Balance | One cell, 30 mV spread, all ≥3800 mV and below 4220 mV, 50–800 mA charging, 15 to below 35 °C, 10 s maximum on and 20 s rest |
| Failure handling | 350 ms maximum accepted inter-sample gap after initialization. First valid scan timeout 1.5 s. Repeated inhibition and readback after faults. |

The 2 mΩ shunt produces only 2 mV at 1 A. The hardware comparator is backup protection. The charger must enforce current. At 5 A the shunt sees 10 mV and dissipates 50 mW. Each additional 100 mAh of imbalance takes about 1.67 h of actual bleed at an assumed 60 mA. Duty limits extend this time. Measure current and resistor temperature. R9 excludes board loads returning directly through VSS. Measure these for long-term SOC correction.

## Estimators

SOC starts unknown until ten minutes of rest within 30 mA with no balancing. The voltage ladder is synthetic test data. Replace REST_MV in src/profile.h with measured 50E rested voltages for 0 through 100 percent in ten percent increments. Use a consistent temperature and capacity window. The integrator uses trapezoidal current, compensated updates, estimated bleed and a quarter-error correction on later qualifying rests. Pack SOC follows the lowest cell. SOH uses learned capacity divided by 4900 mAh after a rested discharge from at least 90 percent to at most 20 percent. The resistance step estimator is a separate diagnostic. No validated impedance-based health percentage is available. RTC backup records retain learned capacity, cycle count and fault history only while the backup supply remains present. U4 VBAT shares 3V3 on this board.

SOP uses a simple current-step resistance estimate with temperature, voltage and SOC limits. No elevated peak allowance. It is advisory and omits transient polarization, lead losses and the converter draw. No accuracy claim applies until controlled cycler tests, independent validation and sensor calibration. The simulated 3920 mA discharge result tests arithmetic alone.

## Hardware release

The cell is external. PCB geometry and components remain R4.7. There is no guarantee of cold boot from bare cells. With R25 open the independent OV heater is disabled. The 50E specification does not establish a guaranteed minimum short-time resistance. Reassess source fault current, F1/F3 coordination, branch fusing, sensor-lead drop, switch SOA and transients before live use. The separate external-protection list is an unqualified fixture proposal. No permanent resistor bank is prescribed for an operational pack. Do not perform a live short. Confirm physical interruption and heater operation with qualified equipment. The mechanical change requires a new 21700-compatible pack assembly.

## References

- [Samsung SDI INR21700-50E specification V1.0, sections 3 and 7](https://e2e.ti.com/cfs-file/__key/communityserver-discussions-components-files/196/INR21700_2D00_50E-Cell-Specification_5F00_V1.0_5F00_180711.pdf)
- [TI BQ76952 reference manual](https://www.ti.com/lit/ug/sluuby2b/sluuby2b.pdf)
- [ST STM32L452xx data sheet](https://www.st.com/resource/en/datasheet/stm32l452re.pdf)
- [Dexerials SFJ series](https://www.dexerials.jp/en/products/surface-mount-fuse/sfj0412.html)
