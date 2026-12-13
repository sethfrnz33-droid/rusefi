# R100 — native SDK interrupt to original SENT sensor registry

An offline regression now combines the actual ESP-IDF GPTimer interrupt, native IRQ handoff and queue, original SENT decoder, snapshot and original rusEFI sensor consumers. Two channels run sequentially with the engine stopped. Programmed alarm values represent synthetic pulse counters; the actual interrupt callback samples the rusEFI scheduler clock for acquisition timestamps. This is not physical GPIO capture or a production peripheral driver.

The new owner was compiled with the pinned ESP-IDF 5.3.1 / Xtensa GCC 13.2.0 toolchain and linked against the existing R99 combined engine object. Three independent ESP-EMU 1.5.0 runs exited zero and produced identical UART logs:

```
IRQ REGISTRY channel=1 edges=216 decoded=22 published=22 loss=1
IRQ REGISTRY channel=2 edges=216 decoded=22 published=22 loss=1
SENT IRQ REGISTRY PASS
```

432 synthetic edge interrupts, 44 decoded frames and 44 publications after initial synchronization, plus two silent-loss interrupts. Original TPS conversion reports 50%, original pressure conversion reports 1000 kPa, and each registry reading is invalidated by the final loss notification. The fixture checks timer resolution, deadline rearming, frame count, bounded drain, conversion and loss handling. It does not test simultaneous independent physical channels, hardware capture latency or production actuator behavior.

Exact tested owner blob: abce1fdb8f7cdc556b138cd2f08a0fc7db9b2c09.
ELF SHA256 2aa67bfc5f56a41637e57f9c0cfd9d9aacd5c71692de8bd516cbc9c666c74644
Merged image SHA256 20f0b472d0b4cef9740d9f341fffe77ac287b316667591345f592407b9ee471e
Each UART SHA256 1cc07fa9c09fa0bb999ddbecc7fcdbcdff18a116fa3ef0402ed23ec8f35e9227

The new replay mode sent-irq-registry requires the existing offline storage and SENT sensor audit flags and verifies both exact channel summaries. The wrapper was source-reviewed, not executed end-to-end; actual local verification reused the R99 combined object and equivalent fixture compile/link/merge commands. No full fresh source rebuild or ECU flash. Remaining: physical capture hardware, acquisition timestamp qualification, production sensor configuration lifecycle, concurrent channels, GDI driver and other hardware-dependent modules. Do not flash the test fixture.
