#pragma once
#include <cstdint>
struct BenchTelemetry {
    uint32_t seconds, rpm, assertions, callbacks, lateTicks, internalHeap, psram, stage, requests;
    uint32_t injectorChecks, pulseUs, stressCallbacks, stressLate;
    uint32_t continuousCount, continuousLate, over5, over10, loadCount, pollDelta, loadPulse;
};
BenchTelemetry readBenchTelemetry();
void startBenchWifi();

uint32_t benchOutputPolls();
