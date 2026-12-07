#pragma once
// Dedicated task-context wideband ACK channel. No task notification slot is shared
// with the SDK, and the receive path never retains a caller's TCB after it exits.
#include <cstdlib>
#include <cstdint>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "scheduler_lock.h"

namespace rusefi::esp32s3 {
class NativeWidebandAck {
public:
    NativeWidebandAck() {
        transaction_ = xSemaphoreCreateMutexStatic(&transactionStorage_);
        state_ = xSemaphoreCreateMutexStatic(&stateStorage_);
        ack_ = xSemaphoreCreateBinaryStatic(&ackStorage_);
        if (!transaction_ || !state_ || !ack_) std::abort();
    }
    NativeWidebandAck(const NativeWidebandAck&) = delete;
    NativeWidebandAck& operator=(const NativeWidebandAck&) = delete;
    void begin() {
        context();
        lock(state_);
        if (owner_ == xTaskGetCurrentTaskHandle()) std::abort();
        unlock(state_);
        lock(transaction_);
        lock(state_);
        (void)xSemaphoreTake(ack_, 0);
        owner_ = xTaskGetCurrentTaskHandle();
        unlock(state_);
    }
    void end() {
        context();
        lock(state_);
        const bool owned = owner_ == xTaskGetCurrentTaskHandle();
        if (owned) { owner_ = nullptr; (void)xSemaphoreTake(ack_, 0); }
        unlock(state_);
        // Some legacy cleanup paths run without a successful begin; never
        // release another transaction's ownership.
        if (owned) unlock(transaction_);
    }
    void signal() {
        context();
        lock(state_);
        if (owner_) (void)xSemaphoreGive(ack_); // coalesce repeated ACKs
        unlock(state_);
    }
    bool wait(unsigned milliseconds) {
        context();
        lock(state_);
        const bool owned = owner_ == xTaskGetCurrentTaskHandle();
        unlock(state_);
        if (!owned) std::abort();
        const uint64_t ticks = (uint64_t(milliseconds) * configTICK_RATE_HZ + 999) / 1000;
        if (ticks >= portMAX_DELAY) std::abort();
        return xSemaphoreTake(ack_, static_cast<TickType_t>(ticks)) == pdTRUE;
    }
private:
    static void context() { if (xPortInIsrContext() || rusefi_esp32s3::locked()) std::abort(); }
    static void lock(SemaphoreHandle_t sem) { if (xSemaphoreTake(sem, portMAX_DELAY) != pdTRUE) std::abort(); }
    static void unlock(SemaphoreHandle_t sem) { if (xSemaphoreGive(sem) != pdTRUE) std::abort(); }
    StaticSemaphore_t transactionStorage_{}, stateStorage_{}, ackStorage_{};
    SemaphoreHandle_t transaction_, state_, ack_;
    TaskHandle_t owner_ = nullptr;
};
}
