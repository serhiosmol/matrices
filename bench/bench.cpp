#include <benchmark/benchmark.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <random>
#include <ranges>

import imatrix;
import jagged_array_matrix;

namespace {

template <typename T>
using Generator = matrices::JaggedArrayMatrix<T> (*)(std::size_t, unsigned);

template <typename T>
matrices::JaggedArrayMatrix<T> make_matrix(std::size_t n, unsigned seed) {
  std::mt19937 gen(seed);
  std::uniform_int_distribution<int> dist(-1, 1);
  matrices::JaggedArrayMatrix<T> m(n, n);
  for (std::size_t i : std::views::iota(0uz, n)) {
    for (std::size_t j : std::views::iota(0uz, n)) {
      m[i, j] = static_cast<T>(dist(gen));
    }
  }
  return m;
}

template <typename T>
void BM_det(benchmark::State& state, Generator<T> gen) {
  const auto m = gen(state.range(0), 42);
  double checksum = 0.0;
  for (auto _ : state) {
    auto d = m.det();
    benchmark::DoNotOptimize(d);
    checksum += static_cast<double>(d.value_or(T{0}));
  }
  benchmark::DoNotOptimize(checksum);
  state.SetComplexityN(state.range(0));
}

template <typename T>
void BM_det_interface(benchmark::State& state, Generator<T> gen) {
  const auto m = gen(state.range(0), 42);
  const matrices::IMatrix<T>& matrix = m;
  double checksum = 0.0;
  for (auto _ : state) {
    auto d = matrix.det();
    benchmark::DoNotOptimize(d);
    checksum += static_cast<double>(d.value_or(T{0}));
  }
  benchmark::DoNotOptimize(checksum);
  state.SetComplexityN(state.range(0));
}

void int_suite(benchmark::Benchmark* b) {
  b->Arg(8)->Arg(12)->Arg(16)->Arg(20)->Arg(24)->Complexity();
}

void double_suite(benchmark::Benchmark* b) {
  b->Arg(8)->Arg(12)->Arg(16)->Arg(20)->Arg(24)->Arg(32)->Arg(64)->Arg(128)->Arg(256)->Complexity();
}

BENCHMARK_CAPTURE(BM_det, bareiss_int64, make_matrix<std::int64_t>)->Apply(int_suite);
BENCHMARK_CAPTURE(BM_det_interface, bareiss_int64, make_matrix<std::int64_t>)->Apply(int_suite);

BENCHMARK_CAPTURE(BM_det, lup_double, make_matrix<double>)->Apply(double_suite);
BENCHMARK_CAPTURE(BM_det_interface, lup_double, make_matrix<double>)->Apply(double_suite);


void verify() {
  matrices::JaggedArrayMatrix<std::int64_t> integers{{4, 1, 2}, {1, 5, 3}, {2, 3, 6}};
  matrices::JaggedArrayMatrix<double> doubles{{4, 1, 2}, {1, 5, 3}, {2, 3, 6}};
  const auto exact = integers.det();
  const auto approx = doubles.det();
  constexpr std::int64_t kExpected = 70;
  if (!exact || !approx || *exact != kExpected ||
      std::abs(*approx - static_cast<double>(kExpected)) >= 1e-9) {
    std::println(stderr, "verification failed: int64={}, double={}", exact.value_or(0),
                 approx.value_or(0.0));
    std::abort();
  }
}

}  // namespace

int main(int argc, char** argv) {
  verify();
  benchmark::Initialize(&argc, argv);
  if (benchmark::ReportUnrecognizedArguments(argc, argv)) {
    return 1;
  }
  benchmark::RunSpecifiedBenchmarks();
  benchmark::Shutdown();
}
