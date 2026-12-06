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
bool chThdShouldTerminateX();
systime_t chVTGetSystemTime();
systime_t chTimeAddX(systime_t, sysinterval_t);
systime_t chThdSleepUntilWindowed(systime_t, systime_t);
void chThdSleepMilliseconds(uint32_t);
void chThdSleepMicroseconds(uint32_t);
void chThdSleep(sysinterval_t);
[[noreturn]] void chThdExit(msg_t);
