# R4.7 Samsung 50E telemetry

CAN frames are standard 11-bit identifiers with DLC 8. Each payload is four little-endian 16-bit words, unsigned unless marked signed. Sent in groups approximately twice a second. These are project-local IDs. Check bus ownership before connecting. Frames have no application acknowledgement or transaction counter. Treat stale or mixed data as invalid. CAN transmission is best-effort and cannot be used as a safety interlock.

| ID | Word 0 | Word 1 | Word 2 | Word 3 |
|---|---|---|---|---|
| 0x510 | Cell 1 mV | Cell 2 mV | Cell 3 mV | Cell 4 mV |
| 0x511 | Stack mV | Signed current mA | SOC permille | SOH permille |
| 0x512 | TS1 signed d°C | TS3 signed d°C | HDQ signed d°C | U1 balance mask |
| 0x513 | State | Fault mask | FET status | Alarm snapshot |
| 0x514 | Charge mA | Discharge mA | Peak cap mA | SOH source (0 unknown, 1 rest, 2 v4 fixed load, 3 v5 variable load) |
| 0x515 | Charge 0.1 W | Discharge 0.1 W | Peak cap 0.1 W | Learned mAh |
| 0x516 | Safety A and B | Safety C | PF A and B | PF C and D |
| 0x517 | Last failed register | CAN enqueue drops low word | Design mAh | Bench build flag |
| 0x518 | Cell 1 resistance | Cell 2 resistance | Cell 3 resistance | Cell 4 resistance |
| 0x519 | Milli-cycles low | Milli-cycles high | Event count low | Last trip cause |

Signed current is positive into the cells. Temperatures are tenths of a degree Celsius. 65535 means unknown for CAN SOC/SOH, -1 in the SWD log. Capacity zero means unlearned. Balance bits 0, 1, 2 and 15 map to cells 1–4. Power estimates are at the stack, before board losses. They are advisory and do not command or authorize current. In a fault, ignore all measurements except as last-known diagnostics.

State codes are 0 WAIT, 1 READY, 2 ACTIVE and 3 TRIPPED. The debug variable status_led mirrors the state. There is no MCU status LED on this PCB.

| Mask | Cause |
|---|---|
| 0x0001 | Communication error or off request not confirmed |
| 0x0002 | Configuration, reset indication or readback failure |
| 0x0004 | Missing fresh scan or sampling gap |
| 0x0008 | U1 safety or permanent failure status |
| 0x0010 | Sensor plausibility or stack disagreement |
| 0x0020 / 0x0040 | Cell undervoltage / overvoltage |
| 0x0080 | Temperature outside software window |
| 0x0100 / 0x0200 | Charge / discharge overcurrent |
| 0x0400 | Reserved |
| 0x0800 | Cell spread above 200 mV |
| 0x1000 | Unexpected FET status |
| 0x2000 | Local stop |
| 0x4000 | Balance mismatch |

SWD memory log reports a CSV header at startup. Time is unsigned milliseconds presented as signed 32-bit decimal. The reg column is the decimal address or command of the last configuration failure. Safety and PF bytes are packed least significant byte first. SWD memory log reports mW, equivalent milli-cycles, event count, first cause of the last trip, CAN enqueue failures, estimated resistance in 0.1 mΩ per cell and the sampled active-low alert assertion. The status snapshot can predate shutdown. 0x513 reports U1 command state and conveys no secondary latch feedback.
Frame 0x518 reports estimated milliohms multiplied by 10. The initial 50 mΩ is a model seed. Ignore it as a fault-current bound. The peak fields cannot exceed the continuous limits. 0x8000 in the fault mask is reserved for startup.

## v5 health reporting

The last 16-bit word of 0x514 identifies the last SOH source. 0 means unavailable, 1 rested, 2 v4 steady-current calibration, 3 variable-current regression. The latter two use volatile state. They do not set the capacity used by the power or SOC algorithms. Interruptions erase the incomplete fit, not a completed result. A reported estimate may therefore be old. A reset clears loaded estimates. Only a valid retained rested capacity can be restored. No timestamp or confidence value is encoded.
