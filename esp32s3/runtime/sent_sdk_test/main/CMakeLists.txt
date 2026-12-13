set(F "${CMAKE_CURRENT_LIST_DIR}/../../../../firmware")
idf_component_register(SRCS "main.cpp" "${F}/libfirmware/sent/src/sent_decoder.cpp" INCLUDE_DIRS "${F}/hw_layer/ports/esp32s3" "${F}/libfirmware/sent/include" REQUIRES freertos esp_driver_gptimer esp_timer)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_20)
