# R101 — concurrent SENT IRQ registry regression (blocked)

New offline fixture allocates two independent native IRQ queues, decoder snapshots and GPTimer alarm sources. Both synthetic channels are scheduled to overlap, and the consumer drains both on the shared notification slot. The test requires exact decoded/publication counts, simultaneous valid registry readings and isolation of the first channel's silent loss while the other remains valid. All these assertions remain unqualified because the new fixture does not reach its test task in the emulator.

Actual pinned toolchain compilation, SDK executable linking and image merge succeeded against the R99 combined engine object. Initial variant with static channel buffers timed out twice at SDK multicore startup. Moving the buffers to the task stack (16 KiB test stack) reached original startup, but repeated runs stalled in the dedicated NVS initialization. Added diagnostic logs before/after NVS init; last UART message was "NVS init enter". No cause established. A temporary RAM-only/no-backend isolation variant also timed out during boot and was rejected. The committed fixture retains the original NVS initialization and diagnostic messages. No production storage or sensor changes.

The unchanged R100 sequential image was rerun as a positive control and passed, with UART SHA256 matching its earlier regression exactly. The new dual-channel result is **NOT PASS**. Replay mode sent-dual-irq is experimental and retains strict success-marker, count and isolation assertions; wrapper not run end-to-end.

Committed source blob: 1e0a3e0a44e6c26a8087c290572e49e924ea12d8.
Rebuilt ELF SHA256 705d5f348a4c1561193f10ba6ce0a0eba976073df297d34af157eb063c10b647.
Rebuilt merged image SHA256 0a92fccd9d31db2044590eed96298cc9d85b422087b6553596fe5cc06867136b.
Diagnostic timeout UART SHA256 e3974a8639d80b2ec2c368e6c3df2aaccb89b691859646fa53c43d3e563f8eb3.
R100 control UART SHA256 1cc07fa9c09fa0bb999ddbecc7fcdbcdff18a116fa3ef0402ed23ec8f35e9227.

Next: isolate the startup stall and run simultaneous channel assertions. Actual GPIO capture, GDI driver, full-module and production timing qualification remain open. No physical I/O or ECU flash. Do not flash this test fixture.
