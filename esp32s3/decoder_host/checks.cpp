#include "pch.h"
#include "trigger_simulator.h"
#include "trigger_decoder_hooks.inc"
#include "decoder_checks.h"
static efitick_t clockTicks=-1;
static uint32_t lastRpm=0;
uint32_t decoderBenchLastRpm(){return lastRpm;}
int64_t decoderBenchClock(){return clockTicks;}
#ifndef RUSEFI_WITH_DECODER_BENCH
efitick_t getTimeNowNt(){return clockTicks;}
efitimeus_t getTimeNowUs(){return clockTicks/4;}
#endif
struct Config:TriggerConfiguration {
    explicit Config(trigger_config_s cfg):TriggerConfiguration("host "){TriggerType=cfg;VerboseTriggerSynchDetails=false;}
    bool isVerboseTriggerSynchDetails()const override{return false;}
    trigger_config_s getType()const override{return TriggerType;}
};
struct Listener final : TriggerStateListener {
    unsigned events=0, syncs=0, losses=0;
    void OnTriggerStateProperState(efitick_t, size_t) override {++events;}
    void OnTriggerSynchronization(bool, bool) override {++syncs;}
    void OnTriggerSynchronizationLost() override {++losses;}
    TriggerStateListener* nextListener() override {return nullptr;}
};
unsigned runDecoderBench(){
    clockTicks=0;
    unsigned checks=0;
    auto check=[&](bool b){++checks;if(!b){std::fprintf(stderr,"decoder assertion %u failed\n",checks);std::abort();}};
    for(int teeth:{12,24,36,60}) for(int missing:{1,2}) for(auto edge:{SyncEdge::RiseOnly,SyncEdge::Rise,SyncEdge::Fall}) for(efitick_t offset:{efitick_t{0},efitick_t{UINT32_MAX}-100000}) {
        TriggerWaveform shape;
        Config cfg({trigger_type_e::TT_TOOTHED_WHEEL,teeth,missing});
        initializeSkippedToothTrigger(&shape,teeth,missing,FOUR_STROKE_CRANK_SENSOR,edge);
        TriggerDecoderBase decoder("host decoder");
        clockTicks=0;
        shape.initializeSyncPoint(decoder,cfg);
        check(!shape.shapeDefinitionError);
        decoder.resetState();
        Listener listener;
        auto feed=[&](efitick_t start){
            for(int i=0;i<static_cast<int>(shape.getSize())*8;i++){
                auto j=i%shape.getSize();
                if(!needEvent(j,shape.wave,0))continue;
                auto signal=shape.wave.getChannelState(0,j)==TriggerValue::RISE?SHAFT_PRIMARY_RISING:SHAFT_PRIMARY_FALLING;
                if(!isUsefulSignal(signal,shape))continue;
                clockTicks=start+static_cast<efitick_t>(getSimulatedEventTime(shape,i));
                auto r=decoder.decodeTriggerEvent("host",shape,&listener,cfg,signal,clockTicks);
                if(i>=static_cast<int>(shape.getSize())*2){check(bool(r));check(decoder.getShaftSynchronized());check(decoder.isValidIndex(shape));}
            }
            check(decoder.getSynchronizationCounter()>=5);
            check(listener.events>0);check(listener.syncs>=5);
        };
        feed(offset);
        unsigned losses=listener.losses;
        clockTicks+=NT_PER_SECOND*2;
        decoder.decodeTriggerEvent("gap",shape,&listener,cfg,SHAFT_PRIMARY_RISING,clockTicks);
        check(!decoder.getShaftSynchronized());
        check(listener.losses==losses+1);
        feed(clockTicks+NT_PER_SECOND*2);
#ifdef ESP_PLATFORM
        chThdSleepMilliseconds(1);
#endif
    }
    const unsigned decoderChecks=checks;
    // End-to-end synthetic edge -> upstream synchronization -> upstream event-angle
    // preparation -> upstream instantaneous RPM. No physical input/output is configured.
    for(int teeth:{12,24,36,60}) for(int missing:{1,2})
    for(auto mode:{FOUR_STROKE_CAM_SENSOR,FOUR_STROKE_CRANK_SENSOR})
    for(auto edge:{SyncEdge::Rise,SyncEdge::RiseOnly}) for(int rpm:{100,500,3000,9000})
    for(efitick_t offset:{efitick_t{1000000},efitick_t{UINT32_MAX}-100000}) {
        auto* central=getTriggerCentral();
        auto& shape=central->triggerShape;
        initializeSkippedToothTrigger(&shape,teeth,missing,mode,edge);
        Config cfg({trigger_type_e::TT_TOOTHED_WHEEL,teeth,missing});
        TriggerDecoderBase decoder("pipeline");
        clockTicks=0;
        shape.initializeSyncPoint(decoder,cfg);
        check(!shape.shapeDefinitionError);
        central->engineCycleEventCount=shape.getLength();
        check(shape.getLength()<=PWM_PHASE_MAX_COUNT);
        TriggerFormDetails details{};
        details.prepareEventAngles(&shape);
        decoder.resetState();
        InstantRpmCalculator calc;
        Listener listener;
        unsigned stableSamples=0;
        const auto size=shape.getSize();
        const auto divider=static_cast<unsigned>(getCrankDivider(mode));
        for(unsigned rev=0;rev<12*divider;rev++) {
            for(unsigned j=0;j<size;j++) {
                if(!needEvent(j,shape.wave,0))continue;
                auto signal=shape.wave.getChannelState(0,j)==TriggerValue::RISE?SHAFT_PRIMARY_RISING:SHAFT_PRIMARY_FALLING;
                if(!isUsefulSignal(signal,shape))continue;
                const double angle=(rev+static_cast<double>(shape.wave.getSwitchTime(j)))*shape.getCycleDuration();
                clockTicks=offset+static_cast<efitick_t>(std::llround(angle*240000000.0/(360.0*rpm)));
                auto r=decoder.decodeTriggerEvent("pipeline",shape,&listener,cfg,signal,clockTicks);
                if(!r) {check(rev<2u*divider);continue;}
                const auto idx=r.Value.CurrentIndex+(decoder.getSynchronizationCounter()%divider)*size;
                check(idx<shape.getLength());
                calc.updateInstantRpm(idx,shape,&details,idx,clockTicks);
                if(rev>=4u*divider) {
                    if(std::fabs(calc.getInstantRpm()-rpm)>=std::max(0.1f,rpm*0.002f)) {
                        std::fprintf(stderr,"pipeline RPM mismatch: teeth=%d missing=%d mode=%d edge=%d expected=%d actual=%f idx=%zu rev=%u\n",teeth,missing,int(mode),int(edge),rpm,calc.getInstantRpm(),size_t(idx),rev);
                    }
                    check(std::fabs(calc.getInstantRpm()-rpm)<std::max(0.1f,rpm*0.002f));
                    lastRpm=static_cast<uint32_t>(std::lround(calc.getInstantRpm()));
                    ++stableSamples;
                }
            }
        }
        check(stableSamples>0);
        check(decoder.getShaftSynchronized());
        check(calc.getInstantRpmRange()<std::max(0.2f,rpm*0.004f));
#ifdef ESP_PLATFORM
        chThdSleepMilliseconds(1);
#endif
    }
    std::printf("%u integrated edge-to-RPM assertions passed\n",checks-decoderChecks);
    std::printf("%u original decoder assertions passed\n",decoderChecks);
    clockTicks=-1;
    return checks;
}
#ifndef RUSEFI_WITH_DECODER_BENCH
int main(){runDecoderBench();}
#endif
