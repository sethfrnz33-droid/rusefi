# R96 — acquisition timestamps and finite IRQ wait

The decoded reading carries the timestamp of the last CRC-valid capture, not the time at which a consumer reads it. CRC failure and repeated reads cannot refresh this timestamp. Failed reads leave the entire output unchanged. The IRQ adapter now preserves the original finite FreeRTOS timeout across stale task notifications using vTaskSetTimeOutState and xTaskCheckForTimeOut.

The initial modified fixture exposed an app_main stack overflow at the existing 3584-byte stack limit; the two large local queue test instances were moved to static storage. No production stack sizing change. An initial run without the explicit emulator network/PSRAM options stalled; the original R95 image was independently rerun with --psram-size 8M --net user and passed. After correcting the fixture stack, the updated actual ESP-IDF incremental build passed and three independent ESP-EMU 1.5.0 runs exited zero with byte-identical UART logs:
```
NATIVE SENT CAPTURE PASS | frames=512 counter/sequence wrap, loss, invalidation, independent channels
NATIVE SENT QUEUE PASS | frames=512 full queue, silent loss, isolated channels, cross-core delivery
NATIVE SENT IRQ PASS | edges=648 decoded=70 reads=624 silent loss wake and idle timeout
NATIVE SENT PASS | frames=1536 checks=9118 three CRC variants, pause, overflow, stale, resync
```
The regression includes a deliberately stale task notification before a three-tick idle wait and asserts at least three ticks elapsed. Across the six CRC/pause cases, it checks the capture timestamp, bad-CRC retention, repeated-read retention and the exact freshness boundary. Failed queue reads preserve the timestamp output field.

Exact tested Git blobs: native_sent_decoder.h b48ee6b4d37681f308fadec45e1e02e0aa7acf6e; native_sent_irq.h 96dbda8b7821ca44b8e2ccc61549bdd3425d4f44; sent_sdk_test/main/main.cpp 800de7034cf930e97360ce4da4ff3f6af379b51b.
ELF SHA256 18c0e0c7cba4ce5639c9859114ea9d788f5bf14b7f03881f3a550e7c047860ee
Merged image SHA256 063832659fd0f72e5f4199d6bdf9650c0c20fc4eeda68dad650914a9646d0e31
Each UART SHA256 45ec9a04f08146603eb26a7366f59770f65823cc053f358627c47a44cb84e82e

No physical SENT capture, original sensor publication, full-engine rebuild, GDI integration or production timing qualification in this revision. The standalone test does not drive physical outputs. Do not flash to an ECU.
