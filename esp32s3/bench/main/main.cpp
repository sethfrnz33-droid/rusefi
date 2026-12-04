#include "pch.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include <atomic>
#include "bench_wifi.h"
#include "../../core_support/injector_checks.h"
#include "esp_timer.h"
#include "../../core_support/core_checks.h"
#include "../../core_support/trigger_checks.h"
#include "../../core_support/rpm_checks.h"
#include "esp_heap_caps.h"
#include "../../decoder_host/decoder_checks.h"
namespace {
std::atomic<unsigned> callbacks{0};
std::atomic<uint32_t> stage{0}, assertionCount{0}, sampleRpm{0};
std::atomic<uint32_t> max_late{0};
std::atomic<bool> early{false};
efitick_t deadlines[3];
std::atomic<uint32_t> injectorChecks{0}, pulseUs{0}, stressCallbacks{0}, stressLate{0};
std::atomic<bool> stressInvalid{false};
efitick_t stressDeadlines[32];
void stressEvent(unsigned index) {
    const auto delta=getTimeNowNt()-stressDeadlines[index];
    const auto prior=stressCallbacks.load(std::memory_order_relaxed);
    if(delta<0 || prior%32!=index) stressInvalid.store(true,std::memory_order_relaxed);
    else if(static_cast<uint64_t>(delta)>stressLate.load(std::memory_order_relaxed)) stressLate.store(static_cast<uint32_t>(delta),std::memory_order_relaxed);
    stressCallbacks.fetch_add(1,std::memory_order_release);
}
void event(unsigned index) {
    const auto delta = getTimeNowNt() - deadlines[index];
    if (delta < 0) early.store(true, std::memory_order_relaxed);
    else if (static_cast<uint64_t>(delta) > max_late.load(std::memory_order_relaxed))
        max_late.store(static_cast<uint32_t>(delta), std::memory_order_relaxed);
    callbacks.fetch_add(1, std::memory_order_release);
}
void bench(void*) {
    ESP_LOGI("rusEFI", "R11 N16R8 bench: synthetic inputs, memory-only output callbacks, no external peripheral drivers");
    ESP_LOGI("rusEFI", "Starting engine math checks");
    stage.store(1);
    const auto mathChecks = runEngineMathBench();
    ESP_LOGI("rusEFI", "%u original engine calculation checks passed", mathChecks);
    injectorChecks.store(runInjectorBench());
    pulseUs.store(injectorBenchPulseUs());
    ESP_LOGI("rusEFI", "%u upstream injector math assertions passed; example pulse %u us", (unsigned)injectorChecks.load(), (unsigned)pulseUs.load());
    stage.store(2);
    ESP_LOGI("rusEFI", "Starting trigger waveform checks");
    ESP_LOGI("rusEFI", "%u original trigger waveform checks passed", runTriggerBench());
    stage.store(3);
    ESP_LOGI("rusEFI", "Starting instantaneous RPM checks");
    ESP_LOGI("rusEFI", "%u original instantaneous RPM checks passed", runRpmBench());
    ESP_LOGI("rusEFI", "Internal heap: %u bytes, PSRAM heap: %u bytes", (unsigned)heap_caps_get_total_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_total_size(MALLOC_CAP_SPIRAM));
    ESP_LOGI("rusEFI", "Starting synthetic runtime decoder checks");
    stage.store(4);
    const auto decoderChecks=runDecoderBench();
    assertionCount.store(decoderChecks);
    sampleRpm.store(decoderBenchLastRpm());
    ESP_LOGI("rusEFI", "%u synthetic runtime decoder + RPM checks passed", decoderChecks);
    ESP_LOGI("rusEFI", "Starting physical GPTimer scheduler checks (no GPIO output)");
    stage.store(5);
    initSingleTimerExecutorHardware();
    auto& scheduler = ___engine.scheduler;
    for (unsigned i = 0; i < 100; ++i) {
        const auto start = getTimeNowNt();
        const auto delay = US2NT(2000 + (i % 3) * 1000);
        for (unsigned j = 0; j < 3; ++j) deadlines[j] = start + delay + US2NT(1000 * j);
        const TimedAction actions[] = {{deadlines[0], action_s::make<event>(0u)},
            {deadlines[1], action_s::make<event>(1u)}, {deadlines[2], action_s::make<event>(2u)}};
        if (!scheduler.scheduleTogether("bench", actions, 3)) std::abort();
        const unsigned expected = (i + 1) * 3;
        const TickType_t began = xTaskGetTickCount();
        while (callbacks.load(std::memory_order_acquire) < expected && xTaskGetTickCount() - began < pdMS_TO_TICKS(1000))
            vTaskDelay(1);
        if (callbacks.load(std::memory_order_acquire) != expected || early.load()) std::abort();
    }
    ESP_LOGI("rusEFI", "300 actual scheduler callbacks; maximum lateness %.2f us", max_late.load() / 4.0);
    ESP_LOGI("rusEFI", "Bench only: no GPIO or engine outputs configured.");
    ESP_LOGI("rusEFI", "Starting V8-equivalent 12000 RPM scheduler bursts: 32 events/10 ms, no pins");
    // 250 isolated four-stroke-equivalent event bursts. Inter-burst gaps are not
    // part of the 3200/s rate, and these are not actual fuel or spark outputs.
    for(unsigned batch=0;batch<250;batch++){
        const auto start=getTimeNowNt()+US2NT(3000);
        TimedAction actions[32]{};
        for(unsigned j=0;j<32;j++){
            stressDeadlines[j]=start+US2NT(j*10000/32);
            actions[j]=TimedAction{stressDeadlines[j],action_s::make<stressEvent>(j)};
        }
        if(!scheduler.scheduleTogether("stress",actions,32)) std::abort();
        const unsigned expected=(batch+1)*32;
        const TickType_t began=xTaskGetTickCount();
        while(stressCallbacks.load(std::memory_order_acquire)<expected && xTaskGetTickCount()-began<pdMS_TO_TICKS(1000))vTaskDelay(1);
        if(stressCallbacks.load(std::memory_order_acquire)!=expected||stressInvalid.load())std::abort();
    }
    ESP_LOGI("rusEFI","Stress complete: %u events; maximum lateness %.2f us",(unsigned)stressCallbacks.load(),stressLate.load()/4.0);
    stage.store(6);
    for (;;) {
        ESP_LOGI("rusEFI", "BENCH PASS | callbacks=%u | max lateness=%.2f us | free internal heap=%u | free PSRAM=%u",
            callbacks.load(std::memory_order_acquire), max_late.load(std::memory_order_relaxed) / 4.0,
            (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
}
BenchTelemetry readBenchTelemetry() {
    return {uint32_t(esp_timer_get_time()/1000000),sampleRpm.load(),assertionCount.load(),callbacks.load(),max_late.load(),
        uint32_t(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),uint32_t(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),stage.load(),0,injectorChecks.load(),pulseUs.load(),stressCallbacks.load(),stressLate.load()};
}
extern "C" void app_main() {
    startBenchWifi();
    if (xTaskCreatePinnedToCore(bench, "rusefi_bench", 32768, nullptr, 5, nullptr, 1) != pdPASS) std::abort();
}
