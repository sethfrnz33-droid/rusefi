# R91 — MAP averaging functional sample regression

Using the recovered R89 storage/TS-enabled engine and the pinned ESP-IDF 5.3.1 / Xtensa GCC 13.2.0 toolchain, cross-compiled five existing translation units with EFI_MAP_AVERAGING=1 and MODULE_MAP_AVERAGING=1. The original MAP algorithm was not replaced. Actual Xtensa nm confirms the averaging, ADC-sample, configuration and phase callback definitions are present. Replaced those five objects in the R89 full-engine link, built the new offline owner, and merged with the existing dedicated NVS partition. All five source hashes match their current Git blobs.

| File | Git blob |
|---|---|
| map_averaging.cpp | d4826a3b500101430571f64e7c2c1d3a33a3f62b |
| init_map.cpp | fbe9e110b9c831bd687f1ef912f56940bedc4ab7 |
| engine_controller.cpp | 256295c72037b5456e4ebd028c36512f08f5bb88 |
| map.cpp | c54fa139cf0fabbf93309268d4ea8394e07d6019 |
| hardware.cpp | 92bca11343def436b163bb0c2b34da5c5118e304 |
| r91_map_owner.cpp | a2512bf1a3da0622c04c20aaba1a1f42844c3003 |

ESP-EMU 1.5.0 exited 0 on the success marker at virtual time 523 ms. No abort, Guru Meditation or failure marker in the UART output. The original engine starts with default MAP averaging disabled in its configuration. The test explicitly initializes the original module buffer and exercises an independent MapAverager with synthetic voltage samples while RPM is zero. The test does not activate angle-triggered windows, enable a physical ADC or drive outputs.

Checks include initially invalid state, unready input handling, conversion of 1/2/3 V to 40/80/120 kPa, low/high rejection, 80 kPa window average, per-cylinder telemetry, outside-window conversion, second-window reset, empty-window retention, stale sensor timeout. Dedicated NVS backend denies writes in this fixture.

UART:
```
Running without MapAveraging...
Running main loop
MAP SAMPLE PASS | original conversion, window average 80 kPa, invalid exclusion, empty window, stale timeout
```

ELF SHA256 dcd4c5bd3e8b08d88874be6490054a1c15b736b297df3154113400d46838c262
Merged SHA256 94010f2babe87442488f0d1fec81032e61c1635b12769d455e7d5216ed8c4558
UART SHA256 0c3f9fe27cc6e15a0f402de6333316d6fc2f336b02fd40ed9e7f73dd676f0cd4

New opt-in RUSEFI_NATIVE_MAP_AUDIT CMake option and replay --mode map apply the feature flags to the complete object set. They were source-reviewed; the successful local run rebuilt the five affected translation units and linked the remaining R89 objects, not a fresh 428-object rebuild through the new wrapper. No blanket all-module pass.

Independent EFI_MC33816=1 compile attempt fails at the legacy mpu_util.h dependency (port_mpu_util.h not found); the driver requires native platform adaptation. No GDI hardware enable, test or readiness claim. Physical ADC capture, angle-triggered MAP sampling, GDI and other production module integration remain open. Do not flash this fixture.
