#include "native_can_rx_queue.h"
#include "esp_log.h"
#include <cstdlib>
using rusefi::esp32s3::NativeCanRxQueue;
static NativeCanRxQueue<uint32_t,4> queue;
static SemaphoreHandle_t ready, done;
static unsigned assertions=0;
static void check(bool value) { ++assertions; if (!value) { ESP_LOGE("queue","Assertion %u failed",assertions); std::abort(); } }
static void producer(void*) {
    for(uint32_t i=0;i<512;i++) {
        while(!queue.put(i)) vTaskDelay(1);
    }
    xSemaphoreGive(done);
    vTaskDelete(nullptr);
}
static void blockedReader(void*) {
    xSemaphoreGive(ready);
    uint32_t value=0;
    const bool result=queue.get(value,portMAX_DELAY);
    // The main task tests this result after synchronization on done.
    if(result) std::abort();
    xSemaphoreGive(done);
    vTaskDelete(nullptr);
}
extern "C" void app_main() {
    ready=xSemaphoreCreateBinary();done=xSemaphoreCreateBinary();check(ready && done);
    queue.clear();check(queue.isEmpty());
    uint32_t value=0xdeadbeef;
    check(!queue.get(value,0) && value==0xdeadbeef);
    for(uint32_t cycle=0;cycle<128;cycle++) {
        for(uint32_t i=0;i<4;i++) check(queue.put(cycle*4+i));
        check(!queue.put(0xffffffff));
        for(uint32_t i=0;i<4;i++) check(queue.get(value,0) && value==cycle*4+i);
        check(queue.isEmpty());
    }
    auto start=xTaskGetTickCount();check(!queue.get(value,3));check(TickType_t(xTaskGetTickCount()-start)>=3);
    check(xTaskCreatePinnedToCore(producer,"queue_producer",4096,nullptr,5,nullptr,1)==pdPASS);
    for(uint32_t i=0;i<512;i++) check(queue.get(value,20)&&value==i);
    check(xSemaphoreTake(done,20)==pdTRUE);check(queue.isEmpty());
    for(unsigned round=0;round<32;round++) {
        check(xTaskCreatePinnedToCore(blockedReader,"queue_reader",4096,nullptr,5,nullptr,1)==pdPASS);
        check(xSemaphoreTake(ready,20)==pdTRUE);vTaskDelay(2);
        check(!queue.get(value,0));
        queue.clear();check(queue.put(0x12340000+round));
        check(xSemaphoreTake(done,20)==pdTRUE);
        check(queue.get(value,0)&&value==0x12340000+round);check(queue.isEmpty());
    }
    ESP_LOGI("queue","NATIVE CAN RX QUEUE PASS | assertions=%u | cross_core_frames=512 | cancellation_rounds=32 | no physical CAN",assertions);
    vSemaphoreDelete(ready);vSemaphoreDelete(done);
}
