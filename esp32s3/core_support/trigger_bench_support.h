#pragma once
#include <cstring>
#include <iterator>
#include "generated_lookup_meta.h"
#define FOUR_STROKE_CYCLE_DURATION 720
#define TWO_STROKE_CYCLE_DURATION 360
#define SYMMETRICAL_CRANK_SENSOR_DIVIDER 4
#define SYMMETRICAL_THREE_TIMES_CRANK_SENSOR_DIVIDER 6
#define SYMMETRICAL_FIVE_TIMES_CRANK_SENSOR_DIVIDER 10
#define SYMMETRICAL_SIX_TIMES_CRANK_SENSOR_DIVIDER 12
#define SYMMETRICAL_TWELVE_TIMES_CRANK_SENSOR_DIVIDER 24
#define PUBLIC_API_WEAK __attribute__((weak))
#ifndef UNUSED
#define UNUSED(x) (void)(x)
#endif
struct trigger_config_s { trigger_type_e type; int customTotalToothCount; int customSkippedToothCount; };
static_assert(sizeof(trigger_config_s)==12);
template<class T, size_t N, class V> void setArrayValues(T (&a)[N], V v) { for(auto& x:a) x=static_cast<T>(v); }
namespace efi { using std::size; }
inline bool isSameF(float a,float b) {return std::fabs(a-b)<1e-6f;}
inline float efiRound(float v,float p) {return std::round(v/p)*p;}
#include "state_sequence.h"
#include "trigger_structure.h"
#include "trigger_universal.h"
inline const char* getTriggerWheel(TriggerWheel w) {return w==TriggerWheel::T_PRIMARY?"primary":"secondary";}
#ifdef RUSEFI_DECODER_HOST
const char* getTrigger_value_e(TriggerValue v);
#else
inline const char* getTrigger_value_e(TriggerValue v) {return v==TriggerValue::RISE?"rise":"fall";}
#endif
inline const char* getTrigger_type_e(trigger_type_e) {return "bench trigger";}
angle_t getEngineCycle(operation_mode_e operationMode);
int getPreviousIndex(int currentIndex,int size);
bool needEvent(int currentIndex,const MultiChannelStateSequence& mcss,int channelIndex);
