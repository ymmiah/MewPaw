// FIFO disk I/O worker (PAW-14 B1). .part writes, truncations,
// flushes and assembly share one queue so a work-steal truncate
// cannot race a write that was posted first. No CEF dependency:
// unit tests drive the same worker the desktop shell uses.
#pragma once
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>

namespace mewpaw {

struct DiskWorker {
  std::mutex mu;
  std::condition_variable cv;
  std::deque<std::function<void()>> q;
  std::thread th;
  bool stop = false;
  DiskWorker() {
    th = std::thread([this] {
      for (;;) {
        std::function<void()> job;
        {
          std::unique_lock<std::mutex> lk(mu);
          cv.wait(lk, [&] { return stop || !q.empty(); });
          if (stop && q.empty()) return;
          job = std::move(q.front());
          q.pop_front();
        }
        job();
      }
    });
  }
  ~DiskWorker() {
    {
      std::lock_guard<std::mutex> lk(mu);
      stop = true;
    }
    cv.notify_all();
    if (th.joinable()) th.join();
  }
  DiskWorker(const DiskWorker&) = delete;
  DiskWorker& operator=(const DiskWorker&) = delete;
  void Post(std::function<void()> fn) {
    {
      std::lock_guard<std::mutex> lk(mu);
      q.push_back(std::move(fn));
    }
    cv.notify_one();
  }
  int64_t queued_bytes = 0;
  static constexpr int64_t kMaxQueuedBytes = 16 * 1024 * 1024;
  // False when full: caller writes synchronously (backpressure).
  bool PostBytes(int64_t n, std::function<void()> fn) {
    {
      std::lock_guard<std::mutex> lk(mu);
      if (n < 0 || queued_bytes + n > kMaxQueuedBytes) return false;
      queued_bytes += n;
      q.push_back([this, n, job_fn = std::move(fn)]() mutable {
        job_fn();
        std::lock_guard<std::mutex> lk2(mu);
        queued_bytes -= n;
      });
    }
    cv.notify_one();
    return true;
  }
  int64_t QueuedBytes() {
    std::lock_guard<std::mutex> lk(mu);
    return queued_bytes;
  }
  // Block until every job posted before this call has finished.
  void Drain() {
    std::mutex done_mu;
    std::condition_variable done_cv;
    bool done = false;
    Post([&] {
      std::lock_guard<std::mutex> lk(done_mu);
      done = true;
      done_cv.notify_one();
    });
    std::unique_lock<std::mutex> lk(done_mu);
    done_cv.wait(lk, [&] { return done; });
  }
};

}  // namespace mewpaw
