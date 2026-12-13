#pragma once
// Task-context storage-manager synchronization; no flash operation here.
#include <atomic>
#include <cstdlib>
#include <cstdint>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "scheduler_lock.h"
namespace rusefi::esp32s3::storage_sync {
inline void requireTask() { if (xPortInIsrContext() || rusefi_esp32s3::locked()) std::abort(); }
class Mutex {
public:
    Mutex() : handle_(xSemaphoreCreateMutexStatic(&storage_)) { if (!handle_) std::abort(); }
    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;
    void lock() { requireTask(); if (xSemaphoreTake(handle_,portMAX_DELAY)!=pdTRUE) std::abort(); }
    void unlock() { requireTask(); if (xSemaphoreGive(handle_)!=pdTRUE) std::abort(); }
private:
    StaticSemaphore_t storage_{};
    SemaphoreHandle_t handle_;
};
class MutexLocker {
public:
    explicit MutexLocker(Mutex& m): mutex_(m) { mutex_.lock(); }
    ~MutexLocker(){mutex_.unlock();}
    MutexLocker(const MutexLocker&)=delete;
    MutexLocker& operator=(const MutexLocker&)=delete;
private:
    Mutex& mutex_;
};
// Single consumer. Claim before dequeue so busy() covers the in-flight request.
// Only task-context producers supported. The consumer must call finish().
template<unsigned Capacity> class Mailbox {
    static_assert(Capacity>0);
public:
    Mailbox(): queue_(xQueueCreateStatic(Capacity,sizeof(uint32_t),bytes_,&storage_)){if(!queue_)std::abort();}
    Mailbox(const Mailbox&)=delete;
    Mailbox& operator=(const Mailbox&)=delete;
    bool post(uint32_t value){requireTask();return xQueueSend(queue_,&value,0)==pdTRUE;}
    bool fetch(uint32_t& value,TickType_t timeout){
        requireTask();if(claimed_.load(std::memory_order_acquire))std::abort();
        if(xQueuePeek(queue_,&value,timeout)!=pdTRUE)return false;
        claimed_.store(true,std::memory_order_release);
        if(xQueueReceive(queue_,&value,0)!=pdTRUE)std::abort();
        return true;
    }
    void finish(){requireTask();if(!claimed_.load(std::memory_order_acquire))std::abort();claimed_.store(false,std::memory_order_release);}
    bool busy()const{requireTask();return uxQueueMessagesWaiting(queue_)!=0||claimed_.load(std::memory_order_acquire);}
private:
    StaticQueue_t storage_{};
    alignas(uint32_t) uint8_t bytes_[Capacity*sizeof(uint32_t)]{};
    QueueHandle_t queue_;
    std::atomic<bool> claimed_{false};
};
}
