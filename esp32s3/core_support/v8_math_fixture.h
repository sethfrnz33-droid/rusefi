#pragma once
// Synthetic inputs for the original calculation methods only. No live ECU tune.
#include <rusefi/scaled_channel.h>
#include "efi_interpolation.h"
#include <rusefi/interpolation.h>
using temperature_t = float;
extern float v8FixtureAfrAdder;
extern float v8FixtureBattery;
struct V8DwellConfig {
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
enum class SensorType { BatteryVoltage };
struct Sensor { static float getOrZero(SensorType){return v8FixtureBattery;} };
#define getOneDegreeTimeMs(rpm) (1000.0f * 60 / 360 / (rpm))
#endif
