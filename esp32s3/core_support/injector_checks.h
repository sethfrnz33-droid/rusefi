#pragma once
#include <cstdint>
unsigned runInjectorBench();
uint32_t injectorBenchPulseUs();

uint32_t runInjectorLoadStep(unsigned step);

// Synthetic per-cylinder calculated durations, not production tune values.
struct V8PulseMath { float fuelMs,dwellMs,advance; unsigned cylinder; };
V8PulseMath v8CalculatedPulse(unsigned firingIndex,unsigned rpm,unsigned step);
