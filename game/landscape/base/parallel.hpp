#pragma once
#include <algorithm>
#include <cstddef>
#include <exception>
#include <iterator>
#include <mutex>
#include <vector>

#if defined(__cpp_lib_execution) && __cpp_lib_execution >= 201603L
#include <execution>
#elif defined(__APPLE__)
#include <dispatch/dispatch.h>
#else
#include <atomic>
#include <thread>
#endif

namespace game {

namespace detail {
template <class Fn>
void parallelIndex(size_t n, Fn&& fn) {
  if (n == 0) return;
  if (n == 1) {
    fn(size_t(0));
    return;
  }
  std::exception_ptr error;
  std::mutex errorMutex;
#if defined(__APPLE__)
  struct Context {
    Fn* fn;
    std::exception_ptr* error;
    std::mutex* mutex;
  } ctx{&fn, &error, &errorMutex};
  dispatch_apply_f(n, DISPATCH_APPLY_AUTO, &ctx, [](void* raw, size_t i) {
    auto* c = static_cast<Context*>(raw);
    try {
      (*c->fn)(i);
    } catch (...) {
      std::lock_guard lock(*c->mutex);
      if (!*c->error) *c->error = std::current_exception();
    }
  });
#else
  const size_t workers = std::min<size_t>(n, std::max<unsigned>(1u, std::thread::hardware_concurrency()));
  std::atomic<size_t> next{0};
  std::vector<std::jthread> pool;
  pool.reserve(workers);
  for (size_t w = 0; w < workers; ++w) {
    pool.emplace_back([&] {
      for (;;) {
        const size_t i = next.fetch_add(1, std::memory_order_relaxed);
        if (i >= n) break;
        try {
          fn(i);
        } catch (...) {
          std::lock_guard lock(errorMutex);
          if (!error) error = std::current_exception();
        }
      }
    });
  }
  pool.clear();
#endif
  if (error) std::rethrow_exception(error);
}
}  // namespace detail

template <class Range, class Fn>
void parallelForEach(Range&& range, Fn&& fn) {
#if defined(__cpp_lib_execution) && __cpp_lib_execution >= 201603L
  std::for_each(std::execution::par, std::begin(range), std::end(range), std::forward<Fn>(fn));
#else
  auto first = std::begin(range);
  auto last = std::end(range);
  if constexpr (std::random_access_iterator<decltype(first)>) {
    const size_t n = size_t(last - first);
    detail::parallelIndex(n, [&](size_t i) { fn(*(first + i)); });
  } else {
    std::vector<decltype(first)> items;
    for (auto it = first; it != last; ++it) items.push_back(it);
    detail::parallelIndex(items.size(), [&](size_t i) { fn(*items[i]); });
  }
#endif
}

}  // namespace game
