# Complete upstream controller compile target. Deliberately separate from the
# runnable foundation: never link incomplete modules into a flashable image.
# Configure with -D RUSEFI_ALL_MODULES=ON; build target rusefi_all_modules.
if(NOT RUSEFI_ALL_MODULES)
    return()
endif()
file(GLOB_RECURSE ALL_CONTROLLER_SOURCES CONFIGURE_DEPENDS
    "${F}/controllers/*.cpp" "${F}/controllers/*.cc" "${F}/controllers/*.c")
list(SORT ALL_CONTROLLER_SOURCES)
add_library(rusefi_all_modules OBJECT EXCLUDE_FROM_ALL ${ALL_CONTROLLER_SOURCES})
get_target_property(FOUNDATION_INCLUDES ${COMPONENT_LIB} INCLUDE_DIRECTORIES)
get_target_property(FOUNDATION_DEFINES ${COMPONENT_LIB} COMPILE_DEFINITIONS)
get_target_property(FOUNDATION_OPTIONS ${COMPONENT_LIB} COMPILE_OPTIONS)
target_include_directories(rusefi_all_modules PRIVATE ${FOUNDATION_INCLUDES})
target_compile_definitions(rusefi_all_modules PRIVATE ${FOUNDATION_DEFINES})
target_compile_options(rusefi_all_modules PRIVATE ${FOUNDATION_OPTIONS})
target_compile_features(rusefi_all_modules PRIVATE cxx_std_20)
target_link_libraries(rusefi_all_modules PRIVATE idf::freertos idf::esp_timer idf::nvs_flash idf::esp_wifi idf::lwip idf::esp_driver_gpio idf::esp_driver_gptimer idf::driver idf::fatfs)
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
target_include_directories(rusefi_all_modules PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${CMAKE_CURRENT_LIST_DIR}/pinned_headers" ${extra_includes}
    "${F}/libfirmware/can" "${F}/config/boards"
    "${F}/ext/lua" "${F}/controllers/lua/luaaa" "${F}/ext/magic_enum/include/magic_enum" "${F}/hw_layer/ports/esp32s3" "${F}/live_data_generated")
target_include_directories(rusefi_all_modules BEFORE PRIVATE "${CMAKE_CURRENT_LIST_DIR}/main/generated_proteus_f7")
target_compile_options(rusefi_all_modules PRIVATE -include "${CMAKE_CURRENT_LIST_DIR}/engine_compile_pch.h" -fmax-errors=8)
# Enable optional registered modules together rather than omit blocked modules.
# Runtime PROD/TS flags remain off; this is explicitly an object-only gate.
target_compile_definitions(rusefi_all_modules PRIVATE
    RUSEFI_ALL_MODULE_COMPILE_ONLY=1 RUSEFI_ESP32S3_NATIVE_CAN_QUEUE=1 EFI_TOOTH_LOGGER_STATICBUFFER_COUNT=4
    EFI_ENGINE_CONTROL=1 EFI_SHAFT_POSITION_INPUT=1 EFI_SIGNAL_EXECUTOR_ONE_TIMER=1
    EFI_IDLE_CONTROL=1 EFI_HPFP=1 EFI_ALTERNATOR_CONTROL=1 EFI_HD_ACR=1
    EFI_VVT_PID=1 EFI_BOOST_CONTROL=1 EFI_LAUNCH_CONTROL=1 EFI_LTFT_CONTROL=1
    EFI_MISFIRE_DETECTION=1 EFI_ETHERNET=1 MODULE_VVL_CONTROLLER=1
    MODULE_CHECK_ENGINE_LIGHT=1 MODULE_MIL=1 MODULE_DTC_MANAGER=1
    EFI_LUA=1 EFI_CAN_SUPPORT=1 EFI_TCU=1 EFI_ELECTRONIC_THROTTLE_BODY=1
    EFI_ANTILAG_SYSTEM=1 EFI_AUX_VALVES=1 ROTATIONAL_IDLE_CONTROLLER=1 EFI_FILE_LOGGING=1)
list(LENGTH ALL_CONTROLLER_SOURCES source_count)
message(STATUS "All-module compile target: ${source_count} upstream controller sources; no exclusions; no firmware linkage")

# Exercise the actual ISO-TP CAN implementation, not its empty guarded object.
# This is still an object-only gate, not a physical CAN driver.
set_property(SOURCE "${F}/controllers/can/isotp/isotp.cpp" APPEND PROPERTY COMPILE_DEFINITIONS HAL_USE_CAN=1)
