module;

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <ranges>
#include <stdexcept>
#include <utility>

export module array;

namespace array {

export template <typename T>
class Array final {
public:
  Array(std::size_t rows, std::size_t cols, T val = T{}) :
    rows_(rows), cols_(cols), size_(rows_ * cols_), ptr_(safe_fill(size_, val)) {}

  Array(std::initializer_list<std::initializer_list<T>> values) :
    rows_(values.size()),
    cols_(max_cols(values)),
    size_(rows_ * cols_),
    ptr_(safe_copy(values, rows_, cols_)) {}


  ~Array() { destroy(); }

  Array(const Array& rhs) :
    rows_(rhs.rows_), cols_(rhs.cols_), size_(rhs.size_), ptr_(safe_copy(rhs.ptr_, size_)) {}

  Array(Array&& rhs) noexcept :
    rows_(rhs.rows_), cols_(rhs.cols_), size_(rhs.size_), ptr_(rhs.ptr_) {
    rhs.rows_ = 0;
    rhs.cols_ = 0;
    rhs.size_ = 0;
    rhs.ptr_ = nullptr;
  }

  Array& operator=(const Array& rhs) {
    if (this == &rhs) {
      return *this;
    }

    Array tmp(rhs);
    swap(tmp);
    return *this;
  }

  Array& operator=(Array&& rhs) noexcept {
    if (this == &rhs) {
      return *this;
    }

    swap(rhs);
    return *this;
  }

  std::size_t rows() const { return rows_; }
  std::size_t cols() const { return cols_; }

  T& operator[](std::size_t i) {
    if (i >= size_) {
      throw std::out_of_range("Array::operator[]: index out of range");
    }
    return ptr_[i];
  }

  const T& operator[](std::size_t i) const {
    if (i >= size_) {
      throw std::out_of_range("Array::operator[]: index out of range");
    }
    return ptr_[i];
  }

  T& operator[](std::size_t i, std::size_t j) {
    if (i >= rows_ || j >= cols_) {
      throw std::out_of_range("Array::operator[]: index out of range");
    }
    return ptr_[i * cols_ + j];
  }

  const T& operator[](std::size_t i, std::size_t j) const {
    if (i >= rows_ || j >= cols_) {
      throw std::out_of_range("Array::operator[]: index out of range");
    }
    return ptr_[i * cols_ + j];
  }

  void swap_rows(std::size_t i, std::size_t j) {
    if (i >= rows_ || j >= rows_) {
      throw std::out_of_range("Array::swap_rows: row index out of range");
    }
    if (i != j) {
      for (std::size_t k : std::views::iota(0uz, cols_)) {
        std::swap(ptr_[i * cols_ + k], ptr_[j * cols_ + k]);
      }
    }
  }

  void swap(Array& rhs) noexcept {
    std::swap(rows_, rhs.rows_);
    std::swap(cols_, rhs.cols_);
    std::swap(size_, rhs.size_);
    std::swap(ptr_, rhs.ptr_);
  }

private:
  static std::size_t checked_size(std::size_t rows, std::size_t cols) {
    if (cols != 0 && rows > std::numeric_limits<std::size_t>::max() / cols) {
      throw std::length_error("Array: size overflow");
    }
    return rows * cols;
  }

  static std::size_t max_cols(std::initializer_list<std::initializer_list<T>> values) {
    std::size_t cols = 0;
    for (const auto& row : values) {
      cols = std::max(cols, row.size());
    }
    return cols;
  }

  static T* safe_copy(const T* src, std::size_t srcsize) {
    if (srcsize == 0) {
      return nullptr;
    }

    T* dest = new T[srcsize];
    try {
      for (std::size_t idx = 0; idx != srcsize; ++idx) {
        dest[idx] = src[idx];
      }
    } catch (...) {
      delete[] dest;
      throw;
    }
    return dest;
  }

  static T* safe_copy(std::initializer_list<std::initializer_list<T>> values,
                      std::size_t rows, std::size_t cols) {
    if (rows == 0 || cols == 0) {
      return nullptr;
    }

    T* dest = new T[rows * cols]{};
    try {
      auto row = values.begin();
      for (std::size_t i : std::views::iota(0uz, rows)) {
        std::copy(row->begin(), row->end(), dest + i * cols);
        ++row;
      }
    } catch (...) {
      delete[] dest;
      throw;
    }
    return dest;
  }

  static T* safe_fill(std::size_t size, const T& val) {
    if (size == 0) {
      return nullptr;
    }

    T* dest = new T[size];
    try {
      std::fill_n(dest, size, val);
    } catch (...) {
      delete[] dest;
      throw;
    }
    return dest;
  }

  void destroy() noexcept { delete[] ptr_; }

  std::size_t rows_, cols_, size_;
  T* ptr_;
};

}  // namespace array
