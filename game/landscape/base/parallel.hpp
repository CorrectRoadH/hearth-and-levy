// Spreads work on the items of a range over all cores and waits for the end.
#pragma once
#include <algorithm>
#include <iterator>
#ifdef _MSC_VER
#include <execution>
#else
#include <atomic>
#include <condition_variable>
#include <exception>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>
#endif

namespace game {

#ifndef _MSC_VER
// The standard library outside of Windows needs another package for its
// parallel algorithms, so a few waiting threads do the same here.
class Crew {
 public:
  static Crew& all() {
    static Crew crew;
    return crew;
  }
  void run(size_t count, const std::function<void(size_t)>& work) {
    if (count < 2 || hands_.empty() || busy_) {
      for (size_t i = 0; i < count; i++) work(i);
      return;
    }
    const std::lock_guard turn(entrance_);
    {
      const std::lock_guard lock(mutex_);
      work_ = &work;
      count_ = count;
      next_ = 0;
      failure_ = nullptr;
      away_ = hands_.size();
      ++round_;
    }
    begin_.notify_all();
    help();
    std::unique_lock lock(mutex_);
    end_.wait(lock, [this] { return !away_; });
    work_ = nullptr;
    if (failure_) std::rethrow_exception(failure_);
  }

 private:
  static inline thread_local bool busy_ = false;
  std::mutex entrance_, mutex_;
  std::condition_variable begin_, end_;
  const std::function<void(size_t)>* work_ = nullptr;
  std::atomic<size_t> next_ = 0;
  size_t count_ = 0, away_ = 0;
  uint64_t round_ = 0;
  bool closing_ = false;
  std::exception_ptr failure_;
  std::vector<std::thread> hands_;

  Crew() {
    const unsigned others = std::max(1u, std::thread::hardware_concurrency()) - 1;
    for (unsigned i = 0; i < others; i++)
      hands_.emplace_back([this] {
        for (uint64_t seen = 0;;) {
          {
            std::unique_lock lock(mutex_);
            begin_.wait(lock, [&] { return closing_ || round_ != seen; });
            if (closing_) return;
            seen = round_;
          }
          help();
          const std::lock_guard lock(mutex_);
          if (!--away_) end_.notify_one();
        }
      });
  }
  ~Crew() {
    {
      const std::lock_guard lock(mutex_);
      closing_ = true;
    }
    begin_.notify_all();
    for (auto& hand : hands_) hand.join();
  }
  void help() {
    busy_ = true;
    for (size_t i; (i = next_++) < count_;) try {
        (*work_)(i);
      } catch (...) {
        const std::lock_guard lock(mutex_);
        if (!failure_) failure_ = std::current_exception();
      }
    busy_ = false;
  }
};
#endif

template <typename Range, typename Work>
void inParallel(Range&& range, Work&& work) {
#ifdef _MSC_VER
  std::for_each(std::execution::par, std::begin(range), std::end(range), work);
#else
  using Item = decltype(std::begin(range));
  std::vector<Item> items;
  for (auto item = std::begin(range); item != std::end(range); ++item) items.push_back(item);
  Crew::all().run(items.size(), [&](size_t i) { work(*items[i]); });
#endif
}

}  // namespace game
