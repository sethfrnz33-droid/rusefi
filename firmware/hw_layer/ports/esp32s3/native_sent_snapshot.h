#pragma once
// Task-context handoff of a complete CRC-validated SENT reading.
// One decoder publishes and invalidates; any task may read. No hardware I/O.
#include "native_sent_decoder.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include <cstdlib>

namespace rusefi::esp32s3 {
class NativeSentSnapshot {
public:
    using Reading = NativeSentDecoder::Reading;
    explicit NativeSentSnapshot(uint64_t maxAgeUs) : maxAgeUs_(maxAgeUs) {
        if (!maxAgeUs_) std::abort();
    }
    NativeSentSnapshot(const NativeSentSnapshot&) = delete;
    NativeSentSnapshot& operator=(const NativeSentSnapshot&) = delete;
    // Retain the capture timestamp across invalidation: delayed or duplicate
    // records must not revive a failed channel. Only a new frame can do so.
    bool publish(const Reading& value, uint64_t nowUs) {
        Guard guard(mux_);
        if (value.status > 15 || value.signal0 > 4095 || value.signal1 > 4095 ||
            value.capturedUs > nowUs || nowUs - value.capturedUs > maxAgeUs_ ||
            (seen_ && value.capturedUs <= reading_.capturedUs)) {
            valid_ = false;
            return false;
        }
        reading_ = value;
        seen_ = valid_ = true;
        return true;
    }
    void invalidate() { Guard guard(mux_); valid_ = false; }
    bool read(uint64_t nowUs, Reading& out) {
        Guard guard(mux_);
        if (!valid_ || nowUs < reading_.capturedUs || nowUs - reading_.capturedUs > maxAgeUs_) return false;
        out = reading_;
        return true;
    }
private:
    struct Guard {
        explicit Guard(portMUX_TYPE& mux) : mux_(mux) {
            if (xPortInIsrContext()) std::abort();
            portENTER_CRITICAL(&mux_);
        }
        ~Guard() { portEXIT_CRITICAL(&mux_); }
        Guard(const Guard&) = delete;
        Guard& operator=(const Guard&) = delete;
        portMUX_TYPE& mux_;
    };
    portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
    const uint64_t maxAgeUs_;
    Reading reading_{};
    bool seen_ = false, valid_ = false;
};
}
