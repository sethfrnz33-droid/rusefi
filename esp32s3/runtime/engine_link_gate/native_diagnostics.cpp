// Explicit audit-only native diagnostics. Not the production logging central.
#ifndef RUSEFI_ALL_MODULE_COMPILE_ONLY
#error "Audit-only diagnostic adapter"
#endif
#include "native_audit_diagnostics.h"

void efiPrintf(const char* fmt, ...) {
    va_list args; va_start(args, fmt); rusefi::esp32s3::emitAuditDiagnostic(fmt, args); va_end(args);
}
namespace priv {
// Older isolated link fixtures omit loggingcentral.cpp; the full target owns this symbol.
__attribute__((weak)) void efiPrintfInternal(const char* fmt, ...) {
    va_list args; va_start(args, fmt); rusefi::esp32s3::emitAuditDiagnostic(fmt, args); va_end(args);
}
}
bool isLocked() { return rusefi_esp32s3::locked(); }
bool isIsrContext() { return xPortInIsrContext(); }
