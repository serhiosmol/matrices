module;

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>
#include <optional>
#include <print>
#include <ranges>
#include <stdexcept>
#include <type_traits>

export module imatrix;

import floating_point_comparing;

namespace matrices {

export template <typename T>
class IMatrix {
public:
  virtual ~IMatrix() = default;

  virtual T& operator[](std::size_t i, std::size_t j) = 0;
  virtual const T& operator[](std::size_t i, std::size_t j) const = 0;

  IMatrix& operator+=(const IMatrix& rhs) & {
    if (!are_same_shaped(rhs)) {
      throw std::invalid_argument("matrices must be same shaped");
    }

    auto rows = this->rows();
    auto cols = this->cols();
    for (std::size_t i : std::views::iota(0uz, rows)) {
      for (std::size_t j : std::views::iota(0uz, cols)) {
        (*this)[i, j] += rhs[i, j];
      }
    }

    return *this;
  }

  IMatrix& operator-=(const IMatrix& rhs) & {
    if (!are_same_shaped(rhs)) {
      throw std::invalid_argument("matrices must be same shaped");
    }

    auto rows = this->rows();
    auto cols = this->cols();
    for (std::size_t i : std::views::iota(0uz, rows)) {
      for (std::size_t j : std::views::iota(0uz, cols)) {
        (*this)[i, j] -= rhs[i, j];
      }
    }

    return *this;
  }

  IMatrix& operator*=(const T& rhs) & {
    auto rows = this->rows();
    auto cols = this->cols();
    for (std::size_t i : std::views::iota(0uz, rows)) {
      for (std::size_t j : std::views::iota(0uz, cols)) {
        (*this)[i, j] *= rhs;
      }
    }

    return *this;
  }

  bool equals(const IMatrix& rhs) const {
    if (this == &rhs) {
      return true;
    }

    if (!are_same_shaped(rhs)) {
      return false;
    }

    auto rows = this->rows();
    auto cols = this->cols();
    for (std::size_t i : std::views::iota(0uz, rows)) {
      for (std::size_t j : std::views::iota(0uz, cols)) {
        if constexpr (std::is_floating_point_v<T>) {
          const T abs_l = std::abs((*this)[i, j]);
          const T abs_r = std::abs(rhs[i, j]);
          const T tol = std::numeric_limits<T>::epsilon() * std::max({T{1}, abs_l, abs_r});
          if (!cmp::are_equal((*this)[i, j], rhs[i, j], tol)) {
            return false;
          }
        } else {
          if ((*this)[i, j] != rhs[i, j]) {
            return false;
          }
        }
      }
    }

    return true;
  }

  friend bool operator==(const IMatrix& lhs, const IMatrix& rhs) { return lhs.equals(rhs); }

  virtual std::size_t rows() const = 0;
  virtual std::size_t cols() const = 0;

  bool is_square() const { return rows() == cols(); }
  bool are_same_shaped(const IMatrix& rhs) const {
    return (rows() == rhs.rows() && cols() == rhs.cols());
  }

  void dump(std::ostream& os = std::cout) const {
    auto rows = this->rows();
    auto cols = this->cols();
    for (std::size_t i : std::views::iota(0uz, rows)) {
      for (std::size_t j : std::views::iota(0uz, cols)) {
        if constexpr (std::is_floating_point_v<T>) {
          std::print(os, "{:8.3f}", (*this)[i, j]);
        } else if constexpr (std::is_integral_v<T>) {
          std::print(os, "{:3}", (*this)[i, j]);
        }
      }
      std::println(os);
    }
  }

  virtual IMatrix& transpose() & = 0;
  virtual IMatrix& negate() & = 0;
  virtual IMatrix& swap_rows(std::size_t i, std::size_t j) & = 0;

  virtual std::optional<T> tr() const = 0;
  virtual std::optional<T> det() const = 0;
};

}  // namespace matrices
