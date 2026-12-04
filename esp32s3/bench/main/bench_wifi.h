#pragma once
#include <cstdint>
struct BenchTelemetry {
    uint32_t seconds, rpm, assertions, callbacks, lateTicks, internalHeap, psram, stage, requests;
    uint32_t injectorChecks, pulseUs, stressCallbacks, stressLate;
};
BenchTelemetry readBenchTelemetry();
void startBenchWifi();
