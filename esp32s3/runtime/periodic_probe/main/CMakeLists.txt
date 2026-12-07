idf_component_register(SRCS "main.cpp" INCLUDE_DIRS "." REQUIRES esp_timer freertos)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)
