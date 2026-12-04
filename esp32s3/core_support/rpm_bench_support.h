#pragma once
// Bench-only synchronized trigger context for the original InstantRpmCalculator.
// This does not discover synchronization or accept external inputs.
#include <rusefi/rusefi_time_types.h>
#define US_TO_NT_MULTIPLIER 4
#define EFI_SHAFT_POSITION_INPUT 1
#define RPM_LOW_THRESHOLD 25 // upstream trigger_central.h default
struct RpmBenchTriggerCentral { TriggerWaveform triggerShape; unsigned engineCycleEventCount=0; float gapAnchorCorrectionDeg=0; };
inline RpmBenchTriggerCentral* getTriggerCentral() { static RpmBenchTriggerCentral central; return &central; }
inline int getCrankDivider(operation_mode_e mode) { auto& shape=getTriggerCentral()->triggerShape; if (mode!=shape.getWheelOperationMode()) std::abort(); return static_cast<int>(shape.getLength()/shape.getSize()); }
template<class A, class B> auto minI(A a,B b) { return std::min(static_cast<size_t>(a),static_cast<size_t>(b)); }
#define assertIsInBoundsWithResult(index,array,msg,result) efiAssert(ObdCode::OBD_PCM_Processor_Fault, std::is_unsigned_v<decltype(index)> && (index)<efi::size(array),msg,result)
#include "instant_rpm_calculator.h"
