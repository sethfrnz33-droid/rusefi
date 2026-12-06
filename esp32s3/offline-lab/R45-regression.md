# R45 local emulator regression — 2026-12-06

## Actual offline build and execution

Source snapshot: uploaded R45 working tree based on 5ea075b32b9f5c20c196d4967c196fa94367b4c9. ESP-IDF 5.3.1 source snapshot and Xtensa GCC 13.2.0, Linux x86_64. No GitHub Actions. The unpacked IDF source has no Git metadata (bootloader reports HEAD-HASH-NOTFOUND). The rebuilt merged image SHA-256 is 5a26a81621dfecc91bdfdd25203595306fb27ad9abf8a16ee2314d5848f1836d. ESP-EMU v1.4.0, N16R8 virtual configuration. The existing memory-only firmware was not modified for either baseline run.

Run the standalone host runner:
```sh
python3 esp32s3/bench/emulator_test.py /path/to/esp-emu /path/to/merged-binary.bin --timeout 300 --log regression.log
```

| Test | Run 1 | Run 2 |
|---|---:|---:|
| Continuous events | 192000 | 192000 |
| Maximum virtual lateness | 2.00 us | 2.25 us |
| Events >5 us | 0 | 0 |
| Valid TCP output polls during continuous stage | 4747 | 4729 |
| Minimum one-second poll window | 73 | 74 |
| Complete stage 8 | Not observed (host timeout) | PASS |
| Full host protocol checks | Not performed | 11 PASS |
| Total output polls including preliminary and ramp stages | 6872 | 8134 |

Second run: 114.231 host seconds, stage 8 confirmed over TCP, 455312 decoder assertions, 300 basic callbacks, 8000 burst callbacks, 6004 math batches. Both ramp cases complete 2880 edges each. Smooth-ramp actual injector mean/max 0.274/5.702 degrees; ignition mean/max 0.180/2.959 degrees; max RPM error 0.643%. Stepped-ramp actual injector mean/max 0.309/15.288 degrees; ignition mean/max 0.229/10.698 degrees. These are emulated timing and synthetic waveforms, not real hardware measurements. First run host timeout prevented final smooth-ramp completion; no claim of full PASS for that run.

## Independent virtual GPIO probe

A local, separately compiled image inserted the probe immediately after usePhysicalSchedulerClock(). It passed 64 alternating rising/falling transitions on two virtual pins with correct channel, polarity, strictly increasing timestamp and no queue fault. Both GPIOs were returned to reset configuration. The GPIO fixture uses local pad loopback via GPIO_MODE_INPUT_OUTPUT; it does not validate externally driven crank/cam, engine synchronization, physical timing, wiring or TLE8888 hardware. Never flash the probe image to a real ECU. The generator gpio_probe.py preserves the tested C++ fixture for a separate lab source copy; the normal firmware has no virtual pin assignments. The generator itself has not been executed as a standalone program in this run.

Observed firmware logs:
```
CONTINUOUS PASS | events=192000 | max=2.25 us | >5us=0 | >10us=0 | output polls=4729 | math batches=6004
CONTINUOUS V8 RAMP PASS | teeth=2484 | cycles/channel=90 | edges=2880 | max RPM error=0.643% | end phase error=5.702 deg
BENCH PASS | callbacks=300 | max lateness=1.50 us | free internal heap=113648 | free PSRAM=8385720
VIRTUAL GPIO PASS | edges=64 | both inputs | real GPIO ISR path
```
