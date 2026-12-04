#include "pch.h"
#include <cstdarg>
#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#else
#include <chrono>
#include <thread>
#endif
namespace { EngineMathBenchConfig config; }
EngineMathBenchConfig* coreBenchConfiguration = &config;
bool warning(ObdCode, const char* fmt, ...) {
    if (fmt) { va_list a; va_start(a,fmt); std::vfprintf(stderr,fmt,a); va_end(a); std::fputc('\n',stderr); }
    return true;
}
void firmwareError(ObdCode, const char* fmt, ...) {
    if (fmt) { va_list a; va_start(a,fmt); std::vfprintf(stderr,fmt,a); va_end(a); std::fputc('\n',stderr); }
    std::abort();
}
void efiPrintf(const char* fmt, ...) { va_list a; va_start(a,fmt); std::vprintf(fmt,a); va_end(a); }
void chThdSleepMilliseconds(int ms) {
#ifdef ESP_PLATFORM
    if (ms > 0) vTaskDelay(std::max<TickType_t>(1, pdMS_TO_TICKS(ms)));
#else
    if (ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(ms));
#endif
}
