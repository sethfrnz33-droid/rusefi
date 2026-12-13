#pragma once
// One instance per capture channel, exclusively owned by the decoder task.
// The producer must supply a sequence for EVERY edge, including dropped edges,
// and must flag hardware overcapture. No GPIO allocation or ISR calls here.
#include "native_sent_decoder.h"

namespace rusefi::esp32s3 {
class NativeSentCapture {
public:
    enum class Result { Primed, NoFrame, Frame, Fault };
    struct Edge {
        uint32_t counter;   // free-running hardware capture count, modulo 2^32
        uint32_t sequence;  // monotonically incremented per-channel edge sequence
        uint64_t capturedUs; // monotonic acquisition time, never dequeue time
        uint8_t flags;
    };
    // maxAgeUs must be shorter than a hardware counter wrap interval.
    explicit NativeSentCapture(uint64_t maxAgeUs, uint32_t clockHz)
        : decoder_(maxAgeUs), maxAgeUs_(maxAgeUs),
          configured_(clockHz && maxAgeUs && maxAgeUs <= (UINT64_C(0xffffffff)*1000000)/clockHz) {}
    Result edge(const Edge& e) {
        if (!configured_ || e.flags) { reset(); return Result::Fault; }
        if (!primed_) { prime(e); return Result::Primed; }
        // Modular arithmetic allows exactly one counter/sequence wrap. A
        // missing edge invalidates the entire frame, even if its interval
        // happens to look like a legal SENT nibble.
        const uint32_t interval = e.counter - previous_.counter;
        if (e.sequence != uint32_t(previous_.sequence + 1) ||
            e.capturedUs <= previous_.capturedUs ||
            e.capturedUs - previous_.capturedUs > maxAgeUs_ ||
            !interval || interval > UINT16_MAX) {
            reset(); prime(e); return Result::Fault;
        }
        previous_ = e;
        const int rc = decoder_.pulse(static_cast<uint16_t>(interval), 0, e.capturedUs);
        return rc > 0 ? Result::Frame : rc < 0 ? Result::Fault : Result::NoFrame;
    }
    bool read(uint64_t nowUs, NativeSentDecoder::Reading& out) {
        return configured_ && decoder_.read(nowUs, out);
    }
    // A producer/queue overflow notification must be delivered even when no
    // later edge arrives; call reset before processing any remaining records.
    void reset() { decoder_.reset(); primed_ = false; previous_ = {}; }
private:
    void prime(const Edge& e) { previous_ = e; primed_ = true; }
    NativeSentDecoder decoder_;
    const uint64_t maxAgeUs_;
    const bool configured_;
    bool primed_ = false;
    Edge previous_{};
};
}
