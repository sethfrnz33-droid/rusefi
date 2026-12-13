#pragma once
// One ISR/task producer and one task consumer per channel. Allocate in
// internal RAM for ISR use. No blocking, allocation or decoder calls in producer.
#include "native_sent_capture.h"
#include <atomic>
#include <stddef.h>

namespace rusefi::esp32s3 {
template<size_t Capacity> class NativeSentQueue {
    static_assert(Capacity >= 2 && Capacity <= 65536 && !(Capacity & (Capacity-1)));
public:
    using Edge = NativeSentCapture::Edge;
    enum class Result { Idle, Progress, Frame, Fault };
    NativeSentQueue(uint64_t maxAgeUs, uint32_t clockHz) : capture_(maxAgeUs, clockHz) {}
    NativeSentQueue(const NativeSentQueue&) = delete;
    NativeSentQueue& operator=(const NativeSentQueue&) = delete;

    // Producer owns head and sets the fault latch; count every attempted
    // capture in Edge::sequence, including those rejected here.
    bool post(const Edge& edge) {
        if (fault_.load(std::memory_order_acquire)) return false;
        if (edge.flags) { reportLoss(); return false; }
        const uint32_t head = head_.load(std::memory_order_relaxed);
        if (head - tail_.load(std::memory_order_acquire) == Capacity) {
            reportLoss(); return false;
        }
        slots_[head & (Capacity-1)] = edge;
        head_.store(head+1, std::memory_order_release);
        return true;
    }
    // Called by the same producer even when no subsequent edge will arrive.
    void reportLoss() { fault_.store(true, std::memory_order_release); }

    // Consumer owns tail and all decoder state. On loss, discard all
    // pre-fault records before re-opening the producer. No old frame may
    // be reconstructed from the backlog after the latch has been observed.
    Result serviceOne() {
        if (recoverLoss()) return Result::Fault;
        const uint32_t tail = tail_.load(std::memory_order_relaxed);
        if (tail == head_.load(std::memory_order_acquire)) return Result::Idle;
        const Edge edge = slots_[tail & (Capacity-1)];
        tail_.store(tail+1, std::memory_order_release);
        const auto rc = capture_.edge(edge);
        if (recoverLoss()) return Result::Fault;
        if (rc == NativeSentCapture::Result::Fault) return Result::Fault;
        return rc == NativeSentCapture::Result::Frame ? Result::Frame : Result::Progress;
    }
    // Consumer only: read a snapshot only after queued records have been
    // serviced. Check both ends to avoid publishing across an observed loss.
    bool read(uint64_t nowUs, NativeSentDecoder::Reading& out) {
        if (recoverLoss() || pending()) return false;
        NativeSentDecoder::Reading value{};
        if (!capture_.read(nowUs, value)) return false;
        if (recoverLoss() || pending()) return false;
        out = value;
        return true;
    }
    // A polling consumer must inspect this even if no edge is queued.
    bool pending() const {
        return fault_.load(std::memory_order_acquire) ||
            head_.load(std::memory_order_acquire) != tail_.load(std::memory_order_acquire);
    }
private:
    bool recoverLoss() {
        if (!fault_.load(std::memory_order_acquire)) return false;
        // Once latched the sole producer stops enqueueing until cleared.
        tail_.store(head_.load(std::memory_order_acquire), std::memory_order_release);
        capture_.reset();
        fault_.store(false, std::memory_order_release);
        return true;
    }
    NativeSentCapture capture_;
    Edge slots_[Capacity]{};
    std::atomic<uint32_t> head_{0}, tail_{0};
    std::atomic<bool> fault_{false};
};
}
