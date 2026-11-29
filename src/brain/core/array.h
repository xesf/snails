#pragma once
// Growable array. Elements are moved on growth, so any movable type works.

#include <stdlib.h>
#include "core/types.h"

namespace brain {

template <typename T>
class Array {
 public:
  Array() = default;
  Array(const Array& o) { *this = o; }
  Array(Array&& o) noexcept : data_(o.data_), size_(o.size_), cap_(o.cap_) {
    o.data_ = nullptr;
    o.size_ = o.cap_ = 0;
  }
  ~Array() { reset(); }

  Array& operator=(const Array& o) {
    if (this == &o) return *this;
    clear();
    reserve(o.size_);
    for (u32 i = 0; i < o.size_; ++i) new (&data_[i]) T(o.data_[i]);
    size_ = o.size_;
    return *this;
  }
  Array& operator=(Array&& o) noexcept {
    if (this == &o) return *this;
    reset();
    data_ = o.data_; size_ = o.size_; cap_ = o.cap_;
    o.data_ = nullptr; o.size_ = o.cap_ = 0;
    return *this;
  }

  u32 size() const { return size_; }
  bool empty() const { return size_ == 0; }
  T* data() { return data_; }
  const T* data() const { return data_; }
  T& operator[](u32 i) { BRAIN_ASSERT(i < size_); return data_[i]; }
  const T& operator[](u32 i) const { BRAIN_ASSERT(i < size_); return data_[i]; }
  T& back() { BRAIN_ASSERT(size_ > 0); return data_[size_ - 1]; }
  const T& back() const { BRAIN_ASSERT(size_ > 0); return data_[size_ - 1]; }
  T* begin() { return data_; }
  T* end() { return data_ + size_; }
  const T* begin() const { return data_; }
  const T* end() const { return data_ + size_; }

  void reserve(u32 n) {
    if (n <= cap_) return;
    T* nd = (T*)malloc(sizeof(T) * n);
    BRAIN_ASSERT(nd);
    for (u32 i = 0; i < size_; ++i) {
      new (&nd[i]) T(move(data_[i]));
      data_[i].~T();
    }
    free(data_);
    data_ = nd;
    cap_ = n;
  }
  // v may refer to an element of this array, so copy it before growing.
  T& push(const T& v) {
    if (size_ == cap_) { T tmp(v); grow(); new (&data_[size_]) T(move(tmp)); }
    else new (&data_[size_]) T(v);
    return data_[size_++];
  }
  T& push(T&& v) {
    if (size_ == cap_) { T tmp(move(v)); grow(); new (&data_[size_]) T(move(tmp)); }
    else new (&data_[size_]) T(move(v));
    return data_[size_++];
  }
  T& push() { grow(); new (&data_[size_]) T(); return data_[size_++]; }
  void pop() { BRAIN_ASSERT(size_ > 0); data_[--size_].~T(); }
  void resize(u32 n) {
    reserve(n);
    while (size_ < n) new (&data_[size_++]) T();
    while (size_ > n) data_[--size_].~T();
  }
  void clear() { while (size_ > 0) data_[--size_].~T(); }
  // Keeps the order of the remaining elements (List<T>.RemoveAt / Insert).
  void remove_at(u32 i) {
    BRAIN_ASSERT(i < size_);
    for (u32 k = i; k + 1 < size_; ++k) data_[k] = move(data_[k + 1]);
    pop();
  }
  void insert(u32 i, const T& v) {
    BRAIN_ASSERT(i <= size_);
    T tmp(v);
    push();
    for (u32 k = size_ - 1; k > i; --k) data_[k] = move(data_[k - 1]);
    data_[i] = move(tmp);
  }

 private:
  void grow() { if (size_ == cap_) reserve(cap_ ? cap_ * 2 : 8); }
  void reset() { clear(); free(data_); data_ = nullptr; cap_ = 0; }

  T* data_ = nullptr;
  u32 size_ = 0;
  u32 cap_ = 0;
};

}  // namespace brain
