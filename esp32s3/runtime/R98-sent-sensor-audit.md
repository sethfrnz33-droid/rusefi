# R98 — original SENT TPS and pressure consumers

The opt-in offline audit bridge routes the R97 native SENT snapshot to the original SENT TPS conversion and original GM pressure FunctionalSensor converter. It uses the actual rusEFI sensor registry, preserves acquisition time when posting values, invalidates the configured channel on a failed snapshot read, and leaves other channels untouched. The snapshot timestamp must be in the rusEFI clock epoch; the independent ESP-IDF clock used by the R95 interrupt fixture is not interchangeable. No production feature flags or physical outputs are enabled. The existing production callbacks are retained.

Actual ESP-IDF 5.3.1 / Xtensa GCC 13.2.0: three affected translation units (tps.cpp, init_tps.cpp, init_fluid_pressure.cpp) cross-compiled with RUSEFI_NATIVE_SENT_SENSOR_AUDIT=1 and replaced their objects in the R89 storage-enabled engine link. The new fixture compiled, linked and booted in ESP-EMU 1.5.0. First run failed an unnecessarily restrictive fixture startup time assertion (>60 ms); replacing it with a positive clock check produced a successful run, exit 0, at virtual time 543 ms. No production behavior was changed to obtain this pass.

Verified original registry registration, synthetic Ford TPS midpoint 50%, GM pressure 1000 kPa, independent invalidation, TPS recovery to 0%, pressure recovery to 100 kPa, and original sensor timeouts despite rereading the retained snapshot. Test uses 500 ms snapshot freshness to expose original 50 ms pressure/200 ms TPS timeouts; not a production timeout recommendation. Inputs are synthetic decoded snapshots, not an end-to-end physical SENT waveform or real sensor calibration verification. Engine is stopped throughout the fixture. No claim of safety qualification.

UART:
```
SENT SENSOR PASS | original registrations, conversions, capture timestamps, invalidation and recovery
```

Exact tested Git blobs:
- tps.h 0a8a328be62c950d06420e1fb2fafa9508940965
- tps.cpp ed07edcf6975e04894826f6f1bfa2036b1a06c18
- init_tps.cpp 9f94ef0859ec09e9f91870914def691d19cc94c4
- init_fluid_pressure.cpp 037056ff66f28461d8fec502b9659f42abe390b2
- native_sent_sensor_audit.h 828070f6ffb07c3aeba93252822203ccc4a7466e
- r98_sent_sensor_owner.cpp 7dff192d10c230c4961f268d28997b20e449d658

ELF SHA256 55fb6aad470400394e513aba2200250c0e42ae69a1448164d26f4e8214e90044
Merged SHA256 da642232d91130fde2df55fcf7e4849439e8ddaae8700b5eedf667659c780351
UART SHA256 d090d926bcef4201208bf97be61b2310b15a6fec35121619bf0149c5b95eea51

The new opt-in CMake flag and recovery replay --mode sent-sensor were source-reviewed but not run end-to-end; local verification used the three-object replacement and actual SDK executable link. Remaining: physical capture and timestamp-domain synchronization, decoder-to-snapshot task integration, configuration lifecycle and concurrency of original stored sensors, per-device plausibility/CRC policy, GDI hardware driver and production validation. Do not flash the fixture.
