# R80: provisional dual TLE8888 board allocation

The user authorized GPIO selection for two TLE8888 devices. This is a proposed custom ESP32-S3-WROOM-1 N16R8 board mapping, based on the existing V8 direct-drive fixture and the TLE8888-1QK reference; actual chip suffix, schematic and electrical qualification remain open. GPIO numbers are MCU GPIOs, not module-pad or connector pin numbers.

| Function | Chip A / GPIO | Chip B / GPIO |
|---|---|---|
| IN1–IN4, injector OUT1–OUT4 | 4, 5, 6, 7 | 12, 13, 14, 15 |
| IN5–IN8, ignition IGN1–IGN4 | 8, 9, 10, 11 | 16, 17, 18, 21 |
| CSN (separate) | 41 | 42 |
| FCLP (SPI SCK) | 38 | 38 |
| SIP (SPI MOSI) | 43 | 43 |
| SDO (SPI MISO) | 44 | 44 |

Other MCU assignments: crank GPIO1, cam GPIO2 (conditioned digital only); CAN TX GPIO40 and RX GPIO39 (one TWAI controller, board-selected transceiver); GPIO47 is an arm request to external fail-safe hardware; GPIO48 is allocated to the external universal sensor interface (R81; see UNIVERSAL_INPUTS.md). Native USB on 19/20, boot straps 0/3/45/46, flash/PSRAM GPIO26–37 and non-module pads remain excluded. No spare nonreserved GPIOs in this allocation. Native ADC pins are not allocated for analog measurements; the external subsystem must support 20 individually configurable universal inputs. See [R81 universal input requirements](UNIVERSAL_INPUTS.md). All 16 timing pins are in GPIO bank 0, separate from SPI, CAN and the arm request.

## Electrical constraints and unfinished work

Use only on a custom board with verified pin availability; DevKit variants may have onboard LED loads. Reuse the existing single-owner DualSpi and its mode-1, 16-bit LSB-first per-device protocol after physical validation. Both chip selects must remain inactive through reset. GPIO43/44 replace UART0 after boot: boot traffic on GPIO43 is possible; no SPI target may be selected then. GPIO39–42 are reused from pad JTAG, so keep pad JTAG inactive and use native USB diagnostics. Hold CAN inactive until the board is initialized. Shared SDO behavior must be verified in reset and fault states; provide board-level isolation if needed, including for any future auxiliary SPI device. Preserve hardware and per-channel protections, the existing inhibited initialization and variant-specific watchdog service.

The shared arm request is **not** a direct output-enable connection. External independently fail-safe circuitry must control INJEN, IGNEN and bidirectional reset of both devices, ensure inhibit during power-up, reset, watchdog faults or MCU failure, and default to inhibited on loss of the request. Separate MCU reset/enable GPIOs per chip are not available in this mapping; the external circuit is not designed or verified here. No circuit or power/load/thermal design, physical GPIO operation, actual board CAN or trigger timing, production INI or actuator integration has been validated. Do not flash the offline fixtures or connect live actuators based on this mapping.

## Evidence

The declarative header and host test were compiled with C++20, -Wall -Wextra -Werror -pedantic and executed: PASS, 27 unique permitted GPIOs, 16 distinct timed channels, reserved pins excluded. This is a host allocation check, not an ESP-IDF firmware build. The previous R79 full-source/replay results are unchanged. The restored ESP-IDF build trees were not available in this execution environment.

Sources:
- Espressif ESP32-S3-WROOM-1/WROOM-1U datasheet v1.8, pp. 11–12 (module pads, octal PSRAM restrictions): https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf
- Infineon TLE8888-1QK datasheet rev. 1.2, pp. 7–8, 66, 197–198 (SPI, direct drive, enables and reset): https://www.infineon.com/assets/row/public/documents/10/49/infineon-infineon-tle8888qk-datasheet-en.pdf

## R82 connector allocation

See [ECU_PINOUT_R82.md](ECU_PINOUT_R82.md) and [ECU_PINOUT_R82.csv](ECU_PINOUT_R82.csv) for the proposed complete ECU interface. These supersede the R80/R81 scope for external terminals without changing the existing MCU GPIO mapping.
