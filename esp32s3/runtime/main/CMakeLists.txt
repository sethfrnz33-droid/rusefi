set(F "${CMAKE_CURRENT_LIST_DIR}/../../../firmware")
set(S "${F}/controllers/sensors")
idf_component_register(SRCS "runtime.cpp" "sensor_checks.cpp" "${F}/libfirmware/util/src/crc.cpp"
    "${S}/core/sensor.cpp" "${S}/core/functional_sensor_base.cpp" "${S}/core/functional_sensor_impl.cpp" "${S}/core/functional_sensor.cpp"
    "${S}/auto_generated_sensor.cpp" "${S}/redundant_sensor.cpp" "${S}/redundant_ford_tps.cpp"
    "${S}/converters/linear_func.cpp" "${S}/converters/resistance_func.cpp" "${S}/converters/identity_func.cpp" "${S}/converters/thermistor_func.cpp"
    INCLUDE_DIRS "." "${F}/controllers" "${F}/controllers/algo" "${F}/controllers/core" "${F}/controllers/generated" "${F}/controllers/math" "${F}/util" "${F}/libfirmware/util/include" "${S}" "${S}/core" "${S}/converters"
    REQUIRES esp_timer freertos nvs_flash)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_20)
target_compile_definitions(${COMPONENT_LIB} PRIVATE META_GENERATED_H_OVERRIDE="rusefi_generated_proteus_f7.h" META_ENGINE_GENERATED_H_OVERRIDE="engine_configuration_generated_structures_proteus_f7.h" EFI_PROD_CODE=0 EFI_UNIT_TEST=0 EFI_SIMULATOR=0 EFI_TUNER_STUDIO=0)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2)

# Board-specific page-4 ABI fixture must precede the shared generated directory.
target_include_directories(${COMPONENT_LIB} BEFORE PRIVATE "${CMAKE_CURRENT_LIST_DIR}/generated_proteus_f7")

# Standalone original module lifecycle smoke test (not full Engine integration).
target_sources(${COMPONENT_LIB} PRIVATE "module_checks.cpp" "${F}/controllers/modules/example_module/example_module.cpp")
target_include_directories(${COMPONENT_LIB} PRIVATE "${F}/controllers/modules/example_module" "${F}/live_data_generated")

include("${CMAKE_CURRENT_LIST_DIR}/../all_modules.cmake")
