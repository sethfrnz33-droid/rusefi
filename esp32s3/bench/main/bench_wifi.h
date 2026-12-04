#pragma once
#include <cstdint>
struct BenchTelemetry {
    uint32_t seconds, rpm, assertions, callbacks, lateTicks, internalHeap, psram, stage, requests;
};
BenchTelemetry readBenchTelemetry();
void startBenchWifi();
