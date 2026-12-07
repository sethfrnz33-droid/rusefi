// Offline full-engine ABI trigger geometry/decoder sweep. No control tasks,
// mapped GPIO, spark or injection. This does not validate physical timing.
#if !defined(RUSEFI_ALL_MODULE_COMPILE_ONLY) || EFI_PROD_CODE
#error "Offline trigger sweep only"
#endif
#include "esp_log.h"
#include "port_microsecond_timer.h"
#include "scheduler_clock.h"
#include "engine_controller.h"
#include "engine_configuration.h"
#include "trigger_simulator.h"
#include "trigger_emulator_algo.h"
#include "auto_generated_enginetypes.h"
#include <cstdlib>
#include <cmath>
void constructNativeEngine();
namespace {
constexpr char tag[]="trigger-sweep";
struct Config final:TriggerConfiguration {
    explicit Config(trigger_config_s cfg):TriggerConfiguration("sweep "){TriggerType=cfg;VerboseTriggerSynchDetails=false;}
    bool isVerboseTriggerSynchDetails()const override{return false;}
    trigger_config_s getType()const override{return TriggerType;}
};
struct Listener final:TriggerStateListener {
    unsigned events=0,syncs=0,losses=0;
    void OnTriggerStateProperState(efitick_t,size_t) override{++events;}
    void OnTriggerSynchronization(bool,bool error) override{if(!error)++syncs;}
    void OnTriggerSynchronizationLost()override{++losses;}
    TriggerStateListener* nextListener()override{return nullptr;}
};
static TriggerWaveform shape;
struct Result{unsigned events=0,syncs=0,losses=0;bool synced=false;};
Result feed(const TriggerWaveform& s,Config& cfg,unsigned rpm,efitick_t offset) {
    TriggerDecoderBase decoder("offline sweep");Listener listener;
    constexpr trigger_event_e rise[]={SHAFT_PRIMARY_RISING,SHAFT_SECONDARY_RISING};
    constexpr trigger_event_e fall[]={SHAFT_PRIMARY_FALLING,SHAFT_SECONDARY_FALLING};
    for(unsigned rev=0;rev<12;rev++) for(unsigned j=0;j<s.getSize();j++) {
        const double angle=(rev+double(s.wave.getSwitchTime(j)))*s.getCycleDuration();
        const auto nt=offset+static_cast<efitick_t>(std::llround(angle*240000000.0/(360.0*rpm)));
        for(unsigned channel=0;channel<2;channel++) {
            if(!needEvent(j,s.wave,channel))continue;
            auto signal=s.wave.getChannelState(channel,j)==TriggerValue::RISE?rise[channel]:fall[channel];
            if(isUsefulSignal(signal,s))decoder.decodeTriggerEvent("sweep",s,&listener,cfg,signal,nt);
        }
    }
    return {listener.events,listener.syncs,listener.losses,decoder.getShaftSynchronized()};
}
void task(void*) {
    portInitMicrosecondTimer();if(!esp32s3SchedulerClockReady())std::abort();
    constructNativeEngine();engine->setConfig();initDataStructures();loadConfiguration();
    unsigned pass=0,fail=0,skip=0;uint64_t events=0;
    for(unsigned id=0;id<static_cast<unsigned>(trigger_type_e::TT_UNUSED);id++) {
        const auto type=static_cast<trigger_type_e>(id);const char* name=getTrigger_type_e(type);
        if(!name||id==88||id==89){++skip;ESP_LOGI(tag,"SKIP id=%u | undefined or board-custom placeholder",id);continue;}
        trigger_config_s tc{type,60,2};Config cfg(tc);
        ESP_LOGI(tag,"BEGIN id=%u %s",id,name);
        shape=TriggerWaveform();
        // Shape algorithms choose their own physical cycle where fixed; use a
        // cam-cycle base for the generic wheel. Skip physical pin checks.
        shape.initializeTriggerWaveform(FOUR_STROKE_CAM_SENSOR,tc,false);
        if(shape.shapeDefinitionError||!shape.getSize()) {++skip;ESP_LOGI(tag,"SKIP id=%u | no shape",id);continue;}
        bool ok=true;unsigned count=0;
        for(unsigned rpm:{200u,3000u,9000u}) {
            auto result=feed(shape,cfg,rpm,efitick_t{UINT32_MAX}-100000);
            ok=ok&&result.synced&&result.syncs>=6&&result.events>0;count+=result.events;
            if(!result.synced||result.syncs<6)ESP_LOGW(tag,"SYNC DIFF id=%u rpm=%u syncs=%u losses=%u",id,rpm,result.syncs,result.losses);
        }
        if(ok){++pass;events+=count;}else ++fail;
        ESP_LOGI(tag,"RESULT id=%u %s %s events=%u",id,name,ok?"PASS":"FAIL",count);
        vTaskDelay(1);
    }
    ESP_LOGI(tag,"TRIGGER SWEEP COMPLETE | pass=%u fail=%u skip=%u events=%llu",pass,fail,skip,(unsigned long long)events);
    vTaskDelete(nullptr);
}
}
extern "C" void app_main(){if(xTaskCreatePinnedToCore(task,"trigger_sweep",16384,nullptr,5,nullptr,1)!=pdPASS)std::abort();}
