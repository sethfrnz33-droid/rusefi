#include "pch.h"
#include "trigger_checks.h"
namespace {
unsigned checks;
void check(bool good) {
    ++checks;
    if (!good) { std::fprintf(stderr,"Trigger waveform check %u failed\n",checks); std::abort(); }
}
void near(float a,float b) { check(std::isfinite(a) && std::fabs(a-b)<0.001f); }
void validate(TriggerWaveform& w) {
    check(!w.shapeDefinitionError);
    check(w.getSize()>0 && w.getSize()<=PWM_PHASE_MAX_COUNT);
    check(w.getLength()>=w.getSize());
    w.wave.checkSwitchTimes(w.getCycleDuration());
    size_t edges[2]={};
    for (size_t i=0;i<w.getSize();++i) {
        const float t=w.wave.getSwitchTime(i);
        check(t>0 && t<=1);
        if(i) check(t>w.wave.getSwitchTime(i-1));
        auto match=w.wave.findAngleMatch(t); check(bool(match) && match.Value==static_cast<int>(i));
        check(w.wave.findInsertionAngle(t)==static_cast<int>(i));
        near(w.getSwitchAngle(i),t*w.getCycleDuration());
        for(int c=0;c<2;++c) {
            bool changed=needEvent(i,w.wave,c);
            auto state=w.wave.getChannelState(c,i);
            if(changed && (!w.useOnlyRisingEdges || state==TriggerValue::RISE)) ++edges[c];
        }
    }
    near(w.wave.getSwitchTime(w.getSize()-1),1);
    for(int c=0;c<2;++c) check(edges[c]==w.getExpectedEventCount(static_cast<TriggerWheel>(c)));
}
}
unsigned runTriggerBench(){
    checks=0;
    TriggerWaveform shape;
    for(auto mode:{FOUR_STROKE_CRANK_SENSOR,FOUR_STROKE_CAM_SENSOR,TWO_STROKE}) {
        for(int teeth:{12,24,36,60}) for(int missing:{0,1,2,3}) {
            for(auto edge:{SyncEdge::RiseOnly,SyncEdge::Rise,SyncEdge::Fall,SyncEdge::Both}) {
                initializeSkippedToothTrigger(&shape,teeth,missing,mode,edge);
                check(shape.getSize()==static_cast<size_t>(2*(teeth-missing)));
                check(shape.getExpectedEventCount(TriggerWheel::T_PRIMARY)==static_cast<size_t>((edge==SyncEdge::RiseOnly?1:2)*(teeth-missing)));
                check(shape.isSynchronizationNeeded==(missing!=0));
                near(shape.getCycleDuration(),mode==FOUR_STROKE_CAM_SENSOR?720:360);
                validate(shape);
            }
        }
    }
    for(auto type:{trigger_type_e::TT_TOOTHED_WHEEL,trigger_type_e::TT_ONE_PLUS_ONE,trigger_type_e::TT_MAZDA_MIATA_NA,
                   trigger_type_e::TT_GM_7X,trigger_type_e::TT_BMW_VANOS_RELUCTOR,trigger_type_e::TT_12_TOOTH_CRANK,
                   trigger_type_e::TT_6_TOOTH_CRANK,trigger_type_e::TT_3_TOOTH_CRANK}) {
        const trigger_config_s config{type,36,1};
        shape.initializeTriggerWaveform(FOUR_STROKE_CRANK_SENSOR,config);
        validate(shape);
    }
    return checks;
}
