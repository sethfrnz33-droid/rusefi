// Experimental rusEFI hardware timer port. Bench only; not vehicle firmware.
#include "global.h"
#include "port_microsecond_timer.h"
#include "timer_deadline.h"
#include "scheduler_clock.h"
#include "driver/gptimer.h"
#include "esp_err.h"
#include <cstdlib>
#include <atomic>
#include "esp_attr.h"

namespace {
gptimer_handle_t timer = nullptr;
std::atomic<uint32_t> maxEntryLate{0}, alarmCalls{0};
// Accessed only from the engine core while the scheduler runs.
uint64_t entryCount=0;
bool inAlarm=false;
// ESP-IDF builds with -mdisable-hardware-atomics; do not require lock-free RMW.
// The ISR is the sole writer during each measurement; task resets occur between tests.

// The production scheduler callback graph is not yet verified IRAM-safe.
// Do not enable cache-disabled callback execution with this implementation.
bool IRAM_ATTR on_alarm(gptimer_handle_t, const gptimer_alarm_event_data_t* edata, void*) {
    // ESP-IDF snapshots the hardware count inside the driver ISR, before our callback.
    const auto delta=edata->count_value>=edata->alarm_value?edata->count_value-edata->alarm_value:0;
    if(delta>maxEntryLate.load(std::memory_order_relaxed))maxEntryLate.store(static_cast<uint32_t>(delta),std::memory_order_relaxed);
    alarmCalls.store(alarmCalls.load(std::memory_order_relaxed)+1,std::memory_order_relaxed);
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
    // Restore the R12 driver-selected priority for comparison.
    config.intr_priority = 0;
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
    alarm.alarm_count = rusefi_esp32s3::alarm_count(read_count(), static_cast<uint32_t>(setTimeNt));
    alarm.flags.auto_reload_on_alarm = false;
    ESP_ERROR_CHECK(gptimer_set_alarm_action(timer, &alarm));
}

// Bench-only ISR diagnostics; reset between tests when the queue is empty.
void resetBenchAlarmStats(){maxEntryLate.store(0,std::memory_order_relaxed);alarmCalls.store(0,std::memory_order_relaxed);}
uint32_t benchAlarmEntryLateTicks(){return maxEntryLate.load(std::memory_order_relaxed);}
uint32_t benchAlarmCount(){return alarmCalls.load(std::memory_order_relaxed);}

// UINT32_MAX denotes an action executed outside the alarm callback.
uint32_t benchDispatchTicks(efitick_t now){return inAlarm && uint64_t(now)>=entryCount ? uint32_t(uint64_t(now)-entryCount) : UINT32_MAX;}
