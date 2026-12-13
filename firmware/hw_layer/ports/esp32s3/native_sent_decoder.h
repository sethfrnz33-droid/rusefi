#pragma once
// Single task owns a decoder instance and supplies captured pulse intervals.
// This adapter does not configure hardware or publish sensor values.
#include "sent_decoder.h"
#include <stdint.h>

namespace rusefi::esp32s3 {
class NativeSentDecoder {
public:
    struct Reading { uint8_t status; uint16_t signal0, signal1; uint64_t capturedUs; };
    explicit NativeSentDecoder(uint64_t maxAgeUs) : maxAgeUs_(maxAgeUs) {}
    int pulse(uint16_t clocks, uint8_t flags, uint64_t captureUs) {
        if (!clocks || flags || (hasPulse_ && captureUs <= lastPulseUs_)) {
            reset();
            return -1;
        }
        if (hasPulse_ && captureUs - lastPulseUs_ > maxAgeUs_) reset();
        lastPulseUs_ = captureUs;
        hasPulse_ = true;
        const int result = decoder_.Decoder(clocks);
        if (result > 0) {
            lastValidUs_ = captureUs;
            valid_ = true;
        }
        return result;
    }
    bool read(uint64_t nowUs, Reading& out) {
        if (!valid_ || nowUs < lastPulseUs_ || nowUs - lastValidUs_ > maxAgeUs_) return false;
        Reading value{};
        if (decoder_.GetSignals(&value.status, &value.signal0, &value.signal1) != 0) return false;
        value.capturedUs = lastValidUs_;
        out = value;
        return true;
    }
    void reset() {
        decoder_ = sent_channel{};
        valid_ = hasPulse_ = false;
        lastPulseUs_ = lastValidUs_ = 0;
    }
private:
    sent_channel decoder_{};
    const uint64_t maxAgeUs_;
    uint64_t lastPulseUs_ = 0, lastValidUs_ = 0;
    bool valid_ = false, hasPulse_ = false;
};
}
