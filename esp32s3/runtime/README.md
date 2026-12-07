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


## R49 — original engine implementation object compilation

The native foundation now imports upstream rusefi_math.h instead of a local absF implementation. It rebuilt successfully with ESP-IDF 5.3.1 and passed all 19165 existing configuration/sensor assertions in ESP-EMU v1.4.0 (merged image SHA-256 0aa4f8ceac4db3d09ca5a9ab5d3e2adf52a1a2f2446ba1c4d50557127768e49b). No watchdog warning or panic was observed.

The separate, tested compile_engine_objects.py audit compiles original, unmodified engine-related .cpp files using the runtime compile_commands.json and original headers. EFI_ENGINE_CONTROL, EFI_SHAFT_POSITION_INPUT and EFI_SIGNAL_EXECUTOR_ONE_TIMER are explicitly enabled. EFI_PROD_CODE, EFI_TUNER_STUDIO and other unported optional features remain disabled in this compile-only scope. Thread and I/O type declarations in engine_compile_pch.h do not implement the HAL. The audit makes no fake definitions of missing linked functions; existing upstream feature guards still apply.

Run locally from this directory:

    python3 compile_engine_objects.py /path/to/build-runtime/compile_commands.json --output /path/to/engine-audit --jobs 6

Observed final replay: 35 of 43 selected translation units compiled to Xtensa objects (audit exits 1, correctly recording eight failures). Includes original Engine constructor and methods in engine.cpp, fuel_schedule.cpp, spark_logic.cpp, fuel_computer.cpp, injector_model.cpp, engine_math.cpp, speed_density.cpp, throttle_model.cpp, trigger_scheduler.cpp, and 12 feature-module sources. Output logs and report.json record each source, compiler errors, source hash and compiled object hash. These objects are NOT linked into the existing runtime image and have not been executed. This is NOT an overall completion percentage.

Remaining compile blockers in this batch:
- Missing ChibiOS hal.h through can.h: accel_enrichment.cpp, engine2.cpp, rpm_calculator.cpp, closed_loop_fuel.cpp, trigger_central.cpp.
- single_timer_executor.cpp: ChibiOS virtual timer, system time and stack-inspection interface.
- event_queue.cpp: missing upstream UNIT_TEST_BUSY_WAIT_CALLBACK definition.
- trigger_decoder.cpp: missing EFI_ERROR_CODE declaration.

The current bench scheduler and decoder had previously passed using their separate bench compatibility headers. Do not claim that is proof of compatibility with the actual Engine object. Production engine linkage, real CAN/FreeRTOS compatibility, all remaining modules and full combined emulation remain outstanding. No changes to the original engine source, no physical outputs, no GitHub Actions. Earlier R48 watchdog checks remain enabled.


## R50/R51 — register all modules before fixing dependencies

R50: standalone upstream ExampleModule lifecycle test linked and executed in the local native foundation. 514 new assertions passed, bringing the runtime total to 19679. This is not an Engine lifecycle integration test.

R51: the opt-in CMake object library `rusefi_all_modules` includes every .cpp/.cc/.c in firmware/controllers (216 source files), with all optional registered module feature flags enabled together. The existing bootable foundation remains separate; this target cannot produce a flashable full-engine image. The CMake generation succeeded locally using ESP-IDF 5.3.1; compile_commands.json contained exactly 216 entries for the new target. The initial bounded Ninja run attempted at least 60 source files and was interrupted at 15 host seconds, with 60 failed commands reported and no successful target compilation established. Do not confuse target membership with successful compilation.

```sh
idf.py -B build-runtime -D IDF_TARGET=esp32s3 -D RUSEFI_ALL_MODULES=ON reconfigure
ninja -C build-runtime -j 8 -k 0 rusefi_all_modules
```

All 47 tracked module entries are represented in the source target: 100% registered for compilation, 1/47 (2.13%) standalone tested, 0/47 full-engine integrated. See module_inventory.json for individual status. The all-feature compile errors are not exclusions:
- MODULE_DTC_MANAGER needs a correctly configured static tooth logger buffer.
- Missing chibios_rt::BaseStaticThread, file logging FIL/FileBufferedWriter declarations, CAN hal.h, ch.h.
- Missing board configuration headers (e.g. mazda_miata_vvt.h, custom_engine.h and bmw.h).
- Lua interpreter sources are absent from the uploaded snapshot.
- Production and TunerStudio features remain disabled by the foundation flags; the controller source list includes their source files but does not demonstrate functionality. Console, init, platform HAL and other non-controller translation units are separately tracked by port_inventory.py and are not part of this object library yet.

No source files were dropped to obtain a pass. No GitHub Actions, physical output enablement or hardware flashing. The current pass is a build registration milestone, not a full port or a successful all-feature compile.

## R52 — complete all-controller object audit

Restored the offline ESP-IDF 5.3.1 and Xtensa 13.2.0 tools from the uploaded package in a fresh local environment. CMake generated a real bench compile database using the uploaded sdkconfig. Reconstructed R51 runtime headers and all optional feature flags, then directly compiled all 216 controller sources using the Xtensa compiler with the SDK include paths. **165/216 object compilations succeeded; 51 failed (76.39% source compile-input success).** Original engine.cpp compiled. No link or execution test was performed this pass. The actual replay used the bench-derived SDK compile commands rather than invoking the committed CMake object target, and the equivalent committed CMake changes remain to be rerun. See R52-object-audit.json for the complete failure inventory.

Changes: add engine configuration include directories; import the actual EthernetConsoleModule definition and thread priority declarations; select actual FatFs FIL declarations; add explicit compile-only thread and CAN frame interfaces and four static logger buffers in the object audit configuration. Thread reference and transport functions are declarations only, with no dummy success returns. These interfaces cannot be treated as runtime-compatible ChibiOS replacements, and the object library remains excluded from the runnable foundation. DTC production logging, tooth logger, full TunerStudio and other production-only guards remain unimplemented. No production safety check was disabled and no hardware output enabled. The 47-module inventory remains 47 registered, 1 standalone tested, 0 integrated. The next work is implementing actual platform primitives and resolving missing submodule headers and generated ABI assertions, not marking guarded empty translation units as functioning modules.

## R53 — 192/216 controller source objects compiled

A complete offline replay attempted every controller source with the same R52 feature flags and Xtensa SDK compiler, after repairing the original 48,000-byte Proteus F7 Lua page ABI (verified against page 5 and luaScript in rusefi_proteus_f7.ini). The shared upstream generated header remains unchanged. Native object compilation passed 192/216 (88.89%), recovering 27 files and regressing none relative to R52's 165/216. See R53-object-audit.json for all remaining failures and recovered source paths.

Restored original error sentinel, production busy-wait test hook, ADC/TPS conversion and sensor headers, standard library formatting, declaration-only virtual timer and GPIO interfaces, and explicit unresolved lock/ISR queries for the object-only audit. No fake-success lock checks, actuator or flash behavior was implemented. The upstream GPS parser and settings parser now explicitly select the original rusEFI string conversion rather than the ambiguous newlib overload; boost PID telemetry now follows the existing EFI_TUNER_STUDIO guard in its Pid declaration.

The three extra compile probes with libfirmware/can on the include path reach deeper missing magic_enum.hpp, fw_configuration.h and GPIO mode dependencies. The CMake target includes the path, but the whole 216-file audit was independently executed using the bench-derived SDK database; the committed CMake object target was not rerun. No new linked engine runtime or emulator test this pass. The tracked module counts remain 47/47 registered, 1/47 standalone tested and 0/47 integrated. No GitHub Actions.

Pinned Lua, LuaAA and wideband dependencies were verified from GitHub gitlinks; direct archive retrieval failed in the offline lab. Restore the exact pinned revisions using git submodule update --init --recursive for the three paths listed in R53-object-audit.json, and include them in the next offline snapshot. Do not replace them with unrelated latest versions. Recovering the source files is not proof of interpreter, CAN or wideband functionality.

## R54 — 197/216 objects, five recovered, zero regressions

Complete independent offline replay of all 216 controller translation units: 197 compiled (91.20%), 19 failed. Recovered electronic_throttle.cpp, engine_configuration.cpp, can_tx.cpp, main_loop.cpp and tc_4.cpp. The compile-only PCH uses original common_headers.h, fragment declarations and MAF/thermistor/EGO declarations; adds two unresolved clock API signatures and engine configuration include paths. The generic four-speed controller now initializes its lookup pointer to nullptr so an unrecognized gear cannot dereference an indeterminate table pointer; no warning was suppressed. See R54-object-audit.json. Neither controller functionality nor the actual CMake target is asserted to have passed from the independent replay.

Four missing gitlinks verified: Lua 037aa8bd0741c66ef886f12170987a94aaeaa602, LuaAA 29def3243f6a6c13bdfaf248a9ee52f2e4b72364, wideband f96da648d6308b5e80f386ff64111c0bd61ce457, magic_enum 7d87efb4a3dddbbe8caa9ca14eff05ede1102ab8. The connector reads GitHub metadata but the local lab has no GitHub DNS resolution; attempts to retrieve the pinned Lua tarball also failed. These dependencies must be restored, not replaced by empty or fake implementations. The all-module CMake include paths now anticipate restored submodules.

**Native timing blocker:** the uploaded R45 SDK config has CONFIG_FREERTOS_HZ=100. The upstream PeriodicController computes an integer period as CH_CFG_ST_FREQUENCY / frequencyHz; for the 1 kHz main loop this truncates to zero. A native timing implementation must support 1 kHz, validate deadline/overrun behavior and preserve watchdog checks. Changing audit declarations does not solve this. No physical outputs, no new runtime/engine test, no GitHub Actions. 47/47 registered, 1/47 standalone tested, 0/47 engine integrated.

## R55 — native periodic timing and link inventory

Recovered the exact original pinned wideband header from GitHub. Its local git hash-object output matched upstream blob 8b1f6365e16ed88374732d0bd546d7c3c4b2c9e6. The targeted original AemXSeriesLambda.cpp compile passed. The audit-only pinned_headers include fallback retains that exact header for offline snapshots. The original submodule gitlink remains unchanged; this is not recovery of the complete wideband submodule. Cumulative source count is 198/216 (91.67%) after R54's 197/216; no full replay this pass. Other 18 failed sources remain outstanding.

The independent periodic_probe project compiled and linked under ESP-IDF 5.3.1, then ran in ESP-EMU v1.4.0 using the original uploaded R45 sdkconfig (100 Hz RTOS tick, 16 MB flash, 8 MB PSRAM, interrupt and task watchdogs enabled). It uses native one-shot esp_timer and FreeRTOS task notifications, not ChibiOS timer declarations. A no-I/O intentional 40 ms task delay tests skipped deadlines, rather than replaying stale callbacks. Actual output:

    PERIODIC PASS | tick_hz=100 | callbacks=2000 | skipped=33 | max_late_us=15 | early_wakes=0 | elapsed_us=2032000

Image SHA-256: 4c4d4346e89429efd4e7321071030e5d35f1d4b662c9ae4e0ccc00bdc1e41d33. No watchdog warnings or panic observed. This is a timing primitive experiment, not a complete native PeriodicController or engine scheduler; do not assume that skipping missed control cycles is appropriate for every engine module. Physical timing and operation under full Wi-Fi/engine load remain unverified.

Reproduce from periodic_probe with the original uploaded sdkconfig, activated offline toolchain and IDF 5.3.1. Build locally with CMake/Ninja and use esptool merge_bin based on flasher_args.json. The local environment lacked argcomplete metadata, so CMake used PYTHON_DEPS_CHECKED=1 to bypass the dependency precheck; the actual compile, link and image generation succeeded. No SDK source change, GitHub Actions or physical flash.

link_inventory.py was run with the 197 R54 controller objects and the one recovered R55 wideband object. Observed 4371 distinct global definitions, 821 distinct strong undefined references and 183 symbols unresolved within this set; 10 objects had no global definitions. SDK/library and non-controller sources are not included in that symbol inventory. This exposes the next work without incorrectly treating compile-only source coverage as full implementation. See R55-object-audit.json. Original engine instance, real platform services, Lua, combined Wi-Fi and engine execution remain unverified. 47/47 modules registered, 1/47 standalone tested, 0/47 engine integrated.

## R56 — native receive FIFO and actual ISO-TP object

Full independent offline replay: 200/216 controller objects compiled (92.59%), up two from the R55 cumulative 198/216, zero regressions. All 216 attempted. The actual ISO-TP implementation is enabled in its translation unit with HAL_USE_CAN=1 and its compiled object contains CanStreamerState::receiveFrame and IsoTpRx::readTimeout, rather than an empty feature-guarded object. The recovered wideband object contains the upstream CAN message handler and command methods; its ChibiOS event functions remain unresolved declarations, not a working runtime transport.

The ISO-TP receiver uses an opt-in native single-consumer FIFO with static storage, cross-core critical sections and a FreeRTOS semaphore wake hint. Reset cancels an in-progress wait without consuming post-reset data; overflow rejects the new item. Task context only, no ISR support; the owner must stop users before destruction. The native queue macro is enabled across the whole audit to keep class layout consistent. Separately fixed the flow-control branch of IsoTpRx::readTimeout to avoid copying from uninitialized variables, and bounded its receive length by actual frame payload, including first-frame header validation. These changes compiled with the real CAN body enabled; full ISO-TP traffic tests have not yet been run.

The isolated queue_probe compiled, linked and executed in ESP-EMU v1.4.0 (100 Hz RTOS tick, N16R8, original R45 sdkconfig). Actual console marker:
    NATIVE CAN RX QUEUE PASS | assertions=2024 | cross_core_frames=512 | cancellation_rounds=32 | no physical CAN
Image SHA-256 d81cdcdbdac5f0c36bf353d31e77298dc0caea1e28984cb481c7a0954d00b50b; emulator exit 0, no watchdog warning observed. Queue tests cover overflow, ordering, wrapping, timeout, concurrent reader rejection and reset recovery. Transfers are uint32_t fixture values, not real CAN frames. The committed probe CMake file selects the common port header rather than a local copy. Reproduce with the same ESP-IDF 5.3.1 toolchain and R45 sdkconfig from queue_probe.

Full replay used the independent bench-derived SDK compile database, not the committed CMake object target. Six tested source blobs match local Git hashes. See R56-object-audit.json for the 16 remaining failures. Still missing pinned Lua, LuaAA, magic_enum and parts of the wideband dependency tree. No new production engine, TunerStudio or physical CAN implementation has linked. 47/47 tracked modules registered, 1/47 standalone module-tested, 0/47 integrated. No GitHub Actions or hardware flashing.

## R57 — direct ISO-TP receiver actually linked and executed

The R56 source count remains 200/216 (92.59%); no complete compile replay this pass. The actual upstream IsoTpRx::readTimeout implementation was revised, rebuilt and linked in a separate ESP-IDF 5.3.1 firmware with the native receive FIFO. The parser now rejects invalid length, orphan consecutive frames, wrong sequence and unexpected new packets during reassembly, ignores complete flow-control frames without prematurely returning, resets incomplete receives on error and reports bounded buffer overflow. This is a shared receive-path change, not just a compile-only substitute. The per-frame timeout policy remains; a total deadline against continuous traffic is still needed. Prior verbose receive diagnostics are not retained in this rewritten function. Other platforms and extended addressing have not been regression-tested.

The emulator fixture provides explicit test-only CAN listener registration and a transmit frame checker; no engine object or physical CAN is configured. The actual receiver and original minI math implementation are linked, not a host reimplementation of the parser. Two successful emulator runs; final image SHA-256 0944c0ca777780fec4ad7a34ac15b7c89447771b24ca0beb7865887bdf1f5c0d. Final output:
    ISOTP RX PASS | assertions=14594 | flow_control=640 | no physical CAN
ESP-EMU exited 0, no watchdog warning or panic observed. 128 rounds of valid single/multiframe input, overflow with canary checks, flow-control-before-data, malformed DLC/lengths, wrong sequence, mid-packet new frame, missing continuation and recovery. Source and fixture Git blobs match the tested local files exactly. CanStreamerState (the distinct streaming path), actual CAN TX/RX, full engine, production TunerStudio and Lua are still unverified. No new registered engine module is counted as integrated.

Reproduction (adapted portable build wrapper; the exact committed wrapper has not separately been run):
    python3 isotp_probe/compile_objects.py /path/to/bench/build/compile_commands.json --output /absolute/path/to/probe-objects
    idf.py -C isotp_probe -B /path/to/probe-build -D SDKCONFIG=/path/to/original-R45-sdkconfig -D RUSEFI_ISOTP_OBJECT_DIR=/absolute/path/to/probe-objects build
Merge the resulting flash image using its flasher_args.json and run ESP-EMU with --chip esp32s3 --psram-size 8M --exit-on 'ISOTP RX PASS'. Use the same SDK and matching configuration for the bench database and probe. Do not flash the test image. No GitHub Actions.

To unblock the remaining Lua and magic_enum compile errors, the offline archive must contain the exact submodule revisions, not empty gitlinks. The Windows dependency collector in collect_missing_dependencies.ps1 packages the pinned missing submodules from an existing checkout without including .git metadata. Upload the ZIP to the conversation for offline extraction.

## R58 — 203 controller objects, first combined relocatable link

All 216 controller translation units replayed using the native Xtensa compiler and existing R56 audit configuration with the R57 receive changes. 203 passed (93.98%), 13 failed, 3 recovered, zero regressions. The original error-handling source now compiles in the audit-only configuration with standard vsnprintf and a fatal abort instead of a C++ exception unavailable in this configuration. Production behavior is unchanged. Bench and QC command sources compile using unresolved declarations for onApplyPreset and the GPIO mode constant; no fake successful operations, real command execution or hardware output implementation. Both declarations must be resolved by the actual runtime before linkage. See R58-object-audit.json.

An initial actual relocatable link of the controller objects failed with duplicate Lua lookup definitions. Upstream controllers/lua/lua.mk chooses output_lookup_generated.cpp, value_lookup_table_generated.cpp and value_lookup.cpp for full lookup. The reduced-flash value_lookup_stubs.cpp and legacy generated value_lookup_generated.cpp are mutually exclusive alternatives, not separate engine modules. Both remain included in the 216-file compile audit, but are not selected for full lookup linkage. No linker duplicate-definition suppression was used.

All 11 additional original utility sources listed in R58-object-audit.json compiled using the same audit PCH and flags. The actual tested relocatable_link_gate.py then combined 201 controller objects and 11 support objects with Xtensa ld -r: return 0, 64248092 bytes, SHA-256 bc53615aa63d80388d564a5638fb3765d30d86a594619b1d03d875aa730592f1. There are 139 strong and one weak undefined references left; these include SDK/libc, native platform services and engine ownership. Relocatable linkage is not a final executable link or evidence that the original Engine object is running.

Reproduce the link with:
    python3 relocatable_link_gate.py --ld /path/to/xtensa-esp32s3-elf-ld --nm /path/to/xtensa-esp32s3-elf-nm --controller-objects /path/to/audited-objects --support-objects /path/to/support-objects --output /path/to/link-report
Use objects from the same compiler configuration, never test-fixture objects. The runner emits each input hash, link log and demangled unresolved symbols. The exact script and two changed source blobs match the locally tested files. Compilation replay still uses the independent bench-derived SDK database rather than the CMake object target.

The 13 compile failures are ten dependent on missing Lua headers, one missing magic_enum header, one legacy ChibiOS thread-ID hook and one ChibiOS network initialization header. The pinned dependency collector remains available in collect_missing_dependencies.ps1; the local lab cannot retrieve GitHub archives directly. No new emulator execution this pass. Registered module count 47/47, standalone validated 1/47, engine integrated 0/47. No GitHub Actions or hardware flashing.

## R59 — original CLI registry execution and support linkage

Reused R58's 203/216 audited controller objects (93.98%), not a fresh full-controller replay. Eight additional native support objects compiled, including original time utilities, engine presets, vehicle speed initialization, stepper implementations, generated CAN categories, TinyMT32 and CLI registry. See R59-object-audit.json for the complete source list. Actual relocatable link of 201 selected controller objects and 19 support objects succeeded (220 objects), 66045512 bytes, SHA-256 a9f4c7431ff7c5cdfeffec7db89eca1ea785fe75d489e37fa33fef8238f871d8. Strong unresolved references decreased from 139 to 132. An intermediate link without CLI had 127 unresolved; original CLI adds real diagnostics/logging dependencies. None of the new support objects were claimed to execute from the relocatable link.

CLI now explicitly calls the original rusEFI atoff parser rather than the ambiguous ESP-IDF libc overload, uses the existing strict safe_atoi template and directly checks its error sentinel (instead of libc atoi and an incorrect absolute-value comparison), and counts the explicitly NaN-accepting command type as one argument. This changes shared CLI behavior intentionally to reject malformed/overflowing integer tokens. The underlying upstream float parser is unchanged; negative decimals and arbitrary malformed float strings were not validated, and the separate NaN-permitting command remains intentionally permissive.

Actual ESP-IDF 5.3.1 CLI-only firmware linked the audited CLI object and original string/math objects; ESP-EMU 1.4.0 output:
    CLI PROBE PASS | assertions=3459 | callbacks=1152 | no ECU commands
128 rounds covered valid integer and float arities, integer overflow, invalid integer tokens, wrong argument counts, unknown commands, NaN rejection/explicit acceptance and duplicate/case registration errors. Test-only diagnostic capture and callbacks, no actual ECU command or production console initialization. Emulator exit 0, no watchdog warning observed. Image SHA-256 4794b5003ffcabdb5a22b18f433179c34ddf523ab3894d25edbe2111aee020c9. The CLI source and fixture hashes match the actual tested files.

Build cli_probe with the original R45 SDK configuration and RUSEFI_SUPPORT_OBJECT_DIR pointing to the support audit directory containing util__cli_registry.cpp.o, libfirmware__util__src__efistringutil.cpp.o, libfirmware__util__src__efistring.cpp.o and libfirmware__util__src__rusefi_math.cpp.o from the same SDK/compiler. The committed CMake file adapts the locally tested absolute paths to portable options and has not been rerun verbatim. Merge flash image from flasher_args.json, then use ESP-EMU --chip esp32s3 --psram-size 8M --exit-on 'no ECU commands'. The probe is not a production firmware image.

No new registered module is counted as fully integrated: 47/47 source registration, 1/47 standalone validated, 0/47 engine integrated. No GitHub Actions or physical flash. The missing Lua/LuaAA/magic_enum dependency sources, 13 controller compile failures and native RTOS/transport/engine ownership dependencies remain. The original time/stepper/preset objects are not proof of an active scheduler or real actuator operation.

## R60 — one full-engine application source set

The preceding controller-only target omitted non-controller startup, libraries, drivers, sensor initialization, console and the Lua interpreter. The new full-engine-sources.txt registers 421 source inputs in one selection: 418 application sources resolved by the upstream Makefile fragments, plus the three current ESP32-S3 native driver sources. It includes the original Engine implementation, its owning engine_controller.cpp, main.cpp, rusefi.cpp, all 47 tracked modules, the full Lua lookup selection, 31 required Lua C files, engine presets, all selected sensor initialization, TunerStudio and logging. The two mutually exclusive Lua lookup alternatives remain in the original 216-controller audit but not the unified source set. Alternate CPU ports and board startup implementations, the ESP-IDF SDK and the bootloader are not counted as application sources. The Makefile list had six stale paths and two unresolved generated-enum/wideband variables, corrected to the existing source paths. Source manifest Git blob verified against the locally generated list: 62465b1ab732624ee0c1b516f2697e09e08303ef.

Full source gate:
    idf.py -B build-full -D RUSEFI_FULL_ENGINE_SOURCE_SET=ON reconfigure
    ninja -C build-full -j 8 -k 0 rusefi_full_engine_objects
    ninja -C build-full rusefi_full_engine_relocatable

The option registers all listed inputs, refuses to configure if any are missing, and supplies a combined relocatable-link target after compilation. The current offline archive is missing the 31 pinned Lua interpreter C sources, so this exact new CMake configuration has not been completed or run. The target is still compile-audit-only, not a flashable firmware; original startup needs native adaptation, production and TunerStudio feature flags remain disabled, and the audit declarations cannot substitute for the HAL.

Actual local progress: reused the R58 203/216 controller audit (201 selected objects after removing the two mutually exclusive implementations). Compiled all 169 present non-controller C++ application sources (142 passed), all four present C sources (2 passed), and all three native port C++ sources (3 passed). Total 348/421 compiled (82.66%), 42 source compilation failures, 31 missing inputs. Of the 390 available sources, 348 compiled. Actual combined Xtensa relocatable linkage of all 348 successful objects passed: 96,090,444 bytes, SHA-256 5f45be86db97057c42d5e43793a5ae4892ff54491138249a91d3b55dbbc0e8b2, 138 strong and one weak unresolved references. This includes many guarded/empty translation units; it is not full implementation or executable linkage. No new emulator run. The original Engine methods compile; engine_controller.cpp still fails because lua.h is absent; main.cpp and rusefi.cpp still require native platform services. No engine object was executed in this pass. See R60-object-audit.json for all 42 failed sources and the 31 missing interpreter paths. The next integration priority is the real engine owner and original startup, not isolated subsystem probes.

## R61 — recover the pinned interpreter and continue full-source integration

Recovered 72 original application files directly from the pinned upstream repositories into esp32s3/offline-lab/pinned-sources: 59 Lua files (including every one of the 31 required interpreter C files), three LuaAA files and ten magic_enum files. All 72 resulting Git blob hashes match the upstream commits, and the manifest records paths, hashes and source revisions. Original submodule gitlinks and licensing notices remain unchanged. This is an application-source fallback, not a complete upstream submodule checkout. CMake now chooses the initialized Lua submodule when present and otherwise uses the recovered Lua application directory, with LuaAA and magic_enum include fallbacks. All 421 manifest inputs remain required. The pinned application source copy is complete for the 31 Lua entries, but the local offline compiler container cannot retrieve the new checkout. The exact amended CMake configuration and Lua compilation have not yet been tested.

Actual local native Xtensa compilation recovered four additional sources using the R60 audit configuration, the original rusEFI string parser in init_sensors.cpp, the explicit ENABLE_PERF_TRACE=1 option and original PT2001/SENT header directories. The source change matches the locally tested Git blob 782d4d6960b6a6d02c0c61211f513aaf8d084d65. All four passed. Combined actual Xtensa ld -r of the 348 R60 successful objects and these four objects passed: 352 objects, 97,173,916 bytes, SHA-256 e9fd122843496522de4c46d709139021dedb423521830604af97df1a7a9fd5d6, 138 strong and one weak unresolved symbols. No full compilation replay or executable image produced. Cumulative source compilation 352/421 (83.61%), 38 last-attempt compilation failures and 31 required Lua C files unavailable in the local snapshot (all 31 now recovered in GitHub). Production and TunerStudio remain disabled in the audit; no new registered engine module has been linked and executed. No physical output or new emulator run. Next priority: synchronize the pinned source checkout into the offline lab, compile the interpreter and original engine owner, and resolve original startup/platform dependencies.

## R62 — actual final executable link gate

Moved past the relocatable link: compiled a native no-I/O owner of the actual original Engine object and attempted to create a real ELF using ESP-IDF's existing SDK link command and archives. The first actual executable link identified 21 distinct unresolved live symbols. Recompiled the original live_data.cpp with MODULE_FAN_CONTROL and MODULE_FUEL_PUMP enabled (these were missing in the object audit), and added audit-only diagnostic/lock adapters. Both real live-data accessors and three logging/lock references now resolve. The tested engine_link_gate/link_gate.py repeats the process using the existing source-status JSON, compatible compiler flags and an SDK Ninja link command with its fixture input objects removed. It recombines 352 application objects plus one native diagnostics object, then links the Engine owner against the real SDK libraries. The final native executable link fails with 16 distinct unresolved symbols; no ELF was generated. Combined object SHA-256 928f48a7d1cae1809a02e044939fc1b68b4a86f40f2e1ab3e5e3c0b46ca3f2e2. See R62-object-audit.json for the exact unresolved list. All three committed gate source files match the local tested Git blobs.

The owner is strictly an audit-only temporary entry point; it constructs the original Engine and would call setConfig() if linkage succeeded. It does not replace original startup and must not be flashed. Its native diagnostics route task-context messages to stdout; unsupported ISR or locked-context logging aborts instead of using unsafe libc formatting. This is not the production logging central. Remaining live unresolved symbols include FreeRTOS-backed thread ownership and semaphore services, microsecond scheduler integration, stack checking, GPIO modes and the original Ethernet module. The 100 Hz FreeRTOS tick remains incompatible with the original integer-tick 1 kHz main-loop period; do not declare these services implemented until the actual runtime is adapted. No new full engine or module execution occurred.

The 421-source registration and 352/421 compiled source count are unchanged from R61; the gate's two temporary support objects are not counted as application sources. Local interpreter synchronization remains blocked by unavailable GitHub DNS and archive retrieval. All required Lua source files and pinned dependencies already exist in the branch. A small ZIP of esp32s3/offline-lab/pinned-sources from the branch can restore the missing local inputs without another full offline collector package. No GitHub Actions or physical flashing.

## R63 — native engine task services, one live executable-link blocker

Replaced the declaration-only thread, counting semaphore, timing and task stack services in the opt-in native engine audit with actual ESP-IDF 5.3.1 implementations. The original ThreadController now sets the FreeRTOS name before task creation; the original PeriodicController uses a microsecond deadline path instead of truncating its period against the 100 Hz RTOS tick. The original ChibiOS path is retained. Native tasks use cooperative stop/join, core-1 affinity, a dynamically allocated TCB and a stack of at least 4096 bytes. The provisional audit priorities 1..26 map to FreeRTOS 1..24 (the lowest three share priority 1). The new adapter preserves ChibiOS's pinned chThdSleepUntilWindowed return contract, but the separate native periodic deadline helper skips missed periods. This policy, dynamic stack sizing, per-wait timer allocation, priority mapping and full-load jitter are not yet production validated. No forced task termination or hardware pin initialization was added. Native scheduler bridge is explicitly audit-only; it forwards validated deadlines to the existing GPTimer backend and real callback, but the original timer initialization and watchdog validation still require integration. Actual task stack headroom tested; ISR stack calculation uses the pinned SDK Xtensa stack layout and has not yet been exercised in this probe.

Fresh independent offline compile replay of all 421 manifest paths with consistent native ABI: 390 present, 354 compiled, 36 failed, 31 Lua C files missing locally, zero regressions. Two C test sources newly compile using correct C-language commands (this is not proof that their guarded test bodies execute). No prior object with incompatible thread layout was reused. The CMake full-source target now registers two additional native platform source files alongside the fixed 421-input manifest; its exact new configuration is not yet exercised because the local snapshot is missing the recovered dependency checkout.

Actual Xtensa final ELF link against the ESP-IDF SDK with 354 application objects, native diagnostic/thread/scheduler objects and the temporary Engine owner: 16 previous live unresolved symbols reduced to one, vtable for EthernetConsoleModule. No ELF generated. Combined relocatable SHA-256 e603de9d87b16f3f7d83878ac26fc856c1f74dbdb21aa7fb96951e93a62158eb. This is a no-I/O owner link gate, not the full application linkage: engine_controller.cpp, original main.cpp and rusefi.cpp remain blocked and were not replaced by successful stubs. The engine has not executed.

A separate native runtime image linked the actual new port and original ThreadController template against the same SDK libraries, then executed in ESP-EMU 1.4.0. Console result:
    NATIVE THREAD PASS | assertions=1673 | restart_rounds=32 | deadlines=512 | skipped=27 | max_late_us=39
Emulator exit 0, no watchdog warning observed. Image SHA-256 aef280b6c71d238b98f8734db8c48e364f27ffe89bb3aae160c2d435b922df4c. The 512 deadlines test the native helper, not an active original engine main loop. Original module validation remains 1/47 standalone, 0/47 integrated.

Exact tested source and replay scripts (ten Git blob hashes verified against the local files) are recorded in R63-object-audit.json. The R63 scripts are snapshots of the existing /tmp/ruslab workflow: r63_replay.py consumes the R61 status and existing engine-link/compile-base.json, r63_link.py consumes the new audit and prior R62 SDK link command, and thread_runtime_probe/r63_probe.py builds the test image ELF. These are lab-specific scripts, not portable installation commands; use fresh output directories before a changed source replay. The current CMake audit is a separate build entrypoint. No GitHub Actions or physical flashing. Next priority: native Ethernet/TunerStudio linkage with all modules retained, and synchronization of recovered Lua application sources into the local compiler environment. The dependency ZIP requested in R62 has not arrived.

## R64 — original Engine constructs, configures and executes its real scheduler

**First bootable native original Engine construction gate.** The R63 final executable link lacked the EthernetConsoleModule vtable. A separate audit-only guard supplies its missing virtual method solely for this no-I/O test: any attempt to initialize that module logs an error and aborts, rather than claiming the service is available. It is not added to the 421-source application target and does not replace the actual Ethernet source, which remains a failed input. No network or module initialization is performed. The initial native ELF linked but booted into an abort during global constructors; the decoded stack pointed to getTimeNowLowerNt -> getTimeNowNt -> EngineState::EngineState -> Engine::Engine before the clock was initialized. The test owner now reserves the original ABI symbol in aligned storage and placement-constructs Engine on core 1 after GPTimer initialization, preserving the existing uninitialized-clock abort guard. The default board configuration callback is explicitly empty for the virtual calibration fixture; the original startup owner is still missing. This fixture is not vehicle firmware.

The actual native Engine (22,880 bytes) completes construction, setConfig, original base/fuel/ignition/cranking default generators, and primary injector model mathematical checks against an explicitly artificial calibration. The original Engine::resetLua clears transient state in 128 rounds; this is not execution of the Lua interpreter. The Engine-owned SingleTimerExecutor also schedules 512 harmless recording callbacks per run via the real existing GPTimer backend and globalTimerCallback, testing order, ISR context, no early execution, and firmware-error state. Three consecutive runs of the same final ESP-EMU image exited successfully, each producing:

    ENGINE CONSTRUCTED | bytes=22880
    ENGINE CONFIG INITIALIZED
    ENGINE DEFAULTS INITIALIZED
    ENGINE INJECTOR MATH PASS
    ENGINE SCHEDULER PASS | events=512 | max_late_ticks=7
    ENGINE CONSTRUCTION PASS | checks=3339 | no module startup or I/O

Total 10,017 checks and 1,536 scheduled callbacks across the three runs. Maximum virtual lateness 7 NT ticks at 4 ticks/us = 1.75 us. No watchdog warning observed. Merged image SHA-256 2c72d6db3fee4df1ef079dcc61ee1eb55f4fcc7e00e984a1891508bbdf33b9ff; ELF SHA-256 52876df516b4bf1d3551df91abf09ef6e88a9a3b030046e9f8551b80c4f5e143. ESP-IDF application description retains the SDK fixture project label rusefi_cli_probe because the actual SDK link command is reused; the live entry point is the new Engine owner. The tested source and runner blobs match the local files exactly. Run the lab-specific engine_link_gate/r64_link.py against the existing R63 object and SDK link command, then use the same ELF-to-image, merge and ESP-EMU procedure as R63. Never flash this image.

The full application compile score is unchanged at 354/421 (84.09%): 36 last-attempt failures and 31 missing local Lua sources. The 47 tracked module registrations remain intact; full engine module lifecycle integration remains 0/47, not 47/47. Constructor and selected method execution are a new separate milestone, not full engine startup. The actual engine_controller.cpp, main.cpp and rusefi.cpp, production/TunerStudio paths, Lua interpreter and native Ethernet console remain outstanding. No physical I/O, main control-loop startup or original production timer-watchdog initialization was attempted. See R64-object-audit.json. No GitHub Actions or hardware flash.
