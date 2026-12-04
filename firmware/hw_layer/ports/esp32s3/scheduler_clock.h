#pragma once
#include <cstdint>
// Native 64-bit count, same clock as getTimeNowLowerNt and GPTimer alarms.
uint64_t esp32s3SchedulerTicks();

// Startup ownership check; must be called on the engine core.
bool esp32s3SchedulerClockReady();
