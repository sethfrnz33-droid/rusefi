set(F "${CMAKE_CURRENT_LIST_DIR}/../../../../firmware")
idf_component_register(SRCS "main.cpp"
    "${F}/hw_layer/ports/esp32s3/native_virtual_timer.cpp"
    "${F}/hw_layer/ports/esp32s3/native_ts_activity.cpp"
    "${F}/controllers/system/periodic_task.cpp" "${F}/util/os_util.cpp"
    INCLUDE_DIRS "." "${F}/hw_layer/ports/esp32s3" "${F}/controllers/system"
        "${F}/util" "${F}/development" "${F}/controllers/core"
    REQUIRES freertos esp_timer)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)
target_compile_definitions(${COMPONENT_LIB} PRIVATE EFI_UNIT_TEST=0 ENABLE_PERF_TRACE=0
    RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME=1 RUSEFI_ALL_MODULE_COMPILE_ONLY=1)
