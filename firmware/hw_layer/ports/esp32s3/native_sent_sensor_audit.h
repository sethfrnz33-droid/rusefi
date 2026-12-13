#pragma once
// Offline only: verify original sensor conversion and timestamp propagation.
#if !defined(RUSEFI_NATIVE_SENT_SENSOR_AUDIT) || EFI_PROD_CODE
#error "Offline SENT sensor audit only"
#endif
#include "native_sent_snapshot.h"
#include "efitime.h"
#include "rusefi_enums.h"
using NativeSentReading = rusefi::esp32s3::NativeSentDecoder::Reading;
void nativeSentTpsUpdate(SentInput input, const NativeSentReading* reading, efitick_t timestamp);
void nativeSentPressureUpdate(SentInput input, const NativeSentReading* reading, efitick_t timestamp);
// Snapshot acquisition times MUST use the rusEFI clock epoch (getTimeNowUs),
// not the independent ESP-IDF timer epoch. Caller owns sensor configuration.
inline void nativeSentSensorAuditUpdate(SentInput input, rusefi::esp32s3::NativeSentSnapshot& snapshot) {
    NativeSentReading reading{};
    const auto now = getTimeNowUs();
    const bool valid = now >= 0 && snapshot.read(uint64_t(now), reading);
    const auto timestamp = valid ? US2NT(reading.capturedUs) : 0;
    nativeSentTpsUpdate(input, valid ? &reading : nullptr, timestamp);
    nativeSentPressureUpdate(input, valid ? &reading : nullptr, timestamp);
}
