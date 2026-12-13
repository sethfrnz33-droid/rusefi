set(F "${CMAKE_CURRENT_LIST_DIR}/../../../../firmware")
idf_component_register(SRCS "main.cpp" INCLUDE_DIRS "${F}/controllers" "${F}/hw_layer/ports/esp32s3" REQUIRES nvs_flash esp_system)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_20)
