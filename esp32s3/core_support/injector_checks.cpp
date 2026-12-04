#include "pch.h"
#include "injector_model.h"
#include "injector_checks.h"
#include "v8_math_checks.h"
#include "speed_density_base.h"
#include "efi_interpolation.h"
namespace {
unsigned checks=0;
uint32_t pulse=0;
void near(float a,float b,float tol=0.0001f) {
    ++checks;
    if(!std::isfinite(a)||std::fabs(a-b)>tol) {
        std::fprintf(stderr,"injector assertion %u failed: actual=%f expected=%f\n",checks,a,b);
        std::abort();
    }
}
struct TestInjector final:InjectorModelBase {
    float flow=5,ratio=1,lag=0.8f,small=2.5f,breakpoint=0.005f;
    InjectorNonlinearMode mode=INJ_None;
    float getInjectorFlowRatio() override{return ratio;}
    void updateState() override{}
    expected<float> getFuelDifferentialPressure() const override{return unexpected;}
    expected<float> getFuelPressure() const override{return unexpected;}
    float getBaseFlowRate() const override{return flow;}
    floatms_t getDeadtime() const override{return lag;}
    InjectorNonlinearMode getNonlinearMode() const override{return mode;}
    float getSmallPulseFlowRate() const override{return small;}
    float getSmallPulseBreakPoint() const override{return breakpoint;}
};
}
uint32_t injectorBenchPulseUs(){return pulse;}
unsigned runInjectorBench(){
    checks=0;
    TestInjector inj;
    // Independently derived expected results for linear mass/flow and deadtime.
    for(float f:{2.5f,5.0f,10.0f}) for(float ratio:{0.5f,1.0f,1.5f}) for(float lag:{0.0f,0.8f,1.5f}){
        inj.flow=f;inj.ratio=ratio;inj.lag=lag;inj.mode=INJ_None;inj.prepare();
        near(inj.getInjectionDuration(0),0);
        near(inj.getInjectionDuration(-0.001f),0);
        for(int mg=1;mg<=50;mg++){
            float mass=mg*0.001f;
            float ideal=mg/(f*ratio);
            near(inj.getInjectionDuration(mass),ideal+lag);
            near(inj.getFuelMassForDuration(ideal),mass);
        }
    }
    inj.flow=5;inj.ratio=1;inj.lag=0.8f;inj.small=2.5f;inj.breakpoint=0.005f;
    inj.mode=INJ_FordModel;inj.prepare();
    near(inj.getInjectionDuration(0.004f),1.4f);
    near(inj.getInjectionDuration(0.005f),1.8f);
    near(inj.getInjectionDuration(0.010f),2.8f);
    inj.mode=INJ_PolynomialAdder;
    engineConfiguration->applyNonlinearBelowPulse=2;
    engineConfiguration->injectorCorrectionPolynomial[0]=0.1f;
    engineConfiguration->injectorCorrectionPolynomial[1]=0.2f;
    inj.prepare();
    near(inj.getInjectionDuration(0.005f),2.1f);
    near(inj.getInjectionDuration(0.015f),3.8f);
    engineConfiguration->applyNonlinearBelowPulse=0;
    for(auto& c:engineConfiguration->injectorCorrectionPolynomial)c=0;
    inj.mode=INJ_None;inj.prepare();
    const float ms=inj.getInjectionDuration(0.010f);
    near(ms,2.8f);pulse=static_cast<uint32_t>(std::lround(ms*1000));
    return checks;
}

// Synthetic engine-load fixture, using upstream air mass, interpolation and injector model.
// No real engine state, physical output or production ignition logic.
uint32_t runInjectorLoadStep(unsigned step){
    engineConfiguration->cylindersCount=8;
    TestInjector inj;
    inj.mode=INJ_None;
    float result=0;
    for(unsigned cyl=0;cyl<8;cyl++){
        const float map=30.0f+float((step+cyl*7)%91);
        const float ve=interpolateClamped(30,0.65f,120,0.95f,map);
        const float air=SpeedDensityBase::getAirmassImpl(ve,map,300.0f);
        const float lambda=interpolateClamped(30,1.0f,120,0.85f,map);
        inj.lag=interpolateClamped(10,1.5f,14,0.8f,12.0f+float(step%3));
        inj.prepare();
        result=inj.getInjectionDuration(v8CycleFuel(air,12000,map,lambda));
        const float dwellMs=v8Dwell(12000,12.0f+float(step%3));
        const float advance=v8Advance(12000,map,cyl);
        if(!std::isfinite(dwellMs)||dwellMs<=0||!std::isfinite(advance))std::abort();
        if(!std::isfinite(result)||result<=0)std::abort();
    }
    return static_cast<uint32_t>(std::lround(result*1000));
}

V8PulseMath v8CalculatedPulse(unsigned firingIndex,unsigned rpm,unsigned step){
    if(firingIndex>=8||rpm<1000||rpm>12000)std::abort();
    engineConfiguration->cylindersCount=8;
    engineConfiguration->firingOrder=FO_1_8_7_2_6_5_4_3;
    const unsigned c=getCylinderNumberAtIndex(firingIndex);
    const float map=30.0f+float((step+c*7)%61);
    const float ve=interpolateClamped(30,0.65f,120,0.95f,map);
    const float air=SpeedDensityBase::getAirmassImpl(ve,map,300.0f);
    const float lambda=interpolateClamped(30,1.0f,120,0.85f,map);
    TestInjector model;
    model.lag=0.8f;model.prepare();
    const float fuel=model.getInjectionDuration(v8CycleFuel(air,float(rpm),map,lambda));
    const float dwell=v8Dwell(float(rpm),12);
    const float advance=v8CorrectedAdvance(float(rpm),map,c,80,30);
    if(!std::isfinite(fuel)||!std::isfinite(dwell)||!std::isfinite(advance)||fuel<=0||dwell<=0)std::abort();
    return {fuel,dwell,advance,c};
}
