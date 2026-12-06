#include "pch.h"
#include <cmath>
#include <new>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_memory_utils.h"
#include "os_util.h"
#include "bench_wifi.h"
#include "../../core_support/injector_checks.h"
#include "../../core_support/v8_math_checks.h"
#include "v8_tle8888_map.h"
#include "esp_timer.h"
#include "../../core_support/core_checks.h"
#include "../../core_support/trigger_checks.h"
#include "../../core_support/rpm_checks.h"
#include "esp_heap_caps.h"
#include "../../decoder_host/decoder_checks.h"
unsigned runTriggerInputQueueChecks();
unsigned runSensorConverterChecks();
unsigned runTle8888ProtocolChecks();
unsigned runTle8888ManagementChecks();
void resetBenchAlarmStats();
void printBenchTickStats();
uint32_t benchAlarmEntryLateTicks();
uint32_t benchAlarmCount();
uint32_t benchDispatchTicks(efitick_t now);
void usePhysicalSchedulerClock();
namespace {
unsigned callbacks{0};
uint32_t stage{0}, assertionCount{0}, sampleRpm{0};
uint32_t max_late{0}, basicDispatch{UINT32_MAX}, burstDispatch{UINT32_MAX}, continuousDispatch{UINT32_MAX};
bool early{false};
efitick_t deadlines[3];
uint32_t injectorChecks{0}, pulseUs{0}, stressCallbacks{0}, stressLate{0};
bool stressInvalid{false};
efitick_t stressDeadlines[32];
constexpr unsigned continuousTotal=192000, lookahead=16;
constexpr efitick_t eventSpacing=1250; // 312.5 us, 3200 events/s
efitick_t continuousStart=0;
uint32_t continuousCount{0},continuousLate{0},over5{0},over10{0},loadCount{0},pollDelta{0},loadPulse{0};
bool continuousError{false};
// Engine counters are private to core 1. The executor already holds its local
// scheduler lock when invoking callbacks; only task-side reads need that lock.
template<class T> T readLocal(const T& value){chibios_rt::CriticalSectionLocker lock;return value;}
portMUX_TYPE telemetryMux=portMUX_INITIALIZER_UNLOCKED;
BenchTelemetry published{};
uint32_t cachedInternal=0,cachedPsram=0;
void refreshHeap(){cachedInternal=heap_caps_get_free_size(MALLOC_CAP_INTERNAL);cachedPsram=heap_caps_get_free_size(MALLOC_CAP_SPIRAM);}
void publish(){
    BenchTelemetry next{};
    const auto seconds=uint32_t(esp_timer_get_time()/1000000);
    {
        chibios_rt::CriticalSectionLocker lock;
        next={seconds,sampleRpm,assertionCount,callbacks,max_late,cachedInternal,cachedPsram,stage,0,injectorChecks,pulseUs,stressCallbacks,stressLate,continuousCount,continuousLate,over5,over10,loadCount,pollDelta,loadPulse};
    }
    // No nested engine/telemetry locks, and never called from the ISR.
    portENTER_CRITICAL(&telemetryMux);
    published=next;
    portEXIT_CRITICAL(&telemetryMux);
}
void continuousEvent(unsigned index) {
    const auto now=getTimeNowNt();
    const auto delta=now-(continuousStart+efitick_t(index)*eventSpacing);
    if(delta<0 || continuousCount!=index) {
        continuousError = true;
    } else {
        if(delta>continuousLate){
            continuousDispatch = benchDispatchTicks(now);
            continuousLate = uint32_t(delta);
        }
        if(delta>20)over5 = over5+1;
        if(delta>40)over10 = over10+1;
    }
    const unsigned next=index+lookahead;
    // The upstream executor supports reentrant scheduling from its callbacks.
    if(next<continuousTotal && !___engine.scheduler.schedule("continuous",nullptr,continuousStart+efitick_t(next)*eventSpacing,action_s::make<continuousEvent>(next)))
        continuousError = true;
    continuousCount = continuousCount+1;
}
// Additional memory-only output routing test. 16 independent on/off channels.
// Channel pair timings are synthetic; no actuator registers or GPIO are written.
uint8_t v8Shadow[2]{};
unsigned v8Edges=0;
bool v8Fault=false;
void v8LogicalEdge(unsigned encoded){
    const unsigned cylinder=(encoded>>2)&7u;
    const bool ignition=(encoded&2u)!=0,on=(encoded&1u)!=0;
    const auto c=v8DirectChannel(cylinder,ignition);
    const uint8_t mask=uint8_t(1u<<(c.input-1));
    if(bool(v8Shadow[c.chip]&mask)==on)v8Fault=true;
    if(on)v8Shadow[c.chip]|=mask;else v8Shadow[c.chip]&=uint8_t(~mask);
    ++v8Edges;
}
void runV8RoutingBench(){
    auto& scheduler=___engine.scheduler;
    constexpr unsigned order[]={0,7,6,1,5,4,3,2}; // synthetic LS-style fixture, not default tune
    for(unsigned cycle=0;cycle<100;cycle++){
        const auto start=getTimeNowNt()+US2NT(3000);
        TimedAction actions[32]{};
        unsigned n=0;
        for(unsigned i=0;i<8;i++){
            const unsigned cyl=order[i];
            for(unsigned kind=0;kind<2;kind++){
                const unsigned code=(cyl<<2)|(kind<<1);
                const unsigned offset=i*900+kind*150;
                actions[n++]={start+US2NT(offset),action_s::make<v8LogicalEdge>(code|1u)};
                actions[n++]={start+US2NT(offset+1800+kind*250),action_s::make<v8LogicalEdge>(code)};
            }
        }
        if(!scheduler.scheduleTogether("v8-logical",actions,n))std::abort();
        const auto began=xTaskGetTickCount();
        while(readLocal(v8Edges)<(cycle+1)*32 && xTaskGetTickCount()-began<pdMS_TO_TICKS(1000))vTaskDelay(1);
        {chibios_rt::CriticalSectionLocker lock;
         if(v8Edges!=(cycle+1)*32 || v8Fault || v8Shadow[0] || v8Shadow[1])std::abort();}
    }
    ESP_LOGI("rusEFI","DUAL TLE8888 LOGICAL PASS | edges=%u | channels=16 | outputs off",v8Edges);
}
// Separate calculated sequence fixture using the original firing order and
// engine math. Absolute deadlines feed the existing executor; no physical pins.
efitick_t calcDue[32]{},calcOn[16]{};
uint32_t calcEdges=0,calcMaxLate=0,calcMaxWidthError=0;
bool calcFault=false;
uint16_t calcActive=0;
void calcEdge(unsigned index){
    const auto now=getTimeNowNt();
    const auto late=now-calcDue[index];
    if(late<0){calcFault=true;return;}
    if(uint64_t(late)>calcMaxLate)calcMaxLate=uint32_t(late);
    const unsigned channel=index/2;
    const uint16_t mask=uint16_t(1u<<channel);
    if(!(index&1)){
        if(calcActive&mask)calcFault=true;
        calcActive|=mask;calcOn[channel]=now;
    }else{
        if(!(calcActive&mask))calcFault=true;
        calcActive&=uint16_t(~mask);
        auto error=(now-calcOn[channel])-(calcDue[index]-calcDue[index-1]);
        if(error<0)error=-error;
        if(uint64_t(error)>calcMaxWidthError)calcMaxWidthError=uint32_t(error);
    }
    // Same logical chip mapping exercised in the original routing fixture.
    v8LogicalEdge(((channel%8)<<2)|((channel>=8)?2u:0u)|((index&1)?0u:1u));
    ++calcEdges;
}
void runCalculatedV8Bench(){
    const unsigned originalEdges=v8Edges;
    for(unsigned cycle=0;cycle<100;cycle++){
        const unsigned rpm=1000+(cycle%12)*1000;
        const double oneDegreeUs=60000000.0/(double(rpm)*360.0);
        const auto base=getTimeNowNt()+US2NT(3000+uint32_t(720*oneDegreeUs));
        TimedAction actions[32]{};
        for(unsigned i=0;i<8;i++){
            const auto m=v8CalculatedPulse(i,rpm,cycle);
            const double tdc=double(i)*90.0;
            // Fixture uses end-of-injection at 360 degrees after compression TDC.
            const auto fuelEnd=base+efitick_t(std::llround((tdc+360.0)*oneDegreeUs*4.0));
            const auto sparkEnd=base+efitick_t(std::llround((tdc-m.advance)*oneDegreeUs*4.0));
            const auto fuelWidth=efitick_t(std::llround(m.fuelMs*4000.0));
            const auto dwellWidth=efitick_t(std::llround(m.dwellMs*4000.0));
            if(fuelWidth<=0||dwellWidth<=0||fuelWidth>=efitick_t(720*oneDegreeUs*4)||dwellWidth>=efitick_t(720*oneDegreeUs*4))std::abort();
            const unsigned f=m.cylinder*2,s=(8+m.cylinder)*2;
            calcDue[f]=fuelEnd-fuelWidth;calcDue[f+1]=fuelEnd;
            calcDue[s]=sparkEnd-dwellWidth;calcDue[s+1]=sparkEnd;
        }
        for(unsigned j=0;j<32;j++)actions[j]={calcDue[j],action_s::make<calcEdge>(j)};
        if(!___engine.scheduler.scheduleTogether("v8-calculated",actions,32))std::abort();
        const auto began=xTaskGetTickCount();
        while(readLocal(calcEdges)<(cycle+1)*32 && xTaskGetTickCount()-began<pdMS_TO_TICKS(1000))vTaskDelay(1);
        {chibios_rt::CriticalSectionLocker lock;
         if(calcEdges!=(cycle+1)*32||calcFault||calcActive||v8Fault||v8Shadow[0]||v8Shadow[1])std::abort();}
    }
    if(v8Edges-originalEdges!=3200)std::abort();
    ESP_LOGI("rusEFI","CALCULATED V8 PASS | edges=%u | 1000-12000 RPM | max edge late=%.2f us | max pulse error=%.2f us",
        (unsigned)calcEdges,calcMaxLate/4.0,calcMaxWidthError/4.0);
}
// Replay a recorded synchronized tooth on the physical timer. Prepare the
// floating-point math in the engine task; only the atomic enqueue is in ISR.
// No live GPIO or production FuelSchedule/SparkLogic controller here.
DecodedPhaseSample phaseSamples[decoderPhaseCases]{};
efitick_t replayReference=0,replayRelative[32]{};
bool replayReady=false,replayFault=false;
unsigned replayReferences=0;
void replayDecodedTooth(unsigned){
    if(!replayReady){replayFault=true;return;}
    TimedAction actions[32]{};
    for(unsigned j=0;j<32;j++){
        calcDue[j]=replayReference+replayRelative[j];
        actions[j]={calcDue[j],action_s::make<calcEdge>(j)};
    }
    if(!___engine.scheduler.scheduleTogether("decoded-v8",actions,32))replayFault=true;
    ++replayReferences;
}
void runDecodedV8Replay(){
    const auto priorEdges=calcEdges;
    calcMaxLate=0;calcMaxWidthError=0;
    for(unsigned cycle=0;cycle<100;cycle++){
        const auto& sample=phaseSamples[cycle%decoderPhaseCases];
        if(!sample.ready()||!std::isfinite(sample.phase)||!std::isfinite(sample.rpm))std::abort();
        const unsigned rpm=static_cast<unsigned>(std::lround(sample.rpm));
        const double ticksPerDegree=240000000.0/(360.0*sample.rpm);
        // The fixture uses the decoded sync point as compression TDC for
        // cylinder 1; this is NOT a real engine's calibrated trigger offset.
        // Plan a full future cycle so every pair has adequate enqueue lead.
        const double origin=1440.0-double(sample.phase);
        for(unsigned i=0;i<8;i++){
            const auto m=v8CalculatedPulse(i,rpm,cycle);
            const double tdc=origin+90.0*i;
            const auto fuelEnd=efitick_t(std::llround((tdc+360.0)*ticksPerDegree));
            const auto sparkEnd=efitick_t(std::llround((tdc-m.advance)*ticksPerDegree));
            const auto fuelWidth=efitick_t(std::llround(m.fuelMs*4000.0));
            const auto dwellWidth=efitick_t(std::llround(m.dwellMs*4000.0));
            if(fuelWidth<=0||dwellWidth<=0||fuelWidth>=720*ticksPerDegree||dwellWidth>=720*ticksPerDegree)std::abort();
            const unsigned f=m.cylinder*2,s=(8+m.cylinder)*2;
            replayRelative[f]=fuelEnd-fuelWidth;replayRelative[f+1]=fuelEnd;
            replayRelative[s]=sparkEnd-dwellWidth;replayRelative[s+1]=sparkEnd;
            if(replayRelative[f]<US2NT(1000)||replayRelative[s]<US2NT(1000))std::abort();
        }
        replayReady=sample.ready();
        replayReference=getTimeNowNt()+US2NT(3000);
        if(!___engine.scheduler.schedule("decoded-tooth",nullptr,replayReference,action_s::make<replayDecodedTooth>(0u)))std::abort();
        const auto began=xTaskGetTickCount();
        const unsigned expected=priorEdges+(cycle+1)*32;
        while(readLocal(calcEdges)<expected&&xTaskGetTickCount()-began<pdMS_TO_TICKS(1000))vTaskDelay(1);
        {chibios_rt::CriticalSectionLocker lock;
         if(calcEdges!=expected||replayReferences!=cycle+1||replayFault||calcFault||calcActive||v8Fault||v8Shadow[0]||v8Shadow[1])std::abort();
         replayReady=false;}
    }
    ESP_LOGI("rusEFI","DECODED V8 REPLAY PASS | references=%u | edges=%u | max edge late=%.2f us | max pulse error=%.2f us",
        replayReferences,(unsigned)(calcEdges-priorEdges),calcMaxLate/4.0,calcMaxWidthError/4.0);
}
// Hardware-timed synthetic teeth, delivered through a bounded single-core ring
// to the original decoder in engine task context. No input or output GPIO.
LiveV8Pattern livePattern{};
constexpr unsigned liveRingSize=128,liveCycles=24;
efitick_t liveRing[liveRingSize]{},liveOffsets[64]{};
efitick_t liveStart=0,livePeriod=0;
unsigned liveRead=0,liveWrite=0,liveTotal=0;
bool liveFault=false;
uint32_t liveToothLate=0,liveQueueHigh=0;
efitick_t liveToothDeadline(unsigned index){
    return liveStart+efitick_t(index/livePattern.count)*livePeriod+liveOffsets[index%livePattern.count];
}
void liveToothEvent(unsigned index){
    const auto now=getTimeNowNt();
    const auto late=now-liveToothDeadline(index);
    if(late<0||index!=liveWrite||liveWrite-liveRead>=liveRingSize){liveFault=true;return;}
    if(uint64_t(late)>liveToothLate)liveToothLate=uint32_t(late);
    liveRing[liveWrite%liveRingSize]=now;
    ++liveWrite;
    if(liveWrite-liveRead>liveQueueHigh)liveQueueHigh=liveWrite-liveRead;
    const auto next=index+1;
    if(next<liveTotal&&!___engine.scheduler.schedule("live-tooth",nullptr,liveToothDeadline(next),action_s::make<liveToothEvent>(next)))liveFault=true;
}
bool popLiveTooth(efitick_t& timestamp,unsigned* queued=nullptr){
    chibios_rt::CriticalSectionLocker lock;
    if(liveFault)std::abort();
    if(liveRead==liveWrite)return false;
    if(queued)*queued=liveWrite-liveRead;
    timestamp=liveRing[liveRead%liveRingSize];++liveRead;
    return true;
}
// A full future engine cycle is planned from a newly decoded reference.
// Deliberately allow ample queue lead for the task's 10 ms RTOS tick.
// This is not tooth-by-tooth correction of previously queued edges.
void enqueueLiveCalculatedCycle(const DecodedPhaseSample& sample,unsigned step){
    if(!sample.ready()||!std::isfinite(sample.rpm)||!std::isfinite(sample.phase)||sample.phase<0||sample.phase>=720)std::abort();
    const unsigned rpm=std::clamp(static_cast<unsigned>(std::lround(sample.rpm)),1000u,12000u);
    const double ticksPerDegree=240000000.0/(360.0*sample.rpm);
    const double origin=2160.0-double(sample.phase);
    TimedAction actions[32]{};
    for(unsigned i=0;i<8;i++){
        const auto m=v8CalculatedPulse(i,rpm,step);
        const double tdc=origin+90.0*i;
        const auto fuelEnd=sample.timestampTicks+efitick_t(std::llround((tdc+360.0)*ticksPerDegree));
        const auto sparkEnd=sample.timestampTicks+efitick_t(std::llround((tdc-m.advance)*ticksPerDegree));
        const auto fuelWidth=efitick_t(std::llround(m.fuelMs*4000.0));
        const auto dwellWidth=efitick_t(std::llround(m.dwellMs*4000.0));
        if(fuelWidth<=0||dwellWidth<=0||fuelWidth>=720*ticksPerDegree||dwellWidth>=720*ticksPerDegree)std::abort();
        const unsigned f=m.cylinder*2,s=(8+m.cylinder)*2;
        calcDue[f]=fuelEnd-fuelWidth;calcDue[f+1]=fuelEnd;
        calcDue[s]=sparkEnd-dwellWidth;calcDue[s+1]=sparkEnd;
    }
    const auto now=getTimeNowNt();
    for(unsigned i=0;i<32;i++){
        if(calcDue[i]<now+US2NT(1000))std::abort();
        actions[i]={calcDue[i],action_s::make<calcEdge>(i)};
    }
    if(!___engine.scheduler.scheduleTogether("live-calculated",actions,32))std::abort();
}
void runLiveV8Bench(){
    const unsigned firstEdges=calcEdges;
    calcMaxLate=0;calcMaxWidthError=0;
    unsigned totalTeeth=0,totalCycles=0;
    float maxRpmError=0;
    uint32_t worstToothLate=0,peakQueue=0;
    for(unsigned nominal:{1000u,6000u,12000u}){
        resetLiveV8Decoder();
        liveRead=0;liveWrite=0;liveFault=false;liveToothLate=0;liveQueueHigh=0;
        livePeriod=480000000LL/nominal;
        for(unsigned i=0;i<livePattern.count;i++)
            liveOffsets[i]=efitick_t(std::llround(double(livePeriod)*livePattern.fractions[i]));
        liveTotal=liveCycles*livePattern.count;
        liveStart=getTimeNowNt()+US2NT(5000);
        const unsigned before=calcEdges;
        unsigned consumed=0,batches=0;
        if(!___engine.scheduler.schedule("live-tooth",nullptr,liveToothDeadline(0),action_s::make<liveToothEvent>(0u)))std::abort();
        const auto began=esp_timer_get_time();
        while(consumed<liveTotal||readLocal(calcEdges)<before+96){
            efitick_t timestamp;
            while(popLiveTooth(timestamp)){
                ++consumed;
                const auto sample=decodeLiveV8Tooth(timestamp);
                if(consumed<4*livePattern.count)continue;
                if(!sample.ready()||!std::isfinite(sample.rpm))std::abort();
                const float error=100.0f*std::fabs(sample.rpm-float(nominal))/float(nominal);
                if(error>5.0f)std::abort();
                maxRpmError=std::max(maxRpmError,error);
                // Use the newest decoded tooth when the previous batch is drained.
                // At most one outstanding 32-edge batch plus one tooth in the pool.
                if(batches<3&&readLocal(calcEdges)==before+batches*32){
                    enqueueLiveCalculatedCycle(sample,totalCycles);
                    ++batches;++totalCycles;
                }
            }
            if(readLocal(liveFault)||readLocal(calcFault)||esp_timer_get_time()-began>6000000)std::abort();
            if(consumed<liveTotal||readLocal(calcEdges)<before+96)vTaskDelay(1);
        }
        {chibios_rt::CriticalSectionLocker lock;
         if(consumed!=liveTotal||liveWrite!=liveTotal||liveRead!=liveWrite||batches!=3||
            calcEdges!=before+96||calcActive||v8Fault||v8Shadow[0]||v8Shadow[1])std::abort();}
        totalTeeth+=consumed;
        worstToothLate=std::max(worstToothLate,liveToothLate);
        peakQueue=std::max(peakQueue,liveQueueHigh);
        ESP_LOGI("rusEFI","LIVE V8 CASE PASS | RPM=%u | teeth=%u | calculated edges=96",nominal,consumed);
    }
    ESP_LOGI("rusEFI","LIVE V8 PASS | teeth=%u | batches=%u | edges=%u | max RPM error=%.3f%% | tooth late=%.2f us | output late=%.2f us | pulse error=%.2f us | queue peak=%u",
        totalTeeth,totalCycles,(unsigned)(calcEdges-firstEdges),double(maxRpmError),
        worstToothLate/4.0,calcMaxLate/4.0,calcMaxWidthError/4.0,static_cast<unsigned>(peakQueue));
}
// Continuous changing-speed fixture, entirely memory-only.
// The waveform generator is independent of the output planner. The planner
// sees only decoder samples and changing synthetic load, never future teeth.
constexpr unsigned rampCycles=108,rampPulses=90,rampTeethPerCycle=23;
efitick_t rampStarts[rampCycles+1]{},rampStart=0;
uint32_t rampOffsets[rampCycles][rampTeethPerCycle]{};
float rampTruthRpmStart[rampCycles]{},rampTruthRpmDelta[rampCycles]{};
double rampTruthRatio[rampCycles]{};
TaskHandle_t rampOwner=nullptr;
unsigned rampConsumed=0;
uint32_t rampLate=0;
struct RampPulse {
    bool used=false,started=false,done=false;
    unsigned channel=0;
    efitick_t open=0,close=0,actualOpen=0,actualClose=0;
    double targetClosePhase=0;
    unsigned lastPredictionTooth=0;
    efitick_t lastPredictionStamp=0;
    float lastPredictionRpm=0;
    double lastPredictionPhase=0;
    unsigned predictionRevisions=0;
};
RampPulse rampSlots[32]{};
// Dedicated scheduling records only for the synthetic ramp. They are never
// copied with the pulse snapshots and are reused only after both edges finish.
scheduling_s rampOpenRecords[32]{},rampCloseRecords[32]{};
struct RampPlan {
    unsigned queued=0;
    unsigned newestSlot=32;
    bool prepared=false;
    unsigned channel=0;
    efitick_t width=0,lastClose=0;
    double endPhase=0;
};
RampPlan rampPlans[16]{};
uint16_t rampActive=0;
uint32_t rampCompletedMask=0,rampPendingMask=0,rampUsedMask=0;
unsigned rampEdges=0,rampPeakPairs=0;
bool rampFault=false;
void wakeRampOwner(){
    if(xPortInIsrContext()){
        BaseType_t woken=pdFALSE;
        vTaskNotifyGiveFromISR(rampOwner,&woken);
        if(woken)portYIELD_FROM_ISR();
    }else xTaskNotifyGive(rampOwner);
}
efitick_t rampToothDue(unsigned i){
    return rampStart+rampStarts[i/rampTeethPerCycle]+rampOffsets[i/rampTeethPerCycle][i%rampTeethPerCycle];
}
void rampToothEvent(unsigned i){
    const auto now=getTimeNowNt();
    const auto late=now-rampToothDue(i);
    if(late<0||i!=liveWrite||liveWrite-liveRead>=liveRingSize){rampFault=true;wakeRampOwner();return;}
    if(uint64_t(late)>rampLate)rampLate=uint32_t(late);
    liveRing[liveWrite%liveRingSize]=now;++liveWrite;
    if(liveWrite-liveRead>liveQueueHigh)liveQueueHigh=liveWrite-liveRead;
    if(i+1<rampCycles*rampTeethPerCycle&&
        !___engine.scheduler.schedule("ramp-tooth",nullptr,rampToothDue(i+1),action_s::make<rampToothEvent>(i+1)))
        rampFault=true;
    wakeRampOwner();
}
void rampPulseEdge(unsigned encoded){
    const unsigned slot=encoded/2;
    const bool close=(encoded&1)!=0;
    auto& p=rampSlots[slot];
    const auto now=getTimeNowNt();
    const uint16_t mask=uint16_t(1u<<p.channel);
    if(!p.used||p.done||now<(close?p.close:p.open)){rampFault=true;wakeRampOwner();return;}
    if(!close){
        if(p.started||(rampActive&mask))rampFault=true;
        p.started=true;p.actualOpen=now;rampActive|=mask;
        rampPendingMask&=~(uint32_t(1u)<<slot);
    }else{
        if(!p.started||!(rampActive&mask))rampFault=true;
        p.actualClose=now;p.done=true;rampActive&=uint16_t(~mask);
        rampCompletedMask|=uint32_t(1u)<<slot;
    }
    v8LogicalEdge(((p.channel%8)<<2)|((p.channel>=8)?2u:0u)|(close?0u:1u));
    ++rampEdges;
    if(close||rampFault)wakeRampOwner();
}
// Caller holds the existing recursive scheduler lock. Insert the closing
// callback first; if opening cannot be queued, remove closing and fail the bench.
// This is exclusively a memory-only fixture, not an actuator driver.
bool queueRampPair(unsigned slot,efitick_t open,efitick_t close){
    auto& scheduler=___engine.scheduler;
    if(rampOpenRecords[slot].action||rampCloseRecords[slot].action||open<=getTimeNowNt()+US2NT(40)||close<=open)return false;
    if(!scheduler.schedule("ramp-close",&rampCloseRecords[slot],close,action_s::make<rampPulseEdge>(slot*2+1)))return false;
    if(open<=getTimeNowNt()+US2NT(16)||!scheduler.schedule("ramp-open",&rampOpenRecords[slot],open,action_s::make<rampPulseEdge>(slot*2))){
        scheduler.cancel(&rampCloseRecords[slot]);return false;
    }
    return true;
}
// Independent waveform truth, only used to score completed pulses.
// Speed is piecewise constant per generator cycle, with <=~6% changes.
double rampTruthPhase(efitick_t stamp,double offset){
    const auto t=stamp-rampStart;
    if(t<0||t>=rampStarts[rampCycles])std::abort();
    unsigned lo=0,hi=rampCycles;
    while(lo+1<hi){const unsigned mid=(lo+hi)/2;if(rampStarts[mid]<=t)lo=mid;else hi=mid;}
    const double u=double(t-rampStarts[lo])/double(rampStarts[lo+1]-rampStarts[lo]);
    const double d=rampTruthRatio[lo];
    const double fraction=std::fabs(d)<1e-9?u:std::expm1(u*std::log1p(d))/d;
    return 720.0*(double(lo)+fraction)-offset;
}
// Causal cycle-profile predictor for the memory-only ramp fixture. The
// interval ring uses decoded angle increments and observed timestamps only.
// A median of five same-phase interval ratios estimates speed trend while
// limiting the influence of individual late tooth callbacks.
struct RampPhasePredictor {
    static constexpr unsigned N=23;
    float angles[N]{},ticks[N]{},ratios[5]{};
    float cumulativeAngle[N+1]{},cumulativeTicks[N+1]{};
    unsigned head=0,count=0,ratioHead=0,ratioCount=0;
    bool ready=false,strongTrend=false;
    float scale=1.0f;
    void observe(float angle,efitick_t elapsed){
        strongTrend=false;
        if(!std::isfinite(angle)||angle<=0||elapsed<=0){ready=false;return;}
        if(count==N&&std::fabs(angles[head]-angle)<0.1f&&ticks[head]>0){
            ratios[ratioHead]=float(elapsed)/ticks[head];
            ratioHead=(ratioHead+1)%5;
            if(ratioCount<5)++ratioCount;
        }else if(count==N){ratioCount=0;ratioHead=0;}
        angles[head]=angle;ticks[head]=float(elapsed);
        head=(head+1)%N;if(count<N)++count;
        ready=count==N&&ratioCount==5;
        if(!ready)return;
        float sorted[5];
        for(unsigned i=0;i<5;i++)sorted[i]=ratios[i];
        for(unsigned i=1;i<5;i++){float x=sorted[i];unsigned j=i;while(j&&sorted[j-1]>x){sorted[j]=sorted[j-1];--j;}sorted[j]=x;}
        scale=std::clamp(sorted[2],0.90f,1.10f);
        cumulativeAngle[0]=cumulativeTicks[0]=0;
        for(unsigned i=0;i<N;i++){
            unsigned idx=(head+i)%N;
            cumulativeAngle[i+1]=cumulativeAngle[i]+angles[idx];
            cumulativeTicks[i+1]=cumulativeTicks[i]+ticks[idx]*scale;
        }
        if(std::fabs(cumulativeAngle[N]-720.0f)>0.2f)ready=false;
        // Require a meaningful median trend and agreement of the middle
        // three ratios before relying more strongly on the cycle history.
        strongTrend=ready&&std::fabs(scale-1.0f)>0.025f&&sorted[3]-sorted[1]<0.02f;
    }
    float predict(float remaining,float ticksPerDegree,bool fastRate)const{
        const float baseline=remaining*ticksPerDegree;
        if(!ready||remaining<=0||remaining>cumulativeAngle[N]||(fastRate&&!strongTrend))return baseline;
        unsigned lo=0,hi=N;
        while(lo+1<hi){unsigned mid=(lo+hi)/2;if(cumulativeAngle[mid]<=remaining)lo=mid;else hi=mid;}
        const float fraction=(remaining-cumulativeAngle[lo])/(cumulativeAngle[hi]-cumulativeAngle[lo]);
        const float profile=cumulativeTicks[lo]+fraction*(cumulativeTicks[hi]-cumulativeTicks[lo]);
        // Blend with local speed so abrupt, non-repeating transients do not
        // rely entirely on the previous cycle. No future generator data.
        const float weight=strongTrend?0.9f:0.5f;
        return (1.0f-weight)*baseline+weight*std::clamp(profile,0.90f*baseline,1.10f*baseline);
    }
};
void runContinuousV8Ramp(bool smooth){
    if(livePattern.count!=rampTeethPerCycle)std::abort();
    resetLiveV8Decoder();
    ESP_LOGI("rusEFI","RAMP WAVEFORM | %s | same channel/pulse counts and timing checks",smooth?"continuous RPM":"original stepped RPM");
    auto rpmAtBoundary=[](unsigned k){
        const double factor=k<8?0.0:k<48?double(k-8)/40.0:k<56?1.0:k<96?double(96-k)/40.0:0.0;
        return 1000.0*std::pow(12.0,factor);
    };
    rampStarts[0]=0;
    for(unsigned k=0;k<rampCycles;k++){
        // Preserve the original stepped fixture exactly. The additional fixture
        // interpolates RPM continuously as a function of crank angle, using
        // the analytic time integral and its inverse for independent scoring.
        const double rpm=rpmAtBoundary(k);
        const double d=smooth?rpmAtBoundary(k+1)/rpm-1.0:0.0;
        const bool varying=std::fabs(d)>=1e-9;
        const double logRatio=varying?std::log1p(d):0.0;
        const double integral=varying?logRatio/d:1.0;
        const auto period=efitick_t(std::llround(480000000.0/rpm*integral));
        rampStarts[k+1]=rampStarts[k]+period;
        rampTruthRatio[k]=d;
        const double normalizedRpm=480000000.0/double(period)*integral;
        rampTruthRpmStart[k]=varying?float(normalizedRpm):480000000.0f/float(period);
        rampTruthRpmDelta[k]=float(normalizedRpm*d);
        for(unsigned j=0;j<rampTeethPerCycle;j++){
            const double fraction=livePattern.fractions[j];
            const double u=varying?std::log1p(d*fraction)/logRatio:fraction;
            rampOffsets[k][j]=uint32_t(std::llround(double(period)*u));
            if(j&&rampOffsets[k][j]<=rampOffsets[k][j-1])std::abort();
        }
    }
    liveRead=liveWrite=0;liveQueueHigh=0;liveFault=false;
    rampConsumed=0;rampEdges=0;rampFault=false;rampLate=0;rampActive=0;rampPeakPairs=0;rampCompletedMask=0;rampPendingMask=0;rampUsedMask=0;
    for(auto& p:rampSlots)p=RampPulse{};
    for(auto& p:rampPlans)p=RampPlan{};
    rampOwner=xTaskGetCurrentTaskHandle();
    ulTaskNotifyTake(pdTRUE,0);
    const unsigned pollsBefore=benchOutputPolls(),edgesBefore=v8Edges;
    unsigned closed=0,perChannel[16]{},referenceCycle=0;
    bool havePhase=false;
    double previousPhase=0,unwrapped=0,truthOffset=0;
    // Bench-only causal estimate from decoded tooth angles and timestamps.
    // Three intervals suppress timestamp jitter without using generator truth.
    double phaseHistory[4]{};
    efitick_t stampHistory[4]{};
    unsigned historyCount=0;
    float maxEstimatorRpmError=0;
    RampPhasePredictor predictor;
    efitick_t previousStamp=0;
    double phaseSum[2]{},phasePeak[2]{};
    unsigned phaseCount[2]{};
    double maxPhaseError=0,maxRpmError=0,maxPredictionPhaseError=0,maxDispatchPhaseError=0;
    unsigned worstChannel=0; double worstTarget=0,worstPredicted=0,worstActual=0;
    unsigned retimedPairs=0,retimeGuardSkips=0,retimeOverlapSkips=0;
    uint32_t maxEdgeLate=0,maxWidthError=0,maxTaskDelay=0;
    efitick_t minCommitLead=INT64_MAX;
    float maxCommitHorizonUs=0;
    unsigned pendingSnapshots=0,backlogRetimePasses=0,fastRateSelections=0,strongTrendSelections=0;
    unsigned reservationPrunes=0,reservationPredictions=0;
    RampPulse worstPulse{};
    struct RetimeStats {unsigned visits=0,small=0,guard=0,overlap=0,changed=0;};
    RetimeStats retimeStats[32]{},worstRetimeStats{};
    struct CompletedRecord { RampPulse pulse; RetimeStats stats; };
    auto* completedRecords=static_cast<CompletedRecord*>(heap_caps_malloc(sizeof(CompletedRecord)*16*rampPulses,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!completedRecords)std::abort();
    unsigned olderPairVisits=0;
    // R32: elapsed wall-time profiling, including ISR/preemption. No hot-path logging.
    uint32_t peakQueueAge=0,peakDecode=0,peakEstimate=0,peakCollect=0,peakPlan=0,peakWork=0,peakOuterCollect=0,peakNotify=0;
    unsigned profileCount=0,over435=0,peakPopDepth=0;
    uint64_t totalWork=0,totalPlan=0;
    auto profileMax=[](uint32_t& peak,efitick_t elapsed){if(elapsed>=0)peak=std::max(peak,uint32_t(elapsed));};
    auto printRampProfile=[&](){
        ESP_LOGI("rusEFI","RAMP PROFILE | samples=%u | queue age max=%.2f us | decode max=%.2f us | estimator max=%.2f us | collect max=%.2f us | planner max=%.2f us | total tooth max=%.2f us | outer collect max=%.2f us | notify wait max=%.2f us",
            profileCount,peakQueueAge/4.0,peakDecode/4.0,peakEstimate/4.0,peakCollect/4.0,peakPlan/4.0,peakWork/4.0,peakOuterCollect/4.0,peakNotify/4.0);
        ESP_LOGI("rusEFI","RAMP PROFILE LOAD | completed teeth=%u | mean work=%.2f us | mean planner=%.2f us | work over 435 us=%u | pop depth peak=%u | ring peak=%u",
            profileCount,profileCount?double(totalWork)/4.0/profileCount:0.0,profileCount?double(totalPlan)/4.0/profileCount:0.0,over435,peakPopDepth,(unsigned)readLocal(liveQueueHigh));
    };
    rampStart=getTimeNowNt()+US2NT(5000);
    if(!___engine.scheduler.schedule("ramp-tooth",nullptr,rampToothDue(0),action_s::make<rampToothEvent>(0u)))std::abort();
    const auto wallStart=esp_timer_get_time();
    // Release completed slots in task context. The ISR never uses floating point.
    auto collect=[&](){
        for(;;){
            RampPulse p;unsigned s=32;
            {chibios_rt::CriticalSectionLocker lock;
             if(!rampCompletedMask)break;
             s=unsigned(__builtin_ctz(rampCompletedMask));
             if(!rampSlots[s].used||!rampSlots[s].done||rampOpenRecords[s].action||rampCloseRecords[s].action)std::abort();
             p=rampSlots[s];rampSlots[s].used=false;
             rampCompletedMask&=~(uint32_t(1u)<<s);
             rampUsedMask&=~(uint32_t(1u)<<s);}
            ++closed;++perChannel[p.channel];
            const auto a=p.actualOpen-p.open,b=p.actualClose-p.close;
            if(a<0||b<0||p.actualClose<=p.actualOpen)std::abort();
            maxEdgeLate=std::max(maxEdgeLate,uint32_t(std::max(a,b)));
            const auto delta=(p.actualClose-p.actualOpen)-(p.close-p.open);
            maxWidthError=std::max(maxWidthError,uint32_t(delta<0?-delta:delta));
            if(closed>16*rampPulses)std::abort();
            // Store completed pulses for independent scoring after the timed run.
            new (&completedRecords[closed-1]) CompletedRecord{p,retimeStats[s]};
        }
    };
    while(rampConsumed<rampCycles*rampTeethPerCycle||closed<16*rampPulses){
        const auto outerCollectStart=getTimeNowNt();collect();
        profileMax(peakOuterCollect,getTimeNowNt()-outerCollectStart);
        efitick_t stamp=0;unsigned popDepth=0;
        while(popLiveTooth(stamp,&popDepth)){
            const auto workStart=getTimeNowNt();
            const auto queueAge=workStart-stamp;
            profileMax(peakQueueAge,queueAge);peakPopDepth=std::max(peakPopDepth,popDepth);
            const unsigned tooth=rampConsumed++;
            const auto sample=decodeLiveV8Tooth(stamp);
            const auto decodeEnd=getTimeNowNt();
            profileMax(peakDecode,decodeEnd-workStart);
            if(tooth<4*rampTeethPerCycle)continue;
            if(!sample.ready()||!std::isfinite(sample.rpm)||!std::isfinite(sample.phase)||sample.phase<0||sample.phase>=720)std::abort();
            const double rawPhase=720.0*(double(tooth/rampTeethPerCycle)+double(livePattern.fractions[tooth%rampTeethPerCycle]));
            if(!havePhase){
                previousPhase=unwrapped=sample.phase;
                truthOffset=rawPhase-unwrapped;
                referenceCycle=unsigned(unwrapped/720.0)+2;
                havePhase=true;
            }else{
                double delta=sample.phase-previousPhase;
                if(delta<0)delta+=720.0;
                if(delta<=0||delta>91)std::abort();
                predictor.observe(delta,stamp-previousStamp);
                unwrapped+=delta;previousPhase=sample.phase;
                if(std::fabs(rawPhase-truthOffset-unwrapped)>0.1)std::abort();
            }
            previousStamp=stamp;
            const unsigned truthCycle=tooth/rampTeethPerCycle;
            const float trueRpm=rampTruthRpmStart[truthCycle]+rampTruthRpmDelta[truthCycle]*float(livePattern.fractions[tooth%rampTeethPerCycle]);
            const double rpmError=100.0f*std::fabs(float(sample.rpm)-trueRpm)/trueRpm;
            maxRpmError=std::max(maxRpmError,rpmError);
            if(rpmError>12.0)std::abort();
            maxTaskDelay=std::max(maxTaskDelay,uint32_t(getTimeNowNt()-stamp));
            const unsigned historySlot=historyCount%4;
            phaseHistory[historySlot]=unwrapped;
            stampHistory[historySlot]=stamp;
            ++historyCount;
            float estimatedRpm=sample.rpm;
            if(historyCount>=4){
                const unsigned oldest=historyCount%4;
                const auto elapsed=stamp-stampHistory[oldest];
                const double angle=unwrapped-phaseHistory[oldest];
                if(elapsed>0 && angle>0){
                    const float candidate=666666.6666667f*float(angle)/float(elapsed);
                    if(std::isfinite(candidate) && candidate>=0.85f*sample.rpm && candidate<=1.15f*sample.rpm)
                        estimatedRpm=candidate;
                }
            }
            // Synthetic bench: prefer two consistent recent intervals when
            // the longer window straddles a speed change. Otherwise retain
            // the previous three-interval estimate and cycle-profile blend.
            bool fastRate=false;
            if(historyCount>=4){
                const unsigned prev=(historyCount+2)%4,older=(historyCount+1)%4;
                const float a=float(unwrapped-phaseHistory[prev]);
                const float b=float(phaseHistory[prev]-phaseHistory[older]);
                const auto t1=stamp-stampHistory[prev],t2=stampHistory[prev]-stampHistory[older];
                if(a>0&&b>0&&t1>0&&t2>0){
                    const float local=float(t1+t2)/(a+b);
                    const float slow=666666.6666667f/estimatedRpm;
                    const float disagreement=std::fabs(float(t1)/a-float(t2)/b);
                    const float candidate=666666.6666667f/local;
                    if(disagreement<0.02f*local&&std::fabs(local-slow)>0.012f*slow&&
                       std::isfinite(candidate)&&candidate>=0.85f*sample.rpm&&candidate<=1.15f*sample.rpm){
                        estimatedRpm=candidate;fastRate=true;++fastRateSelections;
                    }
                }
            }
            maxEstimatorRpmError=std::max(maxEstimatorRpmError,100.0f*std::fabs(estimatedRpm-trueRpm)/trueRpm);
            const float ticksPerDegree=666666.6666667f/estimatedRpm;
            if(predictor.strongTrend)++strongTrendSelections;
            const auto predictTicks=[&](double remaining){
                return predictor.predict(float(remaining),ticksPerDegree,fastRate);
            };
            // R30 hardware observed 2559 us tooth-to-planner delay. A fixed
            // 180-degree horizon is only 2500 us at 12000 RPM, before tooth
            // spacing is considered. Reserve a 4 ms task budget plus the
            // longest 60-degree gap of this synthetic wheel.
            const float commitHorizon=std::max(180.0f*ticksPerDegree,float(US2NT(4000))+60.0f*ticksPerDegree);
            maxCommitHorizonUs=std::max(maxCommitHorizonUs,commitHorizon/4.0f);
            const unsigned rpm=std::clamp(static_cast<unsigned>(std::lround(sample.rpm)),1000u,12000u);
            const auto estimateEnd=getTimeNowNt();
            profileMax(peakEstimate,estimateEnd-decodeEnd);
            collect();
            const auto planStart=getTimeNowNt();
            profileMax(peakCollect,planStart-estimateEnd);
            uint32_t pendingAtStart;
            {chibios_rt::CriticalSectionLocker lock;
             // A sustained queue backlog must never starve pending corrections.
             // Decode in order and consider every pending pair on every tooth;
             // existing real-time guards reject unsafe or expired proposals.
             pendingAtStart=rampPendingMask;
             if(liveRead!=liveWrite)++backlogRetimePasses;}
            for(unsigned i=0;i<16;i++){
                auto& plan=rampPlans[i];
                // Re-evaluate every pending pair in this channel, not just the
                // newest reservation. Preserve both neighbor separation checks.
                // The ISR clears pending bits when opening; revalidate under lock.
                uint32_t candidates=pendingAtStart&(uint32_t(3u)<<(i*2));
                while(candidates){
                    const unsigned slot=unsigned(__builtin_ctz(candidates));
                    candidates&=candidates-1;
                    ++pendingSnapshots;
                    RampPulse snapshot;
                    {chibios_rt::CriticalSectionLocker lock;
                     snapshot=rampSlots[slot];}
                    if(!snapshot.used||snapshot.started||snapshot.done)continue;
                    const bool newest=slot==plan.newestSlot;
                    if(!newest)++olderPairVisits;
                    ++retimeStats[slot].visits;
                    const double remaining=snapshot.targetClosePhase-unwrapped;
                    const auto newClose=stamp+efitick_t(std::lround(predictTicks(remaining)));
                    const auto newOpen=newClose-(snapshot.close-snapshot.open);
                    const auto shift=newOpen-snapshot.open;
                    const efitick_t threshold=US2NT(8);
                    if(shift>=-threshold&&shift<=threshold){++retimeStats[slot].small;continue;}
                    chibios_rt::CriticalSectionLocker lock;
                    auto& p=rampSlots[slot];
                    if(!p.used||p.started||p.done||p.open!=snapshot.open||p.close!=snapshot.close)continue;
                    const auto guard=getTimeNowNt()+US2NT(200);
                    if(p.open<=guard||newOpen<=guard){++retimeGuardSkips;++retimeStats[slot].guard;continue;}
                    const auto& other=rampSlots[slot^1u];
                    if(other.used&&!other.done){
                        const bool otherEarlier=other.targetClosePhase<p.targetClosePhase;
                        if((otherEarlier&&newOpen<=other.close)||(!otherEarlier&&newClose>=other.open)){
                            ++retimeOverlapSkips;++retimeStats[slot].overlap;continue;
                        }
                    }
                    if(!rampOpenRecords[slot].action||!rampCloseRecords[slot].action)std::abort();
                    ___engine.scheduler.cancel(&rampOpenRecords[slot]);
                    ___engine.scheduler.cancel(&rampCloseRecords[slot]);
                    p.open=newOpen;p.close=newClose;
                    p.lastPredictionTooth=tooth;p.lastPredictionStamp=stamp;p.lastPredictionPhase=unwrapped;
                    p.lastPredictionRpm=estimatedRpm;++p.predictionRevisions;
                    if(!queueRampPair(slot,newOpen,newClose))std::abort();
                    if(newest)plan.lastClose=newClose;
                    ++retimedPairs;++retimeStats[slot].changed;
                }
            }
            // Finish all pending-pair corrections before preparing new pulses.
            // This avoids making later channels wait behind new fuel/dwell math.
            for(unsigned i=0;i<16;i++){
                auto& plan=rampPlans[i];
                if(plan.queued==rampPulses)continue;
                const bool ignition=i>=8;
                const unsigned firing=i%8;
                if(!plan.prepared){
                    const auto m=v8CalculatedPulse(firing,rpm,plan.queued);
                    plan.channel=m.cylinder+(ignition?8:0);
                    plan.width=efitick_t(std::llround((ignition?m.dwellMs:m.fuelMs)*4000.0));
                    double end=90.0*firing+(ignition?-double(m.advance):360.0);
                    while(end<0){end+=720;}
                    while(end>=720){end-=720;}
                    plan.endPhase=720.0*(referenceCycle+plan.queued)+end;
                    if(plan.width<=0||plan.width>=720*ticksPerDegree)std::abort();
                    plan.prepared=true;
                }
                // Recalculate the absolute time from the latest tooth until
                // the pair is committed. Already queued edges stay paired.
                const double remaining=plan.endPhase-unwrapped;
                // The causal predictor never returns less than 90% of its
                // positive constant-rate baseline. Use a conservative 89%
                // bound plus a two-tick rounding margin to avoid evaluating
                // reservations that cannot enter the unchanged commit window.
                const float baseline=float(remaining)*ticksPerDegree;
                if(remaining>0&&0.89f*baseline-float(plan.width)>commitHorizon+2.0f){
                    ++reservationPrunes;continue;
                }
                ++reservationPredictions;
                const auto close=stamp+efitick_t(std::lround(predictTicks(remaining)));
                const auto open=close-plan.width;
                // Initial reservation uses the speed-dependent lead budget;
                // subsequent pending-pair retiming remains unchanged.
                // Do not relax the minimum lead or overlap checks.
                if(open-stamp>commitHorizon)continue;
                const auto now=getTimeNowNt();
                if(open<now+US2NT(80)){
                    ESP_LOGE("rusEFI","RAMP LEAD FAILURE | channel=%u | cycle=%u | tooth=%u | rpm=%.1f | phase=%.2f | lead=%.2f us | task delay=%.2f us",
                        plan.channel,plan.queued,tooth,double(sample.rpm),unwrapped,(open-now)/4.0,(now-stamp)/4.0);
                    ESP_LOGE("rusEFI","RAMP FAILURE SPLIT | tooth=%u | channel index=%u | queued on pop=%u | queue wait=%.2f us | decode=%.2f us | estimator=%.2f us | collect=%.2f us | planner so far=%.2f us",
                        tooth,i,popDepth,queueAge/4.0,(decodeEnd-workStart)/4.0,(estimateEnd-decodeEnd)/4.0,(planStart-estimateEnd)/4.0,(now-planStart)/4.0);
                    printRampProfile();
                    std::abort();
                }
                if(open<=plan.lastClose){
                    ESP_LOGE("rusEFI","RAMP OVERLAP FAILURE | channel=%u | cycle=%u | tooth=%u | rpm=%.1f | separation=%.2f us | width=%.2f us",
                        plan.channel,plan.queued,tooth,double(sample.rpm),(open-plan.lastClose)/4.0,plan.width/4.0);
                    std::abort();
                }
                minCommitLead=std::min(minCommitLead,open-now);
                unsigned slot=32;
                {chibios_rt::CriticalSectionLocker lock;
                 for(unsigned s=i*2;s<i*2+2;s++)if(!rampSlots[s].used){slot=s;break;}
                 if(slot<32){
                    auto& p=rampSlots[slot];p=RampPulse{};retimeStats[slot]=RetimeStats{};
                    p.used=true;p.channel=plan.channel;p.open=open;p.close=close;p.targetClosePhase=plan.endPhase;
                    p.lastPredictionTooth=tooth;p.lastPredictionStamp=stamp;p.lastPredictionPhase=unwrapped;p.lastPredictionRpm=estimatedRpm;
                    rampUsedMask|=uint32_t(1u)<<slot;
                    rampPendingMask|=uint32_t(1u)<<slot;
                    rampPeakPairs=std::max(rampPeakPairs,unsigned(__builtin_popcount(rampUsedMask)));
                 }
                 if(slot==32||!queueRampPair(slot,open,close))std::abort();}
                plan.newestSlot=slot;plan.lastClose=close;++plan.queued;plan.prepared=false;
            }
            const auto finished=getTimeNowNt();
            const auto work=finished-workStart,planning=finished-planStart;
            profileMax(peakPlan,planning);profileMax(peakWork,work);
            if(work>=0&&planning>=0){totalWork+=uint64_t(work);totalPlan+=uint64_t(planning);++profileCount;if(work>US2NT(435))++over435;}
        }
        if(readLocal(rampFault)||readLocal(v8Fault)||esp_timer_get_time()-wallStart>15000000){printRampProfile();std::abort();}
        if(rampConsumed<rampCycles*rampTeethPerCycle||closed<16*rampPulses){
            const auto waitStart=getTimeNowNt();ulTaskNotifyTake(pdTRUE,1);profileMax(peakNotify,getTimeNowNt()-waitStart);
        }
    }
    for(unsigned i=0;i<16;i++)if(perChannel[i]!=rampPulses||rampPlans[i].queued!=rampPulses)std::abort();
    {chibios_rt::CriticalSectionLocker lock;
     if(rampFault||liveRead!=liveWrite||rampConsumed!=rampCycles*rampTeethPerCycle||
        rampEdges!=32*rampPulses||v8Edges-edgesBefore!=rampEdges||rampActive||rampCompletedMask||rampPendingMask||rampUsedMask||v8Shadow[0]||v8Shadow[1])std::abort();}
    const unsigned polls=benchOutputPolls()-pollsBefore;
    // Truth scoring is intentionally outside the timed planner loop. The
    // alternative uses the same last causal observation, not future teeth;
    // it is a prediction comparison, not a second scheduler execution.
    double constantSum[2]{},constantPeak[2]{},profileSum[2]{},profilePeak[2]{};
    unsigned actualAbove5[2]{},constantAbove5[2]{},constantCount[2]{};
    for(unsigned index=0;index<closed;index++){
        const auto& record=completedRecords[index];
        const auto& p=record.pulse;
            const double predicted=rampTruthPhase(p.close,truthOffset);
            const double actual=rampTruthPhase(p.actualClose,truthOffset);
            maxPredictionPhaseError=std::max(maxPredictionPhaseError,std::fabs(predicted-p.targetClosePhase));
            maxDispatchPhaseError=std::max(maxDispatchPhaseError,std::fabs(actual-predicted));
            const double error=std::fabs(actual-p.targetClosePhase);
            const unsigned kind=p.channel>=8?1u:0u;
            phaseSum[kind]+=error;phasePeak[kind]=std::max(phasePeak[kind],error);++phaseCount[kind];
            if(error>maxPhaseError){maxPhaseError=error;worstChannel=p.channel;worstTarget=p.targetClosePhase;worstPredicted=predicted;worstActual=actual;worstPulse=p;worstRetimeStats=record.stats;}
        if(!(p.lastPredictionRpm>0)||!std::isfinite(p.lastPredictionRpm))std::abort();
        const auto alternative=p.lastPredictionStamp+efitick_t(std::llround((p.targetClosePhase-p.lastPredictionPhase)*666666.6666667/double(p.lastPredictionRpm)));
        if(alternative>=rampStart&&alternative-rampStart<rampStarts[rampCycles]){
            const double constantError=std::fabs(rampTruthPhase(alternative,truthOffset)-p.targetClosePhase);
            constantSum[kind]+=constantError;constantPeak[kind]=std::max(constantPeak[kind],constantError);
            ++constantCount[kind];if(constantError>5.0)++constantAbove5[kind];
        }
        const double profileError=std::fabs(predicted-p.targetClosePhase);
        profileSum[kind]+=profileError;profilePeak[kind]=std::max(profilePeak[kind],profileError);
        if(profileError>5.0)++actualAbove5[kind];
    }
    heap_caps_free(completedRecords);
    if(constantCount[0]!=phaseCount[0]||constantCount[1]!=phaseCount[1])std::abort();
    ESP_LOGI("rusEFI","RAMP CAUSAL BASELINE | injector mean=%.3f deg max=%.3f deg n=%u | ignition mean=%.3f deg max=%.3f deg n=%u",constantSum[0]/constantCount[0],constantPeak[0],constantCount[0],constantSum[1]/constantCount[1],constantPeak[1],constantCount[1]);
    ESP_LOGI("rusEFI","RAMP PROFILE BASELINE | injector mean=%.3f deg max=%.3f deg n=%u | ignition mean=%.3f deg max=%.3f deg n=%u",profileSum[0]/phaseCount[0],profilePeak[0],phaseCount[0],profileSum[1]/phaseCount[1],profilePeak[1],phaseCount[1]);
    ESP_LOGI("rusEFI","RAMP PREDICTION TAIL | injector >5deg: profile=%u constant=%u | ignition >5deg: profile=%u constant=%u",actualAbove5[0],constantAbove5[0],actualAbove5[1],constantAbove5[1]);
    ESP_LOGI("rusEFI","CONTINUOUS V8 RAMP PASS | teeth=%u | cycles/channel=%u | edges=%u | max RPM error=%.3f%% | end phase error=%.3f deg",
        rampConsumed,rampPulses,rampEdges,maxRpmError,maxPhaseError);
    ESP_LOGI("rusEFI","RAMP TIMING | tooth late=%.2f us | task delay=%.2f us | edge late=%.2f us | width error=%.2f us | peak pairs=%u | queue peak=%u | Wi-Fi polls=%u",
        rampLate/4.0,maxTaskDelay/4.0,maxEdgeLate/4.0,maxWidthError/4.0,rampPeakPairs,(unsigned)liveQueueHigh,polls);
    printRampProfile();
    ESP_LOGI("rusEFI","RAMP minimum committed opening lead=%.2f us",minCommitLead/4.0);
    ESP_LOGI("rusEFI","RAMP LEAD BUDGET | task budget=4000 us | max horizon=%.2f us | min angle=180 deg | gap allowance=60 deg",maxCommitHorizonUs);
    ESP_LOGI("rusEFI","RAMP CAUSAL ESTIMATOR | max RPM error=%.3f%% | two/three interval selection | fast selections=%u | consistent trend selections=%u",double(maxEstimatorRpmError),fastRateSelections,strongTrendSelections);
    ESP_LOGI("rusEFI","RAMP PLANNER SCANS | pending snapshots=%u | teeth=%u | backlog passes serviced=%u",pendingSnapshots,profileCount,backlogRetimePasses);
    ESP_LOGI("rusEFI","RAMP RESERVATION WORK | lower-bound skips=%u | full predictions=%u",reservationPrunes,reservationPredictions);
    ESP_LOGI("rusEFI","RAMP RETIMING | pairs=%u | guard skips=%u | overlap skips=%u | frozen after opening",retimedPairs,retimeGuardSkips,retimeOverlapSkips);
    ESP_LOGI("rusEFI","RAMP PHASE BY OUTPUT | injector mean=%.3f deg max=%.3f deg n=%u | ignition mean=%.3f deg max=%.3f deg n=%u",phaseSum[0]/phaseCount[0],phasePeak[0],phaseCount[0],phaseSum[1]/phaseCount[1],phasePeak[1],phaseCount[1]);
    ESP_LOGI("rusEFI","RAMP PHASE BREAKDOWN | prediction max=%.3f deg | dispatch max=%.3f deg | worst channel=%u | target=%.3f | scheduled=%.3f | actual=%.3f",maxPredictionPhaseError,maxDispatchPhaseError,worstChannel,worstTarget,worstPredicted,worstActual);
    ESP_LOGI("rusEFI","RAMP WORST PULSE | channel=%u | last prediction tooth=%u | RPM=%.2f | revisions=%u | prediction-to-open=%.2f us | prediction-to-close=%.2f us | pulse width=%.2f us",worstPulse.channel,worstPulse.lastPredictionTooth,double(worstPulse.lastPredictionRpm),worstPulse.predictionRevisions,(worstPulse.open-worstPulse.lastPredictionStamp)/4.0,(worstPulse.close-worstPulse.lastPredictionStamp)/4.0,(worstPulse.close-worstPulse.open)/4.0);
    ESP_LOGI("rusEFI","RAMP WORST RETIME | visits=%u | small shifts=%u | guard skips=%u | overlap skips=%u | changes=%u | older-pair visits total=%u",worstRetimeStats.visits,worstRetimeStats.small,worstRetimeStats.guard,worstRetimeStats.overlap,worstRetimeStats.changed,olderPairVisits);
    // Independent post-run counterfactual: exact instantaneous speed at the
    // last prediction, extrapolated at constant speed. Never feeds scheduling.
    // This is a reference, not a lower bound on achievable prediction error.
    const unsigned sourceCycle=worstPulse.lastPredictionTooth/rampTeethPerCycle;
    if(sourceCycle>=rampCycles)std::abort();
    const double sourcePhase=rampTruthPhase(worstPulse.lastPredictionStamp,truthOffset);
    const double sourceFraction=(sourcePhase+truthOffset)/720.0-double(sourceCycle);
    const double sourceRpm=double(rampTruthRpmStart[sourceCycle])+double(rampTruthRpmDelta[sourceCycle])*sourceFraction;
    const auto constantRateClose=worstPulse.lastPredictionStamp+efitick_t(std::llround((worstTarget-sourcePhase)*666666.6666667/sourceRpm));
    const double referenceError=rampTruthPhase(constantRateClose,truthOffset)-worstTarget;
    const double actualOpeningPhase=rampTruthPhase(worstPulse.actualOpen,truthOffset);
    const double actualClosingPhase=rampTruthPhase(worstPulse.actualClose,truthOffset);
    const double pulseAverageRpm=(actualClosingPhase-actualOpeningPhase)*666666.6666667/double(worstPulse.actualClose-worstPulse.actualOpen);
    ESP_LOGI("rusEFI","RAMP WORST REFERENCE | source RPM=%.2f | pulse average RPM=%.2f | constant-rate reference error=%+.3f deg | scheduled error=%+.3f deg | actual error=%+.3f deg | source cycle=%u",sourceRpm,pulseAverageRpm,referenceError,worstPredicted-worstTarget,worstActual-worstTarget,sourceCycle);
    rampOwner=nullptr;
}
void stressEvent(unsigned index) {
    const auto now=getTimeNowNt();
    const auto delta=now-stressDeadlines[index];
    const auto prior=stressCallbacks;
    if(delta<0 || prior%32!=index) stressInvalid = true;
    else if(static_cast<uint64_t>(delta)>stressLate) {
        burstDispatch = benchDispatchTicks(now);
        stressLate = static_cast<uint32_t>(delta);
    }
    stressCallbacks = prior+1;
}
void event(unsigned index) {
    const auto now=getTimeNowNt();
    const auto delta = now - deadlines[index];
    if (delta < 0) early = true;
    else if (static_cast<uint64_t>(delta) > max_late) {
        basicDispatch = benchDispatchTicks(now);
        max_late = static_cast<uint32_t>(delta);
    }
    callbacks = callbacks+1;
}
void bench(void*) {
    ESP_LOGI("rusEFI", "R46 N16R8 bench (upstream sensor converter integration, R12-compatible INI): synthetic inputs, memory-only output callbacks, no external peripheral drivers");
    ESP_LOGI("rusEFI","%u original sensor converter assertions passed",runSensorConverterChecks());
    ESP_LOGI("rusEFI", "Starting engine math checks");
    refreshHeap();
    stage = 1;publish();
    const auto mathChecks = runEngineMathBench();
    ESP_LOGI("rusEFI", "%u original engine calculation checks passed", mathChecks);
    injectorChecks = runInjectorBench();
    pulseUs = injectorBenchPulseUs();
    ESP_LOGI("rusEFI","%u original fuel computer, dwell, advance and trim assertions passed",runV8MathChecks());
    ESP_LOGI("rusEFI", "%u upstream injector math assertions passed; example pulse %u us", (unsigned)injectorChecks, (unsigned)pulseUs);
    stage = 2;publish();
    ESP_LOGI("rusEFI","%u dual TLE8888 SPI protocol assertions passed (synthetic replies)",runTle8888ProtocolChecks());
    ESP_LOGI("rusEFI","%u TLE8888 initialization/watchdog checks passed (synthetic replies)",runTle8888ManagementChecks());
    ESP_LOGI("rusEFI", "Starting trigger waveform checks");
    ESP_LOGI("rusEFI", "%u original trigger waveform checks passed", runTriggerBench());
    stage = 3;publish();
    ESP_LOGI("rusEFI", "Starting instantaneous RPM checks");
    ESP_LOGI("rusEFI", "%u original instantaneous RPM checks passed", runRpmBench());
    ESP_LOGI("rusEFI", "Internal heap: %u bytes, PSRAM heap: %u bytes", (unsigned)heap_caps_get_total_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_total_size(MALLOC_CAP_SPIRAM));
    ESP_LOGI("rusEFI", "Starting synthetic runtime decoder checks");
    stage = 4;publish();
    const auto decoderChecks=runDecoderBench();
    assertionCount = decoderChecks;
    sampleRpm = decoderBenchLastRpm();
    ESP_LOGI("rusEFI", "%u synthetic runtime decoder + RPM checks passed", decoderChecks);
    ESP_LOGI("rusEFI","%u GPIO trigger queue assertions passed (no GPIO attached)",runTriggerInputQueueChecks());
    ESP_LOGI("rusEFI","%u original primary crank/cam phase correction assertions passed (qualified synthetic cam reference)",runPrimaryPhaseBench());
    ESP_LOGI("rusEFI","%u decoded phase and synchronization-loss assertions passed",prepareV8DecodedPhaseSamples(phaseSamples));
    livePattern=prepareLiveV8Pattern();
    ESP_LOGI("rusEFI", "Starting physical GPTimer scheduler checks (no GPIO output)");
    stage = 5;publish();
    // Check representative functions at runtime rather than silently assuming placement.
    const bool callbacksInIram=esp_ptr_in_iram(reinterpret_cast<const void*>(&event)) &&
        esp_ptr_in_iram(reinterpret_cast<const void*>(&stressEvent)) &&
        esp_ptr_in_iram(reinterpret_cast<const void*>(&continuousEvent));
    const bool clockInIram=esp_ptr_in_iram(reinterpret_cast<const void*>(&getTimeNowNt));
    ESP_LOGI("rusEFI","IRAM placement: callbacks=%s clock=%s",callbacksInIram?"YES":"NO",clockInIram?"YES":"NO");
    if(!callbacksInIram || !clockInIram)std::abort();
    initSingleTimerExecutorHardware();
    usePhysicalSchedulerClock();
    resetBenchAlarmStats();
    auto& scheduler = ___engine.scheduler;
    for (unsigned i = 0; i < 100; ++i) {
        const auto start = getTimeNowNt();
        const auto delay = US2NT(2000 + (i % 3) * 1000);
        for (unsigned j = 0; j < 3; ++j) deadlines[j] = start + delay + US2NT(1000 * j);
        const TimedAction actions[] = {{deadlines[0], action_s::make<event>(0u)},
            {deadlines[1], action_s::make<event>(1u)}, {deadlines[2], action_s::make<event>(2u)}};
        if (!scheduler.scheduleTogether("bench", actions, 3)) std::abort();
        const unsigned expected = (i + 1) * 3;
        const TickType_t began = xTaskGetTickCount();
        while (readLocal(callbacks) < expected && xTaskGetTickCount() - began < pdMS_TO_TICKS(1000))
            vTaskDelay(1);
        if (readLocal(callbacks) != expected || readLocal(early)) std::abort();
    }
    ESP_LOGI("rusEFI", "300 actual scheduler callbacks; maximum lateness %.2f us", max_late / 4.0);
    ESP_LOGI("rusEFI","Basic timer entry max %.2f us | interrupts=%u",benchAlarmEntryLateTicks()/4.0,(unsigned)benchAlarmCount());
    ESP_LOGI("rusEFI","Basic worst event dispatch ticks=%u (0xffffffff=task or unavailable)",(unsigned)basicDispatch);
    resetBenchAlarmStats();
    ESP_LOGI("rusEFI", "Bench only: no GPIO or engine outputs configured.");
    ESP_LOGI("rusEFI", "Starting V8-equivalent 12000 RPM scheduler bursts: 32 events/10 ms, no pins");
    // 250 isolated four-stroke-equivalent event bursts. Inter-burst gaps are not
    // part of the 3200/s rate, and these are not actual fuel or spark outputs.
    for(unsigned batch=0;batch<250;batch++){
        const auto start=getTimeNowNt()+US2NT(3000);
        TimedAction actions[32]{};
        for(unsigned j=0;j<32;j++){
            stressDeadlines[j]=start+US2NT(j*10000/32);
            actions[j]=TimedAction{stressDeadlines[j],action_s::make<stressEvent>(j)};
        }
        if(!scheduler.scheduleTogether("stress",actions,32)) std::abort();
        const unsigned expected=(batch+1)*32;
        const TickType_t began=xTaskGetTickCount();
        while(readLocal(stressCallbacks)<expected && xTaskGetTickCount()-began<pdMS_TO_TICKS(1000))vTaskDelay(1);
        if(readLocal(stressCallbacks)!=expected||readLocal(stressInvalid))std::abort();
        if(batch%8==7)publish();
    }
    ESP_LOGI("rusEFI","Stress complete: %u events; maximum lateness %.2f us",(unsigned)stressCallbacks,stressLate/4.0);
    ESP_LOGI("rusEFI","Burst timer entry max %.2f us | interrupts=%u",benchAlarmEntryLateTicks()/4.0,(unsigned)benchAlarmCount());
    ESP_LOGI("rusEFI","Burst worst event dispatch ticks=%u (0xffffffff=task or unavailable)",(unsigned)burstDispatch);
    stage = 6;publish();
    ESP_LOGI("rusEFI","Connect TunerStudio; continuous stress begins after 10 output polls");
    const auto waitingPolls=benchOutputPolls();
    while(benchOutputPolls()-waitingPolls<10){publish();vTaskDelay(pdMS_TO_TICKS(10)>0?pdMS_TO_TICKS(10):1);}
    const auto startPolls=benchOutputPolls();
    resetBenchAlarmStats();
    continuousStart=getTimeNowNt()+US2NT(10000);
    TimedAction initial[lookahead]{};
    for(unsigned j=0;j<lookahead;j++) initial[j]=TimedAction{continuousStart+efitick_t(j)*eventSpacing,action_s::make<continuousEvent>(j)};
    stage = 7;publish();
    if(!scheduler.scheduleTogether("continuous",initial,lookahead))std::abort();
    ESP_LOGI("rusEFI","Continuous 60-second 12000 RPM equivalent test started");
    unsigned loops=0;
    uint32_t minPollsPerSecond=UINT32_MAX,previousPolls=startPolls,fullPollWindows=0;
    const auto startUs=esp_timer_get_time();
    auto nextPublish=startUs;
    auto nextPollWindow=startUs+1000000;
    while(readLocal(continuousCount)<continuousTotal){
        if(readLocal(continuousError) || esp_timer_get_time()-startUs>65000000)std::abort();
        loadPulse = runInjectorLoadStep(loops++);
        loadCount = loops;
        const auto nowUs=esp_timer_get_time();
        if(nowUs>=nextPublish){pollDelta=benchOutputPolls()-startPolls;publish();nextPublish=nowUs+10000;}
        if(nowUs>=nextPollWindow){
            const auto polls=benchOutputPolls();
            minPollsPerSecond=std::min(minPollsPerSecond,polls-previousPolls);
            previousPolls=polls;
            ++fullPollWindows;
            nextPollWindow+=1000000;
        }
        vTaskDelay(1);
    }
    if(readLocal(continuousError) || readLocal(continuousCount)!=continuousTotal)std::abort();
    pollDelta = benchOutputPolls()-startPolls;
    refreshHeap();
    ESP_LOGI("rusEFI","Continuous timer entry max %.2f us | interrupts=%u",benchAlarmEntryLateTicks()/4.0,(unsigned)benchAlarmCount());
    printBenchTickStats();
    ESP_LOGI("rusEFI","Wi-Fi load | polls=%u | mean=%.2f/s | minimum 1s window=%u | full windows=%u",(unsigned)pollDelta,pollDelta/60.0,(unsigned)(fullPollWindows?minPollsPerSecond:0),(unsigned)fullPollWindows);
    ESP_LOGI("rusEFI","CONTINUOUS PASS | events=%u | max=%.2f us | >5us=%u | >10us=%u | output polls=%u | math batches=%u",
        (unsigned)continuousCount,continuousLate/4.0,(unsigned)over5,(unsigned)over10,(unsigned)pollDelta,(unsigned)loadCount);
    const auto continuousEntry=benchAlarmEntryLateTicks();
    const auto continuousIrqs=benchAlarmCount();
    runV8RoutingBench();
    runCalculatedV8Bench();
    runDecodedV8Replay();
    runLiveV8Bench();
    runContinuousV8Ramp(false);
    runContinuousV8Ramp(true);
    stage = 8;publish();
    for (;;) {
        refreshHeap();publish();
        ESP_LOGI("rusEFI", "BENCH PASS | callbacks=%u | max lateness=%.2f us | free internal heap=%u | free PSRAM=%u",
            callbacks, max_late / 4.0,
            (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        ESP_LOGI("rusEFI","CONTINUOUS | events=%u | max=%.2f us | >5us=%u | >10us=%u | polls=%u",(unsigned)continuousCount,continuousLate/4.0,(unsigned)over5,(unsigned)over10,(unsigned)pollDelta);
        ESP_LOGI("rusEFI","TIMER ENTRY | max=%.2f us | interrupts=%u | worst event dispatch ticks=%u",continuousEntry/4.0,(unsigned)continuousIrqs,(unsigned)continuousDispatch);
        ESP_LOGI("rusEFI","WI-FI LOAD | mean=%.2f/s | minimum 1s window=%u",pollDelta/60.0,(unsigned)(fullPollWindows?minPollsPerSecond:0));
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
}
BenchTelemetry readBenchTelemetry() {
    portENTER_CRITICAL(&telemetryMux);
    const auto copy=published;
    portEXIT_CRITICAL(&telemetryMux);
    return copy;
}
extern "C" void app_main() {
    startBenchWifi();
    if (xTaskCreatePinnedToCore(bench, "rusefi_bench", 32768, nullptr, 5, nullptr, 1) != pdPASS) std::abort();
}
