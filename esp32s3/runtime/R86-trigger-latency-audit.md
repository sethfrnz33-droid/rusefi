# R86 — isolate residual trigger delivery latency

Using R84's existing 428 application/support objects and actual SDK link, compiled three independent fixture variants and ran ESP-EMU 1.5.0. Each delivered all 46,632 phases/edges, maintained synchronization through 9,000 RPM, had zero source faults, and completed 1,685 CRC-checked TCP polls with matches at all four steady stages and stop. No unexpected tooth diagnostics found. Strict deadline checks failed in every variant; the emulator exit-on-failure marker is not a pass.

| Variant | Misses | Maximum excess | Peak queue | Maximum TCP response |
|---|---:|---:|---:|---:|
| R85 reference | 7 | 4.25 us | 1 | 1372 us |
| Same-core alarm/consumer | 4 | 10.75 us | 1 | 1164 us |
| Cross-core with handler timing probe | 13 | 28.25 us | 2 | 2081 us |
| Cross-core, enqueue before alarm rearm | 5 | 7.5 us | 1 | 1220 us |

The cross-core trace measured 11 of 13 misses with pre-handler delivery time larger than the measured handler window. Handler window includes preemption and timestamp instrumentation, not exclusive CPU time. The largest excess was 113 ticks, with delivery 254 ticks and handler window 69 ticks against a 222-tick interval. Most misses are associated with handoff delay, but the exact interrupt/task source is not yet established. Trace instrumentation perturbs the timings; it is not a speed improvement.

Early enqueue is a useful alternative but its worst observed overrun exceeds R85. No change to default source affinity, queue/rearm ordering, task priority or strict deadline assertion. All three diagnostic modes exposed as opt-in replay flags:
- --mode capture --capture-same-core
- --mode capture --capture-handler-trace
- --mode capture --capture-early-queue

All four configurations (baseline plus individual flags) were compiled from the final exact committed fixture blob 87ea12e671c96e7b0f4b87bb1e1aaf1d276a217e with Xtensa GCC 13.2.0. Emulator results above are from equivalent experimental source variants before consolidating the flags; the consolidated fixture and CLI were not rerun end-to-end. No production changes or physical ECU tests.

Evidence (experimental merged images SHA256):
- same core: 4fc99f18f9e0a96f401864108cae7264f5e6fbe884053171d0d488e81e76f615
- handler trace: 580522450cbd7f9e8cc5519c9f48632695914cb3647a5f49a9fbe94572283728
- early enqueue: bb2cb8544c122220f9ce8e5821218df1dafd05fd4dc802af0707372ad4a7fca4
- trace UART: 31c3e983cdea5edcf520bbac63c82b6b0874e0a404194bfada38eaed04549a2a
- early enqueue UART: 97cba401c6de0276dddf096a96cb0100d14ac3210b316759d837d7485e178bd6

Remaining: investigate scheduler/interrupt contention without lowering output priority or weakening deadline checks; qualify actual physical capture separately. Storage manager integration and production I/O remain open.
