// FIFO disk I/O worker (PAW-14 B1). .part writes, truncations,
// flushes and assembly share one queue so a work-steal truncate
// cannot race a write that was posted first. No CEF dependency:
// unit tests drive the same worker the desktop shell uses.
#pragma once
#include <condition_variable>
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
