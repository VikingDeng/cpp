#include <chrono>
#include <iostream>
#include <thread>
#include <vector>
#include <iomanip>
#include <atomic>
#include <gtest/gtest.h>
#include "MPMCQueue.h"

// 通用 Benchmark 函数
void run_mpmc_benchmark(int num_producers, int num_consumers, const std::string& label) {
    const size_t Q_SIZE = 65536; // 2^16
    const size_t OPS_PER_THREAD = 10000000; // 每个线程执行 1000万次
    
    MPMCQueue<int> q(Q_SIZE);

    // 用于让所有线程同时起跑，测试瞬时最大压力
    std::atomic<bool> start_flag{false};
    
    std::vector<std::thread> producers;
    std::vector<std::thread> consumers;

    // 预创建生产者
    for (int i = 0; i < num_producers; ++i) {
        producers.emplace_back([&]() {
            // 自旋等待发令枪
            while (!start_flag.load(std::memory_order_acquire)); 
            
            for (size_t j = 0; j < OPS_PER_THREAD; ++j) {
                while (!q.push(1)) {
                    // Benchmark 尽量不 yield，测极限吞吐
                }
            }
        });
    }

    // 预创建消费者
    for (int i = 0; i < num_consumers; ++i) {
        consumers.emplace_back([&]() {
            while (!start_flag.load(std::memory_order_acquire));
            
            int val;
            for (size_t j = 0; j < OPS_PER_THREAD; ++j) {
                while (!q.pop(val)) {
                }
            }
        });
    }

    std::cout << "Starting " << label << " Benchmark (" 
              << num_producers << "P " << num_consumers << "C)..." << std::endl;

    auto start = std::chrono::high_resolution_clock::now();
    
    // 发令枪响
    start_flag.store(true, std::memory_order_release);

    for (auto& t : producers) t.join();
    for (auto& t : consumers) t.join();

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> diff = end - start;

    double seconds = diff.count();
    size_t total_ops = (size_t)(num_producers + num_consumers) * OPS_PER_THREAD;
    
    std::cout << "  Iterations: " << total_ops << "\n";
    std::cout << "  Time:       " << std::fixed << std::setprecision(4) << seconds << " s\n";
    std::cout << "  Throughput: " << std::fixed << std::setprecision(2) 
              << (total_ops / seconds / 1e6) << " M ops/sec\n" << std::endl;
}

int main(int argc, char **argv) {
    testing::InitGoogleTest(&argc, argv);
    
    std::cout << "Running MPMC Correctness Tests...\n";
    int ret = RUN_ALL_TESTS();
    
    if (ret == 0) {
        std::cout << "\nTests Passed. Running Benchmarks...\n";
        std::cout << "============================================\n";
        
        // 场景 1: 1P 1C (基准对比)
        run_mpmc_benchmark(1, 1, "Baseline");

        // 场景 2: 4P 4C (高并发竞争)
        // 这里的线程数可以根据你的 CPU 核心数调整，A100 上核很多，可以设大点
        run_mpmc_benchmark(40, 40, "High Contention");
        
        std::cout << "============================================\n";
    }
    
    return ret;
}