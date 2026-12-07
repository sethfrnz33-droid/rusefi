#include "native_thread_runtime.h"
#include <cstdint>
#include <limits>
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "scheduler_lock.h"

using rusefi::esp32s3::NativeThreadState;
NativeThreadState* NativeThreadState::head_ = nullptr;
portMUX_TYPE NativeThreadState::registryLock_ = portMUX_INITIALIZER_UNLOCKED;
namespace {
void taskContext() {
    if (xPortInIsrContext() || rusefi_esp32s3::locked()) std::abort();
}
void wakeSleeper(void* sem) { xSemaphoreGive(static_cast<SemaphoreHandle_t>(sem)); }
}
void NativeThreadState::start(const char* name,int priority,unsigned bytes,Entry entry,void* arg) {
    taskContext();
    if(active_ || !name || !entry || priority<1 || priority>26) std::abort();
    if(!completion_) completion_=xSemaphoreCreateBinaryStatic(&completionStorage_);
    if(!completion_) std::abort();
    stop_.store(false,std::memory_order_relaxed); entry_=entry; arg_=arg; active_=true;
    // Audit priority range 1..26 -> FreeRTOS 1..24; lowest three share 1.
    const unsigned nativePriority=priority<=3?1:priority-2;
    if(nativePriority>=configMAX_PRIORITIES) std::abort();
    // Keep engine task affinity consistent with the existing core-1 timer port.
    if(xTaskCreatePinnedToCore(run,name,bytes,this,nativePriority,nullptr,1)!=pdPASS) std::abort();
}
void NativeThreadState::run(void* arg) {
    auto& self=*static_cast<NativeThreadState*>(arg);
    portENTER_CRITICAL(&registryLock_);
    self.task_=xTaskGetCurrentTaskHandle();self.next_=head_;head_=&self;
    portEXIT_CRITICAL(&registryLock_);
    self.entry_(self.arg_);
    self.finish(0);
}
NativeThreadState* NativeThreadState::current() {
    taskContext();
    auto task=xTaskGetCurrentTaskHandle();
    portENTER_CRITICAL(&registryLock_);
    auto* s=head_;while(s && s->task_!=task)s=s->next_;
    portEXIT_CRITICAL(&registryLock_);
    return s;
}
[[noreturn]] void NativeThreadState::finish(int32_t result) {
    portENTER_CRITICAL(&registryLock_);
    auto** s=&head_;while(*s && *s!=this)s=&(*s)->next_;
    if(!*s) std::abort();
    *s=next_;next_=nullptr;task_=nullptr;result_=result;
    portEXIT_CRITICAL(&registryLock_);
    // No further access to the owner's storage after signaling completion.
    xSemaphoreGive(completion_);vTaskDelete(nullptr);std::abort();
}
[[noreturn]] void NativeThreadState::exitCurrent(int32_t result) {
    auto* s=current();if(!s)std::abort();s->finish(result);
}
int32_t NativeThreadState::join() {
    taskContext();if(!active_ || current()==this)std::abort();
    if(xSemaphoreTake(completion_,portMAX_DELAY)!=pdTRUE)std::abort();
    active_=false;return result_;
}
bool chThdShouldTerminateX() {auto* s=NativeThreadState::current();return s&&s->stopRequested();}
[[noreturn]] void chThdExit(int32_t result) {NativeThreadState::exitCurrent(result);}
TickType_t chVTGetSystemTime() {return xPortInIsrContext()?xTaskGetTickCountFromISR():xTaskGetTickCount();}
TickType_t chVTGetSystemTimeX(){return chVTGetSystemTime();}
TickType_t chTimeAddX(TickType_t start,TickType_t interval){return start+interval;}
TickType_t chTimeDiffX(TickType_t start,TickType_t end){return end-start;}
TickType_t chThdSleepUntilWindowed(TickType_t prev,TickType_t next){
    taskContext();const auto span=TickType_t(next-prev);const auto now=chVTGetSystemTime();
    // Preserve the pinned ChibiOS contract: wait only inside [prev,next), return next.
    if(span && TickType_t(now-prev)<span) xTaskDelayUntil(&prev,span);
    return next;
}
void chThdSleep(TickType_t ticks){taskContext();if(ticks)vTaskDelay(ticks);}
void chThdSleepMicroseconds(uint32_t us){
    taskContext();if(!us)return;
    if(us<=50){esp_rom_delay_us(us);return;}
    StaticSemaphore_t storage{};auto sem=xSemaphoreCreateBinaryStatic(&storage);if(!sem)std::abort();
    esp_timer_handle_t timer=nullptr;esp_timer_create_args_t args{};
    args.callback=wakeSleeper;args.arg=sem;args.dispatch_method=ESP_TIMER_TASK;args.name="rus_sleep";
    ESP_ERROR_CHECK(esp_timer_create(&args,&timer));ESP_ERROR_CHECK(esp_timer_start_once(timer,us));
    if(xSemaphoreTake(sem,portMAX_DELAY)!=pdTRUE)std::abort();
    ESP_ERROR_CHECK(esp_timer_delete(timer));vSemaphoreDelete(sem);
}
void chThdSleepMilliseconds(uint32_t ms){
    // Split rather than overflow the 32-bit microsecond API.
    while(ms>4000000U){chThdSleepMicroseconds(4000000000U);ms-=4000000U;}
    chThdSleepMicroseconds(ms*1000U);
}
// Exact ESP-IDF 5.3.1 Xtensa ISR stack layout, independently verified in port.c/portasm.S.
extern "C" volatile StackType_t port_IntStack[portNUM_PROCESSORS][configISR_STACK_SIZE];
int getCurrentRemainingStack(){
    uintptr_t sp;asm volatile("mov %0, a1":"=r"(sp));
    uintptr_t base;
    if(xPortInIsrContext()){
        base=reinterpret_cast<uintptr_t>(&port_IntStack[xPortGetCoreID()][0]);
        if(sp<base || sp-base>configISR_STACK_SIZE)return 0;
    }else base=reinterpret_cast<uintptr_t>(pxTaskGetStackStart(nullptr));
    if(!base||sp<base||sp-base>static_cast<uintptr_t>(std::numeric_limits<int>::max()))return 0;
    return static_cast<int>(sp-base);
}

int64_t rusefi::esp32s3::nativeMonotonicUs() { return esp_timer_get_time(); }
int64_t rusefi::esp32s3::nativePeriodicWait(int64_t previous,uint32_t periodUs) {
    taskContext();
    if(!periodUs || previous<0 || previous>INT64_MAX-periodUs)std::abort();
    int64_t target=previous+periodUs;
    auto now=nativeMonotonicUs();
    // Skip expired slots instead of replaying stale control cycles.
    if(now>target) {
        uint64_t periods=static_cast<uint64_t>(now-target)/periodUs+1;
        uint64_t step=periods*periodUs;
        if(step>static_cast<uint64_t>(INT64_MAX-target))std::abort();
        target+=static_cast<int64_t>(step);
    }
    while((now=nativeMonotonicUs())<target) {
        chThdSleepMicroseconds(static_cast<uint32_t>(target-now));
    }
    return target;
}
