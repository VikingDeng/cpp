#include <chrono>
#include <iostream>
#include <thread>
#include <iomanip>
#include <gtest/gtest.h>
#include "SPSCQueue.h"

void benchmark_spsc() {
    // 队列大小设置大一点，减少满/空的概率，测试纯粹的并发开销
    const size_t Q_SIZE = 1024 * 64;
    const size_t ITERATIONS = 100000000; // 1亿次操作

    SPSCQueue<int> q(Q_SIZE);

    auto start = std::chrono::high_resolution_clock::now();

    std::thread producer([&]() {
        for (size_t i = 0; i < ITERATIONS; ++i) {
            while (!q.push(1)) {
                // 如果是 benchmark，尽量不要 yield，让 CPU 跑满，测试极限吞吐
                // 除非想测试 latency
            }
        }
    });

    std::thread consumer([&]() {
        int val;
        for (size_t i = 0; i < ITERATIONS; ++i) {
            while (!q.pop(val)) {
            }
        }
    });

    producer.join();
    consumer.join();

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> diff = end - start;

    double seconds = diff.count();
    double ops = ITERATIONS * 2.0; // Push + Pop

    std::cout << "SPSC Queue Benchmark:\n";
    std::cout << "  Iterations: " << ITERATIONS << "\n";
    std::cout << "  Time:       " << std::fixed << std::setprecision(4) << seconds << " s\n";
    std::cout << "  Throughput: " << std::fixed << std::setprecision(2)
              << (ops / seconds / 1e6) << " M ops/sec\n" << std::endl;
}

int main(int argc, char **argv) {
    testing::InitGoogleTest(&argc, argv);

    std::cout << "Running Correctness Tests...\n";
    int ret = RUN_ALL_TESTS();

    if (ret == 0) {
        std::cout << "Running Benchmark...\n";
        benchmark_spsc();
    }

    return ret;
}