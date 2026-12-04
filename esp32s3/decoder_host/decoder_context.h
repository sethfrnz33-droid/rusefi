#pragma once
#ifndef RUSEFI_DECODER_HOST
#error Host-only decoder fixture
#endif
#if EFI_PROD_CODE || (defined(ESP_PLATFORM) && !defined(RUSEFI_WITH_DECODER_BENCH))
#error This fixture cannot be used in production firmware
#endif
#include <optional>
#include <rusefi/timer.h>
#include <rusefi/rusefi_time_math.h>
#include "trigger_decoder.h"
using efidur_t = efitick_t;
constexpr int EFI_ERROR_CODE = -1;
inline bool isTriggerUpEvent(trigger_event_e e) {return e==SHAFT_PRIMARY_RISING || e==SHAFT_SECONDARY_RISING;}
inline bool isInRange(float low,float value,float high) {return low<=value && value<=high;}
inline const char* boolToString(bool v) {return v?"true":"false";}
inline auto getTimeNowS() {return getTimeNowNt()/NT_PER_SECOND;}
enum class SensorType {Rpm};
struct Sensor {static inline float rpm=0; static float getOrZero(SensorType){return rpm;}};
enum class DecoderBenchPE {DecodeTriggerEvent};
using PE=DecoderBenchPE;
struct DecoderBenchScopePerf {explicit DecoderBenchScopePerf(PE) {}};
using ScopePerf=DecoderBenchScopePerf;
struct DecoderTestPin {bool value=false; void setValue(bool v){value=v;} void toggle(){value=!value;}};
inline struct {DecoderTestPin debugTriggerSync,debugTriggerState;} enginePins;
struct DecoderTestEngine {struct {InstantRpmCalculator instantRpm;} triggerCentral; struct {Timer lastTdcTimer;} rpmCalculator;};
inline DecoderTestEngine* engine=nullptr;

struct engine_configuration_s;
#define assertIsInBounds(index,array,msg) efiAssertVoid(ObdCode::OBD_PCM_Processor_Fault, (index)<efi::size(array),msg)
