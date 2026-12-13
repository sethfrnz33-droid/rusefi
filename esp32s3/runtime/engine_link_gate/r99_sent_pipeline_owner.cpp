// Offline synthetic SENT pulse-to-sensor integration regression. Never flash.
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
#include "native_sent_queue.h"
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
using Queue=rusefi::esp32s3::NativeSentQueue<32>;
struct Channel {
    Queue queue{20000,80000000};
    NativeSentSnapshot snapshot{20000};
    SentInput input;
    uint32_t counter=UINT32_MAX-1000, sequence=UINT32_MAX-3;
    uint64_t captured=0, published=0;
    unsigned frames=0;
    explicit Channel(SentInput i):input(i){}
    bool pulse(unsigned ticks){
        counter+=ticks*240; ++sequence; captured+=ticks*3;
        return queue.post({counter,sequence,captured,0});
    }
    void frame(unsigned mode,unsigned a,unsigned b,bool corrupt=false){
        uint8_t n[]={0,uint8_t(a>>8),uint8_t((a>>4)&15),uint8_t(a&15),uint8_t(b&15),uint8_t((b>>4)&15),uint8_t(b>>8),0};
        n[7]=crc(n,mode);
        if(corrupt){ unsigned v=0; while(v==crc(n,0)||v==crc(n,1)||v==crc(n,2))++v; n[7]=v; }
        check(pulse(56),"sync post");for(auto x:n)check(pulse(12+x),"nibble post");
    }
    void service(){
        // Fixture advances real runtime to the end of the synthetic batch.
        // Both capture and read timestamps use the rusEFI clock epoch.
        while(uint64_t(getTimeNowUs())<captured) vTaskDelay(1);
        for(unsigned i=0;i<33;++i){
            const auto r=queue.serviceOne();
            if(r==Queue::Result::Idle)break;
            if(r==Queue::Result::Fault) snapshot.invalidate();
            if(r==Queue::Result::Frame) ++frames;
            check(i<32,"bounded drain");
        }
        NativeSentReading v{};
        const uint64_t now=getTimeNowUs();
        if(queue.read(now,v)&&v.capturedUs>published){
            check(snapshot.publish(v,now),"publish decoded frame");published=v.capturedUs;
        }
        nativeSentSensorAuditUpdate(input,snapshot);
    }
    void train(unsigned mode,unsigned a,unsigned b){
        for(unsigned i=0;i<8;++i){frame(mode,a,b);service();}
    }
};
static Channel tps{SentInput::INPUT1}, pressure{SentInput::INPUT2};
void expect(SensorType type,float value,const char* why){
    const auto v=Sensor::get(type);check(v&&std::abs(v.Value-value)<0.01f,why);
}
void task(void*){
    namespace audit=rusefi::esp32s3::startup_audit;
    while(!audit::configInitialized.load(std::memory_order_acquire)||!audit::main.load())vTaskDelay(1);
    check(engine->rpmCalculator.isStopped(),"stopped");
    check(Sensor::hasSensor(SensorType::Tps1Unfiltered)&&Sensor::hasSensor(SensorType::FuelPressureHigh),"original registrations");
    vTaskDelay(pdMS_TO_TICKS(30));
    tps.captured=pressure.captured=uint64_t(getTimeNowUs());
    tps.train(0,1905,0);
    pressure.captured=uint64_t(getTimeNowUs());
    pressure.train(2,283,283);
    // Keep TPS fresh while training the second channel.
    tps.frame(0,1905,0);tps.service();
    expect(SensorType::Tps1Unfiltered,50,"pulse TPS 50 percent");
    expect(SensorType::FuelPressureHigh,1000,"pulse pressure 1000 kPa");
    const unsigned before=tps.frames;
    tps.frame(0,250,0,true);tps.service();
    check(tps.frames==before,"corrupted frame rejected");
    check(!Sensor::get(SensorType::Tps1Unfiltered),"CRC fault invalidates audit publication");
    expect(SensorType::FuelPressureHigh,1000,"pressure unaffected by TPS CRC");
    tps.train(0,250,0);expect(SensorType::Tps1Unfiltered,0,"TPS reacquired");
    pressure.queue.reportLoss();pressure.service();
    check(!Sensor::get(SensorType::FuelPressureHigh),"silent pressure capture loss");
    expect(SensorType::Tps1Unfiltered,0,"TPS independent of pressure loss");
    pressure.captured=uint64_t(getTimeNowUs());
    pressure.train(2,200,200);expect(SensorType::FuelPressureHigh,100,"pressure reacquired");
    for(unsigned i=0;i<32;++i)check(tps.pulse(12),"fill TPS queue");
    check(!tps.pulse(12),"TPS queue overflow");tps.service();
    check(!Sensor::get(SensorType::Tps1Unfiltered),"overflow invalidates TPS");
    tps.captured=uint64_t(getTimeNowUs());
    tps.train(0,1905,0);expect(SensorType::Tps1Unfiltered,50,"TPS recovered from overflow");
    vTaskDelay(pdMS_TO_TICKS(30));tps.service();pressure.service();
    check(!Sensor::get(SensorType::Tps1Unfiltered)&&!Sensor::get(SensorType::FuelPressureHigh),"no data both stale");
    ESP_LOGI("sent-sensor","SENT PIPELINE PASS | TPS frames=%u pressure frames=%u CRC, silent loss, overflow, expiry",tps.frames,pressure.frames);
    fflush(stdout);vTaskDelete(nullptr);
}
}
void setup_custom_board_overrides(){setupFixtureBoardOverrides();custom_board_ConfigOverrides=configure;}
void baseMCUInit(){baseFixtureMCUInit();ESP_ERROR_CHECK(backend.init());check(storageRegisterStorage(STORAGE_INT_FLASH,&backend),"backend register");}
void startSentSensorRegression(){check(xTaskCreatePinnedToCore(task,"sent_sensor",8192,nullptr,3,nullptr,1)==pdPASS,"task");}
