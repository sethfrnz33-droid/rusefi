// Native thread integration test. No engine, network, actuators or board IO.
#include "native_thread_runtime.h"
#include "thread_controller.h"
#include "esp_log.h"
#include "esp_timer.h"
#include <atomic>
#include <cstdlib>
#include <inttypes.h>
using namespace rusefi::esp32s3;
static unsigned assertions=0;
static void check(bool ok){++assertions;if(!ok){ESP_LOGE("native-thread","check %u failed",assertions);std::abort();}}
static std::atomic<unsigned> cycles{0};
static chibios_rt::CounterSemaphore ready(0);
static chibios_rt::CounterSemaphore release(0);
static std::atomic<bool> workerOk{true};
class Worker final : public ThreadController<400> {
public:
    Worker():ThreadController("rus_worker",16){}
    void ThreadTask() override {
        if(xPortGetCoreID()!=1 || getCurrentRemainingStack()<128 || chThdShouldTerminateX())workerOk=false;
        ready.signal();release.wait();
        while(!chThdShouldTerminateX()){
            ++cycles;chThdSleepMicroseconds(1000);
        }
        chThdExit(0);
    }
};
extern "C" void app_main(){
    check(getCurrentRemainingStack()>128);
    check(chTimeAddX(TickType_t(-2),4)==2);
    check(chTimeDiffX(TickType_t(-2),2)==4);
    check(chVTGetSystemTimeX()==chVTGetSystemTime());
    auto before=chVTGetSystemTime();auto deadline=chTimeAddX(before,2);
    check(chThdSleepUntilWindowed(before,deadline)==deadline);
    check(TickType_t(chVTGetSystemTime()-before)>=2);
    check(chThdSleepUntilWindowed(before,deadline)==deadline);
    Worker w;
    for(unsigned i=0;i<32;++i){
        cycles=0;w.start();ready.wait();check(w.isStarted());release.signal();
        while(cycles.load()<3)chThdSleepMicroseconds(1000);
        w.requestStop();w.waitStop();check(!w.isStarted());check(workerOk.load());check(cycles.load()>=3);
        vTaskDelay(1); // allow FreeRTOS idle to reap terminated native task allocations
    }
    auto start=nativeMonotonicUs();auto next=start;int64_t maxLate=0;unsigned skipped=0;
    for(unsigned i=0;i<512;++i){
        if(i==256)chThdSleepMilliseconds(27);
        auto prev=next;next=nativePeriodicWait(next,1000);auto now=nativeMonotonicUs();
        check(now>=next);check((next-prev)%1000==0);check(next>prev);
        skipped+=unsigned((next-prev)/1000-1);if(now-next>maxLate)maxLate=now-next;
    }
    check(skipped>=26);check(next-start>=512000);
    ESP_LOGI("native-thread","NATIVE THREAD PASS | assertions=%u | restart_rounds=32 | deadlines=512 | skipped=%u | max_late_us=%" PRId64,assertions,skipped,maxLate);
}
