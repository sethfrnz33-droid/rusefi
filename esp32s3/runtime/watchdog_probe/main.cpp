#include <cstdlib>
#include "esp_timer.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
void setWatchdogResetPeriod(int);
void startWatchdog(int);
void tryResetWatchdog();
#ifndef PROBE_EXPIRE
#define PROBE_EXPIRE 0
#endif
static void check(bool v) { if (!v) std::abort(); }
static void run(void*) {
    setWatchdogResetPeriod(100);
    startWatchdog(500);
    auto start = esp_timer_get_time();
    for (int i=0; i<48; ++i) {
        vTaskDelay(pdMS_TO_TICKS(50));
        tryResetWatchdog();
    }
    check(esp_timer_get_time()-start >= 2350000);
    // Exercise the original extended flash timeout then return to 500ms.
    startWatchdog(5000);
    vTaskDelay(pdMS_TO_TICKS(800));
    tryResetWatchdog();
    startWatchdog(500);
    check(esp_task_wdt_status(xTaskGetIdleTaskHandleForCore(0))==ESP_OK);
    check(esp_task_wdt_status(xTaskGetIdleTaskHandleForCore(1))==ESP_OK);
    if (PROBE_EXPIRE) {
        if (PROBE_EXPIRE == 1) {
            ESP_LOGI("wd-probe", "EXPIRY INJECTION | no feed for 700ms");
            vTaskDelay(pdMS_TO_TICKS(700));
        } else {
            setWatchdogResetPeriod(1000);
            ESP_LOGI("wd-probe", "EXPIRY INJECTION | rate limit exceeds deadline");
            for (int i=0; i<14; ++i) { vTaskDelay(pdMS_TO_TICKS(50)); tryResetWatchdog(); }
        }
        ESP_LOGE("wd-probe", "ERROR: expiry was not detected");
        std::abort();
    }
    ESP_LOGI("wd-probe", "WATCHDOG PROBE PASS | service_calls=49 | original SDK idle watchdogs retained");
    for (;;) { vTaskDelay(pdMS_TO_TICKS(50)); tryResetWatchdog(); }
}
extern "C" void app_main() {
    check(xTaskCreatePinnedToCore(run, "wd_engine", 4096, nullptr, 5, nullptr, 1)==pdPASS);
}
