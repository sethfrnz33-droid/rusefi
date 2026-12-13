#pragma once
// Dedicated consumer task owns its notification slot and decoder. Stop the
// producer before destroying either this object or its consumer task.
// IRQ handoff adapter, not a GPIO/peripheral driver.
#include "native_sent_queue.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstdlib>
namespace rusefi::esp32s3 {
template<size_t Capacity> class NativeSentIrq {
public:
    using Queue = NativeSentQueue<Capacity>;
    using Edge = typename Queue::Edge;
    using Result = typename Queue::Result;
    NativeSentIrq(uint64_t maxAgeUs, uint32_t clockHz, TaskHandle_t consumer)
        : queue_(maxAgeUs,clockHz), consumer_(consumer) {
        if (!consumer_) std::abort();
    }
    NativeSentIrq(const NativeSentIrq&) = delete;
    NativeSentIrq& operator=(const NativeSentIrq&) = delete;
    // Call from sole producer ISR; return wake request to SDK.
    bool postFromIsr(const Edge& edge) {
        (void)queue_.post(edge); // rejection latches loss
        return notify();
    }
    bool lossFromIsr() {
        queue_.reportLoss();
        return notify(); // wake even if no future capture arrives
    }
    Result serviceOne() { requireOwner(); return queue_.serviceOne(); }
    bool read(uint64_t nowUs, NativeSentDecoder::Reading& out) {
        requireOwner(); return queue_.read(nowUs,out);
    }
    // Finite wait allows freshness checks even if input stops. A notification
    // between pending() and wait is retained by RTOS.
    bool wait(TickType_t timeout) {
        requireOwner();
        if (!timeout || timeout == portMAX_DELAY) std::abort();
        TimeOut_t deadline;
        vTaskSetTimeOutState(&deadline);
        TickType_t remaining = timeout;
        do {
            if (queue_.pending()) return true;
            (void)ulTaskNotifyTake(pdTRUE,remaining);
            // A previously serviced edge can leave a notification behind.
            // Do not mistake that notification for elapsed timeout or extend
            // the original deadline when it is spurious.
            if (queue_.pending()) return true;
        } while (xTaskCheckForTimeOut(&deadline,&remaining)==pdFALSE);
        return false;
    }
private:
    void requireOwner() const {
        if (xPortInIsrContext() || xTaskGetCurrentTaskHandle()!=consumer_) std::abort();
    }
    bool notify() {
        BaseType_t wake=pdFALSE;
        vTaskNotifyGiveFromISR(consumer_,&wake);
        return wake==pdTRUE;
    }
    Queue queue_;
    const TaskHandle_t consumer_;
};
}
