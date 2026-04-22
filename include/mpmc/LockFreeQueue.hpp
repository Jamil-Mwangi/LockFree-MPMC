#pragma once

#include <atomic>
#include <vector>
#include <cstddef>
#include <stdexcept>

namespace mpmc {

/**
 * @brief A lock-free Multi-Producer Multi-Consumer (MPMC) queue.
 * Implementation based on Dmitry Vyukov's bounded MPMC queue algorithm.
 */
template <typename T>
class LockFreeQueue {
public:
    explicit LockFreeQueue(size_t capacity)
        : capacity_(capacity),
          buffer_mask_(capacity - 1),
          buffer_(capacity),
          head_(0),
          tail_(0) {
        if ((capacity < 2) || ((capacity & (capacity - 1)) != 0)) {
            throw std::invalid_argument("Capacity must be a power of 2 and >= 2");
        }
        for (size_t i = 0; i < capacity; ++i) {
            buffer_[i].sequence.store(i, std::memory_order_relaxed);
        }
    }

    LockFreeQueue(const LockFreeQueue&) = delete;
    LockFreeQueue& operator=(const LockFreeQueue&) = delete;

    bool enqueue(T const& data) {
        size_t pos = tail_.load(std::memory_order_relaxed);
        for (;;) {
            auto& slot = buffer_[pos & buffer_mask_];
            size_t seq = slot.sequence.load(std::memory_order_acquire);
            intptr_t diff = static_cast<intptr_t>(seq) - static_cast<intptr_t>(pos);

            if (diff == 0) {
                if (tail_.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed)) {
                    slot.data = data;
                    slot.sequence.store(pos + 1, std::memory_order_release);
                    return true;
                }
            } else if (diff < 0) {
                return false;
            } else {
                pos = tail_.load(std::memory_order_relaxed);
            }
        }
    }

    bool dequeue(T& data) {
        size_t pos = head_.load(std::memory_order_relaxed);
        for (;;) {
            auto& slot = buffer_[pos & buffer_mask_];
            size_t seq = slot.sequence.load(std::memory_order_acquire);
            intptr_t diff = static_cast<intptr_t>(seq) - static_cast<intptr_t>(pos + 1);

            if (diff == 0) {
                if (head_.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed)) {
                    data = slot.data;
                    slot.sequence.store(pos + buffer_mask_ + 1, std::memory_order_release);
                    return true;
                }
            } else if (diff < 0) {
                return false;
            } else {
                pos = head_.load(std::memory_order_relaxed);
            }
        }
    }

private:
    struct alignas(64) Slot {
        std::atomic<size_t> sequence;
        T data;
    };

    const size_t capacity_;
    const size_t buffer_mask_;
    std::vector<Slot> buffer_;
    
    alignas(64) std::atomic<size_t> head_;
    alignas(64) std::atomic<size_t> tail_;
};

} // namespace mpmc
