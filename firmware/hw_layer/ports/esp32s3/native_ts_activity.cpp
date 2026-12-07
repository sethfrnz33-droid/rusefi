#include "native_ts_activity.h"
#if !defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME) || !defined(RUSEFI_ALL_MODULE_COMPILE_ONLY)
#error "Native TS activity clock requires the experimental engine audit"
#endif
#include "timer_deadline.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include <cstdlib>

namespace {
// Match the original Timer's UINT32_MAX native-tick elapsed-time saturation.
static_assert(rusefi_esp32s3::tick_hz % 1000000 == 0);
constexpr uint32_t maxElapsedUs = UINT32_MAX / (rusefi_esp32s3::tick_hz / 1000000);
portMUX_TYPE activityLock = portMUX_INITIALIZER_UNLOCKED;
int64_t lastRequestUs = -1; // never received: stale, not recently connected
uint32_t elapsedAt(int64_t now) {
    if (lastRequestUs < 0) return maxElapsedUs;
    if (now < lastRequestUs) std::abort();
    const auto delta = uint64_t(now - lastRequestUs);
    return delta > maxElapsedUs ? maxElapsedUs : static_cast<uint32_t>(delta);
}
uint32_t sample(bool record) {
    if (xPortInIsrContext()) std::abort();
    portENTER_CRITICAL(&activityLock);
    const auto now = esp_timer_get_time();
    const auto elapsed = elapsedAt(now);
    if (record) lastRequestUs = now;
    portEXIT_CRITICAL(&activityLock);
    return elapsed;
}
}
int getSecondsSinceChannelsRequest() { return static_cast<int>(sample(false) / 1000000); }
uint32_t nativeTsRecordChannelsRequest() { return sample(true); }
