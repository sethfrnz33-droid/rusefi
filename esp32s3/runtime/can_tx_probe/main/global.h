#pragma once
// Minimal test-only declarations for the original CAN TX translation unit.
// No engine control, real CAN HAL, or other controller task is linked.
#include <atomic>
#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include <rusefi/arrays.h>
#include "perf_trace.h"
using msg_t = int32_t;
using systime_t = TickType_t;
using sysinterval_t = TickType_t;
using efitick_t = int64_t;
using efitimems_t = uint32_t;
#define EFI_CAN_BUS_COUNT 2
#define CH_CFG_ST_FREQUENCY configTICK_RATE_HZ
#define TIME_MS2I(ms) pdMS_TO_TICKS(ms)
#define MSG_OK 0
#define MSG_RESET -2
#define MSG_TIMEOUT -1
#define TRUE 1
#define UNUSED(x) (void)(x)
inline systime_t chVTGetSystemTimeX() { return xTaskGetTickCount(); }
inline uint32_t getTimeNowMs() { return uint32_t(esp_timer_get_time()/1000); }
[[noreturn]] inline void criticalError(const char*, ...) { std::abort(); }
inline void efiPrintf(const char*, ...) { std::abort(); }
template<typename T, size_t N> void setArrayValues(T (&a)[N], T value) { std::fill_n(a, N, value); }
inline void setArrayValues(uint8_t (&a)[8], int value) { std::fill_n(a, 8, uint8_t(value)); }
struct FixtureEngine { std::atomic<bool> allowCanTx{true}; };
struct FixtureConfig { bool verboseCan=false, verboseCan2=false; };
extern FixtureEngine* engine;
extern FixtureConfig* engineConfiguration;
// Uninstantiated fifo_buffer_sync template requires these declarations.
struct threads_queue_t { void* opaque; };
void osalThreadQueueObjectInit(threads_queue_t*);
void osalThreadDequeueNextI(threads_queue_t*, msg_t);
void osalThreadDequeueAllI(threads_queue_t*, msg_t);
msg_t osalThreadEnqueueTimeoutS(threads_queue_t*, sysinterval_t);
void chSysLock();
void chSysUnlock();
