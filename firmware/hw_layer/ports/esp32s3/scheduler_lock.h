#pragma once
// Scheduler-only compatibility with the upstream RAII locking interface.
// Not a full replacement for ChibiOS. Callers must not block under this lock.
#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
namespace rusefi_esp32s3 {
inline portMUX_TYPE scheduler_mux = portMUX_INITIALIZER_UNLOCKED;
inline unsigned lock_depth[2] = {}; // ESP32-S3 has two cores
inline void lock() {
    if (xPortInIsrContext()) portENTER_CRITICAL_ISR(&scheduler_mux);
    else portENTER_CRITICAL(&scheduler_mux);
    ++lock_depth[xPortGetCoreID()];
}
inline void unlock() {
    --lock_depth[xPortGetCoreID()];
    if (xPortInIsrContext()) portEXIT_CRITICAL_ISR(&scheduler_mux);
    else portEXIT_CRITICAL(&scheduler_mux);
}
inline bool locked() { return lock_depth[xPortGetCoreID()] != 0; }
}
#else
#include <mutex>
namespace rusefi_esp32s3 {
inline std::recursive_mutex scheduler_mux;
inline thread_local unsigned lock_depth = 0;
inline void lock() { scheduler_mux.lock(); ++lock_depth; }
inline void unlock() { --lock_depth; scheduler_mux.unlock(); }
inline bool locked() { return lock_depth != 0; }
}
#endif
namespace chibios_rt {
class CriticalSectionLocker final {
public:
    CriticalSectionLocker() { rusefi_esp32s3::lock(); }
    ~CriticalSectionLocker() { rusefi_esp32s3::unlock(); }
    CriticalSectionLocker(const CriticalSectionLocker&) = delete;
    CriticalSectionLocker& operator=(const CriticalSectionLocker&) = delete;
};
}
