# rusEFI ESP32-S3 N16R8 — experimental R8 bench port

This branch is based on upstream rusEFI commit 9b9f55acc1b73cc7795b661e04a15adf10b5bf9e. It contains the R8 bench build sources, not production ECU firmware. Existing host test fixtures and original R8 documentation are available in the cumulative R8 overlay archive.

## Build

Initialize the original libfirmware submodule and use ESP-IDF 5.4.x:

```bash
git submodule update --init --recursive firmware/libfirmware
bash esp32s3/build-n16r8.sh
```

GitHub Actions compiles the bench target on pushes to esp32s3-port and retains diagnostic logs and successful firmware artifacts.

The bench exercises the original scheduler, engine calculation modules, synthetic trigger waveform generation, runtime trigger decoder and RPM calculations. It has no physical engine outputs, real input capture, production ECU configuration, fuel or ignition execution, or TunerStudio transport. Successful target compilation is not evidence of safe vehicle operation.

## R9 no-I/O hardware smoke test

The previous R8 build linked and generated a binary using ESP-IDF 5.3.1 on Windows. R9 uses native USB Serial/JTAG for diagnostics (GPIO19 D-, GPIO20 D+), so the application's console does not use UART0. All crank/cam, ADC, PWM, CAN, injector and ignition pins remain unassigned; there is no MCP3208, PCA9685 or TWAI initialization. ROM startup behavior is outside the application's control. Disconnect external loads and CAN bus during the initial bench test. No external sensors or LEDs are necessary.

From the existing Windows ESP-IDF PowerShell, inside esp32s3/bench, use a fresh build directory and sdkconfig so the new defaults apply:

```powershell
idf.py -B build-r9 -D SDKCONFIG=sdkconfig.r9 -D IDF_TARGET=esp32s3 build
idf.py -B build-r9 -D SDKCONFIG=sdkconfig.r9 flash monitor
````

Expect individual test-stage messages followed by a repeating BENCH PASS line if all checks complete. R9 has not yet been cross-compiled or executed. Timing results apply only to this synthetic no-I/O bench, not production engine control.

## R10 Wi-Fi TunerStudio bench

R9 hardware reported 455312 synthetic decoder assertions, 300 scheduler callbacks and 13.25 us maximum lateness. R10 adds a read-only TCP implementation of the upstream rusEFI wire envelope, not the full upstream TunerStudio tuning subsystem. It starts the SoftAP before the bench so Wi-Fi runs during the checks. Connect to open bench SSID rusEFI-S3 and manually create a TunerStudio project using esp32s3/bench/rusefi_esp32s3_bench.ini; select TCP/IP 192.168.4.1 port 29001. The RPM gauge is the last actual computed synthetic RPM, not a physical RPM measurement. The test stage reaches 6 on success; tuning writes and actuator commands are rejected. No GPIO or production configuration is assigned. USB serial remains for logs/flashing. R10 has not been compiled or tested on hardware yet.

From the existing ESP-IDF PowerShell in esp32s3/bench:

```powershell
idf.py -B build-r9 -D SDKCONFIG=sdkconfig.r9 build
idf.py -B build-r9 -D SDKCONFIG=sdkconfig.r9 -p COM24 flash monitor
```

After the bench completes, join the AP and run `python ts_smoke_test.py` before connecting TunerStudio, to check the actual TCP protocol and telemetry. Only one client is supported at a time.

## R11 upstream injector math and scheduler stress

R10 TunerStudio Wi-Fi connection was reported working on physical hardware. R11 builds the actual upstream InjectorModelBase, using bench-only input values and excluding production sensor/configuration subclasses; linear, Ford small-pulse and polynomial modes are tested (2760 assertions). It also queues 250 bursts of 32 memory-only events at a four-stroke V8 equivalent 12000 RPM event density (3200 events/s within each 10 ms burst; gaps between bursts). This is not a continuous engine load test or the production injection/ignition controller. No GPIO is driven. The R11 INI adds injector and stress telemetry; import the updated INI in a new project. Use the existing build-r9 commands; after flashing connect to rusEFI-S3, TCP 192.168.4.1:29001. R11 has not yet been built or tested on hardware. The smoke test requires stage 6 and checks the new output fields.

## R12 continuous timing bench

User hardware reported R11 PASS and 17 us maximum V8 burst lateness. R12 uses -O2 for the main scheduler component, retains the original 300/8000-event tests, and waits for ten new output-channel requests after stage 6. It then schedules 192000 events on one absolute timeline at 3200/s for 60 seconds using the original executor and a rolling 16-event queue. The task concurrently computes eight synthetic cylinder air-mass/injector calculations per RTOS tick. The INI requests 100 Hz polling; actual output poll count is measured rather than assumed. Stage 7 runs, stage 8 means all events executed in order without early execution. No latency threshold is asserted. The maximum and counts above 5/10 us are recorded. New INI required; existing build-r9 commands work. No physical pins, full engine controller, or cache-disabled ISR execution. The full IRAM call graph is not yet validated, so GPTIMER_ISR_IRAM_SAFE stays disabled. R12 has not been compiled or hardware tested.

## R13 priority experiment (R12-compatible INI)

R12 user measurements: basic 20 us, burst 27.5 us, continuous 98.5 us maximum callback lateness. R13 requests GPTimer interrupt level 3 on the engine task's core, instead of automatic low-level allocation. It records maximum alarm-to-driver-ISR count snapshot delay and alarm ISR count separately from end callback lateness, resetting at each phase. The small ISR entry wrapper is placed in IRAM, but cache-disabled interrupts remain disabled because the full downstream call graph is not verified. The diagnostics add some overhead, so comparisons are not a controlled single-variable benchmark. The R12 INI and TCP smoke test remain compatible; the wire signature and page revision are intentionally unchanged. No physical pins are used. R13 requires target build and hardware testing.

## R14 callback overhead experiment

R13 user hardware reported basic 91.25 us with 6.50 us timer-entry maximum, and burst 100.75 us with 34.75 us timer-entry maximum. R14 restores automatic interrupt priority, bypasses synthetic decoder clock lookup after startup, uses single-writer atomic load/store rather than read-modify-write in benchmark callback counters, and records the dispatch interval from the driver timestamp to the callback that sets the maximum lateness (ticks at 4 MHz; UINT32_MAX means unavailable). All scheduling remains in the original executor and the R12 INI is compatible. No cache-disabled ISR changes, no physical outputs. Multiple variables changed; compare measured results, not assumed causality. Target compilation and hardware measurements pending.

## R15 telemetry isolation

R14 user observed roughly 16 us disconnected versus 95–98 us connected, including a 94 us dispatch interval after the driver count snapshot. ESP-IDF v5.3.1 newlib/stdatomic.c uses a global spinlock for software atomic operations. R15 removes the bench's software atomics from scheduler and timer callbacks, keeps engine counters private to core 1 with task-side reads under the existing scheduler lock, and publishes an 80-byte coherent snapshot using a separate short task-only lock at up to 100 Hz. TCP reads only that snapshot and maintains its own poll counter, not engine state or heap queries. Heap values are cached during the test. Original event count, workload and R12 wire format remain unchanged. Automatic interrupt priority and non-cache-disabled ISR mode remain unchanged. This tests a contention hypothesis; native compilation, latency, and production ISR validation remain pending.

## R16 IRAM placement experiment

R15 user hardware reported basic callback 97.75 us, timer entry 1.50 us, paired dispatch 96.50 us, and burst callback 102.50 us. Isolating the telemetry snapshot and removing bench software atomics did not resolve the delay. R16 uses ESP-IDF 5.3.1 linker fragment noflash placement for the main callback, upstream event queue and executor, clock runtime and GPTimer port objects, preserving the existing tests, Wi-Fi load, and R12-compatible protocol. ESP-IDF's GPTIMER_ISR_HANDLER_IN_IRAM is default-enabled and the GPTIMER_CTRL_FUNC_IN_IRAM setting is retained; cache-disabled ISR mode is intentionally not enabled. Runtime verifies callbacks and clock placement; verify_scheduler_iram.py checks additional ELF symbols. The entire main object is mapped to simplify this experiment, which costs internal RAM. No latency or compilation claims until tested on target. No physical outputs are configured.

## R17 early wake experiment

R16 target passed 192000 events with 25.50 us max, 196 over 10 us, all over 5 us, 18 us alarm-entry max and 7.5 us paired dispatch. Only 1007 output polls were recorded and the client disconnected, so sustained Wi-Fi load was not demonstrated. R17 requests a 6 us advance to the hardware alarm only, leaving all actual event deadlines intact. The existing 8 us near-event wait prevents early dispatch; a bench-only optimization omits a redundant GPTimer capture when the fresh executor time is already at or beyond the event. Early/missing/order checks remain unchanged. Alarm-entry latency is now relative to the advanced hardware alarm, not the original event deadline; compare the measured event lateness directly. Also records mean output polls/s and minimum one-second-window polling rate; the smoke test targets 100 polls/s using absolute pacing (not guaranteed). Existing R12 INI remains compatible. No cache-disabled ISR mode or GPIO output. Two hot-path changes, not a controlled single-variable experiment. Target build and hardware latency pending.

## R18 interrupt-priority A/B experiment

R17 hardware completed all 192000 events, with 374 over 5 us, 100 over 10 us, maximum 36.50 us, hardware alarm-entry maximum 36.75 us, and paired dispatch 5.75 us. Wi-Fi remained active throughout the 60-second test (5666 output polls, mean 94.43/s, minimum one-second window 85), with 6001 fuel math batches. R18 changes only the requested GPTimer interrupt priority from automatic to level 3, apart from identifying version strings and documentation. IRAM placement, 6 us early hardware wake, actual deadlines, original executor, queue checks, telemetry and workload are unchanged. This repeats the R13 priority experiment after the R16 cache placement and R17 dispatch improvements. R17 remains available at commit 3362d8092884ba1099b64c7671e9caae21e90c63. Compare multiple runs with similar sustained polling rates, since maxima are workload-dependent. No cache-disabled ISR mode, no physical outputs, and no claim of target compilation or timing improvement before testing.

## R19 core isolation and tick correlation

R18 hardware passed 192000 events at 93.62 output polls/s (minimum 88), max 35.25 us, 323 over 5 us, 84 over 10 us, basic max 3 us. R19 explicitly pins lwIP TCP/IP and Ping tasks to core 0 (ESP-IDF 5.3.1 default is no affinity), and ensures Wi-Fi and esp_timer task/ISR affinity choices are core 0. Existing sdkconfig.r9 must be updated with python configure_r19.py before building; the script preserves unrelated configuration and creates sdkconfig.r18-backup once. New builds also get the defaults. R19 retains level-3 GPTimer, 6 us early wake, IRAM mapping, exact deadlines and all R18 workloads. The core-1 tick hook records a cycle timestamp, and the GPTimer ISR counts alarms and alarms more than 10 us late in four bins by elapsed time since the last observed tick hook. These counts indicate correlation only, not definitive identification of interrupt masking sources. The timestamp and diagnostic arithmetic add some overhead, and the tick age assumes fixed 240 MHz CPU frequency as configured. No changes to FreeRTOS tick rate, interrupt masking, or cache-disabled ISR settings. No GPIO outputs. Target compilation and timing pending.

## R20 dual TLE8888 V8 calculation and logical-output bench

R19 hardware confirmed 192000 callbacks, all within 4.25 us, 5564 output requests (92.73/s), core isolation. R20 preserves scheduler and configuration, compiles original FuelComputerBase::getCycleFuel and IgnitionState dwell methods with explicit synthetic inputs, and exercises them during the 192000-event workload. WOT AFR adjustment is a fixture; no production WotEnrichment, sensor subsystem, advance controller or ECU tune is implemented. Dwell duty branch fixture assumes four-stroke individual coils. Adds 1807 fuel/dwell assertions, then a separate 3200-edge memory-only routing test for two chips, each with 4 injector inputs IN1-4 and 4 ignition inputs IN5-8. Logical cylinder numbering 1-4 chip A, 5-8 chip B is a provisional mapping, not bank or connector pinout. Synthetic overlapping pulse edges verify distinct channels and return to off; they are not an engine firing algorithm. No hardware SPI, GPIO, enables, watchdog service or physical actuator support yet. Production driver is already multi-instance but uses ChibiOS. Plan direct GPIO for timed IN1-8 on each chip and SPI for independent chip configuration/diagnostics; preserve INJEN/IGNEN hardware inhibit, reset and variant-specific watchdog behavior. Exact chip suffix, PCB pinout, power supply and load/thermal validation remain open. Existing R12 wire format preserved. R20 target build and physical bench not verified.

## R21 ignition advance lookup and TLE8888 SPI diagnostics

R20 passed 192000 scheduled callbacks and 3200 logical edges with 5 callbacks over 5 us, 2 over 10 us, max 18.25 us and 92.95 polls/s. R21 compiles the original IgnitionState::getInterpolatedIgnitionAngle and getInterpolatedIgnitionTrim with explicit fixture tables and adds 200 independent checks; these calculations also run in the continuous math workload. This is NOT the full ignition correction/advance controller. Adds ESP-IDF 5.3.1 two-device SPI diagnostic transport using mode 1 and 16-bit LSB-first frames (Infineon TLE8888-1QK datasheet Rev 1.2, pp 197-199), existing rusEFI diagnostic register order, independent CS and pipelined response-address validation. Diagnostic snapshots are committed only when the whole read succeeds. The compiled transport requires an initialized bus and explicit board CS pins; the existing bench never attaches devices or drives GPIO. 1806 protocol assertions use synthetic responses and cover frame addresses, separate chip data, exchange failure and mismatched response addresses. Some diagnosis reads can acknowledge/clear latched flags per device documentation; this layer is not a production fault manager. No output-enable writes, watchdog servicing, initialization or live driver operation are implemented here; suffix-specific watchdog behavior, complete driver port, GPIO routing and production fuel/spark control remain pending. ESP-IDF build and target validation pending. R19 scheduler, R12 INI, core affinity unchanged.

## R22 calculated V8 scheduling and inhibited chip management

R21 target passed 192000 callbacks and 3200 logical edges, max 15.25 us, 44 over 5 us, 1 over 10 us, 93.62 polls/s. R22 adds original CLT/IAT temperature table lookups, retains original firing-order lookup, and builds a second 3200-edge memory-only sequence from calculated air/fuel mass, injector duration, dwell, base advance, cylinder trim and temperature corrections across 1000–12000 RPM. Reports edge lateness and pulse-width error. This is a steady-speed phase fixture, not the full original FuelSchedule/TriggerCentral/SparkLogic integration; no physical output. The R21 192000-event load and original routing test remain. Adds ESP-IDF DualSpi inhibited initialization and independent WWD/FWD state machines, checked readback, timeout/error latching, counters, and simulated protocol tests. The TLE8888-1QK Rev 1.2 datasheet pp 33–44, 129–144, 158–160 was checked; use only on an identified compatible device with external INJEN/IGNEN inhibited and a verified reset/power design. A write to WWDConfig0 starts the sequence and increments its counter; the service algorithm includes transaction timing uncertainty and the oscillator tolerance. The methods are not called by app_main, which has no confirmed hardware pinout or device. The caller must schedule service frequently and qualify timing on actual hardware. No global OE set, no protection disabling, no automatic actuator activation. Production running advance corrections (knock, DFCO, idle, cranking, blends etc.), physical capture and original engine cycle controller remain unported. No native ESP-IDF compilation yet.

## R23 decoder-phase to physical executor replay

R22 target completed 192000 continuous events at 93.30 polls/s, max 19 us, 36 over 5 us and 18 over 10 us; 3200 fixed logical edges and 3200 calculated edges passed (calculated max 12 us, pulse error 9 us). R23 retains every previous test. Before switching to the physical GPTimer clock it records upstream synchronized tooth indexes, event angles and calculated instantaneous RPM for 12 RPM cases (1000–12000), using a synthetic 24-1 cam-speed full-cycle wheel. It also exercises a 60-2 crank-only wheel, confirms it remains ineligible for sequential replay without phase disambiguation, and checks the upstream decoder loss-of-sync path. A separate replay fixture prepares 32 calculated edge offsets from each decoded reference phase and RPM and replays the reference itself as a hardware timer callback; the callback queues all 32 paired edges together using the original executor. 100 references/3200 extra memory-only transitions are tested. The synthetic sync point is treated as cylinder-1 TDC for this fixture only. No physical edge capture, live cam/crank disambiguation, dynamic tooth-to-tooth rescheduling, production FuelSchedule/SparkLogic/TriggerCentral, GPIO or live TLE8888 activation. Replay is of recorded decoder results, not live decoding inside the ISR. Actual target compilation and test results remain pending. Existing Wi-Fi signature/config and R19 scheduler unchanged.
