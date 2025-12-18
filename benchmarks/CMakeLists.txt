# =============================================================
# 1. SPSC Benchmark Target
# =============================================================
add_executable(perf_bench_spsc bench_SPSCQueue.cpp)

# 编译选项 (开启 -O3)
if(MSVC)
    target_compile_options(perf_bench_spsc PRIVATE /O2 /Ob2)
else()
    target_compile_options(perf_bench_spsc PRIVATE -O3 -march=native -DNDEBUG)
endif()

# 链接库
target_link_libraries(perf_bench_spsc 
    PRIVATE 
    spsc_core 
    GTest::gtest 
    benchmark::benchmark
)
if(NOT MSVC)
    target_link_libraries(perf_bench_spsc PRIVATE pthread)
endif()

# =============================================================
# 2. MPMC Benchmark Target
# =============================================================
add_executable(perf_bench_mpmc bench_MPMCQueue.cpp)

# 编译选项 (开启 -O3)
if(MSVC)
    target_compile_options(perf_bench_mpmc PRIVATE /O2 /Ob2)
else()
    target_compile_options(perf_bench_mpmc PRIVATE -O3 -march=native -DNDEBUG)
endif()

# 链接库
target_link_libraries(perf_bench_mpmc 
    PRIVATE 
    spsc_core 
    GTest::gtest 
    benchmark::benchmark
)
if(NOT MSVC)
    target_link_libraries(perf_bench_mpmc PRIVATE pthread)
endif()