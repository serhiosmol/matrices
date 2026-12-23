module;

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <ranges>
#include <stdexcept>
#include <utility>

export module jagged_array;

namespace array {

export template <typename T>
class JaggedArray final {
public:
  JaggedArray(std::size_t rows, std::size_t cols, T val = T{}) :
    rows_(rows), cols_(cols), ptr_(safe_fill_table(rows_, cols_, val)) {}

  JaggedArray(std::initializer_list<std::initializer_list<T>> values) :
    rows_(values.size()),
    cols_(max_cols(values)),
    ptr_(safe_copy_table(values, rows_, cols_)) {}

  ~JaggedArray() { destroy(); }

  JaggedArray(const JaggedArray& rhs) :
    rows_(rhs.rows_), cols_(rhs.cols_), ptr_(safe_copy_table(rhs.ptr_, rows_, cols_)) {}

  JaggedArray(JaggedArray&& rhs) noexcept : rows_(rhs.rows_), cols_(rhs.cols_), ptr_(rhs.ptr_) {
    rhs.rows_ = 0;
    rhs.cols_ = 0;
    rhs.ptr_ = nullptr;
  }

  JaggedArray& operator=(const JaggedArray& rhs) {
    if (&rhs == this) {
      return *this;
    }

    JaggedArray tmp(rhs);
    swap(tmp);
    return *this;
  }

  JaggedArray& operator=(JaggedArray&& rhs) noexcept {
    if (&rhs == this) {
      return *this;
    }

    swap(rhs);
    return *this;
  }

  std::size_t rows() const { return rows_; }
  std::size_t cols() const { return cols_; }

  T& operator[](std::size_t i, std::size_t j) {
    if (i >= rows_ || j >= cols_) {
      throw std::out_of_range("JaggedArray::operator[]: index out of range");
    }
    return ptr_[i][j];
  }

  const T& operator[](std::size_t i, std::size_t j) const {
    if (i >= rows_ || j >= cols_) {
      throw std::out_of_range("JaggedArray::operator[]: index out of range");
    }
    return ptr_[i][j];
  }

  void swap_rows(std::size_t i, std::size_t j) {
    if (i >= rows_ || j >= rows_) {
      throw std::out_of_range("JaggedArray::swap_rows: row index out of range");
    }
    std::swap(ptr_[i], ptr_[j]);
  }

  void swap(JaggedArray& rhs) noexcept {
    std::swap(rows_, rhs.rows_);
    std::swap(cols_, rhs.cols_);
    std::swap(ptr_, rhs.ptr_);
  }

private:
  static T* safe_copy(const T* src, std::size_t srcsize) {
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

  static T* safe_copy(std::initializer_list<T> row, std::size_t size) {
    T* dest = new T[size]{};
    try {
      std::copy(row.begin(), row.end(), dest);
    } catch (...) {
      delete[] dest;
      throw;
    }
    return dest;
  }

  static T* safe_fill(std::size_t size, const T& val) {
    T* dest = new T[size];
    try {
      std::fill_n(dest, size, val);
    } catch (...) {
      delete[] dest;
      throw;
    }
    return dest;
  }

  static std::size_t max_cols(std::initializer_list<std::initializer_list<T>> values) {
    std::size_t cols = 0;
    for (const auto& row : values) {
      cols = std::max(cols, row.size());
    }
    return cols;
  }

  static T** safe_fill_table(std::size_t rows, std::size_t cols, const T& val) {
    if (rows == 0) {
      return nullptr;
    }

    T** dest = new T*[rows]{};
    std::size_t constructed = 0;
    try {
      for (; constructed < rows; ++constructed) {
        dest[constructed] = safe_fill(cols, val);
      }
    } catch (...) {
      destroy_rows(dest, constructed);
      delete[] dest;
      throw;
    }
    return dest;
  }

  static T** safe_copy_table(T* const* src, std::size_t rows, std::size_t cols) {
    if (rows == 0) {
      return nullptr;
    }

    T** dest = new T*[rows]{};
    std::size_t constructed = 0;
    try {
      for (; constructed < rows; ++constructed) {
        dest[constructed] = safe_copy(src[constructed], cols);
      }
    } catch (...) {
      destroy_rows(dest, constructed);
      delete[] dest;
      throw;
    }
    return dest;
  }

  static T** safe_copy_table(std::initializer_list<std::initializer_list<T>> values,
                             std::size_t rows, std::size_t cols) {
    if (rows == 0) {
      return nullptr;
    }

    T** dest = new T*[rows]{};
    std::size_t constructed = 0;
    try {
      auto row = values.begin();
      for (; constructed < rows; ++constructed, ++row) {
        dest[constructed] = safe_copy(*row, cols);
      }
    } catch (...) {
      destroy_rows(dest, constructed);
      delete[] dest;
      throw;
    }
    return dest;
  }

  static void destroy_rows(T** ptr, std::size_t count) noexcept {
    for (std::size_t i = 0; i < count; ++i) {
      delete[] ptr[i];
    }
  }

  void destroy_rows(std::size_t count) noexcept { destroy_rows(ptr_, count); }

  void destroy() noexcept {
    destroy_rows(rows_);
    delete[] ptr_;
  }

  std::size_t rows_, cols_;
  T** ptr_;
};

}  // namespace array