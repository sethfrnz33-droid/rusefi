/**
 * @file	rusefi.h
 *
 * @date Dec 25, 2013
 * @author Andrey Belomutskiy, (c) 2012-2020
 */

#pragma once

#if defined(RUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME)
[[noreturn]] void runRusEfi();
extern "C" [[noreturn]] void rebootNow();
[[noreturn]] void runNativeRusEfiStartup();
#else
__NO_RETURN void runRusEfi();
__NO_RETURN void rebootNow();
#endif

void preHalInit();
