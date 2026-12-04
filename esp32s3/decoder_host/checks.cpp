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
// Run before switching getTimeNowNt() to the physical scheduler clock.
// The 24-1 cam-speed wheel has a unique full 720-degree reference.
// A 60-2 crank-speed wheel only establishes a 360-degree reference;
// deliberately do not fabricate cam disambiguation.
unsigned prepareV8DecodedPhaseSamples(DecodedPhaseSample (&samples)[decoderPhaseCases]){
    unsigned checks=0;
    auto check=[&](bool ok){
        ++checks;
        if(!ok){std::fprintf(stderr,"decoded phase check %u failed\n",checks);std::abort();}
    };
    for(auto mode:{FOUR_STROKE_CAM_SENSOR,FOUR_STROKE_CRANK_SENSOR}){
        const int teeth=mode==FOUR_STROKE_CAM_SENSOR?24:60;
        const int missing=mode==FOUR_STROKE_CAM_SENSOR?1:2;
        for(unsigned k=0;k<decoderPhaseCases;k++){
            const unsigned requestedRpm=1000*(k+1);
            auto& shape=getTriggerCentral()->triggerShape;
            initializeSkippedToothTrigger(&shape,teeth,missing,mode,SyncEdge::RiseOnly);
            Config cfg({trigger_type_e::TT_TOOTHED_WHEEL,teeth,missing});
            TriggerDecoderBase decoder("v8-phase");
            clockTicks=0;
            shape.initializeSyncPoint(decoder,cfg);
            check(!shape.shapeDefinitionError);
            getTriggerCentral()->engineCycleEventCount=shape.getLength();
            check(shape.getLength()<=PWM_PHASE_MAX_COUNT);
            TriggerFormDetails details{};
            details.prepareEventAngles(&shape);
            decoder.resetState();
            InstantRpmCalculator calc;
            Listener listener;
            DecodedPhaseSample selected{};
            bool captured=false;
            const unsigned size=shape.getSize();
            const unsigned divider=static_cast<unsigned>(getCrankDivider(mode));
            const bool fullCycle=!shape.needsDisambiguation()&&mode==FOUR_STROKE_CAM_SENSOR;
            check(fullCycle==(mode==FOUR_STROKE_CAM_SENSOR));
            for(unsigned rev=0;rev<8*divider;rev++){
                for(unsigned j=0;j<size;j++){
                    if(!needEvent(j,shape.wave,0))continue;
                    auto signal=shape.wave.getChannelState(0,j)==TriggerValue::RISE?SHAFT_PRIMARY_RISING:SHAFT_PRIMARY_FALLING;
                    if(!isUsefulSignal(signal,shape))continue;
                    const double angle=(rev+double(shape.wave.getSwitchTime(j)))*shape.getCycleDuration();
                    clockTicks=1000000+static_cast<efitick_t>(std::llround(angle*240000000.0/(360.0*requestedRpm)));
                    auto result=decoder.decodeTriggerEvent("v8-phase",shape,&listener,cfg,signal,clockTicks);
                    if(!result){check(rev<2u*divider);continue;}
                    const auto idx=result.Value.CurrentIndex+(decoder.getSynchronizationCounter()%divider)*size;
                    check(idx<shape.getLength());
                    calc.updateInstantRpm(idx,shape,&details,idx,clockTicks);
                    if(rev<4u*divider)continue;
                    const float rpm=calc.getInstantRpm();
                    check(std::isfinite(rpm)&&std::fabs(rpm-requestedRpm)<requestedRpm*0.002f);
                    const float phase=details.eventAngles[idx];
                    check(std::isfinite(phase)&&phase>=0&&phase<720);
                    DecodedPhaseSample sample{clockTicks,rpm,phase,decoder.getShaftSynchronized(),fullCycle};
                    check(sample.ready()==fullCycle);
                    // Select a different synchronized tooth per RPM case.
                    if(!captured&&rev==7*divider&&idx>=((k*size)/decoderPhaseCases)){
                        selected=sample;captured=true;
                    }
                }
            }
            check(captured);
            if(fullCycle){check(selected.ready());samples[k]=selected;}
            else check(!selected.ready());
            // Use the same actual decoder loss path as the existing regressions.
            const unsigned oldLosses=listener.losses;
            clockTicks+=2*NT_PER_SECOND;
            decoder.decodeTriggerEvent("v8-gap",shape,&listener,cfg,SHAFT_PRIMARY_RISING,clockTicks);
            check(!decoder.getShaftSynchronized());
            check(listener.losses==oldLosses+1);
            DecodedPhaseSample afterGap{clockTicks,selected.rpm,selected.phase,decoder.getShaftSynchronized(),fullCycle};
            check(!afterGap.ready());
#ifdef ESP_PLATFORM
            chThdSleepMilliseconds(1);
#endif
        }
    }
    clockTicks=-1;
    return checks;
}

unsigned runPrimaryPhaseBench(){
    unsigned checks=0;
    auto check=[&](bool ok){
        ++checks;
        if(!ok){std::fprintf(stderr,"primary phase assertion %u failed\n",checks);std::abort();}
    };
    for(unsigned rpm:{1000u,6000u,12000u})for(int wanted:{0,1}){
        clockTicks=0;
        auto& shape=getTriggerCentral()->triggerShape;
        initializeSkippedToothTrigger(&shape,60,2,FOUR_STROKE_CRANK_SENSOR,SyncEdge::RiseOnly);
        Config cfg({trigger_type_e::TT_TOOTHED_WHEEL,60,2});
        PrimaryTriggerDecoder decoder("primary phase");
        shape.initializeSyncPoint(decoder,cfg);
        check(!shape.shapeDefinitionError&&shape.needsDisambiguation());
        getTriggerCentral()->engineCycleEventCount=shape.getLength();
        check(shape.getLength()<=PWM_PHASE_MAX_COUNT);
        TriggerFormDetails details{};
        details.prepareEventAngles(&shape);
        decoder.resetState();
        decoder.setNeedsDisambiguation(true,true);
        InstantRpmCalculator calc;
        Listener listener;
        unsigned stable=0;
        bool resolved=false;
        const unsigned size=shape.getSize();
        for(unsigned rev=0;rev<16;rev++){
            for(unsigned j=0;j<size;j++){
                if(!needEvent(j,shape.wave,0))continue;
                auto signal=shape.wave.getChannelState(0,j)==TriggerValue::RISE?SHAFT_PRIMARY_RISING:SHAFT_PRIMARY_FALLING;
                if(!isUsefulSignal(signal,shape))continue;
                const double angle=(rev+double(shape.wave.getSwitchTime(j)))*360.0;
                clockTicks=1000000+efitick_t(std::llround(angle*240000000.0/(360.0*rpm)));
                auto result=decoder.decodeTriggerEvent("primary phase",shape,&listener,cfg,signal,clockTicks);
                if(!result){check(rev<4);continue;}
                auto idx=result.Value.CurrentIndex+(decoder.getSynchronizationCounter()%2)*size;
                check(idx<shape.getLength());
                if(!resolved){
                    check(!decoder.hasSynchronizedPhase());
                    // Synthetic, already-qualified cam reference. Test actual upstream
                    // phase correction, NOT a complete VVT/cam decoder or physical cam input.
                    if(rev==8&&result.Value.CurrentIndex==0){
                        const int before=decoder.getSynchronizationCounter()%2;
                        const auto shift=decoder.syncEnginePhase(2,wanted,720);
                        check(shift==(before==wanted?0:360));
                        check(decoder.getSynchronizationCounter()%2==wanted);
                        check(decoder.hasSynchronizedPhase());
                        calc.resetInstantRpm();
                        idx=result.Value.CurrentIndex+(decoder.getSynchronizationCounter()%2)*size;
                        resolved=true;
                    }
                }
                calc.updateInstantRpm(idx,shape,&details,idx,clockTicks);
                if(rev>=12){
                    check(resolved&&decoder.getShaftSynchronized()&&decoder.hasSynchronizedPhase());
                    check(std::fabs(calc.getInstantRpm()-rpm)<rpm*0.002f);
                    ++stable;
                }
            }
        }
        check(resolved&&stable>0);
        // The production listener must invalidate phase when crank sync is lost.
        const unsigned losses=listener.losses;
        clockTicks+=2*NT_PER_SECOND;
        decoder.decodeTriggerEvent("primary phase gap",shape,&listener,cfg,SHAFT_PRIMARY_RISING,clockTicks);
        check(!decoder.getShaftSynchronized()&&listener.losses==losses+1);
        decoder.resetHasFullSync();
        check(!decoder.hasSynchronizedPhase());
        decoder.resetState();
        check(!decoder.getShaftSynchronized()&&!decoder.hasSynchronizedPhase());
#ifdef ESP_PLATFORM
        chThdSleepMilliseconds(1);
#endif
    }
    clockTicks=-1;
    return checks;
}

namespace {
struct LiveDecoderFixture {
    Config cfg{{trigger_type_e::TT_TOOTHED_WHEEL,24,1}};
    TriggerDecoderBase decoder{"live synthetic"};
    TriggerFormDetails details{};
    InstantRpmCalculator calc;
    Listener listener;
    bool prepared=false;
};
LiveDecoderFixture& liveFixture(){static LiveDecoderFixture f;return f;}
}
LiveV8Pattern prepareLiveV8Pattern(){
    clockTicks=0;
    auto& f=liveFixture();
    auto& shape=getTriggerCentral()->triggerShape;
    initializeSkippedToothTrigger(&shape,24,1,FOUR_STROKE_CAM_SENSOR,SyncEdge::RiseOnly);
    shape.initializeSyncPoint(f.decoder,f.cfg);
    if(shape.shapeDefinitionError||shape.needsDisambiguation()||shape.getLength()>PWM_PHASE_MAX_COUNT)std::abort();
    getTriggerCentral()->engineCycleEventCount=shape.getLength();
    f.details.prepareEventAngles(&shape);
    f.decoder.resetState();
    LiveV8Pattern result{};
    for(unsigned j=0;j<shape.getSize();j++){
        if(!needEvent(j,shape.wave,0))continue;
        const auto signal=shape.wave.getChannelState(0,j)==TriggerValue::RISE?SHAFT_PRIMARY_RISING:SHAFT_PRIMARY_FALLING;
        if(!isUsefulSignal(signal,shape))continue;
        if(signal!=SHAFT_PRIMARY_RISING||result.count>=64)std::abort();
        const auto fraction=shape.wave.getSwitchTime(j);
        if(!std::isfinite(fraction)||fraction<0||fraction>1||
           (result.count&&fraction<=result.fractions[result.count-1]))std::abort();
        result.fractions[result.count++]=fraction;
    }
    if(result.count!=23)std::abort();
    f.prepared=true;
    clockTicks=-1;
    return result;
}
void resetLiveV8Decoder(){
    auto& f=liveFixture();
    if(!f.prepared||clockTicks!=-1)std::abort();
    f.decoder.resetState();
    f.calc=InstantRpmCalculator{};
    f.listener=Listener{};
}
DecodedPhaseSample decodeLiveV8Tooth(int64_t timestampTicks){
    auto& f=liveFixture();
    auto& shape=getTriggerCentral()->triggerShape;
    if(!f.prepared||clockTicks!=-1)std::abort();
    DecodedPhaseSample out{timestampTicks,0,0,false,false};
    const auto result=f.decoder.decodeTriggerEvent("live-tooth",shape,&f.listener,f.cfg,SHAFT_PRIMARY_RISING,timestampTicks);
    if(!result||!f.decoder.getShaftSynchronized())return out;
    const auto idx=result.Value.CurrentIndex;
    if(idx>=shape.getLength())std::abort();
    f.calc.updateInstantRpm(idx,shape,&f.details,idx,timestampTicks);
    out.rpm=f.calc.getInstantRpm();
    out.phase=f.details.eventAngles[idx];
    out.synchronized=true;
    out.fullCycle=!shape.needsDisambiguation();
    return out;
}
#ifndef RUSEFI_WITH_DECODER_BENCH
int main(){runDecoderBench();}
#endif
