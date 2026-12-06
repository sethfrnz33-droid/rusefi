#include "pch.h"
#include "linear_func.h"
#include "resistance_func.h"
#include "identity_func.h"
#include "func_chain.h"

// Bench diagnostic adapters only; production sensor_info_printing.cpp remains
// untouched and must be integrated with the full sensor/engine subsystem.
void LinearFunc::showInfo(float raw) const {
    const auto r=convert(raw);
    if(r.Valid) efiPrintf("Linear converter: %.4f -> %.4f\n",raw,r.Value);
    else efiPrintf("Linear converter invalid: %d\n",int(r.Code));
}
void ResistanceFunc::showInfo(float raw) const {
    const auto r=convert(raw);
    if(r.Valid) efiPrintf("Resistance converter: %.4f V -> %.4f ohms\n",raw,r.Value);
    else efiPrintf("Resistance converter invalid: %d\n",int(r.Code));
}
void IdentityFunction::showInfo(float raw) const { efiPrintf("Identity converter: %.4f\n",raw); }

unsigned runSensorConverterChecks() {
    unsigned checks=0;
    auto check=[&](bool ok){++checks;if(!ok){std::fprintf(stderr,"sensor converter check %u failed\n",checks);std::abort();}};
    auto near=[&](SensorResult r,float expected,float tolerance){check(r.Valid&&std::isfinite(r.Value)&&std::fabs(r.Value-expected)<=tolerance);};
    auto invalid=[&](SensorResult r,UnexpectedCode code){check(!r.Valid&&r.Code==code);};
    for(float divisor:{1.0f,2.0f,4.0f}) {
        LinearFunc positive(divisor),negative(divisor);
        positive.configure(1,0,4,100,-1,101);
        negative.configure(1,100,4,0,-1,101);
        for(int i=0;i<=300;i++) {
            const float x=(1.0f+0.01f*i)/divisor;
            near(positive.convert(x),i/3.0f,0.001f);
            near(negative.convert(x),100-i/3.0f,0.001f);
            near(identityFunction.convert(x),x,0);
        }
        invalid(positive.convert(0),UnexpectedCode::Low);
        invalid(positive.convert(5/divisor),UnexpectedCode::High);
        invalid(negative.convert(0),UnexpectedCode::Low);
        invalid(negative.convert(5/divisor),UnexpectedCode::High);
    }
    for(float supply:{3.3f,5.0f}) for(float resistor:{1000.0f,2490.0f,10000.0f}) for(bool pulldown:{false,true}) {
        ResistanceFunc conv;conv.configure(supply,resistor,pulldown);
        for(int i=2;i<=97;i++) {
            const float fraction=i/100.0f;
            const float voltage=supply*fraction;
            const float f=pulldown?1-fraction:fraction;
            const float expected=resistor*f/(1-f);
            near(conv.convert(voltage),expected,0.00002f*expected+0.01f);
            check(std::fabs(conv.getLastResistance()-expected)<=0.00002f*expected+0.01f);
        }
        invalid(conv.convert(0),UnexpectedCode::Low);check(conv.getLastResistance()==0);
        invalid(conv.convert(supply),UnexpectedCode::High);check(conv.getLastResistance()==0);
    }
    FuncChain<ResistanceFunc,IdentityFunction> chain;
    chain.get<ResistanceFunc>().configure(5,2490,false);
    near(chain.convert(2.5f),2490,0.001f);
    invalid(chain.convert(0),UnexpectedCode::Low);
    invalid(chain.convert(5),UnexpectedCode::High);
    return checks;
}
