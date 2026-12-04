#include "pch.h"
#include "engine_state.h"
#include "rpm_checks.h"
namespace {
unsigned checks;
void check(bool b) { ++checks; if (!b) { std::fprintf(stderr,"RPM check %u failed\n",checks); std::abort(); } }
void constantRpm(int teeth, int missing, int rpm, uint64_t start) {
    auto& shape=getTriggerCentral()->triggerShape;
    initializeSkippedToothTrigger(&shape,teeth,missing,FOUR_STROKE_CAM_SENSOR,SyncEdge::Both);
    getEngineState()->engineCycle=720;
    const auto n=shape.getLength();
    check(n>0 && n<=PWM_PHASE_MAX_COUNT);
    TriggerFormDetails details{};
    // Known simulated sync at first edge; no runtime synchronization is claimed.
    const auto base=shape.getAngle(0);
    for (size_t i=0;i<n;i++) details.eventAngles[i]=shape.getAngle(i)-base;
    InstantRpmCalculator calc;
    for(int cycle=0;cycle<4;cycle++) {
        for(unsigned i=0;i<n;i++) {
            double angle=cycle*720.0+details.eventAngles[i];
            auto ticks=static_cast<efitick_t>(start+std::llround(angle*(60000000.0*4)/(360.0*rpm)));
            calc.updateInstantRpm(i,shape,&details,i,ticks);
            if(cycle>=1) check(std::fabs(calc.getInstantRpm()-rpm)<std::max(0.1f,rpm*0.001f));
        }
    }
    check(calc.getInstantRpmRange()<std::max(0.2f,rpm*0.002f));
    calc.resetInstantRpm(); check(calc.getInstantRpm()==0);
    check(calc.getInstantRpmRange()==0);
    for(unsigned i=0;i<n;i++) calc.setLastEventTimeForInstantRpm(1000+i*100);
    calc.movePreSynchTimestamps();
    for(unsigned i=0;i<n;i++) check(calc.timeOfLastEvent[i]==1000+i*100);
    calc.offsetIndices(1); check(calc.timeOfLastEvent[0]==1000+(n-1)*100);
    calc.offsetIndices(-1); check(calc.timeOfLastEvent[0]==1000);
}
}
unsigned runRpmBench() {
    checks=0;
    for(int teeth:{12,24,36,60}) for(int missing:{0,1,2}) for(int rpm:{100,500,1000,3000,6000,9000}) {
        constantRpm(teeth,missing,rpm,1000000);
        constantRpm(teeth,missing,rpm,UINT32_MAX-100000);
    }
    return checks;
}
