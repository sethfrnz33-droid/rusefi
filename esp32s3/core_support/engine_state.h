#pragma once
struct TriggerBenchEngineState { float engineCycle=720; };
inline TriggerBenchEngineState* getEngineState(){static TriggerBenchEngineState state; return &state;}
