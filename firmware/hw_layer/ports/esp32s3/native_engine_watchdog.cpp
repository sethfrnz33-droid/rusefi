// Experimental offline engine watchdog adapter. This is a software deadline
// supervisor plus an SDK watchdog user, not an independent hardware IWDG.
#if !defined(RUSEFI_ALL_MODULE_COMPILE_ONLY) || !defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
#error "Native engine watchdog requires the experimental engine audit"
#endif
#include <cstdint>
#include <cstdlib>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include "esp_task_wdt.h"
#include "esp_log.h"
#include "scheduler_lock.h"

namespace {
StaticSemaphore_t mutexStorage{};
SemaphoreHandle_t const mutex = xSemaphoreCreateMutexStatic(&mutexStorage);
esp_timer_handle_t supervisor = nullptr;
esp_task_wdt_user_handle_t watchdogUser = nullptr;
int64_t lastFeedUs = 0;
int64_t deadlineUs = 0;
int64_t timeoutUs = 0;
int64_t resetPeriodUs = 0;
void requireTask() {
    if (!mutex || xPortInIsrContext() || rusefi_esp32s3::locked()) std::abort();
}
struct Guard {
    Guard() { requireTask(); if (xSemaphoreTake(mutex, portMAX_DELAY) != pdTRUE) std::abort(); }
    ~Guard() { if (xSemaphoreGive(mutex) != pdTRUE) std::abort(); }
};
void checkDeadline(int64_t now) {
    if (supervisor && now >= deadlineUs) {
        ESP_LOGE("engine-wdt", "ENGINE WATCHDOG EXPIRED");
        std::abort();
    }
}
void inspect(void*) {
    Guard guard;
    checkDeadline(esp_timer_get_time());
}
void feed(int64_t now) {
    ESP_ERROR_CHECK(esp_task_wdt_reset_user(watchdogUser));
    lastFeedUs = now;
    deadlineUs = now + timeoutUs;
}
}

void setWatchdogResetPeriod(int resetMs) {
    Guard guard;
    if (resetMs < 0) std::abort();
    checkDeadline(esp_timer_get_time());
    resetPeriodUs = int64_t(resetMs) * 1000;
}
void startWatchdog(int timeoutMs) {
    Guard guard;
    // Original application uses 500, 5000 and 7000 ms. Do not allow
    // zero or arbitrarily long timeouts, nor change the SDK watchdog config.
    if (timeoutMs <= 0 || timeoutMs > 7000) std::abort();
    auto now = esp_timer_get_time();
    checkDeadline(now);
    timeoutUs = int64_t(timeoutMs) * 1000;
    if (!supervisor) {
        ESP_ERROR_CHECK(esp_task_wdt_add_user("rusEFI engine", &watchdogUser));
        esp_timer_create_args_t args{};
        args.callback = inspect;
        args.dispatch_method = ESP_TIMER_TASK;
        args.name = "engine_wdt";
        ESP_ERROR_CHECK(esp_timer_create(&args, &supervisor));
        feed(esp_timer_get_time());
        ESP_ERROR_CHECK(esp_timer_start_periodic(supervisor, 10000));
    } else {
        // The separate SDK user watchdog remains unchanged even when the
        // original flash/MFS code requests a longer software deadline.
        feed(now);
    }
}
void tryResetWatchdog() {
    Guard guard;
    if (!supervisor) std::abort();
    const auto now = esp_timer_get_time();
    checkDeadline(now); // never allow a late feed to conceal an expiry
    if (now - lastFeedUs >= resetPeriodUs) feed(now);
}
