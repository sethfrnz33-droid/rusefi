#include "pch.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include <atomic>
#include "../../core_support/core_checks.h"
#include "../../core_support/trigger_checks.h"
#include "../../core_support/rpm_checks.h"
#include "esp_heap_caps.h"
#include "../../decoder_host/decoder_checks.h"
namespace {
std::atomic<unsigned> callbacks{0};
std::atomic<uint32_t> max_late{0};
std::atomic<bool> early{false};
efitick_t deadlines[3];
void event(unsigned index) {
    const auto delta = getTimeNowNt() - deadlines[index];
    if (delta < 0) early.store(true, std::memory_order_relaxed);
    else if (static_cast<uint64_t>(delta) > max_late.load(std::memory_order_relaxed))
        max_late.store(static_cast<uint32_t>(delta), std::memory_order_relaxed);
    callbacks.fetch_add(1, std::memory_order_release);
}
void bench(void*) {
    ESP_LOGI("rusEFI", "R9 N16R8 bench: synthetic inputs, memory-only output callbacks, no external peripheral drivers");
    ESP_LOGI("rusEFI", "Starting engine math checks");
    const auto mathChecks = runEngineMathBench();
    ESP_LOGI("rusEFI", "%u original engine calculation checks passed", mathChecks);
    ESP_LOGI("rusEFI", "Starting trigger waveform checks");
    ESP_LOGI("rusEFI", "%u original trigger waveform checks passed", runTriggerBench());
    ESP_LOGI("rusEFI", "Starting instantaneous RPM checks");
    ESP_LOGI("rusEFI", "%u original instantaneous RPM checks passed", runRpmBench());
    ESP_LOGI("rusEFI", "Internal heap: %u bytes, PSRAM heap: %u bytes", (unsigned)heap_caps_get_total_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_total_size(MALLOC_CAP_SPIRAM));
    ESP_LOGI("rusEFI", "Starting synthetic runtime decoder checks");
    ESP_LOGI("rusEFI", "%u synthetic runtime decoder + RPM checks passed", runDecoderBench());
    ESP_LOGI("rusEFI", "Starting physical GPTimer scheduler checks (no GPIO output)");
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
    for (;;) {
        ESP_LOGI("rusEFI", "BENCH PASS | callbacks=%u | max lateness=%.2f us | free internal heap=%u | free PSRAM=%u",
            callbacks.load(std::memory_order_acquire), max_late.load(std::memory_order_relaxed) / 4.0,
            (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
}
extern "C" void app_main() {
    if (xTaskCreatePinnedToCore(bench, "rusefi_bench", 32768, nullptr, 5, nullptr, 1) != pdPASS) std::abort();
}
