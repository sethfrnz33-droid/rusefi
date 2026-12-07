#pragma once
// Task-context synchronization for the original CAN TX queue only.
// Never block while holding the engine scheduler spinlock.
#if !defined(RUSEFI_ALL_MODULE_COMPILE_ONLY) || !defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
#error "Experimental native CAN TX synchronization only"
#endif
#include <cstdlib>
#include <cstdint>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "scheduler_lock.h"

namespace rusefi::esp32s3::can_tx {
inline void requireTask() {
    if (xPortInIsrContext() || rusefi_esp32s3::locked()) std::abort();
}
class Mutex {
public:
    Mutex() : handle_(xSemaphoreCreateMutexStatic(&storage_)) { if (!handle_) std::abort(); }
    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;
    void lock() { requireTask(); if (xSemaphoreTake(handle_, portMAX_DELAY) != pdTRUE) std::abort(); }
    void unlock() { requireTask(); if (xSemaphoreGive(handle_) != pdTRUE) std::abort(); }
private:
    StaticSemaphore_t storage_{};
    SemaphoreHandle_t handle_;
};
// Queue and completion-slot fields share this task mutex. Waiters release it
// before blocking, then reacquire it before examining or unlinking their node.
// A wake always holds the same mutex, so it cannot touch an expired stack node.
inline Mutex stateMutex;
inline void lock() { stateMutex.lock(); }
inline void unlock() { stateMutex.unlock(); }
class WaitQueue {
public:
    WaitQueue() = default;
    WaitQueue(const WaitQueue&) = delete;
    WaitQueue& operator=(const WaitQueue&) = delete;
    int32_t wait(TickType_t timeout) {
        requireTask();
        if (!timeout) return -1;
        Node node;
        node.sem = xSemaphoreCreateBinaryStatic(&node.storage);
        if (!node.sem) std::abort();
        node.next = head_;
        head_ = &node;
        unlock();
        xSemaphoreTake(node.sem, timeout);
        lock();
        auto** link = &head_;
        while (*link && *link != &node) link = &(*link)->next;
        if (!*link) std::abort();
        *link = node.next;
        const auto result = node.done ? node.result : -1;
        vSemaphoreDelete(node.sem);
        return result;
    }
    void wakeAll(int32_t result) {
        requireTask();
        for (auto* node = head_; node; node = node->next) {
            if (node->done) continue;
            node->result = result;
            node->done = true;
            if (xSemaphoreGive(node->sem) != pdTRUE) std::abort();
        }
    }
private:
    struct Node {
        StaticSemaphore_t storage{};
        SemaphoreHandle_t sem = nullptr;
        Node* next = nullptr;
        bool done = false;
        int32_t result = -1;
    };
    Node* head_ = nullptr;
};
}
