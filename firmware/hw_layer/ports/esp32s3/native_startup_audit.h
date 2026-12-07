#pragma once
// Counters for the no-I/O startup regression only; never a production feature.
#if !defined(RUSEFI_ALL_MODULE_COMPILE_ONLY) || !defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME) || EFI_PROD_CODE || (EFI_TUNER_STUDIO && !defined(RUSEFI_NATIVE_TS_AUDIT))
#error "Offline startup audit only"
#endif
#include <atomic>
#include <cstdint>
namespace rusefi::esp32s3::startup_audit {
inline std::atomic<uint32_t> fast{0}, slow{0}, main{0};
inline std::atomic<bool> configInitialized{false};
}
