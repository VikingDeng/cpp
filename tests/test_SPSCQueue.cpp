#include <gtest/gtest.h>

#include <atomic>
#include <thread>
#include <vector>

#include "SPSCQueue.h"
namespace {
TEST(SPSCQueueTest, SingleProducerSingleConsumerCorrectness) {
    // 容量 1024
    SPSCQueue<int> q(1024);

    const int NUM_ITEMS = 1000000;
    std::atomic<bool> producer_done{false};

    // 生产者线程
    std::thread producer([&]() {
        for (int i = 0; i < NUM_ITEMS; ++i) {
            // 忙等待写入
            while (!q.push(i)) {
                std::this_thread::yield();
            }
        }
        producer_done = true;
    });

    // 消费者线程
    std::thread consumer([&]() {
        int val = -1;
        for (int i = 0; i < NUM_ITEMS; ++i) {
            // 忙等待读取
            while (!q.pop(val)) {
                std::this_thread::yield();
            }
            // 强校验：顺序必须一致
            ASSERT_EQ(val, i) << "Value mismatch at index " << i;
        }
    });

    producer.join();
    consumer.join();

    // 最终队列应该为空
    EXPECT_TRUE(q.empty());
}

struct Tracker {
    static std::atomic<int> construct_count;
    static std::atomic<int> destruct_count;

    int value;

    Tracker(int v) : value(v) { construct_count++; }
    Tracker(const Tracker& o) : value(o.value) { construct_count++; }      // 拷贝构造
    Tracker(Tracker&& o) noexcept : value(o.value) { construct_count++; }  // 移动构造

    // 【新增】移动赋值运算符
    Tracker& operator=(Tracker&& o) noexcept {
        value = o.value;
        return *this;
    }

    // 【新增】拷贝赋值运算符 (为了完整性，虽然这里可能用不到)
    Tracker& operator=(const Tracker& o) {
        value = o.value;
        return *this;
    }

    ~Tracker() { destruct_count++; }

    // 重置计数器
    static void reset() {
        construct_count = 0;
        destruct_count = 0;
    }
};

std::atomic<int> Tracker::construct_count{0};
std::atomic<int> Tracker::destruct_count{0};

TEST(SPSCQueueTest, ObjectLifetimeManagement) {
    Tracker::reset();

    {
        // 作用域限制，让 queue 在这里析构
        SPSCQueue<Tracker> q(10);

        // 1. Push 进去 5 个
        for (int i = 0; i < 5; ++i) {
            q.push(Tracker(i));
        }

        // 2. Pop 出来 3 个
        Tracker t(0);
        for (int i = 0; i < 3; ++i) {
            bool res = q.pop(t);
            ASSERT_TRUE(res);
            ASSERT_EQ(t.value, i);
        }

        // 此时队列里还剩 2 个 (value=3, 4)
    }
    // 这里 q 析构了，剩余的 2 个元素应该被 q 的析构函数清理掉

    // 校验：
    // 构造总数 = 5(push进去的临时对象) + 5(队列内部move构造) + 1(外部temp t) = 11 次左右
    // 关键是：构造次数 必须等于 析构次数
    // 如果 destruct_count < construct_count，说明有内存泄漏！
    ASSERT_EQ(Tracker::construct_count.load(), Tracker::destruct_count.load())
        << "Memory Leak Detected! Constructed: " << Tracker::construct_count
        << ", Destructed: " << Tracker::destruct_count;
}

TEST(SPSCQueueTest, MoveSemanticsString) {
    SPSCQueue<std::string> q(100);
    std::string input = "Hello World This Is A Long String To Avoid SSO";

    // 验证 push(T&&)
    q.push(std::move(input));
    ASSERT_TRUE(input.empty());  // 原字符串应该被掏空

    std::string output;
    bool res = q.pop(output);

    ASSERT_TRUE(res);
    ASSERT_EQ(output, "Hello World This Is A Long String To Avoid SSO");
}
}