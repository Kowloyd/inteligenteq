add_executable(rh_dsp_tests DspTests.cpp)
target_link_libraries(rh_dsp_tests PRIVATE rh_dsp)
target_include_directories(rh_dsp_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME dsp COMMAND rh_dsp_tests)

add_executable(rh_realtime_tests RealtimeTests.cpp)
target_link_libraries(rh_realtime_tests PRIVATE rh_dsp)
add_test(NAME realtime COMMAND rh_realtime_tests)

# Measurements, not pass/fail: detection statistics, tracking error, CPU load.
add_executable(rh_benchmark Benchmark.cpp)
target_link_libraries(rh_benchmark PRIVATE rh_dsp)
