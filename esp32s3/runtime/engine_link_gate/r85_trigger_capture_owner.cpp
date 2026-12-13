// Offline independent GPTimer phase source and original Engine consumer. Never flash.
#define startNativeTsLoopbackRegression startRunningTriggerRegression
#include "r75_startup_owner.cpp"
#undef startNativeTsLoopbackRegression
#include "engine_controller.h"
#include "trigger_central.h"
#include "trigger_emulator_algo.h"
#include "native_startup_audit.h"
#include "scheduler_clock.h"
#include "driver/gptimer.h"
#include "esp_heap_caps.h"
#include "freertos/queue.h"
#include <cmath>
#include <atomic>

std::atomic<unsigned> r78LoadStage{0};
std::atomic<bool> r78LoadReady{false}, r78LoadDone{false};
void startR78TriggerTcpLoad();
namespace {
namespace audit=rusefi::esp32s3::startup_audit;
constexpr char tag[]="capture-audit";
constexpr unsigned capacity=50000, queueCapacity=128;
constexpr uint32_t resolution=4000000;
#if defined(RUSEFI_CAPTURE_SAME_CORE_AUDIT)
constexpr int sourceCore=1;
#else
constexpr int sourceCore=0;
#endif
struct Phase { uint32_t deadline; uint8_t signals, stage; bool endCycle; };
struct Capture { uint32_t index, late; uint64_t stamp; };
Phase* phases=nullptr;
QueueHandle_t queue=nullptr;
unsigned count=0, produced=0; // producer-owned until final capture or stop
std::atomic<unsigned> fault{0}; // 1=wrong alarm, 2=late rearm, 3=SDK failure, 4=queue overflow
std::atomic<bool> sourceDone{false};
TaskHandle_t sourceTask=nullptr;
uint64_t sourceEpoch=0;
gptimer_handle_t sourceTimer=nullptr;
unsigned peak=0;
void require(bool b,const char* why){if(!b){ESP_LOGE(tag,"FAIL: %s",why);std::abort();}}
bool onAlarm(gptimer_handle_t timer,const gptimer_alarm_event_data_t* event,void*) {
    if(produced>=count || event->alarm_value!=phases[produced].deadline || event->count_value<event->alarm_value){fault.store(1,std::memory_order_release);return false;}
    const auto observed=esp32s3SchedulerTicks();
    const uint64_t delta=event->count_value-event->alarm_value;
    if(delta>UINT32_MAX){fault.store(1,std::memory_order_release);return false;}
    const Capture captured{produced,static_cast<uint32_t>(delta),observed};
    ++produced;
    BaseType_t wake=pdFALSE;
    auto deliver=[&](){
        if(xQueueSendFromISR(queue,&captured,&wake)!=pdTRUE){fault.store(4,std::memory_order_release);return false;}
        const unsigned depth=uxQueueMessagesWaitingFromISR(queue);
        if(depth>peak)peak=depth;
        return true;
    };
#if defined(RUSEFI_CAPTURE_EARLY_QUEUE_AUDIT)
    if(!deliver())return wake==pdTRUE;
#endif
    if(produced<count){
        gptimer_alarm_config_t next{};next.alarm_count=phases[produced].deadline;
        uint64_t now=0;
        if(gptimer_get_raw_count(timer,&now)!=ESP_OK){fault.store(3,std::memory_order_release);return wake==pdTRUE;}
        if(next.alarm_count<=now){fault.store(2,std::memory_order_release);return wake==pdTRUE;}
        if(gptimer_set_alarm_action(timer,&next)!=ESP_OK){fault.store(3,std::memory_order_release);return wake==pdTRUE;}
    }
#if !defined(RUSEFI_CAPTURE_EARLY_QUEUE_AUDIT)
    if(!deliver())return wake==pdTRUE;
#endif
    return wake==pdTRUE;
}
void source(void*) {
    gptimer_handle_t timer=nullptr;
    gptimer_config_t cfg{};cfg.clk_src=GPTIMER_CLK_SRC_DEFAULT;cfg.direction=GPTIMER_COUNT_UP;cfg.resolution_hz=resolution;cfg.intr_priority=3;
    ESP_ERROR_CHECK(gptimer_new_timer(&cfg,&timer));sourceTimer=timer;
    uint32_t actual=0;ESP_ERROR_CHECK(gptimer_get_resolution(timer,&actual));require(actual==resolution,"timer resolution");
    gptimer_event_callbacks_t cb{};cb.on_alarm=onAlarm;
    ESP_ERROR_CHECK(gptimer_register_event_callbacks(timer,&cb,nullptr));
    ESP_ERROR_CHECK(gptimer_enable(timer));ESP_ERROR_CHECK(gptimer_set_raw_count(timer,0));
    gptimer_alarm_config_t first{};first.alarm_count=phases[0].deadline;
    ESP_ERROR_CHECK(gptimer_set_alarm_action(timer,&first));
    const auto before=esp32s3SchedulerTicks();ESP_ERROR_CHECK(gptimer_start(timer));const auto after=esp32s3SchedulerTicks();
    sourceEpoch=before+(after-before)/2;
    ESP_LOGI(tag,"SOURCE core=%d epoch_bracket_ticks=%u",xPortGetCoreID(),unsigned(after-before));
    ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    ESP_ERROR_CHECK(gptimer_stop(timer));ESP_ERROR_CHECK(gptimer_disable(timer));ESP_ERROR_CHECK(gptimer_del_timer(timer));
    sourceDone.store(true,std::memory_order_release);vTaskDelete(nullptr);
}
void task(void*) {
    while(!audit::configInitialized.load(std::memory_order_acquire)||!audit::main.load())vTaskDelay(1);
    auto& tc=engine->triggerCentral;const auto& shape=tc.triggerShape;
    require(shape.getSize()>0&&!shape.shapeDefinitionError,"default shape");
    engine->rpmCalculator.Register();
    phases=static_cast<Phase*>(heap_caps_malloc(capacity*sizeof(Phase),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));require(phases,"phase allocation");
    queue=xQueueCreate(queueCapacity,sizeof(Capture));require(queue,"capture queue");
    uint64_t start=US2NT(20000);
    auto feedCycle=[&](unsigned rpm,unsigned stage){
        const double cycleNt=double(shape.getCycleDuration())*60000000.0*US_TO_NT_MULTIPLIER/(360.0*rpm);
        for(unsigned j=0;j<shape.getSize();++j){
            const auto deadline=start+static_cast<uint64_t>(std::llround(double(shape.wave.getSwitchTime(j))*cycleNt));
            require(count<capacity&&deadline<=UINT32_MAX&&(!count||deadline>phases[count-1].deadline),"phase plan order/capacity");
            uint8_t signals=0;
            for(unsigned ch=0;ch<2;++ch){if(!needEvent(j,shape.wave,ch))continue;
                bool rising=shape.wave.getChannelState(ch,j)==TriggerValue::RISE;
                rising^=ch==0?engineConfiguration->invertPrimaryTriggerSignal:engineConfiguration->invertSecondaryTriggerSignal;
                signals|=uint8_t((rising?2:1)<<(2*ch));}
            phases[count++]={static_cast<uint32_t>(deadline),signals,static_cast<uint8_t>(stage),j+1==shape.getSize()};
        }
        start+=static_cast<uint64_t>(std::llround(cycleNt));
    };
    unsigned previous=600, stage=0;
    for(unsigned rpm:{600u,1500u,3000u,9000u}){
        while(previous<rpm){previous+=std::min(previous/100,rpm-previous);feedCycle(previous,0);}
        ++stage;for(unsigned rev=0;rev<30;++rev)feedCycle(rpm,stage);
    }
    require(count==46632,"default phase inventory");
    ESP_LOGI(tag,"PLAN phases=%u bytes=%u",count,unsigned(capacity*sizeof(Phase)));
    startR78TriggerTcpLoad();while(!r78LoadReady.load(std::memory_order_acquire))vTaskDelay(1);
    const auto oldFast=audit::fast.load(),oldMain=audit::main.load();
    require(xTaskCreatePinnedToCore(source,"capture_src",4096,nullptr,6,&sourceTask,sourceCore)==pdPASS,"source task");
    uint64_t lastStamp=0,maxDelivery=0;unsigned maxLate=0,edges=0,stageEdges=0,current=0,overdue=0,cycle=0;
    struct Miss {unsigned index,stage,late,delivery,phaseTicks,overTicks;
#if defined(RUSEFI_CAPTURE_HANDLER_TRACE)
        unsigned handlerTicks;
#endif
    };
    Miss misses[16]{};unsigned loggedMisses=0;
    constexpr unsigned rpmByStage[]={0,600,1500,3000,9000};
    auto report=[&]{if(current){const auto rpm=engine->rpmCalculator.getCachedRpm();ESP_LOGI(tag,"RPM expected=%u actual=%d sync=%d edges=%u capture_late_ticks=%u delivery_ticks=%llu overdue=%u",rpmByStage[current],int(rpm),int(tc.triggerState.getShaftSynchronized()),stageEdges,maxLate,(unsigned long long)maxDelivery,overdue);require(tc.triggerState.getShaftSynchronized()&&std::isfinite(rpm)&&std::abs(rpm-rpmByStage[current])<=rpmByStage[current]*.05f,"steady RPM/sync");}};
    for(unsigned i=0;i<count;++i){
        Capture c{};
        if(xQueueReceive(queue,&c,pdMS_TO_TICKS(1000))!=pdTRUE){ESP_LOGE(tag,"SOURCE STOP index=%u fault=%u",i,fault.load());require(false,"capture timeout");}
        require(c.index==i,"capture sequence");
        const auto p=phases[i];
        if(p.stage!=current){report();current=p.stage;cycle=0;stageEdges=0;r78LoadStage.store(current,std::memory_order_release);}
        if(c.late>maxLate)maxLate=c.late;
        const auto now=esp32s3SchedulerTicks();require(now>=c.stamp,"delivery clock order");
        if(now-c.stamp>maxDelivery)maxDelivery=now-c.stamp;
#ifdef RUSEFI_CAPTURE_IDEAL_AUDIT
        const auto stamp=sourceEpoch+p.deadline;
#else
        const auto stamp=c.stamp;
#endif
        require(stamp>lastStamp,"nonmonotonic capture");lastStamp=stamp;
        for(unsigned ch=0;ch<2;++ch){const unsigned signal=(p.signals>>(2*ch))&3;if(signal){handleShaftSignal(ch,signal==2,stamp);++edges;++stageEdges;}}
#if defined(RUSEFI_CAPTURE_HANDLER_TRACE)
        const auto handlerEnd=esp32s3SchedulerTicks();
#endif
        require(!hasFirmwareError(),"firmware error");
        // Compare directly in the independent source timer domain, after delivery.
        uint64_t complete=0;ESP_ERROR_CHECK(gptimer_get_raw_count(sourceTimer,&complete));
        if(i+1<count&&complete>=phases[i+1].deadline){
            ++overdue;
            if(loggedMisses<16)misses[loggedMisses++]={i,current,unsigned(c.late),unsigned(now-c.stamp),unsigned(phases[i+1].deadline-p.deadline),unsigned(complete-phases[i+1].deadline)
#if defined(RUSEFI_CAPTURE_HANDLER_TRACE)
                ,unsigned(handlerEnd-now)
#endif
            };
        }
        if(p.endCycle){++cycle;if((current!=1||cycle>1)&&!tc.triggerState.getShaftSynchronized()){ESP_LOGE(tag,"SYNC LOSS index=%u capture_late_ticks=%u delivery_ticks=%llu",i,unsigned(c.late),(unsigned long long)(now-c.stamp));require(false,"cycle sync");}}
    }
    xTaskNotifyGive(sourceTask);while(!sourceDone.load(std::memory_order_acquire))vTaskDelay(1);
    report();ESP_LOGI(tag,"CAPTURE TOTAL phases=%u edges=%u peak=%u max_capture_late_ticks=%u max_delivery_ticks=%llu overdue=%u fault=%u",count,edges,peak,maxLate,(unsigned long long)maxDelivery,overdue,fault.load());
    require(!fault.load()&&produced==count&&uxQueueMessagesWaiting(queue)==0,"capture completeness");
    for(unsigned m=0;m<loggedMisses;++m){const auto& d=misses[m];
#if defined(RUSEFI_CAPTURE_HANDLER_TRACE)
        ESP_LOGI(tag,"MISS index=%u stage=%u alarm_late=%u delivery=%u interval=%u excess=%u handler_ticks=%u",d.index,d.stage,d.late,d.delivery,d.phaseTicks,d.overTicks,d.handlerTicks);
#else
        ESP_LOGI(tag,"MISS index=%u stage=%u alarm_late=%u delivery=%u interval=%u excess=%u",d.index,d.stage,d.late,d.delivery,d.phaseTicks,d.overTicks);
#endif
    }
    vQueueDelete(queue);heap_caps_free(phases);
    vTaskDelay(pdMS_TO_TICKS(2000));r78LoadStage.store(5,std::memory_order_release);while(!r78LoadDone.load(std::memory_order_acquire))vTaskDelay(1);
    require(engine->rpmCalculator.getCachedRpm()==0&&audit::fast.load()>oldFast&&audit::main.load()>oldMain&&!hasFirmwareError(),"stop/control callbacks");
    require(!overdue,"delivery deadline");
    ESP_LOGI(tag,"TRIGGER CAPTURE LOAD PASS | no physical I/O");vTaskDelete(nullptr);
}
}
void startRunningTriggerRegression(){if(xTaskCreatePinnedToCore(task,"capture_consumer",12288,nullptr,24,nullptr,1)!=pdPASS)std::abort();}
