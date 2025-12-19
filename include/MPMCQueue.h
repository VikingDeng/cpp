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
class MPMCQueue {
   private:
    struct Cell {
        std::atomic<size_t> sequence;
        T data;
    };

   public:
    explicit MPMCQueue(const size_t capacity) : capacity_(capacity), mask_(capacity - 1) {
        if (capacity_ < 2 || (capacity_ & (capacity_ - 1)) != 0) {
            throw std::invalid_argument("Capacity must be a power of 2");
        }

        size_t align = std::max(alignof(Cell), hardware_constructive_interference_size);
        size_t size = sizeof(Cell) * capacity_;
        size_t alloc_size = (size + align - 1) & ~(align - 1);

        buffer_ = static_cast<Cell*>(std::aligned_alloc(align, alloc_size));
        if (!buffer_)
            throw std::bad_alloc();

        for (size_t i = 0; i < capacity_; ++i) {
            new (&buffer_[i].sequence) std::atomic<size_t>(i);
        }

        enqueue_pos_.store(0, std::memory_order_relaxed);
        dequeue_pos_.store(0, std::memory_order_relaxed);
    }

    ~MPMCQueue(){
        for(size_t i=0;i<capacity_;i++){
            buffer_[i].sequence.~atomic<size_t>();
        }
        std::free(buffer_);
    }

    MPMCQueue(const MPMCQueue&) = delete;
    MPMCQueue& operator=(const MPMCQueue&) = delete;

    bool push(const T&item){
        Cell* cell;
        size_t pos = enqueue_pos_.load(std::memory_order_relaxed);

        while(true){
            cell = &buffer_[pos & mask_];
            size_t seq = cell->sequence.load(std::memory_order_acquire);
            intptr_t diff = (intptr_t)seq - (intptr_t)pos;

            if(diff == 0){
                if(enqueue_pos_.compare_exchange_weak(pos,pos+1,std::memory_order_relaxed)){
                    new (&cell->data) T(item);
                    cell->sequence.store(pos+1,std::memory_order_release);
                    return true;
                }
            } else if(diff<0){
                return false;
            } else{
                pos = enqueue_pos_.load(std::memory_order_relaxed);
            }
        }
    }

    template<typename...Args>
    bool emplace(Args&&... args){
        Cell* cell;
        size_t pos = enqueue_pos_.load(std::memory_order_relaxed);

        while (true) {
            cell = &buffer_[pos & mask_];
            size_t seq = cell->sequence.load(std::memory_order_acquire);
            intptr_t diff = (intptr_t)seq - (intptr_t)pos;

            if (diff == 0) {
                if (enqueue_pos_.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed)) {
                    new (&cell->data) T(std::forward<Args>(args)...);
                    cell->sequence.store(pos + 1, std::memory_order_release);
                    return true;
                }
            } else if (diff < 0) {
                return false;
            } else {
                pos = enqueue_pos_.load(std::memory_order_relaxed);
            }
        }
    }

    bool pop(T& v){
        Cell* cell;
        size_t pos = dequeue_pos_.load(std::memory_order_relaxed);

        while(true){
            cell = &buffer_[pos & mask_];
            size_t seq = cell->sequence.load(std::memory_order_acquire);
            intptr_t diff = (intptr_t)seq - (intptr_t)(pos+1);

            if(diff==0){
                if(dequeue_pos_.compare_exchange_weak(pos,pos+1,std::memory_order_relaxed)){
                    v = std::move(cell->data);
                    cell->data.~T();
                    cell->sequence.store(pos+mask_+1,std::memory_order_release);
                    return true;
                }
            } else if(diff<0){
                return false;
            } else{
                pos = dequeue_pos_.load(std::memory_order_relaxed);
            }
        }
    }

   private:
    const size_t capacity_;
    const size_t mask_;
    Cell* buffer_;

    alignas(hardware_destructive_interference_size) std::atomic<size_t> enqueue_pos_;
    alignas(hardware_destructive_interference_size) std::atomic<size_t> dequeue_pos_;
};