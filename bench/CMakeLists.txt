add_executable(
    hwmn_bench
    bench.cpp
)

target_link_libraries(
    hwmn_bench
    PRIVATE
    matrices
    benchmark::benchmark
)