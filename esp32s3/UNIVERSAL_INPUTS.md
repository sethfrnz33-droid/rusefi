# R81 — 20 universal sensor inputs

User requirement: 20 independent external input terminals, each configurable as an analog voltage input, analog temperature (resistive thermistor) input, or digital input. These are additional to the two dedicated crank/cam inputs and do not consume injector or ignition channels. All 20 must support all three modes; do not divide the connector into fixed analog/temperature/digital banks.

## Proposed architecture

Retain the R80 ESP32-S3 GPIO map, both TLE8888 devices, all 16 direct output signals, CAN and USB. Allocate GPIO48 (formerly reserved auxiliary CS) to a dedicated external sensor acquisition subsystem on the existing GPIO38/43/44 SPI bus. It must expose at least 20 distinct single-ended ADC-capable terminals, independent switched sensor excitation per terminal, and coherent samples/status over SPI. A sensor coprocessor is a candidate implementation, not yet a selected part or completed circuit. Its SPI output must be high impedance when deselected, including reset; use hardware isolation if needed. No change to the two chip selects or safety arm request.

Each universal input needs a protected automotive front end, appropriate attenuation/buffering for the selected ADC reference, input filtering, and a separately controllable precision pull-up to the sensor reference for resistive temperature sensing. Exact resistance, voltage range, clamp design, tolerance, and environmental limits remain to be selected and validated. A 0–5 V sensor range is a proposed design target, not a qualified input rating; no direct 12 V input rating is claimed.

| Mode | Behavior |
|---|---|
| Analog voltage | Excitation off; return calibrated voltage and validity. |
| Analog temperature | Excitation on; return voltage and use configurable thermistor calibration. |
| Digital | Configurable supported bias, threshold, hysteresis, debounce and inversion; return logic state. |

Digital mode targets switches and other appropriately conditioned low-speed logic signals; it is not a replacement for hardware crank/cam timing or a guaranteed high-frequency counter. Additional frequency capture must be separately specified and validated.

## Firmware acceptance criteria

- Twenty independently configurable channels, including mixed modes simultaneously; safe default with excitation off.
- No implicit pin reuse, no output actuation from sensor configuration and no modification to existing output inhibits or watchdog behavior.
- ADC samples and digital state have timestamps/sequence, validity, open/short diagnostics where physically distinguishable, and transport error status; stale or corrupt data must be marked invalid rather than treated as a valid zero or held indefinitely.
- SPI ownership and bounded transactions must preserve both TLE8888 watchdog service and scheduler deadlines. Confirm real sample throughput and worst-case latency under simultaneous telemetry and trigger processing.
- Map inputs through actual rusEFI ADC/sensor and digital input interfaces and generated production INI. Verify 20-channel availability in firmware, not only the connector or external processor.
- Qualify excitation accuracy, protection, ADC settling, cross-channel interference, thresholds and fault responses on an unloaded bench before hardware use.

Status: architecture and acceptance requirements only. No sensor processor selection, schematic, driver implementation, firmware build or physical test in R81.
