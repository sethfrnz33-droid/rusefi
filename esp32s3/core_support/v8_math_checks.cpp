#include "pch.h"
#include "v8_math_fixture.h"
#include "fuel_computer.h"
#include "ignition_state.h"
#include "v8_math_checks.h"
float v8FixtureAfrAdder=0;
float v8FixtureBattery=12;
V8DwellConfig v8DwellConfig{};
namespace {
struct FixtureFuel final: FuelComputerBase {
    float stoich=14.7f,lambda=1;
    float getStoichiometricRatio() const override{return stoich;}
    float getTargetLambda(float,float) const override{return lambda;}
    float getTargetLambdaLoadAxis(float load) const override{return load;}
};
FixtureFuel fuel;
IgnitionState dwell;
unsigned checks=0;
void near(float actual,float expected,float tol=0.0001f){
    ++checks;
    if(!std::isfinite(actual)||std::fabs(actual-expected)>tol){
        std::fprintf(stderr,"V8 math check %u failed: %f != %f\n",checks,actual,expected);
        std::abort();
    }
}
}
float v8CycleFuel(float air,float rpm,float map,float lambda){
    fuel.lambda=lambda;
    return fuel.getCycleFuel(air,rpm,map);
}
float v8Dwell(float rpm,float battery){
    v8FixtureBattery=battery;
    dwell.updateDwell(rpm,false);
    return dwell.getDwell();
}
float v8Advance(float rpm,float map,unsigned cylinder){
    if(cylinder>=8)std::abort();
    return IgnitionState::getInterpolatedIgnitionAngle(rpm,map)
        + IgnitionState::getInterpolatedIgnitionTrim(cylinder,rpm,map);
}
unsigned runV8MathChecks(){
    checks=0;
    for(float stoich:{9.0f,14.7f})for(float lambda:{0.8f,1.0f,1.2f})for(float adder:{-1.0f,0.0f,1.0f}){
        fuel.stoich=stoich;fuel.lambda=lambda;v8FixtureAfrAdder=adder;
        for(unsigned i=1;i<=100;i++){
            const float air=i*0.01f;
            near(fuel.getCycleFuel(air,3000,50),air/(stoich*lambda+adder));
        }
    }
    fuel.stoich=14.7f;v8FixtureAfrAdder=0;
    v8DwellConfig=V8DwellConfig{};
    near(v8Dwell(3000,12),3);
    near(v8Dwell(6000,10),3.125f);
    near(v8Dwell(12000,14),1.8f);
    near(v8Dwell(4500,11),2.75f*1.125f);
    dwell.updateDwell(300,true);near(dwell.getDwell(),4);
    v8DwellConfig.dwellDutyModeEnabled=true;
    near(v8Dwell(12000,12),3);
    near(v8Dwell(6000,12),6);
    v8DwellConfig=V8DwellConfig{};
    for(unsigned c=0;c<8;c++){
        for(auto& row:v8DwellConfig.ignTrims[c].table)
            for(auto& cell:row)cell=float(c)*0.25f;
        for(float load:{30.f,52.5f,75.f,97.5f,120.f})
            for(float rpm:{1000.f,3500.f,6000.f,9000.f,12000.f}){
                const float base=20.f+(rpm<=6000.f?(rpm-1000.f)/500.f:10.f+(rpm-6000.f)/600.f)-(load-30.f)/9.f;
                near(v8Advance(rpm,load,c),base+float(c)*0.25f);
            }
    }
    return checks;
}
