# R92 — native SENT fast-channel decoder

The task-owned adapter reuses the original rusEFI SENT decoder without modifying its library. It rejects invalid/overflow capture flags, zero pulse widths and nonmonotonic timestamps, resets on excessive pulse gaps, and rejects stale readings based on the last CRC-valid frame. A bad CRC cannot refresh the last valid reading; the prior reading remains available only until its configured timeout. The 20 ms timeout used here is a test parameter, not a production sensor requirement. No physical capture, ISR, GPIO mapping, sensor publication or actuator control is implemented by this adapter.

Actual standalone ESP-IDF 5.3.1 / Xtensa GCC 13.2.0 build and ESP-EMU 1.5.0 run exited zero. UART:
```
NATIVE SENT PASS | frames=1536 checks=4728 three CRC variants, pause, overflow, stale, resync
```
The test generates 256 changing frames for each of three upstream CRC variants (including the GDI pressure-sensor variant) both with and without pause pulses, using an independent bitwise polynomial implementation. Verifies both 12-bit values and status, CRC rejection, timeout, overflow invalidation, nonmonotonic timestamps and recovery after capture gaps/reset. Synthetic intervals only. Slow-channel CRC and acquisition, real capture hardware, per-device CRC policy, real sensor timeouts and integration with rusEFI SENT TPS/pressure publication remain unqualified.

Reproduce from this directory with the exported pinned IDF environment:
```sh
idf.py -B build set-target esp32s3
idf.py -B build build
python -m esptool --chip esp32s3 merge_bin --flash_mode dio --flash_size 16MB -o build/merged.bin 0x0 build/bootloader/bootloader.bin 0x8000 build/partition_table/partition-table.bin 0x10000 build/native_sent_test.bin
esp-emu --chip esp32s3 --firmware build/merged.bin --exit-on 'NATIVE SENT PASS'
```

All six newly committed build/source files verified byte-identical by Git blob hash to local tested files. Original local decoder source/header Git blob hashes: 1a06255a9a45e47c82acd3e5d428a159a34e6b76 / d1ec84d6acf1dc0b6b82078b998ef9bc9a6fb661. Original library is a dependency of the restored source snapshot.

ELF SHA256 750eae0ac4e5eb38ca71bf5e49726a0fd73ee0711c5593ceff3c384d60cbdd04
Merged image SHA256 8634264eae862385f01f341038a82e4c06dee11d1a763e82775c62f9f7e84271
UART SHA256 c931c81a362461f1b830a368d936ebbbe7eb0b15fce3e3d703d832cf8b189a38

No full-engine rebuild or GDI driver progress claimed by this standalone regression. Next integration requires the native capture producer and existing high-level SENT sensor consumers. Do not flash this test to an ECU.
