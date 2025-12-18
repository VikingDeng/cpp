add_executable(unit_tests 
        test_SPSCQueue.cpp
        test_MPMCQueue.cpp
        )

target_link_libraries(unit_tests
        PRIVATE
        spsc_core
        GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(unit_tests)