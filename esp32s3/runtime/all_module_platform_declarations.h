#pragma once
// Only the all-module object audit may use these declarations. They have no
// executable implementations and must never be linked into a firmware image.
#ifndef RUSEFI_ALL_MODULE_COMPILE_ONLY
#error "Compile audit declarations are not an ESP32 runtime HAL"
#endif
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ff.h"
class FileBufferedWriter;
using tprio_t = int;
using systime_t = TickType_t;
using sysinterval_t = TickType_t;
using msg_t = int32_t;
#define CH_CFG_ST_FREQUENCY configTICK_RATE_HZ
#define NORMALPRIO 16
#define LOWPRIO 1
#if defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
#include "native_thread_runtime.h"
#else
namespace chibios_rt {
class ThreadReference {
public:
    void requestTerminate();
    msg_t wait();
};
template<int StackSize> class BaseStaticThread {
public:
    ThreadReference start(tprio_t);
protected:
    virtual void main() = 0;
    void setName(const char*);
};
}
#endif
bool chThdShouldTerminateX();
systime_t chVTGetSystemTime();
systime_t chTimeAddX(systime_t, sysinterval_t);
systime_t chThdSleepUntilWindowed(systime_t, systime_t);
void chThdSleepMilliseconds(uint32_t);
void chThdSleepMicroseconds(uint32_t);
void chThdSleep(sysinterval_t);
[[noreturn]] void chThdExit(msg_t);

// Native object audit only: retain actual error sentinel and busy-wait semantics
// from firmware/global.h, and do not substitute successful hardware operations.
#define EFI_ERROR_CODE 0xffffffff
#define UNIT_TEST_BUSY_WAIT_CALLBACK() {}
#define CCM_OPTIONAL
#define MSG_OK ((msg_t)0)
using time_msecs_t = uint32_t;
#if defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
#include "native_virtual_timer.h"
#else
using vtfunc_t = void (*)(void*, void*);
struct virtual_timer_t { void* opaque; };
void chVTObjectInit(virtual_timer_t*);
#endif
#define TIME_MS2I(ms) pdMS_TO_TICKS(ms)
int getCurrentRemainingStack();
#define EXPECTED_REMAINING_STACK 128
#define hasLotsOfRemainingStack() (getCurrentRemainingStack() > EXPECTED_REMAINING_STACK)
// Declarations only: the actual pin HAL remains unlinked.
bool efiReadPin(brain_pin_e pin);
bool efiReadPin(brain_pin_e pin, pin_input_mode_e mode);

// Object-only defaults from firmware/global.h; actual runtime task sizing is separate.
#define UTILITY_THREAD_STACK_SIZE 400
#define DC_THREAD_STACK_SIZE 512
#define TIME_I2MS(ticks) ((uint32_t)((uint64_t)(ticks) * 1000 / configTICK_RATE_HZ))
#define chsnprintf std::snprintf

systime_t chVTGetSystemTimeX();
sysinterval_t chTimeDiffX(systime_t start, systime_t end);

// Compile audit only: unresolved task event and queue contracts.
using eventmask_t = uint32_t;
#define EVENT_MASK(n) (eventmask_t(1) << (n))
thread_t* chThdGetSelfX();
void chEvtSignal(thread_t*, eventmask_t);
eventmask_t chEvtWaitAnyTimeout(eventmask_t, sysinterval_t);
eventmask_t chEvtGetAndClearEvents(eventmask_t);
struct threads_queue_t { void* opaque; };
void osalThreadQueueObjectInit(threads_queue_t*);
void osalThreadDequeueNextI(threads_queue_t*, msg_t);
void osalThreadDequeueAllI(threads_queue_t*, msg_t);
msg_t osalThreadEnqueueTimeoutS(threads_queue_t*, sysinterval_t);
void chSysLock();
void chSysUnlock();
#define MSG_RESET ((msg_t)-2)
#if !defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
namespace chibios_rt {
class CounterSemaphore {
public:
    explicit CounterSemaphore(int);
    void signal();
    msg_t wait();
};
}

#endif
// Object audit: actual implementations must be provided at linkage.
extern const iomode_t PAL_MODE_OUTPUT_PUSHPULL;
void onApplyPreset();
#define chvsnprintf std::vsnprintf
