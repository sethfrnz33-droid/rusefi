#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

namespace rusefi::esp32s3 {
// Task-context FIFO for a single ISO-TP reader and task-context producers.
// No heap allocation, no overwrite on full, and clear cancels a pending read.
// The binary semaphore is only a wake hint; the ring and generation are authoritative.
template<typename T, size_t Capacity>
class NativeCanRxQueue {
    static_assert(Capacity > 0 && std::is_trivially_copyable_v<T>);
public:
    NativeCanRxQueue() : wake_(xSemaphoreCreateBinaryStatic(&semaphore_)) {
        configASSERT(wake_);
    }
    NativeCanRxQueue(const NativeCanRxQueue&) = delete;
    NativeCanRxQueue& operator=(const NativeCanRxQueue&) = delete;
    ~NativeCanRxQueue() {
        // Owner must stop producers and the consumer before destruction.
        vSemaphoreDelete(wake_);
    }
    bool put(const T& item) {
        portENTER_CRITICAL(&mux_);
        const bool room = count_ < Capacity;
        if (room) {
            data_[(head_ + count_) % Capacity] = item;
            ++count_;
        }
        portEXIT_CRITICAL(&mux_);
        if (room) xSemaphoreGive(wake_);
        return room;
    }
    bool get(T& item, TickType_t timeout) {
        const TickType_t start = xTaskGetTickCount();
        portENTER_CRITICAL(&mux_);
        if (reading_) {
            portEXIT_CRITICAL(&mux_);
            return false;
        }
        reading_ = true;
        const auto generation = generation_;
        for (;;) {
            if (generation != generation_) {
                reading_ = false;
                portEXIT_CRITICAL(&mux_);
                return false;
            }
            if (count_) {
                item = data_[head_];
                head_ = (head_ + 1) % Capacity;
                --count_;
                reading_ = false;
                portEXIT_CRITICAL(&mux_);
                return true;
            }
            portEXIT_CRITICAL(&mux_);
            const auto elapsed = TickType_t(xTaskGetTickCount() - start);
            if ((timeout != portMAX_DELAY && elapsed >= timeout) ||
                xSemaphoreTake(wake_, timeout == portMAX_DELAY ? portMAX_DELAY : timeout - elapsed) != pdTRUE) {
                portENTER_CRITICAL(&mux_);
                reading_ = false;
                portEXIT_CRITICAL(&mux_);
                return false;
            }
            portENTER_CRITICAL(&mux_);
        }
    }
    void clear() {
        portENTER_CRITICAL(&mux_);
        head_ = count_ = 0;
        ++generation_;
        portEXIT_CRITICAL(&mux_);
        xSemaphoreGive(wake_);
    }
    bool isEmpty() const {
        portENTER_CRITICAL(&mux_);
        bool empty = count_ == 0;
        portEXIT_CRITICAL(&mux_);
        return empty;
    }
private:
    std::array<T, Capacity> data_{};
    size_t head_ = 0, count_ = 0;
    uint64_t generation_ = 0;
    bool reading_ = false;
    mutable portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
    StaticSemaphore_t semaphore_{};
    SemaphoreHandle_t wake_;
};
}
