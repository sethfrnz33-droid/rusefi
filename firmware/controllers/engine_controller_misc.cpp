/*
 * @file engine_controller_misc.cpp
 *
 * @date Mar 22, 2020
 * @author Andrey Belomutskiy, (c) 2012-2020
 */

#include "pch.h"

#if !defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
// ChibiOS-only TCB extension. Native ESP-IDF tasks have an opaque TCB.
static uint8_t nextThreadId = 0;
void threadInitHook(void* vtp) {
	// No lock required, this is already under lock
	auto tp = reinterpret_cast<thread_t*>(vtp);
	tp->threadId = ++nextThreadId;
}
#endif

#if ENABLE_PERF_TRACE
void irqEnterHook() {
	perfEventBegin(PE::ISR);
}

void irqExitHook() {
	perfEventEnd(PE::ISR);
}

void contextSwitchHook() {
	perfEventInstantGlobal(PE::ContextSwitch);
}

#else
void irqEnterHook() {}
void irqExitHook() {}
void contextSwitchHook() {}
#endif /* ENABLE_PERF_TRACE */

#if defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME) && !EFI_TUNER_STUDIO
// CAN-originated preset commands share the actual refresh timer even without TS transport.
void onApplyPreset() {
	engine->engineTypeChangeTimer.reset();
}
#endif
