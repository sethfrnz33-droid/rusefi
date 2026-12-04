#pragma once
#include <stdint.h>

namespace rusefi_esp32s3 {
constexpr uint32_t tick_hz = 4000000;
constexpr uint32_t minimum_lead = 8; // 2 us, matches upstream scheduler minimum
// The upstream scheduler permits deadlines no more than ten seconds ahead,
// so the signed half-range interpretation of its 32-bit counter is unambiguous.
constexpr uint64_t alarm_count(uint64_t raw, uint32_t target) {
    const uint32_t delta = target - static_cast<uint32_t>(raw);
    return raw + ((delta >= 0x80000000u || delta < minimum_lead)
                  ? minimum_lead : delta);
}
}
