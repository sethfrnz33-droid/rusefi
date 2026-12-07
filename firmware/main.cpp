/**
 * @file	main.cpp
 * @brief C++ main entry point
 *
 * See rusefi.cpp for implementation details notes.
 *
 * @date Nov 29, 2012
 * @author Andrey Belomutskiy, (c) 2012-2023
 *      http://rusefi.com/
 */

#include "pch.h"

#include "rusefi.h"
#if defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
#include "port_microsecond_timer.h"
#include "scheduler_clock.h"
// These remain required board services, not successful no-op implementations.
void baseMCUInit();
void constructNativeEngine();
#else
#include "mpu_util.h"
#endif

#include "fw_configuration.h"
#include "board_overrides.h"

#ifdef HW_HELLEN
#include "hellen_meta.h"
#endif

// this function is used to link all the possibles overrides of the bord, is one of the first func call, before any hw init!
// use ONLY for the setup of the overrides!!
void setup_custom_board_overrides();

std::optional<setup_custom_board_overrides_type> custom_board_preHalInit;

RUSEFI_STACK_FOREIGN_ROOT(idle, "__idle_thread", PORT_IDLE_THREAD_STACK_SIZE);

#if defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
// Separate from app_main: the offline harness must explicitly own the core-1 task.
// Do not link this entrypoint into the existing no-I/O construction fixture.
[[noreturn]] void runNativeRusEfiStartup() {
	if (xPortGetCoreID() != 1 || xPortInIsrContext()) std::abort();
#else
int main(void) {
#endif
#if defined(HW_HELLEN) && !defined(HELLEN_BOARD_MM64)
	// Shared defaults first, so firmware and board callbacks can replace them.
	setupHellenBoardOverrides();
#endif
	setup_custom_fw_overrides();
	setup_custom_board_overrides();
	// Maybe your board needs to do something special before HAL init
	preHalInit();
	call_board_override(custom_board_preHalInit);

	/*
	 * ChibiOS/RT initialization
	 */
#if !defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
	halInit();
	chSysInit();
#endif

	/**
	 * most basic MCU initialization - no configuration access, no external hardware access
	 */
	baseMCUInit();
#if defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
	portInitMicrosecondTimer();
	if (!esp32s3SchedulerClockReady()) std::abort();
	constructNativeEngine();
#endif
	runRusEfi();
#if !defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
	return 0;
#endif
}

RUSEFI_STACK_PROCESS_ROOT();

// Weak linked default implementation (not necessarily required for all boards)
__attribute__((weak)) void preHalInit() { }
