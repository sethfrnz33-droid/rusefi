/*
 * @file periodic_task.cpp
 *
 * @date: Jul 8, 2019
 * @author Andrey Belomutskiy, (c) 2012-2020
 */

#include "periodic_task.h"
#include "os_util.h"
#include "perf_trace.h"

#if !EFI_UNIT_TEST
#if defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
static void nativePeriodicDispatch(void* timer, void* controller) {
    runAndScheduleNext(static_cast<virtual_timer_t*>(timer), static_cast<PeriodicTimerController*>(controller));
}
#endif
void runAndScheduleNext(virtual_timer_t *vtp, PeriodicTimerController *controller) {
	{
		ScopePerf perf(PE::PeriodicTimerControllerPeriodicTask);
		controller->PeriodicTask();
	}

#if defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
    const auto ms = controller->getPeriodMs();
    if (ms <= 0) std::abort();
    nativeVirtualTimerArmUs(vtp, uint64_t(ms) * 1000, nativePeriodicDispatch, controller);
#else
	chVTSetAny(vtp, TIME_MS2I(controller->getPeriodMs()), (vtfunc_t) &runAndScheduleNext, controller);
#endif
}
#endif /* EFI_UNIT_TEST */
