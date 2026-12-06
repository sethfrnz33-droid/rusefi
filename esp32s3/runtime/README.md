# ESP32-S3 native runtime foundation

This separate ESP-IDF project uses original generated rusEFI configuration structures and the original sensor registry rather than the reduced engine types in the existing bench. It is not a full firmware implementation and must not be used on an engine. No physical actuator output is configured. The Proteus F7 generated layout is used as a virtual ABI fixture, not an ESP32 PCB assignment. Production flags remain disabled until their dependencies are ported.

Build with ESP-IDF 5.3.1 from this directory using idf.py -B build-runtime -D IDF_TARGET=esp32s3 build, then merge-bin with the same build directory. Run the merged flash image in ESP-EMU v1.4.0 with --chip esp32s3 --psram-size 8M --exit-on 'RUNTIME FOUNDATION PASS'. No GitHub Actions.

## Local validation

Offline native compilation and emulation succeeded. Merged image SHA256: bbd37a34388a1000b1c77cc7d66e735ced5c20b6f4235d686960cbc5c5d84f2d. Application binary 213888 bytes. Bootloader log HEAD-HASH-NOTFOUND is expected from the supplied source archive without Git metadata.

Observed:
- CONFIG ABI | engine=4180 | persistent=17816 | container=17828
- TUNE ABI CRC PASS | assertions=8387
- SENSOR REGISTRY PASS | assertions=628
- RUNTIME FOUNDATION PASS | engine controller not yet integrated

The checks cover original persistent configuration CRC and representative single-bit corruptions in memory, original registry and stored/functional sensors, linear conversion, invalid/timeout results, mock reset, original redundant and Ford asymmetric pedal/TPS logic (including the upstream exact-threshold invalid result), and original thermistor conversion. This is not a flash storage test. The diagnostics and platform time/error adapters are local, not the complete upstream diagnostic subsystem. The prior bench remains unchanged.

## Full-port audit

Use port_inventory.py --runtime build-runtime/compile_commands.json --bench path/to/bench/compile_commands.json --output inventory.json. Local audit tracked 410 application translation units, including optional/board-specific ones; 11 of 28 upstream sensor source files are native runtime build inputs. No engine-cycle or feature-module source is integrated into this new target yet. Compile input membership is not functional coverage, and cannot be used as a completion percentage.

An actual Xtensa syntax probe including the upstream Engine header through this runtime pch fails first on missing thread_t, iomode_t, and callback type declarations (VoidInt, Void, VoidPtr). The native platform abstraction and complete upstream PCH dependencies are the next engine integration barrier. The uploaded firmware snapshot also lacks ext/lua/lapi.c and ext/lua/lua.h; the pinned Lua interpreter sources must be recovered. Production engine object, trigger/actuator dispatch, actual tune lifecycle/storage, Lua, CAN, full TunerStudio, and all remaining modules still need integration and functional execution. Do not infer full engine or Wi-Fi regression success from this runtime smoke test. The harsh transport runner remains in the separate bench.


## R48 — secondary table ABI and Engine header probe

The shared page_4_generated.h was generated for another board (700-byte layout). The native runtime now selects a separate Proteus F7 page-4 fixture with the original field declarations, correct 1268-byte page size and all 19 field offsets checked by static_assert against firmware/tunerstudio/generated/rusefi_proteus_f7.ini. The shared upstream header is unchanged. Actual upstream ExtraPageContainer CRC validation detected all 10144 individual data-bit corruptions and rejected corrupt version and CRC metadata. Both CRC test loops yield to the RTOS; initial non-yielding test logged a task watchdog warning, and the rebuilt yielding version completed without that warning. No watchdog settings were weakened.

Local native build and emulator boot:
- TUNE ABI CRC PASS | assertions=8387
- SENSOR REGISTRY PASS | assertions=628
- PAGE4 ABI CRC PASS | bytes=1268 | assertions=10150
- RUNTIME FOUNDATION PASS | engine controller not yet integrated
- Merged image SHA256 aa0dadf1240b53585d5de422171197b51defe321784a925767fca5fcf1243b9a

The actual original Engine header passed the Xtensa syntax-only probe using declaration-only thread and GPIO types and the corrected secondary-table ABI. Two existing macro redefinition warnings remain (BIT and INTERPOLATION_A). Reproduce with python3 probe_engine.py build-runtime/compile_commands.json. The committed portable script adapts the locally executed probe; it has not been separately run verbatim. The probe does not construct Engine, link its methods, or implement the platform HAL. The next blocker is compiling/linking upstream engine.cpp and its dependencies. No production controller or physical outputs are enabled. No GitHub Actions.
