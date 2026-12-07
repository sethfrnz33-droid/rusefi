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
namespace {
// The S3 does not support FPU use in interrupt context. The full offline
// startup uses this task-dispatch mode for original callbacks containing
// floating point. Integer-only historical scheduler probes retain their
// existing direct ISR mode. Neither mode is validated for physical outputs.
TaskHandle_t offlineSchedulerTask = nullptr;
void runOfflineScheduler(void*) {
    for (;;) {
        // Coalesce notifications: the original executor drains due events
        // using its absolute deadlines, not the number of alarm notifications.
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (xPortInIsrContext() || xPortGetCoreID() != 1) std::abort();
        globalTimerCallback();
    }
}
}
void enableOfflineSchedulerTaskDispatch() {
    if (offlineSchedulerTask || esp32s3SchedulerClockReady() || xPortInIsrContext() || xPortGetCoreID() != 1) std::abort();
    constexpr UBaseType_t priority = configMAX_PRIORITIES - 1;
    if (xTaskCreatePinnedToCore(runOfflineScheduler, "offline_sched", 8192, nullptr,
                               priority, &offlineSchedulerTask, 1) != pdPASS) std::abort();
}
void portMicrosecondTimerCallback() {
    if (!offlineSchedulerTask) { globalTimerCallback(); return; }
    BaseType_t wake = pdFALSE;
    vTaskNotifyGiveFromISR(offlineSchedulerTask, &wake);
    if (wake == pdTRUE) portYIELD_FROM_ISR();
}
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
