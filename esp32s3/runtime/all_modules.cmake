# Complete upstream controller compile target. Deliberately separate from the
# runnable foundation: never link incomplete modules into a flashable image.
# Configure with -D RUSEFI_ALL_MODULES=ON; build target rusefi_all_modules.
if(NOT RUSEFI_ALL_MODULES AND NOT RUSEFI_FULL_ENGINE_SOURCE_SET)
    return()
endif()
set(pinned_sources "${CMAKE_CURRENT_LIST_DIR}/../offline-lab/pinned-sources")
# Prefer a normal initialized submodule. For offline snapshots, use the exact
# upstream application files recorded in the pinned-source manifest.
set(lua_source_dir "${F}/ext/lua")
if(NOT EXISTS "${lua_source_dir}/lua.h")
    set(lua_source_dir "${pinned_sources}/lua")
endif()
if(RUSEFI_FULL_ENGINE_SOURCE_SET)
    # One integration source set, including the original Engine owner, startup,
    # all selected feature modules, console, Lua interpreter, and native drivers.
    # Missing sources are a hard failure, not an excuse to shrink the build.
    set(module_target rusefi_full_engine_objects)
    file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/full-engine-sources.txt" full_source_paths)
    set(ALL_CONTROLLER_SOURCES)
    set(missing_sources)
    foreach(source IN LISTS full_source_paths)
        set(resolved_source "${F}/${source}")
        if(source MATCHES "^ext/lua/(.+)$")
            set(resolved_source "${lua_source_dir}/${CMAKE_MATCH_1}")
        endif()
        list(APPEND ALL_CONTROLLER_SOURCES "${resolved_source}")
        if(NOT EXISTS "${resolved_source}")
            list(APPEND missing_sources "${source}")
        endif()
    endforeach()
    if(missing_sources)
        list(LENGTH missing_sources missing_count)
        list(JOIN missing_sources "\n  " missing_display)
        message(FATAL_ERROR "Full engine source set missing ${missing_count} required inputs:\n  ${missing_display}\nRestore the pinned submodules; do not exclude these files.")
    endif()
else()
    set(module_target rusefi_all_modules)
    file(GLOB_RECURSE ALL_CONTROLLER_SOURCES CONFIGURE_DEPENDS
        "${F}/controllers/*.cpp" "${F}/controllers/*.cc" "${F}/controllers/*.c")
endif()
list(SORT ALL_CONTROLLER_SOURCES)
add_library(${module_target} OBJECT EXCLUDE_FROM_ALL ${ALL_CONTROLLER_SOURCES})
get_target_property(FOUNDATION_INCLUDES ${COMPONENT_LIB} INCLUDE_DIRECTORIES)
get_target_property(FOUNDATION_DEFINES ${COMPONENT_LIB} COMPILE_DEFINITIONS)
get_target_property(FOUNDATION_OPTIONS ${COMPONENT_LIB} COMPILE_OPTIONS)
target_include_directories(${module_target} PRIVATE ${FOUNDATION_INCLUDES})
option(RUSEFI_NATIVE_TS_AUDIT "Enable original TunerStudio protocol in the offline full-engine target" OFF)
if(RUSEFI_NATIVE_TS_AUDIT)
    if(NOT RUSEFI_FULL_ENGINE_SOURCE_SET)
        message(FATAL_ERROR "Native TS audit requires the full engine source set")
    endif()
    list(REMOVE_ITEM FOUNDATION_DEFINES EFI_TUNER_STUDIO=0)
    list(APPEND FOUNDATION_DEFINES EFI_TUNER_STUDIO=1 RUSEFI_NATIVE_TS_AUDIT=1)
endif()
option(RUSEFI_NATIVE_STORAGE_AUDIT "Enable native storage in the offline full-engine source gate" OFF)
if(RUSEFI_NATIVE_STORAGE_AUDIT)
    if(NOT RUSEFI_FULL_ENGINE_SOURCE_SET OR NOT RUSEFI_NATIVE_TS_AUDIT)
        message(FATAL_ERROR "Native storage audit requires full engine and native TS audit")
    endif()
    list(APPEND FOUNDATION_DEFINES RUSEFI_NATIVE_STORAGE_AUDIT=1)
endif()
option(RUSEFI_NATIVE_MAP_AUDIT "Enable original MAP averaging in the offline native engine" OFF)
if(RUSEFI_NATIVE_MAP_AUDIT)
    if(NOT RUSEFI_NATIVE_STORAGE_AUDIT OR NOT RUSEFI_NATIVE_TS_AUDIT OR NOT RUSEFI_FULL_ENGINE_SOURCE_SET)
        message(FATAL_ERROR "Native MAP audit requires full engine, storage and TS audit")
    endif()
    list(APPEND FOUNDATION_DEFINES EFI_MAP_AVERAGING=1 MODULE_MAP_AVERAGING=1 RUSEFI_NATIVE_MAP_AUDIT=1)
endif()
option(RUSEFI_NATIVE_SENT_SENSOR_AUDIT "Enable offline SENT sensor consumer bridge" OFF)
if(RUSEFI_NATIVE_SENT_SENSOR_AUDIT)
    if(NOT RUSEFI_NATIVE_STORAGE_AUDIT OR NOT RUSEFI_FULL_ENGINE_SOURCE_SET)
        message(FATAL_ERROR "Native SENT sensor audit requires full engine and storage audit")
    endif()
    list(APPEND FOUNDATION_DEFINES RUSEFI_NATIVE_SENT_SENSOR_AUDIT=1)
endif()
target_compile_definitions(${module_target} PRIVATE ${FOUNDATION_DEFINES})
target_compile_options(${module_target} PRIVATE ${FOUNDATION_OPTIONS})
target_compile_features(${module_target} PRIVATE cxx_std_20)
target_link_libraries(${module_target} PRIVATE idf::freertos idf::esp_timer idf::nvs_flash idf::esp_wifi idf::lwip idf::esp_driver_gpio idf::esp_driver_gptimer idf::driver idf::fatfs)
# Include original header directories, not alternate-board HAL implementations.
foreach(subdir controllers util hw_layer init console ext_algo development libfirmware/util/include config/engines config)
    file(GLOB_RECURSE headers CONFIGURE_DEPENDS "${F}/${subdir}/*.h" "${F}/${subdir}/*.hpp")
    foreach(header IN LISTS headers)
        get_filename_component(dir "${header}" DIRECTORY)
        if(NOT dir MATCHES "/(ports|boards)/")
            list(APPEND extra_includes "${dir}")
        endif()
    endforeach()
endforeach()
list(REMOVE_DUPLICATES extra_includes)
target_include_directories(${module_target} PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${CMAKE_CURRENT_LIST_DIR}/pinned_headers" ${extra_includes}
    "${F}/libfirmware/can" "${F}/config/boards" "${F}/hw_layer/ports"
    "${lua_source_dir}" "${F}/controllers/lua/luaaa" "${F}/ext/magic_enum/include/magic_enum"
    "${pinned_sources}/luaaa" "${pinned_sources}/magic_enum/include/magic_enum" "${F}/hw_layer/ports/esp32s3" "${F}/live_data_generated")
target_include_directories(${module_target} BEFORE PRIVATE "${CMAKE_CURRENT_LIST_DIR}/main/generated_proteus_f7")
target_compile_options(${module_target} PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:-include${CMAKE_CURRENT_LIST_DIR}/engine_compile_pch.h>" -fmax-errors=8)
# Enable optional registered modules together rather than omit blocked modules.
# Runtime PROD/TS flags remain off; this is explicitly an object-only gate.
target_compile_definitions(${module_target} PRIVATE
    RUSEFI_ALL_MODULE_COMPILE_ONLY=1 RUSEFI_ESP32S3_NATIVE_CAN_QUEUE=1 EFI_TOOTH_LOGGER_STATICBUFFER_COUNT=4 ENABLE_PERF_TRACE=1
    MODULE_FAN_CONTROL=1 MODULE_FUEL_PUMP=1
    EFI_ENGINE_CONTROL=1 EFI_SHAFT_POSITION_INPUT=1 EFI_SIGNAL_EXECUTOR_ONE_TIMER=1
    EFI_IDLE_CONTROL=1 EFI_HPFP=1 EFI_ALTERNATOR_CONTROL=1 EFI_HD_ACR=1
    EFI_VVT_PID=1 EFI_BOOST_CONTROL=1 EFI_LAUNCH_CONTROL=1 EFI_LTFT_CONTROL=1
    EFI_MISFIRE_DETECTION=1 EFI_ETHERNET=1 MODULE_VVL_CONTROLLER=1
    MODULE_CHECK_ENGINE_LIGHT=1 MODULE_MIL=1 MODULE_DTC_MANAGER=1
    EFI_LUA=1 EFI_CAN_SUPPORT=1 EFI_TCU=1 EFI_ELECTRONIC_THROTTLE_BODY=1
    EFI_ANTILAG_SYSTEM=1 EFI_AUX_VALVES=1 ROTATIONAL_IDLE_CONTROLLER=1 EFI_FILE_LOGGING=1)
list(LENGTH ALL_CONTROLLER_SOURCES source_count)
message(STATUS "${module_target}: ${source_count} required sources; object audit only")

# Exercise the actual ISO-TP CAN implementation, not its empty guarded object.
# This is still an object-only gate, not a physical CAN driver.
set_property(SOURCE "${F}/controllers/can/isotp/isotp.cpp" APPEND PROPERTY COMPILE_DEFINITIONS HAL_USE_CAN=1)

if(RUSEFI_FULL_ENGINE_SOURCE_SET)
    # The normal Make build generates a small, independently rebuilt signature
    # header. Offline audit snapshots only contain the matching generated meta
    # header, so extract its exact two definitions rather than inventing an ID.
    # This is the Proteus F7 ABI fixture, not a production ESP32-S3 signature.
    set(audit_meta "${F}/controllers/generated/rusefi_generated_proteus_f7.h")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${audit_meta}")
    file(STRINGS "${audit_meta}" audit_signature_hash REGEX "^#define SIGNATURE_HASH [0-9]+$")
    file(STRINGS "${audit_meta}" audit_ts_signature REGEX "^#define TS_SIGNATURE \"[^\"]+\"$")
    list(LENGTH audit_signature_hash audit_hash_count)
    list(LENGTH audit_ts_signature audit_signature_count)
    if(NOT audit_hash_count EQUAL 1 OR NOT audit_signature_count EQUAL 1)
        message(FATAL_ERROR "Missing or ambiguous generated ABI fixture signature")
    endif()
    string(REGEX REPLACE "^#define SIGNATURE_HASH " "" audit_hash "${audit_signature_hash}")
    if(NOT audit_ts_signature MATCHES "[.]proteus_f7[.]${audit_hash}\"$")
        message(FATAL_ERROR "Generated ABI fixture signature/hash mismatch")
    endif()
    set(audit_signature_header "${CMAKE_CURRENT_BINARY_DIR}/signature_proteus_f7.h")
    file(CONFIGURE OUTPUT "${audit_signature_header}" CONTENT
        "#pragma once\n@audit_signature_hash@\n@audit_ts_signature@\n" @ONLY)
    set_property(SOURCE "${F}/console/binary/signature.cpp" APPEND PROPERTY COMPILE_DEFINITIONS
        "SIGNATURE_H_OVERRIDE=\"${audit_signature_header}\"" SHORT_BOARD_NAME=proteus_f7)
    # Native class layout requires rebuilding every application object together.
    # These platform implementations are additional to the fixed 421-input
    # upstream application manifest, never replacements for missing sources.
    target_compile_definitions(${module_target} PRIVATE RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME=1)
    target_sources(${module_target} PRIVATE
        "${F}/hw_layer/ports/esp32s3/native_thread_runtime.cpp"
        "${F}/hw_layer/ports/esp32s3/native_scheduler_bridge.cpp"
        "${F}/hw_layer/ports/esp32s3/native_virtual_timer.cpp"
        "${F}/hw_layer/ports/esp32s3/native_ts_activity.cpp"
        "${F}/hw_layer/ports/esp32s3/native_can_twai.cpp"
        "${F}/hw_layer/ports/esp32s3/native_engine_watchdog.cpp")
    if(RUSEFI_NATIVE_TS_AUDIT)
        target_sources(${module_target} PRIVATE "${F}/hw_layer/ports/esp32s3/native_ts_socket.cpp")
        # Use the IDF lwIP configuration instead of the legacy ChibiOS console header.
        set_property(SOURCE "${F}/hw_layer/ports/esp32s3/native_ts_socket.cpp" APPEND PROPERTY INCLUDE_DIRECTORIES "$ENV{IDF_PATH}/components/lwip/port/include")
        target_link_libraries(${module_target} PRIVATE idf::esp_netif idf::esp_event)
    endif()
    target_include_directories(${module_target} PRIVATE
        "${F}/libfirmware/pt2001/include" "${F}/libfirmware/pt2001/project/rusefi/sample_code"
        "${F}/libfirmware/sent/include")
    add_custom_target(rusefi_full_engine_relocatable
        COMMAND "${CMAKE_LINKER}" -r -o "${CMAKE_BINARY_DIR}/full-engine-relocatable.o" "$<TARGET_OBJECTS:${module_target}>"
        DEPENDS ${module_target}
        COMMAND_EXPAND_LISTS VERBATIM)
endif()
