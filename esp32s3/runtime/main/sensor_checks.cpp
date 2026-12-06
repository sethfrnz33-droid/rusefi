#include "pch.h"
#include "stored_value_sensor.h"
#include "functional_sensor.h"
#include "redundant_sensor.h"
#include "redundant_ford_tps.h"
#include "linear_func.h"
#include "resistance_func.h"
#include "identity_func.h"
#include "thermistor_func.h"
// Diagnostic implementations until upstream diagnostic TU's dependencies are ported.
void StoredValueSensor::showInfo(const char* n)const{auto v=get();efiPrintf("%s valid=%d value=%f",n,v.Valid,v.Value);}
void FunctionalSensor::showInfo(const char* n)const{StoredValueSensor::showInfo(n);if(auto f=getFunction())f->showInfo(getRaw());}
void RedundantSensor::showInfo(const char* n)const{efiPrintf("%s redundant",n);}
void RedundantFordTps::showInfo(const char* n)const{efiPrintf("%s Ford redundant",n);}
void LinearFunc::showInfo(float x)const{auto v=convert(x);efiPrintf("linear %f -> %f valid=%d",x,v.Value,v.Valid);}
void ResistanceFunc::showInfo(float x)const{auto v=convert(x);efiPrintf("resistance %f -> %f valid=%d",x,v.Value,v.Valid);}
void IdentityFunction::showInfo(float x)const{efiPrintf("identity %f",x);}
void ThermistorFunc::showInfo(float x)const{auto v=convert(x);efiPrintf("thermistor %f -> %f valid=%d",x,v.Value,v.Valid);}
unsigned runSensorRegistryChecks(){
    unsigned count=0;
    auto check=[&](bool ok){++count;if(!ok){efiPrintf("Sensor check %u failed",count);std::abort();}};
    auto near=[&](SensorResult r,float v){check(r.Valid&&std::fabs(r.Value-v)<0.01f);};
    auto bad=[&](SensorResult r,UnexpectedCode why){check(!r.Valid&&r.Code==why);};
    Sensor::resetRegistry();
    LinearFunc a,b;a.configure(0.5f,0,4.5f,100,-1,101);b.configure(0.5f,100,4.5f,0,-1,101);
    FunctionalSensor first(SensorType::AcceleratorPedalPrimary,MS2NT(100)),second(SensorType::AcceleratorPedalSecondary,MS2NT(100));
    RedundantSensor combined(SensorType::AcceleratorPedal,first.type(),second.type());
    check(first.Register());check(second.Register());check(combined.Register());combined.configure(2,false);
    check(!first.get().Valid);
    first.postRawValue(1,getTimeNowNt());bad(first.get(),UnexpectedCode::Configuration);
    first.setFunction(a);second.setFunction(b);
    for(int i=0;i<=100;i++){
        float v=i;auto now=getTimeNowNt();first.postRawValue(.5f+4*v/100,now);second.postRawValue(4.5f-4*v/100,now);
        near(Sensor::get(combined.type()),v);near(first.get(),v);near(second.get(),v);
        check(Sensor::isRedundant(combined.type()));check(first.hasRaw());
    }
    second.postRawValue(4.5f,getTimeNowNt());bad(combined.get(),UnexpectedCode::Inconsistent);
    first.postRawValue(0,getTimeNowNt());bad(first.get(),UnexpectedCode::Low);bad(combined.get(),UnexpectedCode::Inconsistent);
    first.postRawValue(2.5f,getTimeNowNt()-MS2NT(150));bad(first.get(),UnexpectedCode::Timeout);
    Sensor::inhibitTimeouts(true);near(first.get(),50);Sensor::inhibitTimeouts(false);
    first.postRawValue(2.5f,getTimeNowNt());second.postRawValue(2.5f,getTimeNowNt());near(combined.get(),50);
    Sensor::setMockValue(first.type(),70);bad(combined.get(),UnexpectedCode::Inconsistent);Sensor::resetMockValue(first.type());near(combined.get(),50);
    combined.unregister();first.unregister();second.unregister();bad(Sensor::get(combined.type()),UnexpectedCode::Configuration);
    Sensor::resetRegistry();
    // Exercise the original asymmetric Ford TPS algorithm and the generated
    // thermistor configuration type, not just their presence in the archive.
    StoredValueSensor primary(SensorType::Tps1Primary,0),secondary(SensorType::Tps1Secondary,0);
    RedundantFordTps ford(SensorType::Tps1,primary.type(),secondary.type());
    ford.configure(2,50);check(primary.Register());check(secondary.Register());check(ford.Register());
    for(int i=0;i<=100;i++){
        primary.setValidValue(i,getTimeNowNt());secondary.setValidValue(std::min(100,2*i),getTimeNowNt());
        if(i==45)bad(ford.get(),UnexpectedCode::Inconsistent);else near(ford.get(),i);
    }
    secondary.setValidValue(10,getTimeNowNt());bad(ford.get(),UnexpectedCode::Inconsistent);
    ford.unregister();primary.unregister();secondary.unregister();
    thermistor_conf_s tc{};tc.tempC_1=0;tc.tempC_2=25;tc.tempC_3=100;
    tc.resistance_1=32650;tc.resistance_2=10000;tc.resistance_3=680;tc.bias_resistor=2490;
    ThermistorFunc therm;therm.configure(tc);
    near(therm.convert(tc.resistance_1),tc.tempC_1);near(therm.convert(tc.resistance_2),tc.tempC_2);near(therm.convert(tc.resistance_3),tc.tempC_3);
    bad(therm.convert(0),UnexpectedCode::Low);
    Sensor::resetRegistry();return count;
}
