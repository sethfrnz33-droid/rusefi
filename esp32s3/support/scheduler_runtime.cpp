#include "pch.h"
#include "scheduler_clock.h"
#include "port_microsecond_timer.h"
#include "microsecond_timer.h"
BenchEngine ___engine;
static BenchConfig config;
BenchConfig* engineConfiguration = &config;
#ifdef RUSEFI_WITH_DECODER_BENCH
#include "../decoder_host/decoder_checks.h"
#endif
// One-way switch after synthetic decoder tests, before scheduling any physical alarm.
static bool physicalClockOnly=false;
void usePhysicalSchedulerClock(){physicalClockOnly=true;}
efitick_t getTimeNowNt() {
#ifdef RUSEFI_WITH_DECODER_BENCH
    // Only used during the synthetic bench, before the scheduler starts.
    if(!physicalClockOnly){
        const auto synthetic=decoderBenchClock();
        if (synthetic>=0) return synthetic;
    }
#endif
    return static_cast<efitick_t>(esp32s3SchedulerTicks());
}
efitimeus_t getTimeNowUs() { return NT2US(getTimeNowNt()); }
void initMicrosecondTimer() { portInitMicrosecondTimer(); }
// Bench substitute for the production wrapper (whose watchdog and thread dependencies
// are unavailable). Calls the real ESP32-S3 port and real upstream executor.
void setHardwareSchedulerTimer(efitick_t now, efitick_t due) {
    if (due - now >= TOO_FAR_INTO_FUTURE_NT) std::abort();
    portSetHardwareSchedulerTimer(now, std::max(due, now + US2NT(2)));
}
void globalTimerCallback();
void portMicrosecondTimerCallback() { globalTimerCallback(); }
