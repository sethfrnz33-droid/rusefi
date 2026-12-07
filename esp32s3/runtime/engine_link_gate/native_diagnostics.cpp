// Explicit audit-only native diagnostics. Not the production logging central.
#ifndef RUSEFI_ALL_MODULE_COMPILE_ONLY
#error "Audit-only diagnostic adapter"
#endif
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "scheduler_lock.h"
#include "esp_rom_sys.h"

namespace {
void emit(const char* fmt, va_list args) {
    // No libc formatting under the scheduler lock or in interrupt context.
    // Fail closed until the native asynchronous diagnostic path is implemented.
    if (xPortInIsrContext() || rusefi_esp32s3::locked()) {
        esp_rom_printf("engine-link: unsupported diagnostic context\n");
        std::abort();
    }
    std::vprintf(fmt, args);
    std::putchar('\n');
}
}
void efiPrintf(const char* fmt, ...) {
    va_list args; va_start(args, fmt); emit(fmt, args); va_end(args);
}
namespace priv {
void efiPrintfInternal(const char* fmt, ...) {
    va_list args; va_start(args, fmt); emit(fmt, args); va_end(args);
}
}
bool isLocked() { return rusefi_esp32s3::locked(); }
bool isIsrContext() { return xPortInIsrContext(); }
