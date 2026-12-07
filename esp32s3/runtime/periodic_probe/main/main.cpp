#include "periodic_deadline.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstdlib>
#include <inttypes.h>
using rusefi::esp32s3::PeriodicDeadline;
static void require(bool ok) { if (!ok) std::abort(); }
static void wake(void* task) { xTaskNotifyGive(static_cast<TaskHandle_t>(task)); }
extern "C" void app_main() {
    PeriodicDeadline zero(0); require(!zero.start(0));
    PeriodicDeadline limit(1000); require(!limit.start(INT64_MAX-999));
    PeriodicDeadline model(1000); require(model.start(0));
    require(!model.advance(999)); require(model.advance(1000)); require(model.next()==2000);
    require(model.advance(4500)); require(model.next()==5000 && model.skipped()==2);
    PeriodicDeadline deadline(1000); require(deadline.start(esp_timer_get_time()));
    esp_timer_handle_t timer = nullptr;
    esp_timer_create_args_t args{}; args.callback = wake; args.arg = xTaskGetCurrentTaskHandle();
    args.dispatch_method = ESP_TIMER_TASK; args.name = "periodic_probe";
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    int64_t maxLate=0, first=0, last=0; unsigned early=0;
    for (unsigned i=0; i<2000; ++i) {
        const auto target=deadline.next();
        for (;;) {
            auto now=esp_timer_get_time();
            if (now>=target) break;
            ESP_ERROR_CHECK(esp_timer_start_once(timer, target-now));
            require(ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000))!=0);
            if(esp_timer_get_time()<target) ++early;
        }
        auto now=esp_timer_get_time();
        if (i == 0) { first = now; }
        last = now;
        auto late=now-target; if(late>maxLate)maxLate=late;
        // Intentional multi-period overrun in this no-I/O test only.
        if(i==1000) vTaskDelay(pdMS_TO_TICKS(40));
        require(deadline.advance(esp_timer_get_time()));
    }
    ESP_ERROR_CHECK(esp_timer_delete(timer));
    require(deadline.skipped()>=20);
    require(last-first>=1999000);
    ESP_LOGI("periodic","PERIODIC PASS | tick_hz=%d | callbacks=2000 | skipped=%" PRIu64 " | max_late_us=%" PRId64 " | early_wakes=%u | elapsed_us=%" PRId64,configTICK_RATE_HZ,deadline.skipped(),maxLate,early,last-first);
}
