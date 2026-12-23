// PAW-14 Phase 2: disk-thread truncation order, per-tab prompt
// isolation, crash-safe AtomicWriteFile + 0600, monotonic progress.
#include "../disk_worker.h"
#include "../../core/downloader/mewpaw_dl_core.h"
#include "../../core/security/security_core.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#ifndef _WIN32
#include <sys/stat.h>
#endif

static int fails = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
  printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static std::string ReadAll(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(f),
                     std::istreambuf_iterator<char>());
}

int main(int argc, char** argv) {
  using namespace mewpaw;
  std::string dir = argc > 1 ? argv[1] : ".";

  // --- B1: truncation runs on the disk worker after queued writes ---
  {
    DiskWorker disk;
    std::string part = dir + "/paw14-steal.part";
    disk.Post([&] {
      std::ofstream out(part, std::ios::binary | std::ios::trunc);
      std::string chunk(100, 'A');
      out.write(chunk.data(), (std::streamsize)chunk.size());
    });
    disk.Post([&] {
      std::ofstream out(part, std::ios::binary | std::ios::app);
      std::string leftover(40, 'B');  // in-flight donor leftover
      out.write(leftover.data(), (std::streamsize)leftover.size());
    });
    disk.Post([&] { dl::TruncateFile(part, 80); });
    disk.Drain();
    CHECK(dl::DiskFileSize(part) == 80);
    CHECK(ReadAll(part) == std::string(80, 'A'));
    // A second truncate posted after more writes still sees FIFO order.
    disk.Post([&] {
      std::ofstream out(part, std::ios::binary | std::ios::app);
      std::string extra(10, 'C');
      out.write(extra.data(), (std::streamsize)extra.size());
    });
    disk.Post([&] { dl::TruncateFile(part, 80); });
    disk.Drain();
    CHECK(dl::DiskFileSize(part) == 80);
  }

  // --- B2: HTTPS and protocol prompts keyed by browser_id ---
  {
    struct Prompt {
      bool active = false;
      int browser_id = -1;
      std::string url;
    };
    sec::TabPromptStore<Prompt> https;
    sec::TabPromptStore<Prompt> proto;
    Prompt h1; h1.url = "https://one.example/";
    Prompt h2; h2.url = "https://two.example/";
    Prompt p1; p1.url = "mailto:one@example";
    Prompt p2; p2.url = "mailto:two@example";
    https.Show(11, h1);
    https.Show(22, h2);
    proto.Show(11, p1);
    proto.Show(22, p2);
    CHECK(https.For(11) && https.For(11)->url == "https://one.example/");
    CHECK(https.For(22) && https.For(22)->url == "https://two.example/");
    CHECK(proto.For(11) && proto.For(11)->browser_id == 11);
    CHECK(proto.For(22) && proto.For(22)->url == "mailto:two@example");
    https.Clear(11);  // decide / navigate tab 11
    CHECK(https.For(11) == nullptr);
    CHECK(https.For(22) && https.For(22)->active);
    proto.EraseTab(22);  // tab close
    CHECK(proto.For(22) == nullptr);
    CHECK(proto.For(11) && proto.For(11)->url == "mailto:one@example");
  }

  // --- B3: AtomicWriteFile replaces in place and uses 0600 ---
  {
    std::string path = dir + "/paw14-state.txt";
    {
      std::ofstream f(path, std::ios::binary | std::ios::trunc);
      f << "OLD-MANIFEST";
    }
    CHECK(dl::AtomicWriteFile(path, "NEW-MANIFEST"));
    CHECK(ReadAll(path) == "NEW-MANIFEST");
    CHECK(dl::AtomicWriteFile(path, "NEWER-MANIFEST"));
    CHECK(ReadAll(path) == "NEWER-MANIFEST");
#ifndef _WIN32
    struct stat st {};
    CHECK(stat(path.c_str(), &st) == 0);
    CHECK((st.st_mode & 0777) == 0600);
#endif
    std::remove((path + ".tmp").c_str());
  }

  // --- B4: DoneWrite progress is monotonic and flush-accurate ---
  {
    int64_t done = 0;
    done = dl::MonotonicWriteDone(done, 40, 100);
    CHECK(done == 40);
    done = dl::MonotonicWriteDone(done, 70, 100);
    CHECK(done == 70);
    // Stale disk snapshot while a later write is queued must not dip.
    done = dl::MonotonicWriteDone(done, 50, 100);
    CHECK(done == 70);
    // Work-steal shortened the range; leftover past the new end is ignored.
    done = dl::MonotonicWriteDone(done, 95, 80);
    CHECK(done == 80);
    CHECK(dl::TruncatedSegmentDone(80, 80) == 80);
    CHECK(dl::SegmentsDone({{0, 79, 80, dl::SegState::Done, 0},
                            {80, 99, 0, dl::SegState::Idle, 0}}) == 80);
  }

  // --- D17: bounded byte queue, FIFO control jobs still run ---
  {
    DiskWorker disk;
    // Block the worker so queued bytes accumulate deterministically.
    std::mutex gate_mu;
    std::condition_variable gate_cv;
    bool open_gate = false;
    disk.Post([&] {
      std::unique_lock<std::mutex> lk(gate_mu);
      gate_cv.wait(lk, [&] { return open_gate; });
    });
    int64_t chunk = DiskWorker::kMaxQueuedBytes / 2;
    CHECK(disk.PostBytes(chunk, [] {}));
    CHECK(disk.PostBytes(chunk, [] {}));
    CHECK(!disk.PostBytes(1, [] {}));  // full: caller writes inline
    CHECK(disk.QueuedBytes() == DiskWorker::kMaxQueuedBytes);
    bool control_ran = false;
    disk.Post([&] { control_ran = true; });
    {
      std::lock_guard<std::mutex> lk(gate_mu);
      open_gate = true;
    }
    gate_cv.notify_one();
    disk.Drain();
    CHECK(control_ran);
    CHECK(disk.QueuedBytes() == 0);
  }

  printf("paw14_test: %d checks, %d failures\n", checks, fails);
  return fails ? 1 : 0;
}
