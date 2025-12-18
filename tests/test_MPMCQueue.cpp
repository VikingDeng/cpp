#include <gtest/gtest.h>
#include <thread>
#include <vector>
#include <atomic>
#include <string>
#include <numeric>
#include "MPMCQueue.h" // 确保引用了新的 MPMCQueue.h

namespace {
// ==========================================
// 辅助类：Tracker (完全复用 SPSC 的逻辑)
// ==========================================
struct Tracker {
    static std::atomic<int> construct_count;
    static std::atomic<int> destruct_count;

    int value;

    Tracker(int v) : value(v) { construct_count++; }
    Tracker(const Tracker& o) : value(o.value) { construct_count++; }      // 拷贝构造
    Tracker(Tracker&& o) noexcept : value(o.value) { construct_count++; }  // 移动构造

    Tracker& operator=(Tracker&& o) noexcept {
        value = o.value;
        return *this;
    }

    Tracker& operator=(const Tracker& o) {
        value = o.value;
        return *this;
    }

    ~Tracker() { destruct_count++; }

    static void reset() {
        construct_count = 0;
        destruct_count = 0;
    }
};

std::atomic<int> Tracker::construct_count{0};
std::atomic<int> Tracker::destruct_count{0};

// ==========================================
// 测试用例
// ==========================================

// 1. 基础测试：单生产单消费 (1P-1C)，确保基础逻辑没挂
TEST(MPMCQueueTest, BasicSingleThreaded) {
    MPMCQueue<int> q(1024); // 容量必须是2的幂

    const int NUM_ITEMS = 1000;
    for (int i = 0; i < NUM_ITEMS; ++i) {
        ASSERT_TRUE(q.push(i));
    }

    int val;
    for (int i = 0; i < NUM_ITEMS; ++i) {
        ASSERT_TRUE(q.pop(val));
        ASSERT_EQ(val, i);
    }
}

// 2. 核心测试：多生产多消费并发正确性 (4P-4C)
TEST(MPMCQueueTest, MultiProducerMultiConsumerCorrectness) {
    const size_t CAP = 65536; // 必须 2 的幂
    MPMCQueue<int> q(CAP);

    const int NUM_PRODUCERS = 4;
    const int NUM_CONSUMERS = 4;
    const int ITEMS_PER_PRODUCER = 100000; // 每个生产者写 10w 数据
    
    // 使用原子累加器来校验数据总和
    // 逻辑：所有 Push 进去的数之和，必须等于所有 Pop 出来的数之和
    std::atomic<long long> push_sum{0};
    std::atomic<long long> pop_sum{0};
    std::atomic<int> producers_done{0};

    std::vector<std::thread> producers;
    std::vector<std::thread> consumers;

    // --- 启动生产者 ---
    for (int i = 0; i < NUM_PRODUCERS; ++i) {
        producers.emplace_back([&, i]() {
            for (int j = 0; j < ITEMS_PER_PRODUCER; ++j) {
                int val = j + 1; // 写入 1, 2, 3...
                while (!q.push(val)) {
                    std::this_thread::yield(); // 满了就让出 CPU
                }
                push_sum.fetch_add(val, std::memory_order_relaxed);
            }
            producers_done.fetch_add(1, std::memory_order_release);
        });
    }

    // --- 启动消费者 ---
    for (int i = 0; i < NUM_CONSUMERS; ++i) {
        consumers.emplace_back([&]() {
            int val;
            while (true) {
                if (q.pop(val)) {
                    pop_sum.fetch_add(val, std::memory_order_relaxed);
                } else {
                    // 如果队列空了，且所有生产者都结束了，那就退出
                    if (producers_done.load(std::memory_order_acquire) == NUM_PRODUCERS) {
                        // 双重检查：确保真的很空（防止 race condition）
                        // 尝试最后再 pop 一次，如果还是失败说明真的没了
                        if (!q.pop(val)) break;
                        pop_sum.fetch_add(val, std::memory_order_relaxed);
                    } else {
                        std::this_thread::yield();
                    }
                }
            }
        });
    }

    for (auto& t : producers) t.join();
    for (auto& t : consumers) t.join();

    // 校验：进出总量必须守恒
    ASSERT_EQ(push_sum.load(), pop_sum.load()) 
        << "Data Mismatch! Push Sum: " << push_sum.load() 
        << ", Pop Sum: " << pop_sum.load();
}

// 3. 生命周期测试 (Memory Leak Check)
TEST(MPMCQueueTest, ObjectLifetimeManagement) {
    Tracker::reset();
    {
        MPMCQueue<Tracker> q(16); // 必须 2 的幂

        // Push 5 个
        for (int i = 0; i < 5; ++i) {
            q.push(Tracker(i));
        }

        // Pop 3 个
        Tracker t(0);
        for (int i = 0; i < 3; ++i) {
            bool res = q.pop(t);
            ASSERT_TRUE(res);
            ASSERT_EQ(t.value, i);
        }
    } 
    // q 析构，剩余 2 个 Tracker 应该被清理

    ASSERT_EQ(Tracker::construct_count.load(), Tracker::destruct_count.load())
        << "Memory Leak Detected! Constructed: " << Tracker::construct_count
        << ", Destructed: " << Tracker::destruct_count;
}

// 4. Move 语义测试
TEST(MPMCQueueTest, MoveSemanticsString) {
    MPMCQueue<std::string> q(16);
    std::string input = "MPMC Move Semantics Test String";
    
    q.push(std::move(input));
    ASSERT_TRUE(input.empty()); // 验证源被掏空

    std::string output;
    bool res = q.pop(output);
    
    ASSERT_TRUE(res);
    ASSERT_EQ(output, "MPMC Move Semantics Test String");
}
}