# R93 — SENT capture counter and sequence continuity

The new task-owned capture adapter consumes free-running 32-bit counter records with a per-channel edge sequence, monotonic acquisition timestamp and error flags. It primes on the first edge, derives modular pulse intervals, rejects discontinuities, zero/oversized intervals and nonmonotonic or excessive time gaps, and resets its original R92 decoder on capture faults. Independent channels retain independent state. A bad decoder CRC remains subject to the R92 last-valid-frame freshness policy. Hardware clock frequency is supplied by the caller, not inferred; a timeout spanning an entire counter wrap is rejected. The producer must count all attempted edges and deliver overflow/reset notification even if no further edge arrives. No hardware producer or high-level sensor publication is implemented here.

Actual ESP-IDF 5.3.1 incremental standalone SDK build, followed by ESP-EMU 1.5.0, exited 0:
```
NATIVE SENT CAPTURE PASS | frames=512 counter/sequence wrap, loss, invalidation, independent channels
NATIVE SENT PASS | frames=1536 checks=6300 three CRC variants, pause, overflow, stale, resync
```

512 additional valid frames on two interleaved independent channels; verifies timer/sequence rollover, dropped edge, overcapture, zero/oversized intervals, nonmonotonic timestamps, long gap, reset, stale timeout, recovery and invalid clock/timeout configurations. Total assertions include the previous R92 regression. Synthetic acquisition records at an 80 MHz test clock, not physical capture timing.

Exact tested source hashes:
- native_sent_capture.h b37d4f485bb2129b4007e826cdeb0049ce9c463b
- sent_sdk_test/main/main.cpp 378fc66d36b3d8a332e403baf2b79a0b10f73d7b

ELF SHA256 945b55e017d8c1487070a18e9f6f507020ccf5810c3cadd1d4f65c6ceafb9efb
Merged image SHA256 42d416b3dc640333d552deb749c457279137efa08e1245a1368e17463a722f6f
UART SHA256 02de09427d800fd195ba3c7c33ed61307d2bb5202f97b9a504adc0ae7ae86ff7

Remaining: real native capture producer and overflow notification, original SENT TPS/pressure sensor publication, slow-channel support, GDI driver and physical validation. No full-engine rebuild or production hardware change. Do not flash the test fixture.
