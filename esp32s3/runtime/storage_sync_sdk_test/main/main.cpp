#include "native_storage_sync.h"
#include <cstdio>
using namespace rusefi::esp32s3::storage_sync;
static Mailbox<16> box;
static Mutex mutex;
static TaskHandle_t mainTask;
static unsigned counter=0;
static void check(bool ok){if(!ok)std::abort();}
static void producer(void*){
    for(unsigned i=0;i<2000;++i){
        {MutexLocker guard(mutex);++counter;}
        while(!box.post(i))vTaskDelay(1);
    }
    xTaskNotifyGive(mainTask);vTaskDelete(nullptr);
}
extern "C" void app_main(){
    uint32_t value=0;
    check(!box.busy()&&!box.fetch(value,0));
    for(unsigned i=0;i<16;++i)check(box.post(i));
    check(!box.post(16));
    for(unsigned i=0;i<16;++i){check(box.busy()&&box.fetch(value,0)&&value==i);check(box.busy());box.finish();}
    check(!box.busy()&&!box.fetch(value,1));
    mainTask=xTaskGetCurrentTaskHandle();
    check(xTaskCreatePinnedToCore(producer,"producer",4096,nullptr,5,nullptr,1-xPortGetCoreID())==pdPASS);
    for(unsigned i=0;i<2000;++i){
        check(box.fetch(value,pdMS_TO_TICKS(1000))&&value==i&&box.busy());
        {MutexLocker guard(mutex);++counter;}
        box.finish();
    }
    check(ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(1000))==1);
    check(counter==4000&&!box.busy());
    puts("STORAGE SYNC PASS | FIFO 2016, full/empty, in-flight, cross-core mutex 4000");fflush(stdout);
}
