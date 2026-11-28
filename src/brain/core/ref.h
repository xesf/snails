#pragma once
// Shared ownership for ported code that relied on the C# garbage collector: an object may be held by
// a container (for example a TransformBlender) and by the code that created it. Intrusive and not
// thread-safe, like the single-threaded game code it serves.

#include "core/types.h"

namespace brain {

class RefCounted {
 public:
  void retain() { ++refs_; }
  void release() {
    BRAIN_ASSERT(refs_ > 0);
    if (--refs_ == 0) delete this;
  }

 protected:
  RefCounted() = default;
  RefCounted(const RefCounted&) : refs_(0) {}
  RefCounted& operator=(const RefCounted&) { return *this; }
  virtual ~RefCounted() = default;

 private:
  u32 refs_ = 0;
};

template <typename T>
class Ref {
 public:
  Ref() = default;
  Ref(T* p) : p_(p) { if (p_) p_->retain(); }  // NOLINT: implicit, like a C# reference
  Ref(const Ref& o) : p_(o.p_) { if (p_) p_->retain(); }
  Ref(Ref&& o) noexcept : p_(o.p_) { o.p_ = nullptr; }
  template <typename U>
  Ref(const Ref<U>& o) : p_(o.get()) { if (p_) p_->retain(); }  // NOLINT: upcast
  ~Ref() { if (p_) p_->release(); }
  Ref& operator=(const Ref& o) { Ref t(o); swap_with(t); return *this; }
  Ref& operator=(Ref&& o) noexcept { Ref t(move(o)); swap_with(t); return *this; }

  T* get() const { return p_; }
  T* operator->() const { return p_; }
  T& operator*() const { return *p_; }
  explicit operator bool() const { return p_ != nullptr; }
  bool operator==(const Ref& o) const { return p_ == o.p_; }

 private:
  void swap_with(Ref& o) { T* t = p_; p_ = o.p_; o.p_ = t; }
  T* p_ = nullptr;
};

template <typename T, typename... Args>
Ref<T> make_ref(Args&&... args) { return Ref<T>(new T(static_cast<Args&&>(args)...)); }

}  // namespace brain
