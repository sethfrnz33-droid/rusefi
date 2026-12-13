# R88 — original storage manager native compile gate

Native storage is now opt-in through RUSEFI_NATIVE_STORAGE_AUDIT=ON, requiring the full-engine and native TS audit targets. The original storage manager uses the R87 mailbox and mutex, publishes its pending-write mask before releasing the in-flight queue claim, validates record IDs, preserves the validated-tune mutex and requires explicit board flash permission and stopped RPM even for forced requests. Extra-page writes propagate NVS/backend failure instead of marking an unsuccessful write complete. The single-consumer pending mask uses atomic load/store rather than unavailable Xtensa atomic RMW symbols. Other platform paths retain their existing storage operations.

## Verification

Actual ESP-IDF 5.3.1 / Xtensa GCC 13.2.0 compile commands from the R84 full-engine build, with the additional storage audit definition, compiled 14 individual translation units with zero failures: storage.cpp, flash_main.cpp, tunerstudio.cpp, extra_flash_pages.cpp, second_tables.cpp, lua_config_page.cpp, basic_configuration.cpp, engine_configuration.cpp, settings.cpp, status_loop.cpp, bench_test.cpp, long_term_fuel_trim.cpp, rusefi.cpp and main.cpp. Final storage.cpp was recompiled after adding extra-page result propagation. Its undefined symbol inventory contains no __atomic functions.

Exact local/Git source blobs:
- common_headers.h 0992d937e0410714a3a16d7c5a55528fb43f61fd
- storage.h b6377e6a1b3bb345270c3d49619edbdb8a2962ec
- tunerstudio.cpp a003c225abe7e6d566e3493044e79f424bbd51ab
- flash_main.cpp cfa33abfe0e81e40917489b77101fd6a3f8f7161
- storage.cpp 64f5b3fe77b28f10d4c71e592b1a85e4fc464bac
- all_modules.cmake 417dcc65ffa8a35267c1a467ab583c0485b34a8c
- final storage.cpp object SHA256 620b9e4b9fa4fed653fea483f88c9715a4a3525c554c1a8af65c97e220d7816c

The new CMake option was source-reviewed; full 428-object rebuild, link and emulator run with this feature are not yet completed. The offline owner must register the real NVS backend before configuration load, provide a dedicated partition and explicit write-permission provider, and test original validated burn, retry, readback and reboot. The existing native TS audit remains read-only. A stopped-RPM check alone is not a production flash/start interlock. Production I/O and trigger deadline qualification remain open. No ECU was flashed.
