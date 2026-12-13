# R94 — native SENT capture queue and loss notification

Adds a bounded, allocation-free SPSC queue per channel. The producer owns its write index and sets a sticky capture-loss flag, including when no subsequent edge arrives. The consumer owns the decoder and read index, discards the backlog on loss, resets capture state and then permits new records. Reads are consumer-only and refuse pending records or observed loss. No capture peripheral, interrupt registration, task wake policy or sensor publication is implemented. The producer must report loss and increment sequence for every attempted edge. The intended ISR use still needs physical interrupt-context, code-placement and latency qualification.

Actual incremental ESP-IDF 5.3.1 / Xtensa 13.2.0 build succeeded; no unresolved atomic symbols in the fixture object. ESP-EMU 1.5.0 exited zero on the final success marker:
```
NATIVE SENT CAPTURE PASS | frames=512 counter/sequence wrap, loss, invalidation, independent channels
NATIVE SENT QUEUE PASS | frames=512 full queue, silent loss, isolated channels, cross-core delivery
NATIVE SENT PASS | frames=1536 checks=8464 three CRC variants, pause, overflow, stale, resync
```

New tests fill a 32-entry queue, reject overflow and subsequent posts while loss is latched, invalidate an existing reading without further input, discard pre-fault backlog, recover with new frames, isolate a second channel, reject a flagged capture, preserve the output argument on invalid read, and refuse a reading until the pending frame is consumed. 512 additional frames were sent from a FreeRTOS task on the opposite core, using task notifications to pace each nine-edge burst. This is a cross-core handoff regression, not an unpaced stress test or real ISR qualification. Total generated test frames reported by the three suites: 2560 (excluding training frames).

Exact tested Git blobs: native_sent_queue.h 80a004dca9616ac3bf9493641b07ab4d6bdbb026; sent_sdk_test/main/main.cpp 91ca018049bbc56dd63757de51a98f8fa725d93a.
ELF SHA256 2b87435c91f2b210b8cdfe77e7859d4970faf821eb82a8c8ba6905468ff77172
Merged image SHA256 1cf9be611797f3d01b69a1bb11c8ac43fbc8130efa9e2f402974279cd993ac01
UART SHA256 b19616d3f122ff0a31580d1a051c175f67c4c481a732e5ab3f744a12d97103ee

Remaining: native physical capture producer, bounded wakeup and stale-data publication, high-level TPS/pressure integration, slow-channel support, GDI driver and full runtime timing qualification. No full-engine rebuild or ECU flash performed.
