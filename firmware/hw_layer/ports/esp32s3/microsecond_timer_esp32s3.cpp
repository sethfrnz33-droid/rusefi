// Experimental rusEFI hardware timer port. Bench only; not vehicle firmware.
#include "global.h"
#include "port_microsecond_timer.h"
#include "timer_deadline.h"
#include "scheduler_clock.h"
#include "driver/gptimer.h"
#include "esp_err.h"
#include <cstdlib>
#include "esp_attr.h"

namespace {
gptimer_handle_t timer = nullptr;
uint32_t maxEntryLate=0, alarmCalls=0;
// Accessed only from the engine core while the scheduler runs.
uint64_t entryCount=0;
bool inAlarm=false;
// Timer statistics are core-1-only: ISR writes, task reads/resets after the queue drains.

// The production scheduler callback graph is not yet verified IRAM-safe.
// Do not enable cache-disabled callback execution with this implementation.
bool IRAM_ATTR on_alarm(gptimer_handle_t, const gptimer_alarm_event_data_t* edata, void*) {
    // ESP-IDF snapshots the hardware count inside the driver ISR, before our callback.
    const auto delta=edata->count_value>=edata->alarm_value?edata->count_value-edata->alarm_value:0;
    if(delta>maxEntryLate)maxEntryLate=static_cast<uint32_t>(delta);
    ++alarmCalls;
    entryCount=edata->count_value;
    inAlarm=true;
    portMicrosecondTimerCallback();
    inAlarm=false;
    return false;
}

uint64_t read_count() {
    uint64_t count = 0;
    if (!timer) std::abort();
    ESP_ERROR_CHECK(gptimer_get_raw_count(timer, &count));
    return count;
}
}

void portInitMicrosecondTimer() {
    if (timer) return;
    gptimer_config_t config{};
    config.clk_src = GPTIMER_CLK_SRC_DEFAULT;
    config.direction = GPTIMER_COUNT_UP;
    // R18: isolate interrupt priority now that the scheduler lives in IRAM.
    // Keep the R17 early wake and all actual event deadlines unchanged.
    config.intr_priority = 3;
    config.resolution_hz = rusefi_esp32s3::tick_hz;
    ESP_ERROR_CHECK(gptimer_new_timer(&config, &timer));
    uint32_t actual = 0;
    ESP_ERROR_CHECK(gptimer_get_resolution(timer, &actual));
    if (actual != rusefi_esp32s3::tick_hz) std::abort();
    gptimer_event_callbacks_t callbacks{};
    callbacks.on_alarm = on_alarm;
    ESP_ERROR_CHECK(gptimer_register_event_callbacks(timer, &callbacks, nullptr));
    ESP_ERROR_CHECK(gptimer_enable(timer));
    ESP_ERROR_CHECK(gptimer_set_raw_count(timer, 0));
    ESP_ERROR_CHECK(gptimer_start(timer));
}

uint64_t esp32s3SchedulerTicks() {
    return read_count();
}

uint32_t getTimeNowLowerNt() {
    return static_cast<uint32_t>(read_count());
}

void portSetHardwareSchedulerTimer(efitick_t nowNt, efitick_t setTimeNt) {
    (void)nowNt;
    gptimer_alarm_config_t alarm{};
    // Wake the executor 6 us before its deadline to cover dispatch overhead.
    // The upstream queue still checks the unmodified absolute event time and
    // spins only within its existing 8 us near-event window. No early output.
    constexpr uint32_t wakeAdvanceTicks=24;
    alarm.alarm_count = rusefi_esp32s3::alarm_count(read_count(), static_cast<uint32_t>(setTimeNt)-wakeAdvanceTicks);
    alarm.flags.auto_reload_on_alarm = false;
    ESP_ERROR_CHECK(gptimer_set_alarm_action(timer, &alarm));
}

// Bench-only ISR diagnostics; reset between tests when the queue is empty.
void resetBenchAlarmStats(){maxEntryLate=0;alarmCalls=0;}
uint32_t benchAlarmEntryLateTicks(){return maxEntryLate;}
uint32_t benchAlarmCount(){return alarmCalls;}

// UINT32_MAX denotes an action executed outside the alarm callback.
uint32_t benchDispatchTicks(efitick_t now){return inAlarm && uint64_t(now)>=entryCount ? uint32_t(uint64_t(now)-entryCount) : UINT32_MAX;}
