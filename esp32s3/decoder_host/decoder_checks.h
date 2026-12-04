#pragma once
#include <cstdint>
// Synthetic decoder bench only; -1 outside the test.
int64_t decoderBenchClock();
unsigned runDecoderBench();

// Last actual calculated RPM from the completed synthetic test matrix.
uint32_t decoderBenchLastRpm();

// Recorded upstream decoder result, in sync-relative engine coordinates.
// Only cam-speed/full-cycle fixtures qualify for sequential replay.
struct DecodedPhaseSample {
    int64_t timestampTicks=0;
    float rpm=0,phase=0;
    bool synchronized=false,fullCycle=false;
    bool ready() const {return synchronized&&fullCycle&&rpm>0;}
};
constexpr unsigned decoderPhaseCases=12;
unsigned prepareV8DecodedPhaseSamples(DecodedPhaseSample (&samples)[decoderPhaseCases]);
