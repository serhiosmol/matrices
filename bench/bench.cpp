#include <benchmark/benchmark.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <print>
#include <random>
#include <ranges>

import imatrix;
import contiguous_array_matrix;
import jagged_array_matrix;

namespace {

template <typename Matrix>
using Generator = Matrix (*)(std::size_t, unsigned);

using JI64 = matrices::JaggedArrayMatrix<std::int64_t>;
using JDbl = matrices::JaggedArrayMatrix<double>;
using CI64 = matrices::ContiguousArrayMatrix<std::int64_t>;
using CDbl = matrices::ContiguousArrayMatrix<double>;

template <typename Matrix, typename T>
Matrix fill_matrix(std::size_t n, unsigned seed) {
  std::mt19937 gen(seed);
  std::uniform_int_distribution<int> dist(-1, 1);
  Matrix m(n, n);
  for (std::size_t i : std::views::iota(0uz, n)) {
    for (std::size_t j : std::views::iota(0uz, n)) {
      m[i, j] = static_cast<T>(dist(gen));
    }
  }
  return m;
}

template <typename T>
matrices::JaggedArrayMatrix<T> make_jagged_matrix(std::size_t n, unsigned seed) {
  return fill_matrix<matrices::JaggedArrayMatrix<T>, T>(n, seed);
}

template <typename T>
matrices::ContiguousArrayMatrix<T> make_contiguous_matrix(std::size_t n, unsigned seed) {
  return fill_matrix<matrices::ContiguousArrayMatrix<T>, T>(n, seed);
}

template <typename Matrix>
void BM_det(benchmark::State& state, Generator<Matrix> gen) {
  const Matrix m = gen(state.range(0), 42);
  using T = typename decltype(m.det())::value_type;
  double checksum = 0.0;
  for (auto _ : state) {
    auto d = m.det();
    benchmark::DoNotOptimize(d);
    checksum += static_cast<double>(d.value_or(T{}));
  }
  benchmark::DoNotOptimize(checksum);
  state.SetComplexityN(state.range(0));
}

template <typename Matrix>
void BM_det_interface(benchmark::State& state, Generator<Matrix> gen) {
  const Matrix m = gen(state.range(0), 42);
  using T = typename decltype(m.det())::value_type;
  const matrices::IMatrix<T>& matrix = m;
  double checksum = 0.0;
  for (auto _ : state) {
    auto d = matrix.det();
    benchmark::DoNotOptimize(d);
    checksum += static_cast<double>(d.value_or(T{}));
  }
  benchmark::DoNotOptimize(checksum);
  state.SetComplexityN(state.range(0));
}

void common_sizes(benchmark::Benchmark* b) { b->Arg(8)->Arg(12)->Arg(16)->Arg(20)->Arg(24); }

void int_suite(benchmark::Benchmark* b) {
  common_sizes(b);
  b->Complexity();
}

void double_suite(benchmark::Benchmark* b) {
  common_sizes(b);
  b->Arg(32)->Arg(64)->Arg(128)->Arg(256)->Complexity();
}

constexpr Generator<JI64> jagged_i64 = make_jagged_matrix<std::int64_t>;
constexpr Generator<CI64> contiguous_i64 = make_contiguous_matrix<std::int64_t>;
constexpr Generator<JDbl> jagged_double = make_jagged_matrix<double>;
constexpr Generator<CDbl> contiguous_double = make_contiguous_matrix<double>;

BENCHMARK_CAPTURE(BM_det, bareiss_int64_jagged, jagged_i64)->Apply(int_suite);
BENCHMARK_CAPTURE(BM_det_interface, bareiss_int64_jagged, jagged_i64)->Apply(int_suite);
BENCHMARK_CAPTURE(BM_det, bareiss_int64_contiguous, contiguous_i64)->Apply(int_suite);
BENCHMARK_CAPTURE(BM_det_interface, bareiss_int64_contiguous, contiguous_i64)->Apply(int_suite);

BENCHMARK_CAPTURE(BM_det, lup_double_jagged, jagged_double)->Apply(double_suite);
BENCHMARK_CAPTURE(BM_det_interface, lup_double_jagged, jagged_double)->Apply(double_suite);
BENCHMARK_CAPTURE(BM_det, lup_double_contiguous, contiguous_double)->Apply(double_suite);
BENCHMARK_CAPTURE(BM_det_interface, lup_double_contiguous, contiguous_double)->Apply(double_suite);

void verify() {
  constexpr std::int64_t kExpected = 70;
  const JI64 ji{{4, 1, 2}, {1, 5, 3}, {2, 3, 6}};
  const CI64 ci{{4, 1, 2}, {1, 5, 3}, {2, 3, 6}};
  const JDbl jd{{4, 1, 2}, {1, 5, 3}, {2, 3, 6}};
  const CDbl cd{{4, 1, 2}, {1, 5, 3}, {2, 3, 6}};

  if (ji.det() != kExpected || ci.det() != kExpected ||
      std::abs(jd.det().value_or(0.0) - static_cast<double>(kExpected)) >= 1e-9 ||
      std::abs(cd.det().value_or(0.0) - static_cast<double>(kExpected)) >= 1e-9) {
    std::println(stderr, "verification failed: expected {}", kExpected);
    std::abort();
  }

  const auto gi = jagged_i64(12, 42);
  const auto gc = contiguous_i64(12, 42);
  for (std::size_t i : std::views::iota(0uz, 12uz)) {
    for (std::size_t j : std::views::iota(0uz, 12uz)) {
      if (gi[i, j] != gc[i, j]) {
        std::println(stderr, "generator mismatch at [{}, {}]", i, j);
        std::abort();
      }
    }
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
