// The shader warm-up, Cue's side (shader_warm.h): when to ask for it, and ending it if a film loses
// frames while it runs.
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>

#include "helper_job.h"
#include "../core/util.h"
#include "app.h"
#include "platform.h"
#include "shader_warm.h"

namespace {
constexpr UINT kLookAgain = 10000;  // ms: Windows was saving battery: asked again later
constexpr int kMostLooks = 30;      // ~5 minutes of asking in one session, then the next start
constexpr double kLongest = 120;    // s: a warm-up that takes longer is ended (tried at the next start)
constexpr int kWarmDropSeconds = 3;  // seconds of the last 6 in which a film lost frames: it ends

std::string first_line(const std::filesystem::path& p) {
  std::ifstream f(p, std::ios::binary);
  std::string s;
  std::getline(f, s);
  while (!s.empty() && (s.back() == '\r' || s.back() == ' ')) s.pop_back();
  return s;
}
}  // namespace

// T_WARM: is a warm-up due? Then start it, 1.5 s after the engine is ready, whatever Cue is doing:
// the person who opens Cue for the first time rarely rests at the home (and Cue opened by a file
// never shows it), and the songs, prepared first, are ready some 15 s later (26/11, 22h30). It
// runs at the lowest priority of the processor and of the graphics card, so a film playing beside
// it comes first; if the film loses frames anyway, it ends (warm_watch_drops). While it runs, the
// same timer watches it once a second.
void App::warm_shaders_check() {
  if (separate_window_) { KillTimer(hwnd_, T_WARM); return; }
  if (closing_app_ || !mpv_ok_) { KillTimer(hwnd_, T_WARM); return; }
  if (warm_proc_) {
    DWORD code = STILL_ACTIVE;
    GetExitCodeProcess(warm_proc_, &code);
    if (code == STILL_ACTIVE) {
      // held still while a film is open, playing or paused (the author felt one lose frames beside
      // it, 26/11, 23h30, and the timeline's preview unsteady while it worked beside a paused film,
      // 27/11, 1h20) and for a file's first 3 s (its opening, its own shaders); it goes on at the
      // home and beside a song (it draws one picture per step, paused: next to nothing for the
      // graphics card), so the next kind of song is ready (holding it beside songs too, a PNG song
      // and the mini player stood still, 26/11, 23h56)
      warm_hold(warm_should_hold());
      if (warm_held_) warm_t0_ += 1.0;  // (those seconds are not its own)
      else if (now() - warm_t0_ > kLongest) warm_shaders_stop("it took too long");
      return;
    }
    log("shader warm-up: " + std::string(code == 0 ? "done" : "ended without finishing (" + std::to_string(code) + ")") + " in " +
        std::to_string((int)std::lround((now() - warm_t0_) * 1000)) + "ms");
    CloseHandle(warm_proc_);
    warm_proc_ = nullptr;
    if (warm_job_) { CloseHandle(warm_job_); warm_job_ = nullptr; }
    KillTimer(hwnd_, T_WARM);
    return;
  }
  KillTimer(hwnd_, T_WARM);
  if (warm_asked_ || device_.software()) return;
  // (again after a film ended it: only while no film plays)
  if (warm_retry_ && loaded_ && !audio_only_) {
    if (++warm_looks_ < kMostLooks) SetTimer(hwnd_, T_WARM, kLookAgain, nullptr);
    return;
  }
  const std::filesystem::path cache = data_dir_ / "shader-cache";
  const std::string mark = shader_warm_mark(gpu_tier_name(device_.gpu));
  if (first_line(cache / "warm.txt") == mark) { warm_asked_ = true; return; }
  // never while Windows saves battery
  SYSTEM_POWER_STATUS ps{};
  const bool saving = GetSystemPowerStatus(&ps) && ps.ACLineStatus == 0 && (ps.SystemStatusFlag & 1);
  if (saving) {
    if (++warm_looks_ < kMostLooks) SetTimer(hwnd_, T_WARM, kLookAgain, nullptr);
    return;
  }
  warm_asked_ = true;
  wchar_t exe[MAX_PATH];
  GetModuleFileNameW(nullptr, exe, MAX_PATH);
  std::wstring cmd = L"\"" + std::wstring(exe) + L"\" --shader-warm \"" + cache.wstring() + L"\" \"" +
                     (data_dir_ / "blur-cloud-1.0.hook").wstring() + L"\" tier=" + widen(gpu_tier_name(device_.gpu)) +
                     L" look=" + std::to_wstring(store_.music_look) + L" mono=" + (store_.music_mono ? L"1" : L"0") +
                     L" fps=" + std::to_wstring(device_.music_fps()) + L" w=" + std::to_wstring(std::max(cw_, 640)) +
                     L" h=" + std::to_wstring(std::max(ch_, 360)) + L" smooth=" + (store_.smooth_motion ? L"1" : L"0") +
                     L" frame=" + std::to_wstring((int)music_frame_for(cw_, ch_, music_frame_scale(dpi_, cw_, ch_, store_.ui_scale), music_frame_, dpi_ / 96.0)) +
                     L" top=" + std::to_wstring(ch_);
  // where Cue's picture is: the helper draws on the same screen (each screen has its own way of
  // showing colours, and the engine's shaders are written for it), hidden behind Cue
  {
    POINT o{0, 0};
    if (IsIconic(hwnd_) || !ClientToScreen(hwnd_, &o)) {
      MONITORINFO mi{sizeof mi};
      if (GetMonitorInfoW(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTOPRIMARY), &mi)) o = {mi.rcWork.left, mi.rcWork.top};
    }
    cmd += L" x=" + std::to_wstring(o.x) + L" y=" + std::to_wstring(o.y);
  }
  if (engine_cfg_.log) cmd += L" \"log=" + (data_dir_ / "mpv-warm.log").wstring() + L"\"";
  // a job: the helper ends with Cue, whatever way Cue ends
  warm_job_ = helper_job::create();  // (ends with Cue; one process, no clipboard: helper_job.h)
  STARTUPINFOW si{};
  si.cb = sizeof si;
  // no spinning "working in background" pointer (as the other helpers): Windows showed it for 2 s
  // over Cue whenever this one started, a moment after a film opened (Biel, 7/12: "aparece o
  // carregando no mouse"); held still while a film plays, it never made the first move that ends it
  si.dwFlags = STARTF_FORCEOFFFEEDBACK;
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(exe, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED | IDLE_PRIORITY_CLASS,
                      nullptr, nullptr, &si, &pi)) {
    if (warm_job_) { CloseHandle(warm_job_); warm_job_ = nullptr; }
    log("shader warm-up: the helper could not start");
    return;
  }
  if (warm_job_) AssignProcessToJobObject(warm_job_, pi.hProcess);
  // (something playing already, a file Cue was opened with: it starts held, let go at the home)
  const bool playing = warm_should_hold();
  if (!playing) ResumeThread(pi.hThread);
  CloseHandle(pi.hThread);
  warm_proc_ = pi.hProcess;
  warm_t0_ = now();
  warm_drops0_ = -1;
  warm_drop_at_.clear();
  warm_held_ = playing;
  trace("shader warm-up: started");
  SetTimer(hwnd_, T_WARM, 1000, nullptr);
}

// The film lost frames beside it (or it took too long): the warm-up gives the graphics card back
// at once. What it prepared stays (the engine keeps each shader as it is made); not written as
// done, so the next start prepares the rest.
void App::warm_shaders_stop(const char* why) {
  if (!warm_proc_) return;
  warm_held_ = false;
  if (warm_job_) TerminateJobObject(warm_job_, 4);
  else TerminateProcess(warm_proc_, 4);
  log(std::string("shader warm-up: stopped (") + why + ") after " + std::to_string((int)std::lround((now() - warm_t0_) * 1000)) + "ms");
  CloseHandle(warm_proc_);
  warm_proc_ = nullptr;
  if (warm_job_) { CloseHandle(warm_job_); warm_job_ = nullptr; }
  KillTimer(hwnd_, T_WARM);
  // A film ended it: tried again in this session once no film plays (the home, a song), once.
  if (std::string(why) == "the film lost frames" && !warm_retry_) {
    warm_retry_ = true;
    warm_asked_ = false;
    warm_looks_ = 0;
    SetTimer(hwnd_, T_WARM, kLookAgain, nullptr);
  }
}

// T_POLL, playing: a film that keeps losing frames while the warm-up runs ends it (frames lost in
// 3 different seconds of the last 6). One burst is not the warm-up's: Cue's own engine makes a
// shader of its own for a new size or the timeline's preview, and the picture waits once; that
// ended the warm-up after 8 s in the author's test (26/11, 23h20), before the PNG song was ready.
// (Before the sync's own count, which starts again: those frames were the warm-up's.)
void App::warm_watch_drops() {
  if (!warm_proc_ || audio_only_ || !loaded_ || !mpv_ok_) return;
  if (warm_held_) { warm_drops0_ = -1; return; }  // (held still: the frames are not its)
  const double d = lost_frames();  // (observed: App::on_property)
  const double t = now();
  // (the film's first 3 s are its own: its opening, its own shaders being made)
  if (warm_drops0_ < 0 || d < warm_drops0_ || t - open_started_ < 3) { warm_drops0_ = d; return; }
  if (d > warm_drops0_) {
    warm_drops0_ = d;
    const double sec = std::floor(t);
    if (warm_drop_at_.empty() || warm_drop_at_.back() != sec) warm_drop_at_.push_back(sec);
  }
  while (!warm_drop_at_.empty() && warm_drop_at_.front() < std::floor(t) - 5) warm_drop_at_.erase(warm_drop_at_.begin());
  if ((int)warm_drop_at_.size() < kWarmDropSeconds) return;
  warm_shaders_stop("the film lost frames");
  sync_drops0_ = -1;
}

// Whether the warm-up waits: a film open (playing or paused: the person may be on its timeline,
// whose preview the engine draws), or any file in its first 3 s. Not at the home, nor beside a song.
bool App::warm_should_hold() const {
  return mode_ != Mode::Home && (now() - open_started_ < 3 || (loaded_ && !audio_only_));
}

// The helper held still (every thread suspended) or let go. While held it neither draws nor
// compiles: nothing of the processor or the graphics card is its.
void App::warm_hold(bool hold) {
  if (!warm_proc_ || hold == warm_held_) return;
  using Fn = LONG(NTAPI*)(HANDLE);
  static Fn suspend = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtSuspendProcess")));
  static Fn resume = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtResumeProcess")));
  Fn f = hold ? suspend : resume;
  if (!f || f(warm_proc_) < 0) return;
  warm_held_ = hold;
  trace(std::string("shader warm-up: ") + (hold ? "held while Cue plays" : "going on"));
}
