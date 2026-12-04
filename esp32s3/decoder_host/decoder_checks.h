#pragma once
#include <cstdint>
// Synthetic decoder bench only; -1 outside the test.
int64_t decoderBenchClock();
unsigned runDecoderBench();

// Last actual calculated RPM from the completed synthetic test matrix.
uint32_t decoderBenchLastRpm();
