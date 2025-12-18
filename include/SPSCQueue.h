#pragma once
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <utility>

#ifdef __cpp_lib_hardware_interference_size
using std::hardware_constructive_interference_size;
using std::hardware_destructive_interference_size;
#else
constexpr std::size_t hardware_constructive_interference_size = 64;
constexpr std::size_t hardware_destructive_interference_size = 64;
#endif
template <typename T>
class SPSCQueue {
   public:
    explicit SPSCQueue(const size_t capacity) : capacity_(capacity) {
        size_t align = std::max(alignof(T), hardware_constructive_interference_size);
        size_t size = sizeof(T) * (capacity_ + 1);
        size_t alloc_size = (size + align - 1) & ~(align - 1);
        buffer_ = static_cast<T *>(std::aligned_alloc(align, alloc_size));
        if (!buffer_)
            throw std::bad_alloc();
    }

    ~SPSCQueue() {
        while (front_.load(std::memory_order_relaxed) != tail_.load(std::memory_order_relaxed)) {
            size_t idx = front_.load(std::memory_order_relaxed);
            buffer_[idx].~T();
            front_.store((idx + 1) % (capacity_ + 1), std::memory_order_relaxed);
        }
        std::free(buffer_);
    }

    SPSCQueue(const SPSCQueue &) = delete;
    SPSCQueue operator=(const SPSCQueue &) = delete;

    template <typename... Args>
    bool emplace(Args &&...args) {
        const size_t curr_tail = tail_.load(std::memory_order_relaxed);
        const size_t next_tail = (curr_tail + 1) % (capacity_ + 1);

        if (next_tail == front_cache_) {
            front_cache_ = front_.load(std::memory_order_acquire);
            if (next_tail == front_cache_) {
                return false;
            }
        }

        new (&buffer_[curr_tail]) T(std::forward<Args>(args)...);
        tail_.store(next_tail, std::memory_order_release);
        return true;
    }

    bool push(const T &item) { return emplace(item); }

    bool push(T &&item) { return emplace(std::move(item)); }

    bool pop(T &v) {
        const size_t curr_front = front_.load(std::memory_order_relaxed);

        if (curr_front == tail_cache_) {
            tail_cache_ = tail_.load(std::memory_order_acquire);
            if (curr_front == tail_cache_) {
                return false;
            }
        }

        v = std::move(buffer_[curr_front]);
        buffer_[curr_front].~T();

        const size_t next_front = (curr_front + 1) % (capacity_ + 1);
        front_.store(next_front, std::memory_order_release);
        return true;
    }

    bool empty() const { return front_.load(std::memory_order_relaxed) == tail_.load(std::memory_order_relaxed); }

   private:
    const size_t capacity_;
    T *buffer_;

    alignas(hardware_destructive_interference_size) std::atomic<size_t> tail_{0};
    size_t front_cache_{0};

    alignas(hardware_destructive_interference_size) std::atomic<size_t> front_{0};
    size_t tail_cache_{0};

    // std::atomic<size_t> tail_{0};
    // std::atomic<size_t> front_{0};
    // size_t front_cache_{0};
    // size_t tail_cache_{0};
};