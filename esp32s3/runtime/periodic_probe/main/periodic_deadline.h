#pragma once
#include <cstdint>
namespace rusefi::esp32s3 {
// Microsecond deadline arithmetic independent of the RTOS tick frequency.
// Single task owns this object. Late arrivals skip missed slots, never replay them.
class PeriodicDeadline {
public:
    explicit constexpr PeriodicDeadline(uint32_t periodUs) : period_(periodUs) {}
    constexpr bool start(int64_t now) {
        if (!period_ || now < 0 || now > INT64_MAX - period_) return false;
        next_ = now + period_; skipped_ = 0; started_ = true; return true;
    }
    constexpr int64_t next() const { return next_; }
    constexpr uint64_t skipped() const { return skipped_; }
    constexpr bool due(int64_t now) const { return started_ && now >= next_; }
    constexpr bool advance(int64_t now) {
        if (!due(now)) return false;
        const auto missed = static_cast<uint64_t>(now - next_) / period_;
        const auto step = static_cast<uint64_t>(period_) * (missed + 1);
        if (step > static_cast<uint64_t>(INT64_MAX - next_) || missed > UINT64_MAX - skipped_) {
            started_ = false; return false;
        }
        next_ += static_cast<int64_t>(step); skipped_ += missed; return true;
    }
private:
    uint32_t period_;
    int64_t next_ = 0;
    uint64_t skipped_ = 0;
    bool started_ = false;
};
}
