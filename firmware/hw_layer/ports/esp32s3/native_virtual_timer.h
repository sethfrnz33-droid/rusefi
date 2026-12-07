#pragma once
// Experimental full-engine audit adapter, not a production timer HAL.
// The original three PeriodicTimerController instances have static lifetime.
#if !defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME) || !defined(RUSEFI_ALL_MODULE_COMPILE_ONLY)
#error "Native virtual timer requires the experimental native engine audit"
#endif
#include <cstdint>
#include <cstdlib>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"

using vtfunc_t = void (*)(void*, void*);
struct virtual_timer_t {
    virtual_timer_t() = default;
    virtual_timer_t(const virtual_timer_t&) = delete;
    virtual_timer_t& operator=(const virtual_timer_t&) = delete;
    ~virtual_timer_t() { if (timer_) std::abort(); }
private:
    friend void chVTObjectInit(virtual_timer_t*);
    friend void nativeVirtualTimerArmUs(virtual_timer_t*, uint64_t, vtfunc_t, void*);
    static void wake(void*);
    static void dispatch(void*);
    esp_timer_handle_t timer_ = nullptr;
    TaskHandle_t owner_ = nullptr, worker_ = nullptr;
    portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
    vtfunc_t callback_ = nullptr;
    void* arg_ = nullptr;
    bool pending_ = false, dispatching_ = false;
};
void chVTObjectInit(virtual_timer_t*);
void nativeVirtualTimerArmUs(virtual_timer_t*, uint64_t us, vtfunc_t, void*);
