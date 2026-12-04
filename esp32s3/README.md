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
