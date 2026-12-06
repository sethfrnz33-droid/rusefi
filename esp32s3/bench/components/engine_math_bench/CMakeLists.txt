set(ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../..")
set(F "${ROOT}/firmware")
set(S "${ROOT}/esp32s3/core_support")
# Keep calculation-only headers private: they do not describe a production ECU tune.
idf_component_register(SRCS
    "${F}/controllers/algo/airmass/speed_density_base.cpp"
    "${F}/controllers/math/firing_order.cpp"
    "${F}/util/math/interpolation.cpp"
    "${F}/util/math/efi_pid.cpp"
    "${F}/controllers/hysteresis.cpp"
    # Keep the upstream Timer implementation with its decoder consumers to avoid
    # a backward static-archive dependency on the main component.
    "${F}/libfirmware/util/src/timer.cpp"
    "${S}/runtime.cpp" "${S}/core_checks.cpp"
    PRIV_INCLUDE_DIRS "${F}/libfirmware/util/include" "${S}" "${F}/controllers/algo" "${F}/controllers/algo/airmass"
    "${F}/controllers" "${F}/controllers/generated" "${F}/controllers/core"
    "${F}/util" "${F}/util/math" "${F}/live_data_generated"
    REQUIRES freertos)
target_compile_definitions(${COMPONENT_LIB} PRIVATE META_GENERATED_H_OVERRIDE="rusefi_generated_proteus_f7.h")
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_20)
# Compile original waveform definitions and state sequence logic, not a substitute decoder.
file(GLOB TRIGGER_SHAPES CONFIGURE_DEPENDS "${F}/controllers/trigger/decoders/trigger_*.cpp")
set(TRIGGER_SOURCES ${TRIGGER_SHAPES} "${F}/controllers/core/state_sequence.cpp"
    "${F}/controllers/trigger/trigger_emulator_algo.cpp" "${S}/trigger_checks.cpp")
target_sources(${COMPONENT_LIB} PRIVATE ${TRIGGER_SOURCES})
target_include_directories(${COMPONENT_LIB} PRIVATE "${F}/controllers/trigger/decoders")
set_source_files_properties(${TRIGGER_SOURCES} PROPERTIES COMPILE_DEFINITIONS "RUSEFI_TRIGGER_BENCH;RUSEFI_RPM_BENCH;RUSEFI_DECODER_HOST;RUSEFI_WITH_DECODER_BENCH")

# Original instantaneous RPM computation, driven by synthetic synchronized events only.
set(RPM_SOURCES "${F}/controllers/trigger/instant_rpm_calculator.cpp" "${S}/rpm_checks.cpp")
target_sources(${COMPONENT_LIB} PRIVATE ${RPM_SOURCES})
target_include_directories(${COMPONENT_LIB} PRIVATE "${F}/controllers/trigger")
set_source_files_properties(${RPM_SOURCES} PROPERTIES COMPILE_DEFINITIONS "RUSEFI_TRIGGER_BENCH;RUSEFI_RPM_BENCH;RUSEFI_DECODER_HOST;RUSEFI_WITH_DECODER_BENCH")

# Synthetic runtime decoder checks; not production TriggerCentral or real input capture.
set(DECODER "${ROOT}/esp32s3/decoder_host")
set(DECODER_SOURCES "${F}/controllers/trigger/trigger_decoder.cpp"
    "${F}/controllers/trigger/trigger_simulator.cpp" "${DECODER}/checks.cpp")
target_sources(${COMPONENT_LIB} PRIVATE ${DECODER_SOURCES})
# The isolated bench headers must precede the production ChibiOS headers.
target_include_directories(${COMPONENT_LIB} BEFORE PRIVATE "${DECODER}")
set_source_files_properties(${DECODER_SOURCES} PROPERTIES COMPILE_DEFINITIONS
    "RUSEFI_TRIGGER_BENCH;RUSEFI_RPM_BENCH;RUSEFI_DECODER_HOST;RUSEFI_WITH_DECODER_BENCH")

# Compile the original injector base math, with only the production-dependent subclasses excluded.
set(INJECTOR_SOURCES "${F}/controllers/algo/fuel/injector_model.cpp" "${S}/injector_checks.cpp")
target_sources(${COMPONENT_LIB} PRIVATE ${INJECTOR_SOURCES})
target_include_directories(${COMPONENT_LIB} PRIVATE "${F}/controllers/algo/fuel")
set_source_files_properties(${INJECTOR_SOURCES} PROPERTIES COMPILE_DEFINITIONS "RUSEFI_INJECTOR_MATH_BENCH")

# Original fuel computer base and original dwell methods, with explicit bench fixtures.
set(V8_FUEL "${F}/controllers/algo/fuel/fuel_computer.cpp")
set(V8_DWELL "${F}/controllers/algo/ignition/ignition_state.cpp")
target_sources(${COMPONENT_LIB} PRIVATE "${V8_FUEL}" "${V8_DWELL}" "${S}/v8_math_checks.cpp")
target_include_directories(${COMPONENT_LIB} PRIVATE "${F}/controllers/algo/ignition")
set_source_files_properties("${V8_FUEL}" PROPERTIES COMPILE_DEFINITIONS "RUSEFI_V8_MATH_BENCH")
set_source_files_properties("${V8_DWELL}" PROPERTIES COMPILE_DEFINITIONS "RUSEFI_V8_MATH_BENCH;RUSEFI_V8_DWELL_SOURCE")

# Match the scheduler component's optimization level on the synthetic bench.
# Keep IEEE floating-point behavior and all assertions: no fast-math or NDEBUG.
target_compile_options(${COMPONENT_LIB} PRIVATE -O2)

# Original sensor converter implementations, with bench-only diagnostic adapters.
set(SENSOR_CONVERTERS "${F}/controllers/sensors/converters")
target_sources(${COMPONENT_LIB} PRIVATE
    "${SENSOR_CONVERTERS}/linear_func.cpp"
    "${SENSOR_CONVERTERS}/resistance_func.cpp"
    "${SENSOR_CONVERTERS}/identity_func.cpp"
    "${S}/sensor_converter_checks.cpp")
target_include_directories(${COMPONENT_LIB} PRIVATE "${SENSOR_CONVERTERS}"
    "${F}/controllers/sensors" "${F}/controllers/sensors/core")
set_source_files_properties("${SENSOR_CONVERTERS}/linear_func.cpp" PROPERTIES
    COMPILE_OPTIONS "-include;${S}/pch.h;-include;${F}/util/math/efi_interpolation.h")
