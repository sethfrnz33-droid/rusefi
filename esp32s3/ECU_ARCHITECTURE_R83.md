# R83 — cost-optimized modular ECU architecture

TLE8888 is optional, not a board requirement. Preserve R82 external connector cavity and signal identities exactly (96 positions, 94 assigned, two reserved); the R83 CSV supersedes the internal routing column and unqualified TLE stage ratings. The prior dual-TLE design remains a comparison baseline, not a commitment to buy those ICs.

## Partition
| Subsystem | Proposed control architecture |
|---|---|
| Eight injector-capable low sides | Direct ESP32-S3 timing GPIO, protected low-side stages with appropriate inductive clamp, independent calibrated current measurement |
| Eight auxiliary low sides | SPI-controlled protected switches or local expansion-controller PWM; independent calibrated current measurement |
| Eight 5 V ignition logic outputs | Direct ESP32-S3 timing GPIO, protected 3.3-to-5 V logic buffers with fail-safe inactive state |
| Twenty universal inputs | External ADC or sensor MCU, independently switched precision pull-ups, analog voltage/temperature/digital modes |
| Two VR inputs | Dedicated differential conditioning, direct ESP32-S3 crank/cam capture |
| Two full H-bridges | Dedicated protected bridge stages with local hardware PWM, independent bidirectional current measurement, hardware inhibit/fault response |
| Two knock | Dedicated analog front ends and time-qualified capture/processing |
| Two wideband | Dedicated LSU controller channels; local pump/heater loops |
| Two 5 V supplies | Independent protected sensor regulators |
| CAN / LIN | Standalone automotive transceivers, native TWAI and local UART respectively |
| 12 V power | Protected automotive supply, standby/key input and power domains as in R82 |

Reuse GPIO4–7 and 12–15 for eight direct low-side timing signals, GPIO8–11 and 16–18/21 for eight ignition timing signals, GPIO1/2 for conditioned VR signals, GPIO38/43/44 for SPI, GPIO41/42/48 as candidate device selects, GPIO40/39 for CAN, GPIO47 for independent external hardware arm-request circuitry, and GPIO19/20 for USB. SPI transfers must not determine individual injection/ignition edge timing, bridge protection or inhibit behavior. SPI-controlled auxiliary functions may use hardware PWM or a local controller if their timing requirements demand it. Select assignment and bus topology are provisional; ensure per-device SPI mode, MISO high impedance during reset/deselect, bounded transactions and fault handling. Preserve independent safety protection and safe outputs during reset or lost communication.

Cost evaluation must include the complete populated BOM, external sensing/clamp circuitry, PCB area, thermal design, assembly and availability; cheaper switch ICs alone do not establish a cheaper ECU. The TLE8888-1QK reference LCSC C540096 listing currently showed no stock, further motivating alternatives (https://www.lcsc.com/product-image/C540096.html). No substitute power semiconductor selected in this revision. Required continuous and peak currents per low side, inductive energy, H-bridge current and 5 V rail current are not specified; do not silently use R82's unequal TLE ratings as requirements. Establish ratings, protection, package thermal limits, logic compatibility and orderable LCSC availability before selecting actual parts.

R83 is a logical architecture and route update only. No schematic, final BOM, production firmware or hardware test. All 96 cavity/signal pairs are unchanged and verified by comparison with R82.
