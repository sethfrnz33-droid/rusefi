// Experimental rusEFI hardware timer port. Bench only; not vehicle firmware.
#include "global.h"
#include "port_microsecond_timer.h"
#include "timer_deadline.h"
#include "scheduler_clock.h"
#include "driver/gptimer.h"
#include "esp_err.h"
#include <cstdlib>
#include "esp_attr.h"
#include "esp_cpu.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_freertos_hooks.h"
#include "esp_log.h"
#include "sdkconfig.h"

namespace {
gptimer_handle_t timer = nullptr;
uint32_t maxEntryLate=0, alarmCalls=0;
// Tick hook and alarm ISR run only on core 1; one aligned 32-bit sample.
// The tick timestamp is observational, not a trace of all interrupt masking.
volatile uint32_t lastTickCycles=0;
volatile bool tickSeen=false;
constexpr uint32_t cyclesPerUs=CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
uint32_t tickSamples[4]{}, lateSamples[4]{}, worstTickAge=UINT32_MAX;
void IRAM_ATTR benchTickHook(){
    lastTickCycles=esp_cpu_get_cycle_count();
    tickSeen=true;
}
// Accessed only from the engine core while the scheduler runs.
uint64_t entryCount=0;
bool inAlarm=false;
// Timer statistics are core-1-only: ISR writes, task reads/resets after the queue drains.

// The production scheduler callback graph is not yet verified IRAM-safe.
// Do not enable cache-disabled callback execution with this implementation.
bool IRAM_ATTR on_alarm(gptimer_handle_t, const gptimer_alarm_event_data_t* edata, void*) {
    // ESP-IDF snapshots the hardware count inside the driver ISR, before our callback.
    const auto delta=edata->count_value>=edata->alarm_value?edata->count_value-edata->alarm_value:0;
    const auto age=tickSeen?uint32_t(esp_cpu_get_cycle_count()-lastTickCycles)/cyclesPerUs:UINT32_MAX;
    const unsigned bin=age<10?0:age<50?1:age<100?2:3;
    ++tickSamples[bin];
    if(delta>40)++lateSamples[bin];
    if(delta>maxEntryLate){maxEntryLate=static_cast<uint32_t>(delta);worstTickAge=age;}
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
    if(xPortGetCoreID()!=1)std::abort();
    ESP_ERROR_CHECK(esp_register_freertos_tick_hook_for_cpu(benchTickHook,1));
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

bool esp32s3SchedulerClockReady() {return timer!=nullptr;}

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
void resetBenchAlarmStats(){maxEntryLate=0;alarmCalls=0;worstTickAge=UINT32_MAX;for(unsigned i=0;i<4;i++){tickSamples[i]=0;lateSamples[i]=0;}}
uint32_t benchAlarmEntryLateTicks(){return maxEntryLate;}
uint32_t benchAlarmCount(){return alarmCalls;}

// UINT32_MAX denotes an action executed outside the alarm callback.
uint32_t benchDispatchTicks(efitick_t now){return inAlarm && uint64_t(now)>=entryCount ? uint32_t(uint64_t(now)-entryCount) : UINT32_MAX;}

// Task-only after the queue is empty. Counts are relative to the last observed
// core-1 tick hook and include all alarms in each age bucket for normalization.
void printBenchTickStats(){
    ESP_LOGI("rusEFI","TICK PROFILE | age us: 0-9 / 10-49 / 50-99 / 100+ | alarms=%u/%u/%u/%u | entry >10us=%u/%u/%u/%u | worst entry tick age=%u us",
        (unsigned)tickSamples[0],(unsigned)tickSamples[1],(unsigned)tickSamples[2],(unsigned)tickSamples[3],
        (unsigned)lateSamples[0],(unsigned)lateSamples[1],(unsigned)lateSamples[2],(unsigned)lateSamples[3],(unsigned)worstTickAge);
}
