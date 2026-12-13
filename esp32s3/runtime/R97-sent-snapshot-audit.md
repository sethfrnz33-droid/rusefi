# R97 — cross-core SENT reading snapshot

Adds a task-context publication primitive for one decoder and multiple readers. A short per-instance SDK critical section protects the status, two signal values, full 64-bit acquisition timestamp and validity together. Rejects invalid payload widths, future/stale publications, and duplicate/out-of-order timestamps. Explicit invalidation retains the last accepted timestamp so an equal or older frame cannot restore validity. The caller must process capture loss before publishing any subsequent frame; this is not a capture queue or a replacement for its loss handling. Readers retain the supplied output on failure. The freshness interval is a caller-provided setting, not a production sensor calibration.

Actual ESP-IDF 5.3.1 incremental native build and ESP-EMU 1.5.0 execution passed (exit 0, no failure/abort marker). UART:
```
NATIVE SENT CAPTURE PASS | frames=512 counter/sequence wrap, loss, invalidation, independent channels
NATIVE SENT QUEUE PASS | frames=512 full queue, silent loss, isolated channels, cross-core delivery
NATIVE SENT IRQ PASS | edges=648 decoded=70 reads=624 silent loss wake and idle timeout
NATIVE SENT SNAPSHOT PASS | frames=512 coherent tuples, freshness, replay rejection, invalidation
NATIVE SENT PASS | frames=1536 checks=12206 three CRC variants, pause, overflow, stale, resync
```
The additional 512 synthetic snapshots are published from a task on the opposite core using a notification handshake. Each is checked for coherent fields, original capture time, exact expiry boundary and invalidation. Timestamps exceed 32 bits. This is a paced publication test, not an unpaced concurrent contention or physical sensor test.

Exact tested Git blobs: native_sent_snapshot.h 4b624d31918ff58df8e20744e9f329c0705da075; sent_sdk_test/main/main.cpp f7d723dfd5b299992853be0b66293de086b9b9ee.
ELF SHA256 f3175ef02544d6512c78b8b4c46df303df77337230268a24aef8e8a60c00a08f
Merged image SHA256 6461870f767df756d23d7ebeedb4cd1aa575b92f00ab337046531eb0e2e59b05
UART SHA256 4c9989c3e29ae964d029c10ab196624d07577f4841c6c5d2ffe0b709cd12b72d

Original SENT TPS/pressure consumers still timestamp on processing and have not been wired to this snapshot. Physical capture, sensor publication, full-engine integration, GDI driver and production timing remain unqualified. No physical outputs or ECU flash.
