// Offline SDK interrupt-to-original SENT sensor regression. Never flash.
#if !defined(RUSEFI_NATIVE_SENT_SENSOR_AUDIT) || !defined(RUSEFI_NATIVE_STORAGE_AUDIT) || EFI_PROD_CODE
#error "Offline SENT sensor audit only"
#endif
#define baseMCUInit baseFixtureMCUInit
#define setup_custom_board_overrides setupFixtureBoardOverrides
#define startNativeTsLoopbackRegression startSentSensorRegression
#include "r75_startup_owner.cpp"
#undef baseMCUInit
#undef setup_custom_board_overrides
#undef startNativeTsLoopbackRegression
#include "native_nvs_storage.h"
#include "native_startup_audit.h"
#include "native_sent_sensor_audit.h"
#include "native_sent_irq.h"
#include "scheduler_clock.h"
#include "driver/gptimer.h"
#include <atomic>
#include <cmath>
namespace {
using rusefi::esp32s3::NativeSentSnapshot;
bool denyWrite(){return false;}
rusefi_esp32s3::NativeNvsStorage backend(denyWrite);
void configure(){
    engineConfiguration->consumeObdSensors=false;
    engineConfiguration->sentEtbType=SentEtbType::FORD_TYPE_1;
    engineConfiguration->EtbSentInput=SentInput::INPUT1;
    engineConfiguration->FuelHighPressureSentType=SentFuelHighPressureType::GM_TYPE;
    engineConfiguration->FuelHighPressureSentInput=SentInput::INPUT2;
}
void check(bool ok,const char* why){if(!ok){ESP_LOGE("sent-sensor","FAIL: %s",why);std::abort();}}
// Independent polynomial generator, not a call into the decoder CRC code.
uint8_t crcStep(uint8_t v) {
    for (unsigned i=0;i<4;++i) v=((v<<1)^((v&8)?13:0))&15;
    return v;
}
uint8_t crc(const uint8_t* n,unsigned mode) {
    uint8_t c=5;
    for(unsigned i=mode?1:0;i<7;++i) c=mode?(crcStep(c)^n[i]):crcStep(c^n[i]);
    return mode==2?crcStep(c):c;
}
using Irq=rusefi::esp32s3::NativeSentIrq<64>;
constexpr unsigned frames=24, edges=frames*9;
struct Source {
    Irq* irq=nullptr;
    uint32_t deadline[edges+1]{};
    unsigned index=0;
    std::atomic<bool> loss{false}, failed{false};
};
static Source source;
static bool alarm(gptimer_handle_t timer,const gptimer_alarm_event_data_t* event,void* arg){
    auto& s=*static_cast<Source*>(arg);
    unsigned i=s.index++;
    if(i>edges || event->alarm_value!=s.deadline[i]){
        s.failed.store(true,std::memory_order_release);return s.irq->lossFromIsr();
    }
    if(i==edges){s.loss.store(true,std::memory_order_release);return s.irq->lossFromIsr();}
    gptimer_alarm_config_t next{};next.alarm_count=s.deadline[i+1];
    uint64_t count=0;
    if(gptimer_get_raw_count(timer,&count)!=ESP_OK || count>=next.alarm_count || gptimer_set_alarm_action(timer,&next)!=ESP_OK){
        s.failed.store(true,std::memory_order_release);return s.irq->lossFromIsr();
    }
    // Programmed synthetic counter; actual callback time in rusEFI clock domain.
    return s.irq->postFromIsr({uint32_t(event->alarm_value),i,esp32s3SchedulerTicks()/US_TO_NT_MULTIPLIER,0});
}
void run(SentInput input,SensorType type,unsigned mode,unsigned a,unsigned b,float expected){
    Irq irq{20000,4000000,xTaskGetCurrentTaskHandle()};
    NativeSentSnapshot snapshot{20000};
    source.irq=&irq;source.index=0;source.loss.store(false);source.failed.store(false);
    uint8_t n[]={0,uint8_t(a>>8),uint8_t((a>>4)&15),uint8_t(a&15),uint8_t(b&15),uint8_t((b>>4)&15),uint8_t(b>>8),0};n[7]=crc(n,mode);
    unsigned k=0;uint32_t deadline=80000;
    for(unsigned j=0;j<frames;++j){deadline+=56*12;source.deadline[k++]=deadline;for(auto x:n){deadline+=(12+x)*12;source.deadline[k++]=deadline;}}
    source.deadline[k]=deadline+8000;
    gptimer_handle_t timer=nullptr;gptimer_config_t cfg{};cfg.clk_src=GPTIMER_CLK_SRC_DEFAULT;cfg.direction=GPTIMER_COUNT_UP;cfg.resolution_hz=4000000;cfg.intr_priority=3;
    ESP_ERROR_CHECK(gptimer_new_timer(&cfg,&timer));uint32_t hz=0;ESP_ERROR_CHECK(gptimer_get_resolution(timer,&hz));check(hz==4000000,"clock");
    gptimer_event_callbacks_t cb{};cb.on_alarm=alarm;ESP_ERROR_CHECK(gptimer_register_event_callbacks(timer,&cb,&source));
    ESP_ERROR_CHECK(gptimer_enable(timer));ESP_ERROR_CHECK(gptimer_set_raw_count(timer,0));gptimer_alarm_config_t first{};first.alarm_count=source.deadline[0];ESP_ERROR_CHECK(gptimer_set_alarm_action(timer,&first));ESP_ERROR_CHECK(gptimer_start(timer));
    unsigned decoded=0,published=0;uint64_t last=0;bool lost=false;
    const auto end=getTimeNowUs()+1000000;
    while(!lost && getTimeNowUs()<end){
        irq.wait(1);
        for(unsigned i=0;i<65;++i){
            auto r=irq.serviceOne();if(r==Irq::Result::Idle)break;
            check(!source.failed.load(std::memory_order_acquire),"timer source");
            if(r==Irq::Result::Fault){snapshot.invalidate();if(source.loss.load(std::memory_order_acquire)){lost=true;break;}}
            if(r==Irq::Result::Frame)++decoded;
            check(i<64,"bounded drain");
        }
        NativeSentReading v{};const auto now=uint64_t(getTimeNowUs());
        if(irq.read(now,v)&&v.capturedUs>last){check(snapshot.publish(v,now),"publish");last=v.capturedUs;++published;}
        nativeSentSensorAuditUpdate(input,snapshot);
        if(published&&!lost){auto value=Sensor::get(type);check(value&&std::abs(value.Value-expected)<0.01f,"original sensor conversion");}
    }
    ESP_ERROR_CHECK(gptimer_stop(timer));ESP_ERROR_CHECK(gptimer_disable(timer));ESP_ERROR_CHECK(gptimer_del_timer(timer));
    check(lost&&!source.failed.load()&&source.index==edges+1,"loss notification");
    check(decoded==frames-2&&published>0,"decoded frames");
    check(!Sensor::get(type),"silent loss invalidated registry");
    ESP_LOGI("sent-sensor","IRQ REGISTRY channel=%u edges=%u decoded=%u published=%u loss=1",unsigned(input),edges,decoded,published);
}
void task(void*){
    namespace audit=rusefi::esp32s3::startup_audit;
    while(!audit::configInitialized.load(std::memory_order_acquire)||!audit::main.load())vTaskDelay(1);
    check(engine->rpmCalculator.isStopped(),"stopped");
    check(Sensor::hasSensor(SensorType::Tps1Unfiltered)&&Sensor::hasSensor(SensorType::FuelPressureHigh),"original registrations");
    run(SentInput::INPUT1,SensorType::Tps1Unfiltered,0,1905,0,50);
    run(SentInput::INPUT2,SensorType::FuelPressureHigh,2,283,283,1000);
    check(engine->rpmCalculator.isStopped(),"still stopped");
    ESP_LOGI("sent-sensor","SENT IRQ REGISTRY PASS");fflush(stdout);vTaskDelete(nullptr);
}
}
void setup_custom_board_overrides(){setupFixtureBoardOverrides();custom_board_ConfigOverrides=configure;}
void baseMCUInit(){baseFixtureMCUInit();ESP_ERROR_CHECK(backend.init());check(storageRegisterStorage(STORAGE_INT_FLASH,&backend),"backend register");}
void startSentSensorRegression(){check(xTaskCreatePinnedToCore(task,"sent_sensor",8192,nullptr,3,nullptr,1)==pdPASS,"task");}
