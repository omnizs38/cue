// Subtitle sync ("sincronia", 1.4.2): the helper that hears the film and the app's side that runs
// it. The arithmetic is portable (core/sub_sync.h, core/sub_sync_plan.h); here only Windows:
//  * the helper, Cue.exe --sub-sync: one engine for the whole analysis (no video, no subtitle,
//    8 kHz mono, as fast as it decodes), going from stretch to stretch; every stretch's samples
//    are heard by the detector and dropped (a few MB, whatever the film's length); idle priority
//    and Windows' background mode (its disk reads wait for everything else)
//  * SubSyncer: one helper at a time, in a job that ends with Cue; only where allowance() says
//    (core/sub_sync_plan.h: this PC's own disk on its own, anywhere when asked)
//  * nothing leaves the PC, nothing is written next to the films (a corrected copy, when the
//    subtitle has cuts, goes in Cue's own folder)
#pragma once
#include <windows.h>

#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "../core/sub_sync_plan.h"

// The helper's own work: `film` heard, `sub` ("track:N" by order, "track:#N" by its number in the
// file, or "track:auto", for one of the film's own
// tracks) lined up, the answer written to `out` (subsync::encode, then a few measurements). 0 when
// it did (4: another helper kept the scratch files past kHelperWait, nothing done); `options`: mode=quick|whole, dur=S, tracks=auto|off, cuts=0|1, copy=PATH (the corrected
// copy, when there are cuts); for measuring only: shift=S, shuffle=N, ref-shift=S.
int sub_sync_main(const std::string& out, const std::string& film, const std::string& sub,
                  const std::vector<std::string>& options);

// Where a film is, asked of Windows (a cloud-only file is never opened to find out).
subsync::Place film_place(const std::string& path);

class SubSyncer {
 public:
  struct Job {
    std::string film, sub;       // sub: a file, or "track:N"
    bool whole = false, asked = false, use_tracks = true;
    double film_seconds = 0;     // the playing engine's
    uint64_t id = 0;             // the caller's, given back with the answer
  };
  struct Answer {                // posted (a new Answer*, the receiver deletes it)
    uint64_t id = 0;
    bool ran = false;            // false: not allowed here, or the helper failed
    subsync::Outcome outcome;
    std::wstring copy;           // the corrected copy (cuts), in Cue's folder; empty: none
    const char* why = "";       // not run: why (the film's place, the battery, the PC, the helper), for cue.log
    bool failed = false;         // not run because the helper broke (crashed, stalled, too long): tried again later
    int code = 0;                // (1.5, 6/12) the helper's exit code when it broke, for cue.log (9: it crashed)
  };
  SubSyncer() = default;
  ~SubSyncer();
  SubSyncer(const SubSyncer&) = delete;
  SubSyncer& operator=(const SubSyncer&) = delete;
  void init(const std::wstring& folder, HWND hwnd, UINT msg, const DeviceTier& device);
  // a newer request replaces one not started yet; one running goes on (cancel() ends it)
  void request(const Job& job);
  void cancel();   // Esc on the line: the helper ends now, no answer
  void stop();     // closing
  // the corrected copies' rotation (sub_sync_cache.h): those not in `keep` (or past the folder's
  // limit) are deleted, on a thread of its own at the lowest priority, once; and what a helper
  // ended in the middle left (its samples), only while no helper works (sub_sync_scratch.h)
  void tidy(std::vector<std::string> keep);

 private:
  void run();
  bool run_helper(const Job& job, Answer& a);
  std::wstring folder_;
  HWND hwnd_ = nullptr;
  UINT msg_ = 0;
  DeviceTier device_;
  std::mutex mu_;
  std::condition_variable cv_;
  std::thread worker_;
  bool quit_ = false, cancelled_ = false;
  std::unique_ptr<Job> next_;
  HANDLE helper_ = nullptr;
};
