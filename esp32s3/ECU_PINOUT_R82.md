# R82 — ESP32-S3 dual TLE8888 ECU connector pinout

**Provisional logical connector/net assignment for PCB design; not a verified production harness.** Uses two 48-position connector designators (A: signals, B: outputs and power); no specific connector housing, cavity orientation, contact rating, PCB or circuit selected. User requested 20 universal GPI, two VR, 16 low sides, eight 5 V logic, two full H-bridges, one CAN, two knock, two wideband, two 5 V sensor supplies, 12 V power, low-side/bridge current measurement and LIN. Interpret the 16 low sides as **including** eight injector-capable channels, not 16 auxiliaries plus injectors. Wideband reference choice is Bosch LSU 4.9; actual sensor/controller selection open. Two connectors are a design decision rather than an existing harness.

## Connector A — sensors and communications

| Cavity | Signal | Internal route |
|---|---|---|
| A01 | GPI1 | External sensor interface channel 1 |
| A02 | GPI2 | External sensor interface channel 2 |
| A03 | GPI3 | External sensor interface channel 3 |
| A04 | GPI4 | External sensor interface channel 4 |
| A05 | GPI5 | External sensor interface channel 5 |
| A06 | GPI6 | External sensor interface channel 6 |
| A07 | GPI7 | External sensor interface channel 7 |
| A08 | GPI8 | External sensor interface channel 8 |
| A09 | GPI9 | External sensor interface channel 9 |
| A10 | GPI10 | External sensor interface channel 10 |
| A11 | GPI11 | External sensor interface channel 11 |
| A12 | GPI12 | External sensor interface channel 12 |
| A13 | GPI13 | External sensor interface channel 13 |
| A14 | GPI14 | External sensor interface channel 14 |
| A15 | GPI15 | External sensor interface channel 15 |
| A16 | GPI16 | External sensor interface channel 16 |
| A17 | GPI17 | External sensor interface channel 17 |
| A18 | GPI18 | External sensor interface channel 18 |
| A19 | GPI19 | External sensor interface channel 19 |
| A20 | GPI20 | External sensor interface channel 20 |
| A21 | 5V_SENSOR_1 | TLE A T5V1 |
| A22 | SGND_1A | Sensor ground network 1 |
| A23 | SGND_1B | Sensor ground network 1 |
| A24 | 5V_SENSOR_2 | TLE B T5V1 |
| A25 | SGND_2A | Sensor ground network 2 |
| A26 | SGND_2B | Sensor ground network 2 |
| A27 | VR1+ | TLE A VRIN1 |
| A28 | VR1- | TLE A VRIN2 |
| A29 | VR2+ | TLE B VRIN1 |
| A30 | VR2- | TLE B VRIN2 |
| A31 | KNOCK1+ | Dedicated knock AFE 1 |
| A32 | KNOCK1- | Dedicated knock AFE 1 |
| A33 | KNOCK2+ | Dedicated knock AFE 2 |
| A34 | KNOCK2- | Dedicated knock AFE 2 |
| A35 | WB1_IP | Dedicated LSU controller 1 |
| A36 | WB1_VM | Dedicated LSU controller 1 |
| A37 | WB1_IA | Dedicated LSU controller 1 |
| A38 | WB1_UN | Dedicated LSU controller 1 |
| A39 | WB2_IP | Dedicated LSU controller 2 |
| A40 | WB2_VM | Dedicated LSU controller 2 |
| A41 | WB2_IA | Dedicated LSU controller 2 |
| A42 | WB2_UN | Dedicated LSU controller 2 |
| A43 | CAN_H | TLE A CANH |
| A44 | CAN_L | TLE A CANL |
| A45 | LIN | TLE A LIN |
| A46 | SHIELD_1 | Designated shield termination 1 |
| A47 | SHIELD_2 | Designated shield termination 2 |
| A48 | LOGIC_GND | Quiet logic reference |

## Connector B — power and outputs

| Cavity | Signal | Internal route |
|---|---|---|
| B01 | LS1 | TLE A OUT1 + independent current measurement 1 |
| B02 | LS2 | TLE A OUT2 + independent current measurement 2 |
| B03 | LS3 | TLE A OUT3 + independent current measurement 3 |
| B04 | LS4 | TLE A OUT4 + independent current measurement 4 |
| B05 | LS5 | TLE B OUT1 + independent current measurement 5 |
| B06 | LS6 | TLE B OUT2 + independent current measurement 6 |
| B07 | LS7 | TLE B OUT3 + independent current measurement 7 |
| B08 | LS8 | TLE B OUT4 + independent current measurement 8 |
| B09 | LS9 | TLE A OUT5 + independent current measurement 9 |
| B10 | LS10 | TLE A OUT6 + independent current measurement 10 |
| B11 | LS11 | TLE A OUT7 + independent current measurement 11 |
| B12 | LS12 | TLE A OUT14 + independent current measurement 12 |
| B13 | LS13 | TLE B OUT5 + independent current measurement 13 |
| B14 | LS14 | TLE B OUT6 + independent current measurement 14 |
| B15 | LS15 | TLE B OUT7 + independent current measurement 15 |
| B16 | LS16 | TLE B OUT14 + independent current measurement 16 |
| B17 | IGN1 | TLE A IGN1 |
| B18 | IGN2 | TLE A IGN2 |
| B19 | IGN3 | TLE A IGN3 |
| B20 | IGN4 | TLE A IGN4 |
| B21 | IGN5 | TLE B IGN1 |
| B22 | IGN6 | TLE B IGN2 |
| B23 | IGN7 | TLE B IGN3 |
| B24 | IGN8 | TLE B IGN4 |
| B25 | HB1_A | External full bridge 1 |
| B26 | HB1_B | External full bridge 1 |
| B27 | HB2_A | External full bridge 2 |
| B28 | HB2_B | External full bridge 2 |
| B29 | WB1_H+ | Protected wideband heater feed 1 |
| B30 | WB1_H- | Dedicated wideband heater controller 1 |
| B31 | WB2_H+ | Protected wideband heater feed 2 |
| B32 | WB2_H- | Dedicated wideband heater controller 2 |
| B33 | BAT12_STBY | Protected standby supply |
| B34 | KEY12 | Protected key sensing |
| B35 | ECU12_1 | Protected main ECU power network |
| B36 | ECU12_2 | Protected main ECU power network |
| B37 | HB12_1 | Fused bridge 1 supply |
| B38 | HB12_2 | Fused bridge 2 supply |
| B39 | WB12_1 | Fused wideband 1 supply |
| B40 | WB12_2 | Fused wideband 2 supply |
| B41 | PGND_ECU1 | Power return network |
| B42 | PGND_ECU2 | Power return network |
| B43 | PGND_HB1 | Bridge power return |
| B44 | PGND_HB2 | Bridge power return |
| B45 | PGND_WB1 | Heater power return |
| B46 | PGND_WB2 | Heater power return |
| B47 | RESERVED_1 | No connection |
| B48 | RESERVED_2 | No connection |

## MCU routing and subsystem design

Retain R80 GPIO assignments: GPIO4–7 / 12–15 to TLE A/B IN1–4, GPIO8–11 / 16–18,21 to TLE A/B IN5–8. GPIO1/2 receive conditioned VROUT from TLE A/B, respectively. GPIO38/43/44 shared SPI, chip selects GPIO41/42/48 respectively TLE A, TLE B and expansion interface. GPIO40/39 TWAI TX/RX through TLE A CAN transceiver after verifying VDDIO and electrical compatibility; GPIO47 remains an arm request to independent fail-safe hardware, never a direct enable. USB GPIO19/20 retained. No additional ESP32 GPIO assumed available.

The single SPI expansion interface requires a dedicated implementation capable of 20 independently configurable GPI channels plus at least 18 separate current measurements (16 low-side load currents and two bidirectional bridge motor currents), two sensor-rail monitoring measurements, two dedicated knock front ends with suitable bandwidth and capture synchronization, two dedicated wideband controllers, and local hardware control/communication interfaces for two full bridges and LIN (UART through TLE A LINTX/LINRX). No current or diagnostic input consumes a user GPI. Independent pull-up/excitation per GPI, 0–5 V target, protected voltage/thermistor/digital modes. A separate sensor/IO processor is the architecture candidate, not a chosen device; actual interface bandwidth and timing must be established before schematic freeze. Knock time alignment and bridge control deadlines cannot be inferred from ordinary SPI polling. Hardware bridge inhibits and current/fault protection must remain independent of software/SPI availability. Two 5 V tracker outputs (one from each TLE) are proposed; current and thermal budgets not qualified. Never parallel regulator outputs or assume standby and main rails can be directly tied.

TLE8888-1QK Table 23: OUT1–4 maximum operating 2.2 A, OUT5–7 4.5 A, OUT14–20 0.6 A, IGN1–4 5 V push-pull 20 mA magnitude. Allocation is eight 2.2 A, six 4.5 A and two 0.6 A low-side stages. These are IC limits, not guaranteed simultaneous or continuous ECU ratings. LS9–16 are SPI auxiliary channels, not additional direct-timed injector outputs. If all 16 must support a higher minimum current or precision PWM, use suitable separately selected hardware and revise the net allocation. The TLE's fault bits do not establish calibrated current measurement; each low-side channel requires individual qualified measurement hardware including transient/flyback tolerance. H-bridges are dedicated external full-bridge stages, not paired 0.6 A TLE outputs. No bridge current rating inferred. LSU controllers must include calibrated pump-cell and heater control; never wire VM to battery or chassis ground. Knock inputs need their own front ends. 12 V inputs and returns are separate proposed feed domains; terminal count, fusing, reverse polarity/load dump protection, copper and ground strategy depend on actual current budget. Heater supplies must be controlled as required by the selected sensor/controller. No automatic actuator enable or protection changes. All circuits and firmware remain unimplemented and unqualified; do not wire a vehicle from this logical map alone.

Sources: Infineon TLE8888-1QK Rev 1.2, tables 23–24 and chapter 10, https://www.infineon.com/assets/row/public/documents/10/49/infineon-infineon-tle8888qk-datasheet-en.pdf ; Bosch Motorsport LSU 4.9 connector reference, https://www.bosch-motorsport.com/content/downloads/Raceparts/en-GB/51865867208058251.html .

Allocation validation: 96 unique cavities and signal names, 94 assigned, two reserved; category counts checked at generation. No firmware compile, electrical or mechanical test performed. See ECU_PINOUT_R82.csv for machine-readable data.
