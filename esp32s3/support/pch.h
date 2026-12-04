#pragma once
#include "global.h"
#include "single_timer_executor.h"
// Unavailable logging/telemetry dependencies are represented ONLY in this bench.
#include "obd_error_codes.h"
enum class PE { EventQueueInsertTask, EventQueueExecuteAll, EventQueueExecuteCallback,
    SingleTimerExecutorScheduleByTimestamp, SingleTimerExecutorDoExecute, SingleTimerExecutorScheduleTimerCallback };
struct ScopePerf { explicit ScopePerf(PE) {} };
[[noreturn]] inline void criticalError(const char* fmt, ...) { std::fprintf(stderr, "critical: %s\n", fmt); std::abort(); }
template<typename... Args> inline void firmwareError(ObdCode, const char* fmt, Args...) { criticalError(fmt); }
template<typename... Args> inline void warning(ObdCode, const char*, Args...) {}
#define efiAssert(code,condition,message,ret) do { if (!(condition)) { criticalError(message); return ret; } } while (0)
#define efiAssertVoid(code,condition,message) do { if (!(condition)) { criticalError(message); return; } } while (0)
inline bool hasLotsOfRemainingStack() { return true; } // bench has no production stack analyzer
inline int maxI(int a, int b) { return std::max(a,b); }
struct BenchEngine { SingleTimerExecutor scheduler; };
extern BenchEngine ___engine;
constexpr int DBG_EXECUTOR = 1;
struct BenchConfig { int debugMode = 0; };
extern BenchConfig* engineConfiguration;
