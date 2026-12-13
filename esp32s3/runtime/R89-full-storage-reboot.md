# R89 — full-engine persistent configuration integration

## Build

Restored pinned ESP-IDF 5.3.1 / Xtensa GCC 13.2.0 environment, existing R84 source snapshot with R88 integration changes, and the exact previously tested native NVS and storage synchronization headers. Reconfigured the full 421-application-source target plus seven native support sources with both RUSEFI_NATIVE_TS_AUDIT=ON and RUSEFI_NATIVE_STORAGE_AUDIT=ON. All 428 compile commands contained both audit definitions; the full rebuild completed with 428 compilation steps and no errors. A duplicate earlier Ninja invocation was interrupted; the subsequent full build completed and a final CMake/Ninja consistency check reported no work to do. All six R88 changed files match the hashes recorded in R88-native-storage-integration.md.

The actual SDK-linked fixture uses the original startup and original storage manager, with a dedicated 1 MiB NVS partition and no physical board I/O. Application image is 751200 bytes (fits 1 MiB factory partition). The fixture changes only the offline vehicle-name metadata field and validates the tune using the original validation function. It calls the original validated queue API under the tune mutex, not a raw write as a substitute for a burn. The transport remains read-only; this is not a TunerStudio wire burn test.

## ESP-EMU 1.5.0 — PASS

- Initial boot from blank storage.
- Explicit write permission denied; pending request did not write.
- Invalidated the queued validated tune; permitting flash did not save that invalidated request.
- Original validation and storage manager saved primary and backup settings; both passed readback CRC checks.
- Original manager saved secondary-table and Lua pages; in-memory container CRC checks passed.
- SDK reboot; original startup loaded the stored calibration and restored the marker in engine configuration. Both settings copies passed CRC checks, and both extra-page containers validated.
- Exit 0, both success markers present, no abort or Guru Meditation.
- Existing startup messages remain: setTpsAccelLen length zero and No MapAveraging support; these also occurred in the earlier TCP fixture. Not evidence of all-module production support.

Actual record container sizes: settings 17828 bytes per copy, secondary tables 1280 bytes, Lua 48032 bytes. The partition capacity is an offline fixture decision, not a finalized production layout.

Selected UART:
```
RECORD SIZES settings=17828 tables=1280 lua=48032
Tune edited after Burn; not saved. Burn again to save the new tune.
STORAGE BURN PASS | denied, invalidated, primary, backup, tables, Lua
Read valid configuration from flash!
RECORD SIZES settings=17828 tables=1280 lua=48032
FULL STORAGE REBOOT PASS | original manager and config load
```

## Reproducibility and evidence

- Fixture blob 8e35ba57c9d3aee6d8ba2c648c0bd56837f156d1 and partition CSV blob d2e008ff5c65f8ccbab5c3a01e56176475be8ca1 match the local tested source.
- NVS backend blob ea52a9411ab2b72718139c8451e96b94769a1e34.
- SDK configuration SHA256 6eba9da183c1d20830915a4216ed744141dab499279a14b31865df3f8fa3c8c1.
- Compile log SHA256 9470cd1fdb234e4999587a67556533b5572f07d17a2f61a0f8f1ff20492f06b3.
- Partition binary SHA256 c445b7b174b28db6cad9702eb38dd8fe90f18de7803199ad0337364013076599.
- ELF SHA256 a5be9aebed9e5ab79d8b1e736c5dd46407adf099683b791749e0f14acf78b5e6.
- Merged image SHA256 b9cc725a5dcc2afcfa4031d3a2fd97f39d37003de040477171a9076fa8e3297e.
- UART SHA256 5e138afb70b6fd1a14a1a64b371dfb9626b8ab05b26d9403aa870d6572fd1b90.

The recovery replay script now offers --mode storage, configures the audit build flag when requested, rejects mismatched object flags, merges the dedicated partition table and requires both success markers and original config reload. The local run used equivalent build/link/merge commands, not the newly committed wrapper end-to-end.

Remaining: interrupted-write and corrupted-primary fallback tests, actual TunerStudio protocol writes and burns, production flash/start interlock and partition sizing, physical I/O and the strict trigger timing qualification. The engine in this test never receives physical triggers or drives outputs. Do not flash this fixture.
