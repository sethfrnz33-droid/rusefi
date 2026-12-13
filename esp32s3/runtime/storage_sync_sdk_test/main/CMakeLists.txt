set(F "${CMAKE_CURRENT_LIST_DIR}/../../../../firmware")
idf_component_register(SRCS "main.cpp" INCLUDE_DIRS "${F}/hw_layer/ports/esp32s3" REQUIRES freertos)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_20)
