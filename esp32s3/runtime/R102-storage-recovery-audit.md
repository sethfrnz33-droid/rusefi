# R102 — native calibration backup recovery

The R89 storage regression is extended with deliberate offline corruption of the primary calibration's application CRC after both copies have been saved and verified. The native NVS backend writes the modified primary record; NVS metadata remains valid. The fixture checks that the mismatch is present before reboot and remains present after reboot, that the original startup restores the expected calibration marker from the valid backup, and that the backup and extra-page containers validate. No production code changes.

The actual pinned ESP-IDF 5.3.1 / Xtensa GCC 13.2.0 owner compiled and linked against the R89 storage-enabled combined object. Three independent ESP-EMU 1.5.0 executions exited zero and yielded identical UART logs. All original R89 assertions remain in the fixture.

Selected UART markers:
```
STORAGE BURN PASS | denied, invalidated, primary, backup, tables, Lua
PRIMARY CRC FAULT INJECTED
Read valid configuration from flash!
STORAGE BACKUP RECOVERY PASS
```

Exact tested Git owner blob b64e56afae6e1320f0dda417ecd8d57fcfb69e4c.
ELF SHA256 abe545b90d1718ae06e6246da93a8bb40f9d20f35180f05d79a5af87a2f8796e
Merged SHA256 2afac4fb08b5459a9da3e0705674c4a05932bcf269e37887f98abf8d8214ef43
Each UART SHA256 cfddbb8f39ee8b7aed0b9d8f1cacc2d86118da7dc7d4db8ba3e013e3faf28ce5

The new storage-recovery replay mode was added but not executed end-to-end; the local run reused the R89 combined object with actual SDK compile/link/merge commands. This verifies application-level primary CRC fallback, not interrupted flash writes, NVS physical corruption, automatic primary repair, both-copy corruption, or TunerStudio wire-level writes. No physical ECU was flashed. Do not flash the test fixture.
