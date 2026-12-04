#include "pch.h"
#include "core_checks.h"
#include "speed_density_base.h"
#include "efi_interpolation.h"
#include "efi_pid.h"
#include "hysteresis.h"
#include <array>
#include <limits>
namespace {
unsigned count;
void check(bool ok) { ++count; if (!ok) { std::fprintf(stderr,"engine math check %u failed\n",count); std::abort(); } }
void near(float actual, float expected, float tolerance = 0.0001f) { check(std::isfinite(actual) && std::fabs(actual-expected)<=tolerance); }
}
unsigned runEngineMathBench() {
    count=0;
    for (unsigned cyl: {1u,2u,3u,4u,5u,6u,8u,9u,10u,12u}) {
        engineConfiguration->cylindersCount=cyl;
        for (int p=20;p<=300;p+=10) for (int t=250;t<=400;t+=25) {
            const float ve=0.85f;
            const float expected=static_cast<float>(ve * 2.0 * p / (0.28705 * t * cyl));
            near(SpeedDensityBase::getAirmassImpl(ve,p,t),expected);
        }
    }
    engineConfiguration->cylindersCount=4;
    near(idealGasLaw(0.5f,101.325f,293.15f),0.602f,0.001f);
    engineConfiguration->firingOrder=FO_1_3_4_2;
    const unsigned expected4[]={0,2,3,1};
    for(unsigned i=0;i<4;i++) check(getCylinderNumberAtIndex(i)==expected4[i]);
    engineConfiguration->cylindersCount=6; engineConfiguration->firingOrder=FO_1_5_3_6_2_4;
    const unsigned expected6[]={0,4,2,5,1,3};
    for(unsigned i=0;i<6;i++) check(getCylinderNumberAtIndex(i)==expected6[i]);
    engineConfiguration->cylindersCount=8; engineConfiguration->firingOrder=FO_1_8_7_2_6_5_4_3;
    const unsigned expected8[]={0,7,6,1,5,4,3,2};
    for(unsigned i=0;i<8;i++) check(getCylinderNumberAtIndex(i)==expected8[i]);
    for(int x=-100;x<=200;x++) {
        near(interpolateClamped(0,10,100,30,x),10+0.2f*std::clamp(x,0,100));
        near(interpolateMsg("bench",0,10,100,30,x),10+0.2f*x);
    }
    float axis[]={1000,2000,4000,8000}; check(ensureArrayIsAscending("rpm",axis));
    for(int x=0;x<9000;x+=25) {
        int i=x<1000?-1:x<2000?0:x<4000?1:x<8000?2:3;
        check(findIndexMsg("rpm",axis,4,static_cast<float>(x))==i);
    }
    Hysteresis h; check(!h.test(5,10,0)); check(h.test(11,10,0)); check(h.test(5,10,0)); check(!h.test(-1,10,0));
    pid_s settings{2.0f,1.0f,0,0,10,-100,100}; Pid pid(&settings);
    for (int i=1;i<=50;i++) near(pid.getOutput(5,0,0.01f),10.0f+0.05f*i);
    pid.reset(); pid.conditionalIntegration=true;
    for(int i=0;i<1000;i++) near(pid.getOutput(100,0,0.01f),100);
    near(pid.getIntegration(),0); near(pid.getOutput(0,0,0.01f),0);
    PidIndustrial industrial(&settings); near(industrial.getOutput(5,0,0.01f),10.05f);
    PidCic cic(&settings); near(cic.getOutput(5,0,0.01f),10+0.05f/32);
    engineConfiguration->cylindersCount=4; engineConfiguration->firingOrder=FO_1_3_4_2;
    return count;
}
