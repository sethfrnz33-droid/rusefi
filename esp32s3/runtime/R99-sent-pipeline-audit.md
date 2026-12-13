# R99 — synthetic SENT pulse-to-sensor registry regression

The new offline owner composes the existing native capture, bounded queue, original SENT decoder, cross-core snapshot and R98 original sensor conversion/registry bridge. It generates synthetic pulse-counter records for two independent channels, using the rusEFI clock epoch, an independent CRC calculation and test-only timing. No physical peripheral, new production sensor policy, or actuator behavior was added.

The actual pinned ESP-IDF 5.3.1 / Xtensa GCC 13.2.0 fixture compiled and linked with the R98 original full-engine object set (R89 objects plus the three SENT-enabled sensor translation units). Three independent ESP-EMU 1.5.0 runs exited zero, without abort, failure or Guru Meditation markers, and yielded byte-identical UART logs:

```
SENT PIPELINE PASS | TPS frames=21 pressure frames=12 CRC, silent loss, overflow, expiry
```

Verified 33 decoded frames; original registry reports 50% TPS and 1000 kPa pressure from synthetic pulse sequences, rejects a corrupted frame, invalidates TPS after CRC error under the fixture's conservative policy, preserves the other channel, recovers TPS to 0%, invalidates pressure on silent loss, reacquires pressure at 100 kPa, invalidates TPS on queue overflow, reacquires TPS at 50%, and expires both readings after input stops. The 20 ms snapshot/decoder age is an offline test setting, not a production sensor requirement. The engine remains stopped. The test uses task-generated capture records and a task-owned polling pipeline, not physical GPIO edges, hardware acquisition timestamps or the R95 IRQ producer.

Exact tested owner Git blob: 414fc51e5cab783213c0a4aaa82151f507d21f1d.
ELF SHA256 8aaac57ce0ba5d787384f9dd038a7cf5b3b95189e70e29628d910a752e3a422e
Merged image SHA256 66ec75a62fb8aa47653e0c4ecd643deace3b14987837fa231a92a6ea0caa8d13
Each UART SHA256 b8e1bdfedb16d7a56e9033ededac194b151c7cedbb8a54cdf5a079e900473f5a

Replay --mode sent-pipeline has been added and source-reviewed; local verification used equivalent fixture compile/link/merge commands with existing objects, not the new wrapper or a fresh full-engine rebuild. Remaining physical capture, IRQ-to-registry integration, timestamp synchronization, configuration lifecycle and concurrent sensor access qualification, GDI power-driver integration, and production timing validation are not solved by this regression. Do not flash this test fixture.
