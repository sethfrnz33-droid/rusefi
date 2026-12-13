# R95 — native SENT interrupt-to-task handoff

Adds a dedicated-consumer IRQ adapter around the R94 bounded SPSC queue. The producer callback notifies the decoder task on every post attempt and on standalone loss; the task owns decoder state, checks its ownership, and uses a finite wait for freshness checks even if no further capture occurs. The caller must dedicate the task notification slot, keep the object in internal RAM, stop the producer before destroying the consumer/object, and provide capture timestamps and loss indications. The adapter does not allocate or map a GPIO or implement a physical capture peripheral.

Actual ESP-IDF 5.3.1 / Xtensa GCC 13.2.0 build linked successfully with the SDK GPTimer driver. The test uses an actual 4 MHz timer interrupt callback to feed the existing native SENT queue/decoder with 648 synthetic edge records (72 frames including decoder acquisition). The counter is the programmed alarm value, not a hardware GPIO latch; the timestamp comes from esp_timer_get_time() in the callback. A distinct final interrupt reports capture loss without posting another edge. The task checks payload, invalidation and a finite idle wait. Three independent ESP-EMU 1.5.0 runs exit 0 and produce byte-identical UART logs:
```
NATIVE SENT CAPTURE PASS | frames=512 counter/sequence wrap, loss, invalidation, independent channels
NATIVE SENT QUEUE PASS | frames=512 full queue, silent loss, isolated channels, cross-core delivery
NATIVE SENT IRQ PASS | edges=648 decoded=70 reads=624 silent loss wake and idle timeout
NATIVE SENT PASS | frames=1536 checks=9093 three CRC variants, pause, overflow, stale, resync
```
No unresolved atomic symbols in test main object. No physical interrupt latency or cache-disabled ISR qualification implied. Prior cross-core task-to-task test is retained; this new interrupt fixture runs on the app task's core. No full-engine rebuild.

Exact tested Git blobs:
- native_sent_irq.h 8ed8436b4711ff4099a64fdbfb7b8d8743e0a07c
- sent_sdk_test/main/main.cpp 82d6748c840d72dc341272a4c4b6b010374ffde8
- sent_sdk_test/main/CMakeLists.txt da869d80588c2e9584ed8dd49134e6a44e3cc13b

ELF SHA256 546607dec1c2ca7d5612f7a615b3dc1e829854ad3449d788f109ecb6763aca55
Merged image SHA256 ac5cb06fd19733177880325445182375b2283ab47acc6aa0fdf08b9222075bd2
Each UART log SHA256 1b870fc72a93b95510ebaaad17dff043ebe30732a8d2732c1b17a619db979e51

Remaining: actual capture peripheral integration, acquisition timestamp provenance, high-level TPS/pressure publication and invalidation, hardware timing, GDI driver integration, and full production module qualification. Do not flash this standalone test fixture.
