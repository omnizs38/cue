// (1.5, 8/12) The subtitle sync helper's leftovers, on real Windows (sub_sync_scratch.h): a helper
// ended in the middle leaves its samples in Cue's folder; the tidy at start deletes them, never
// while a helper holds the scratch lock, and never anything else (the app's answer, a corrected
// copy, the person's state). Windows only: the lock is a named Windows object.
#include <windows.h>

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "../src/win/sub_sync_scratch.h"

namespace fs = std::filesystem;

static void put(const fs::path& p, size_t bytes) {
  std::ofstream f(p, std::ios::binary);
  f << std::string(bytes, 'x');
}

int main() {
  wchar_t tmp[MAX_PATH]{};
  GetTempPathW(MAX_PATH, tmp);
  const fs::path dir = fs::path(tmp) / ("cue-scratch-test-" + std::to_string(GetCurrentProcessId()));
  fs::remove_all(dir);
  fs::create_directories(dir);
  auto fill = [&] {
    put(dir / "sub-sync.tmp.a.pcm", 213 * 1024);
    put(dir / "sub-sync.tmp.b.pcm", 200 * 1024);
    put(dir / "sub-sync.tmp.part", 300);
    put(dir / "sub-sync-4242-1337.tmp.a.pcm", 213 * 1024);
    put(dir / "sub-sync-4242-1337.tmp.b.pcm", 200 * 1024);
    put(dir / "sub-sync-4242-1337.tmp.part", 300);
  };
  auto others_there = [&] {
    return fs::exists(dir / "sub-sync.tmp") && fs::exists(dir / "sub-sync-4242-1337.tmp") &&
           fs::exists(dir / "sub-sync-copy-0123456789abcdef.srt") &&
           fs::exists(dir / "state.json") && fs::exists(dir / "subtitles" / "x.srt");
  };
  put(dir / "sub-sync.tmp", 40);  // (the app's own answers: never the tidy's)
  put(dir / "sub-sync-4242-1337.tmp", 40);
  put(dir / "sub-sync-copy-0123456789abcdef.srt", 900);
  put(dir / "state.json", 25);
  fs::create_directories(dir / "subtitles");
  put(dir / "subtitles" / "x.srt", 10);
  fill();

  // a helper at work (here a thread of this process holds the lock, as a helper's main thread does)
  HANDLE held = CreateEventW(nullptr, TRUE, FALSE, nullptr), go = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  std::thread helper([&] {
    auto* lock = new subsync_scratch::Lock;  // (never let go, as a helper ended in the middle)
    assert(lock->made() && lock->take(1000));
    SetEvent(held);
    WaitForSingleObject(go, INFINITE);
  });
  WaitForSingleObject(held, INFINITE);
  assert(subsync_scratch::clear_leftovers(dir.wstring()) == 0);  // its files: left alone, at once
  assert(fs::exists(dir / "sub-sync.tmp.a.pcm") && fs::exists(dir / "sub-sync.tmp.b.pcm") && fs::exists(dir / "sub-sync.tmp.part"));
  assert(fs::exists(dir / "sub-sync-4242-1337.tmp.a.pcm") && fs::exists(dir / "sub-sync-4242-1337.tmp.b.pcm") &&
         fs::exists(dir / "sub-sync-4242-1337.tmp.part"));
  assert(others_there());

  // the helper ends in the middle (its lock abandoned): its leftovers go, nothing else
  SetEvent(go);
  helper.join();
  assert(subsync_scratch::clear_leftovers(dir.wstring()) == 6);
  assert(!fs::exists(dir / "sub-sync.tmp.a.pcm") && !fs::exists(dir / "sub-sync.tmp.b.pcm") && !fs::exists(dir / "sub-sync.tmp.part"));
  assert(!fs::exists(dir / "sub-sync-4242-1337.tmp.a.pcm") && !fs::exists(dir / "sub-sync-4242-1337.tmp.b.pcm") &&
         !fs::exists(dir / "sub-sync-4242-1337.tmp.part"));
  assert(others_there());

  // nothing to clear: nothing happens; and a lock that is free again is taken by the next helper
  assert(subsync_scratch::clear_leftovers(dir.wstring()) == 0);
  {
    // (on a thread of its own, as a helper is another process: the tidy is never the lock's holder)
    HANDLE took = CreateEventW(nullptr, TRUE, FALSE, nullptr), done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::thread next([&] {
      subsync_scratch::Lock lock;
      assert(lock.made() && lock.take(0));
      SetEvent(took);
      WaitForSingleObject(done, INFINITE);
    });  // (let go as a helper that ends well)
    WaitForSingleObject(took, INFINITE);
    fill();
    assert(subsync_scratch::clear_leftovers(dir.wstring()) == 0);  // (held by the next helper: kept)
    SetEvent(done);
    next.join();
    CloseHandle(took);
    CloseHandle(done);
  }
  assert(subsync_scratch::clear_leftovers(dir.wstring()) == 6);  // (let go: cleared)
  assert(others_there());

  fs::remove_all(dir);
  CloseHandle(held);
  CloseHandle(go);
  std::puts("sub_sync_scratch_win_test: ok");
  return 0;
}
