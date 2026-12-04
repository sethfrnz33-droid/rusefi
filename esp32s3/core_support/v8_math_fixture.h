#pragma once
// Synthetic inputs for the original calculation methods only. No live ECU tune.
#include <rusefi/scaled_channel.h>
#include "efi_interpolation.h"
#include <rusefi/interpolation.h>
using temperature_t = float;
extern float v8FixtureAfrAdder;
extern float v8FixtureBattery;
extern float v8FixtureClt,v8FixtureIat;
extern bool v8FixtureCltValid,v8FixtureIatValid;
struct V8DwellConfig {
    float ignitionCltCorrLoadBins[2]={30,120};
    float ignitionCltCorrTempBins[2]={0,100};
    float ignitionCltCorrTable[2][2]={{4,0},{2,-2}};
    float ignitionIatCorrLoadBins[2]={30,120};
    float ignitionIatCorrTempBins[2]={0,100};
    float ignitionIatCorrTable[2][2]={{0,-4},{-2,-6}};
    float ignitionRpmBins[3]={1000,6000,12000};
    float ignitionLoadBins[3]={30,75,120};
    float ignitionTable[3][3]={{20,30,40},{15,25,35},{10,20,30}};
    float ignTrimRpmBins[2]={1000,12000};
    float ignTrimLoadBins[2]={30,120};
    struct Trim { float table[2][2]{}; } ignTrims[8]{};
    float ignitionDwellForCrankingMs=4;
    bool dwellDutyModeEnabled=false;
    float dwellDutyPercent=30;
    float sparkDwellRpmBins[4]={1000,3000,6000,12000};
    float sparkDwellValues[4]={3,3,2.5f,2};
    float dwellVoltageCorrVoltBins[4]={8,10,12,14};
    float dwellVoltageCorrValues[4]={1.5f,1.25f,1.0f,0.9f};
};
extern V8DwellConfig v8DwellConfig;
// The original dwell implementation uses these names. Redirect ONLY its TU.
#ifdef RUSEFI_V8_DWELL_SOURCE
#undef engineConfiguration
#define engineConfiguration (&v8DwellConfig)
#define config (&v8DwellConfig)
enum class SensorType { BatteryVoltage,Clt,Iat };
struct Sensor {
    struct Reading { float Value; bool valid; explicit operator bool() const{return valid;} };
    static Reading get(SensorType type){
        if(type==SensorType::Clt)return {v8FixtureClt,v8FixtureCltValid};
        if(type==SensorType::Iat)return {v8FixtureIat,v8FixtureIatValid};
        return {v8FixtureBattery,true};
    }
    static float getOrZero(SensorType type){auto r=get(type);return r?r.Value:0;}
};
#define getOneDegreeTimeMs(rpm) (1000.0f * 60 / 360 / (rpm))
#endif
