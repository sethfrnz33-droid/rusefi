// Native integration gate only. Original timer startup/watchdog validation and
// physical board initialization must be completed before production use.
#if !defined(RUSEFI_ALL_MODULE_COMPILE_ONLY) || !defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
#error "Incomplete native integration scheduler bridge is not production firmware"
#endif
#include "pch.h"
#include "microsecond_timer.h"
#include "port_microsecond_timer.h"
#include "scheduler_clock.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstdlib>

// Native SDK mode representation, not a GPIO configuration operation.
extern const iomode_t PAL_MODE_OUTPUT_PUSHPULL = static_cast<iomode_t>(GPIO_MODE_OUTPUT);
void globalTimerCallback();
void portMicrosecondTimerCallback() { globalTimerCallback(); }
void setHardwareSchedulerTimer(efitick_t nowNt, efitick_t setTimeNt) {
    if (!esp32s3SchedulerClockReady() || xPortGetCoreID() != 1) std::abort();
    if (hasFirmwareError()) return;
    // Preserve the upstream minimum delay and upper bound. No unvalidated
    // deadline is forwarded to the existing GPTimer port.
    if (nowNt < 0 || setTimeNt < 0 || nowNt > INT64_MAX-US2NT(2)) std::abort();
    if (setTimeNt < nowNt + US2NT(2)) setTimeNt = nowNt + US2NT(2);
    if (setTimeNt-nowNt >= TOO_FAR_INTO_FUTURE_NT) {
        firmwareError(ObdCode::CUSTOM_ERR_TIMER_OVERFLOW, "native scheduler deadline too far");
        return;
    }
    portSetHardwareSchedulerTimer(nowNt,setTimeNt);
}
