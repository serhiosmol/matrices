module;

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <optional>
#include <print>
#include <ranges>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

export module contiguous_array_matrix;

import imatrix;
import array;
import floating_point_comparing;

namespace matrices {

export template <typename T>
class ContiguousArrayMatrix final : public IMatrix<T> {
public:
  explicit ContiguousArrayMatrix(std::size_t rows, std::size_t cols, T val = T{}) :
    array_(rows, cols, val) {}

  explicit ContiguousArrayMatrix(std::initializer_list<std::initializer_list<T>> values) :
    array_(values) {}

  static ContiguousArrayMatrix eye(std::size_t n) {
    ContiguousArrayMatrix result(n, n, T{0});
    for (std::size_t i : std::views::iota(0uz, n)) {
      result[i, i] = T{1};
    }
    return result;
  }

  T& operator[](std::size_t i, std::size_t j) override { return array_[i, j]; }
  const T& operator[](std::size_t i, std::size_t j) const override { return array_[i, j]; }

  static ContiguousArrayMatrix sum(const ContiguousArrayMatrix& lhs, const ContiguousArrayMatrix& rhs) {
    auto tmp = lhs;
    tmp += rhs;
    return tmp;
  }

  static ContiguousArrayMatrix diff(const ContiguousArrayMatrix& lhs, const ContiguousArrayMatrix& rhs) {
    auto tmp = lhs;
    tmp -= rhs;
    return tmp;
  }

  static ContiguousArrayMatrix scale(const T& lhs, const ContiguousArrayMatrix& rhs) {
    auto tmp = rhs;
    tmp *= lhs;
    return tmp;
  }

  static ContiguousArrayMatrix scale(const ContiguousArrayMatrix& lhs, const T& rhs) {
    auto tmp = lhs;
    tmp *= rhs;
    return tmp;
  }

  static ContiguousArrayMatrix product(const ContiguousArrayMatrix& lhs, const ContiguousArrayMatrix& rhs) {
    auto left_rows = lhs.rows();
    auto left_cols = lhs.cols();
    auto right_rows = rhs.rows();
    auto right_cols = rhs.cols();

    if (left_cols != right_rows) {
      throw std::invalid_argument("multiplication is not defined for such matrices");
    }

    ContiguousArrayMatrix tmp{left_rows, right_cols, T{0}};
    for (std::size_t i : std::views::iota(0uz, left_rows)) {
      for (std::size_t k : std::views::iota(0uz, left_cols)) {
        for (std::size_t j : std::views::iota(0uz, right_cols)) {
          tmp[i, j] += lhs[i, k] * rhs[k, j];
        }
      }
    }

    return tmp;
  }

  std::size_t rows() const override { return array_.rows(); }
  std::size_t cols() const override { return array_.cols(); }

  ContiguousArrayMatrix& transpose() & override {
    auto rows = this->rows();
    auto cols = this->cols();
    ContiguousArrayMatrix tmp(cols, rows, T{});
    for (std::size_t i : std::views::iota(0uz, rows)) {
      for (std::size_t j : std::views::iota(0uz, cols)) {
        tmp[j, i] = (*this)[i, j];
      }
    }

    std::swap(tmp, *this);
    return *this;
  }

  ContiguousArrayMatrix& negate() & override {
    auto rows = this->rows();
    auto cols = this->cols();
    for (std::size_t i : std::views::iota(0uz, rows)) {
      for (std::size_t j : std::views::iota(0uz, cols)) {
        (*this)[i, j] = -(*this)[i, j];
      }
    }

    return *this;
  }

  ContiguousArrayMatrix& swap_rows(std::size_t i, std::size_t j) & override {
    if (i >= rows() || j >= rows()) {
      throw std::out_of_range("ContiguousArrayMatrix::swap_rows: row index out of range");
    }
    if (i != j) {
      array_.swap_rows(i, j);
    }
    return *this;
  }

  std::optional<T> tr() const override {
    if (!this->is_square()) {
      return std::nullopt;
    }

    auto rows = this->rows();
    T trace = T{0};

    for (std::size_t i : std::views::iota(0uz, rows)) {
      trace += (*this)[i, i];
    }

    return trace;
  }

  std::optional<T> det() const override {
    if (!this->is_square()) {
      return std::nullopt;
    }

    if (!rows()) {
      return T{1};
    }

    if constexpr (std::is_floating_point_v<T>) {
      return det_lup();
    } else if constexpr (std::is_integral_v<T>) {
      return det_bareiss();
    } else {
      return std::nullopt;
    }
  }

private:
  T det_lup() const {
    auto rows = this->rows();
    auto cols = this->cols();
    std::size_t swaps = 0;
    ContiguousArrayMatrix a = *this;

    std::vector<T> column_scale(cols, T{0});
    for (std::size_t i : std::views::iota(0uz, rows)) {
      for (std::size_t j : std::views::iota(0uz, cols)) {
        column_scale[j] = std::max(column_scale[j], std::abs(a[i, j]));
      }
    }

    for (std::size_t k : std::views::iota(0uz, rows)) {
      std::size_t k_prime = k;
      T p = T{0};
      for (std::size_t i : std::views::iota(k, rows)) {
        if (std::abs(a[i, k]) > p) {
          p = std::abs(a[i, k]);
          k_prime = i;
        }
      }

      if (cmp::are_equal(
          p, T{0}, column_scale[k] * static_cast<T>(rows) * std::numeric_limits<T>::epsilon())) {
        return T{0};
      }

      if (k != k_prime) {
        a.swap_rows(k, k_prime);
        ++swaps;
      }

      for (std::size_t i : std::views::iota(k + 1, rows)) {
        a[i, k] /= a[k, k];
        for (std::size_t j : std::views::iota(k + 1, rows)) {
          a[i, j] -= a[i, k] * a[k, j];
        }
      }
    }

    T result = T{1};
    for (std::size_t i : std::views::iota(0uz, rows)) {
      result *= a[i, i];
    }

    auto sign = (swaps % 2) ? T{-1} : T{1};
    return sign * result;
  }

  T det_bareiss() const {
    auto rows = this->rows();
    std::size_t swaps = 0;
    T pivot = T{1};
    ContiguousArrayMatrix a = *this;

    if (rows < 2) {
      return a[0, 0];
    }

    for (std::size_t k : std::views::iota(0uz, rows - 1)) {
      std::size_t r{k};
      while (r < rows && a[r, k] == T{0}) {
        ++r;
      }

      if (r == rows) {
        return T{0};
      }

      if (r != k) {
        a.swap_rows(k, r);
        ++swaps;
      }

      for (std::size_t i : std::views::iota(k + 1, rows)) {
        for (std::size_t j : std::views::iota(k + 1, rows)) {
          a[i, j] = (a[i, j] * a[k, k] - a[i, k] * a[k, j]) / pivot;
        }
      }

      pivot = a[k, k];
    }

    auto sign = (swaps % 2) ? T{-1} : T{1};
    return sign * a[rows - 1, rows - 1];
  }

  array::Array<T> array_;
};

}  // namespace matrices

