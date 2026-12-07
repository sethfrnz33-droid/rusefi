#include "native_virtual_timer.h"
#include "scheduler_lock.h"
#include "esp_err.h"

namespace {
void requireEngineTask() {
    if (xPortInIsrContext() || xPortGetCoreID() != 1 || rusefi_esp32s3::locked()) std::abort();
}
// Audit priority and stack size: validate with full engine workload before use.
constexpr unsigned workerPriority = 18;
constexpr unsigned workerStackBytes = 8192;
static_assert(workerPriority < configMAX_PRIORITIES);
}
void virtual_timer_t::wake(void* arg) {
    // The SDK timer service can run on core 0. The original controller code
    // always runs on its dedicated core-1 worker, never in this callback.
    auto& t = *static_cast<virtual_timer_t*>(arg);
    xTaskNotifyGive(t.worker_);
}
void virtual_timer_t::dispatch(void* arg) {
    auto& t = *static_cast<virtual_timer_t*>(arg);
    for (;;) {
        if (ulTaskNotifyTake(pdTRUE, portMAX_DELAY) != 1) std::abort();
        requireEngineTask();
        portENTER_CRITICAL(&t.mux_);
        if (!t.pending_ || t.dispatching_ || !t.callback_) std::abort();
        auto cb = t.callback_;
        auto par = t.arg_;
        t.pending_ = false;
        t.dispatching_ = true;
        portEXIT_CRITICAL(&t.mux_);
        cb(&t, par);
        portENTER_CRITICAL(&t.mux_);
        t.dispatching_ = false;
        portEXIT_CRITICAL(&t.mux_);
    }
}
void chVTObjectInit(virtual_timer_t* t) {
    requireEngineTask();
    if (!t || t->timer_ || t->worker_) std::abort();
    t->owner_ = xTaskGetCurrentTaskHandle();
    esp_timer_create_args_t args{};
    args.callback = virtual_timer_t::wake;
    args.arg = t;
    args.dispatch_method = ESP_TIMER_TASK;
    args.name = "rus_vt";
    ESP_ERROR_CHECK(esp_timer_create(&args, &t->timer_));
    if (xTaskCreatePinnedToCore(virtual_timer_t::dispatch, "rus_vt", workerStackBytes,
                               t, workerPriority, &t->worker_, 1) != pdPASS) std::abort();
}
void nativeVirtualTimerArmUs(virtual_timer_t* t, uint64_t us, vtfunc_t cb, void* arg) {
    requireEngineTask();
    if (!t || !t->timer_ || !cb || !us || us > INT64_MAX - uint64_t(esp_timer_get_time())) std::abort();
    auto caller = xTaskGetCurrentTaskHandle();
    portENTER_CRITICAL(&t->mux_);
    if (t->pending_ || (caller != t->owner_ && caller != t->worker_) ||
        (t->dispatching_ && caller != t->worker_)) std::abort();
    t->callback_ = cb;
    t->arg_ = arg;
    t->pending_ = true;
    portEXIT_CRITICAL(&t->mux_);
    ESP_ERROR_CHECK(esp_timer_start_once(t->timer_, us));
}
