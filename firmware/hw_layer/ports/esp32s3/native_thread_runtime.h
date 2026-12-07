#pragma once
// ESP-IDF 5.3.1 native task backend for the experimental no-I/O integration gate.
// No physical ECU operation is implied. Task owners must join before destruction.
#include <atomic>
#include <cstdlib>
#include <cstring>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/idf_additions.h"

namespace rusefi::esp32s3 {
int64_t nativeMonotonicUs();
int64_t nativePeriodicWait(int64_t previous, uint32_t periodUs);
class NativeThreadState {
public:
    using Entry = void (*)(void*);
    NativeThreadState() = default;
    NativeThreadState(const NativeThreadState&) = delete;
    NativeThreadState& operator=(const NativeThreadState&) = delete;
    ~NativeThreadState() { if (active_) std::abort(); }
    void start(const char* name, int priority, unsigned stackBytes, Entry entry, void* arg);
    void requestStop() { stop_.store(true, std::memory_order_release); }
    bool stopRequested() const { return stop_.load(std::memory_order_acquire); }
    int32_t join();
    bool active() const { return active_; } // owner task only
    static NativeThreadState* current();
    [[noreturn]] static void exitCurrent(int32_t result);
private:
    static void run(void* self);
    [[noreturn]] void finish(int32_t result);
    std::atomic<bool> stop_{false};
    bool active_ = false; // start/join serialized by owner
    StaticSemaphore_t completionStorage_{};
    SemaphoreHandle_t completion_ = nullptr;
    Entry entry_ = nullptr;
    void* arg_ = nullptr;
    int32_t result_ = 0;
    TaskHandle_t task_ = nullptr;
    NativeThreadState* next_ = nullptr;
    static NativeThreadState* head_;
    static portMUX_TYPE registryLock_;
};
}

namespace chibios_rt {
class ThreadReference {
public:
    ThreadReference() = default;
    explicit ThreadReference(rusefi::esp32s3::NativeThreadState* state) : state_(state) {}
    void requestTerminate() { if (!state_) std::abort(); state_->requestStop(); }
    int32_t wait() { if (!state_) std::abort(); auto* s=state_; state_=nullptr; return s->join(); }
private:
    rusefi::esp32s3::NativeThreadState* state_ = nullptr;
};
template<int StackSize> class BaseStaticThread {
public:
    ThreadReference start(int priority) {
        // ESP-IDF tasks allocate their TCB and stack dynamically. Never reuse a
        // static TCB before the remote core's idle task has reaped it.
        constexpr unsigned bytes = StackSize < 4096 ? 4096 : StackSize;
        state_.start(name_,priority,bytes,[](void* self){static_cast<BaseStaticThread*>(self)->main();},this);
        return ThreadReference(&state_);
    }
protected:
    virtual void main() = 0;
    void setName(const char* name) {
        if (state_.active()) {
            // FreeRTOS has no supported rename API; the owner sets the name before start.
            if (std::strncmp(pcTaskGetName(nullptr),name,configMAX_TASK_NAME_LEN-1)!=0) std::abort();
        } else { name_=name; }
    }
private:
    rusefi::esp32s3::NativeThreadState state_;
    const char* name_ = "rusEFI";
};
class CounterSemaphore {
public:
    explicit CounterSemaphore(int initial) {
        if (initial<0 || initial>32767) std::abort();
        sem_=xSemaphoreCreateCountingStatic(32767,initial,&storage_);
        if (!sem_) std::abort();
    }
    void signal() { if (xSemaphoreGive(sem_)!=pdTRUE) std::abort(); }
    int32_t wait() { if(xSemaphoreTake(sem_,portMAX_DELAY)!=pdTRUE) std::abort(); return 0; }
private:
    StaticSemaphore_t storage_{};
    SemaphoreHandle_t sem_;
};
}
