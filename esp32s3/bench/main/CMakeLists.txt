set(ROOT "${CMAKE_CURRENT_LIST_DIR}/../../..")
set(PORT "${ROOT}/firmware/hw_layer/ports/esp32s3")
set(TIMER "${ROOT}/firmware/controllers/system/timer")
set(MICRO "${ROOT}/firmware/hw_layer/microsecond_timer")
set(SUPPORT "${ROOT}/esp32s3/support")
idf_component_register(SRCS "main.cpp" "bench_wifi.cpp" "trigger_input_checks.cpp" "${PORT}/trigger_input_s3.cpp" "tle8888_protocol_checks.cpp" "${PORT}/tle8888_s3_spi.cpp" "${SUPPORT}/scheduler_runtime.cpp"
    "${PORT}/microsecond_timer_esp32s3.cpp" "${TIMER}/event_queue.cpp" "${TIMER}/single_timer_executor.cpp"
    INCLUDE_DIRS "${ROOT}/firmware/libfirmware/util/include" "${SUPPORT}" "${PORT}" "${TIMER}" "${MICRO}" "${ROOT}/firmware/ext_algo" "${ROOT}/firmware/controllers/algo"
    LDFRAGMENTS "scheduler_iram.lf"
    REQUIRES esp_hw_support esp_driver_gptimer esp_driver_spi esp_driver_gpio freertos heap engine_math_bench esp_wifi esp_event esp_netif lwip esp_timer nvs_flash)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_20)

target_compile_definitions(${COMPONENT_LIB} PRIVATE RUSEFI_WITH_DECODER_BENCH)

# Keep the same SDK config for comparison; optimize the application scheduler translation units.
target_compile_options(${COMPONENT_LIB} PRIVATE -O2)
