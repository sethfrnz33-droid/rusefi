#pragma once
// Temporary task-context diagnostic sink, not the production TS logging queue.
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

namespace rusefi::esp32s3 {
inline void emitAuditDiagnostic(const char* fmt, va_list args) {
    // Keep the existing refusal for contexts where libc formatting is unsafe.
    if (xPortInIsrContext() || rusefi_esp32s3::locked()) {
        esp_rom_printf("engine-link: unsupported diagnostic context\n");
        std::abort();
    }
    std::vprintf(fmt, args);
    std::putchar('\n');
}
}
