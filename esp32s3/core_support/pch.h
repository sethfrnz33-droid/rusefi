#pragma once
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstddef>
#include "efifeatures.h"
#include "rusefi_types.h"
#include "firing_order.h"
#include "error_handling.h"
// Bench-only configuration fields, not a binary ECU tune layout.
struct EngineMathBenchConfig {
    struct { int rpm = 400; } cranking;
    bool overrideTriggerGaps = false;
    float applyNonlinearBelowPulse = 0;
    float injectorCorrectionPolynomial[4] = {};
    float displacement = 2.0f;
    unsigned cylindersCount = 4;
    firing_order_e firingOrder = FO_1_3_4_2;
    Gpio triggerInputPins[2] = {Gpio::Unassigned,Gpio::Unassigned};
};
extern EngineMathBenchConfig* coreBenchConfiguration;
#define engineConfiguration coreBenchConfiguration
// Matches the fields/types of pid_s in the supplied generated board config.
struct pid_s {
    float pFactor, iFactor, dFactor;
    int16_t offset, periodMs, minValue, maxValue;
};
static_assert(sizeof(pid_s) == 20);
inline int maxI(int a, int b) { return std::max(a,b); }
void efiPrintf(const char*, ...);
void chThdSleepMilliseconds(int ms);
#ifdef RUSEFI_TRIGGER_BENCH
#include "trigger_bench_support.h"
#endif
#ifdef RUSEFI_RPM_BENCH
#include "rpm_bench_support.h"
#endif

#ifdef RUSEFI_DECODER_HOST
#include "decoder_context.h"
#endif
