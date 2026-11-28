#pragma once
// C# delegates and events for ported code: a function plus the object it is bound to.
//   Delegate<void(void*)> d = Delegate<void(void*)>::bind<Screen, &Screen::on_end>(screen);
//   d(param);

#include "core/array.h"

namespace brain {

template <typename Sig>
class Delegate;

template <typename R, typename... Args>
class Delegate<R(Args...)> {
 public:
  Delegate() = default;
  // A free function.
  static Delegate from(R (*fn)(Args...)) {
    Delegate d;
    d.self_ = (void*)fn;
    d.call_ = [](void* self, Args... a) -> R { return ((R(*)(Args...))self)(a...); };
    return d;
  }
  // A member function bound to an object.
  template <typename T, R (T::*Method)(Args...)>
  static Delegate bind(T* obj) {
    Delegate d;
    d.self_ = obj;
    d.call_ = [](void* self, Args... a) -> R { return (((T*)self)->*Method)(a...); };
    return d;
  }
  explicit operator bool() const { return call_ != nullptr; }
  R operator()(Args... a) const { return call_(self_, a...); }
  bool operator==(const Delegate& o) const { return self_ == o.self_ && call_ == o.call_; }

 private:
  void* self_ = nullptr;
  R (*call_)(void*, Args...) = nullptr;
};

// C# event: a list of delegates (`+=` is add, `-=` is remove). Handlers may be added or removed
// while the event is being raised; the raise works on a copy, like a C# multicast delegate.
template <typename... Args>
class Event {
 public:
  typedef Delegate<void(Args...)> Handler;
  void add(Handler h) { handlers_.push(h); }
  void remove(Handler h) {
    for (u32 i = handlers_.size(); i > 0; --i)  // removes the last match, like Delegate.Remove
      if (handlers_[i - 1] == h) {
        for (u32 k = i - 1; k + 1 < handlers_.size(); ++k) handlers_[k] = handlers_[k + 1];
        handlers_.pop();
        return;
      }
  }
  bool empty() const { return handlers_.empty(); }
  void operator()(Args... a) const {
    Array<Handler> copy = handlers_;
    for (const Handler& h : copy) h(a...);
  }

 private:
  Array<Handler> handlers_;
};

}  // namespace brain
