// (1.5, Biel: "meça antes de mexer"; what only his PC can tell) What Cue says in cue.log about its
// own speed, for the measures that need Windows, the graphics card or a battery:
// - the start, once: how long Windows took before Cue's code ran, the window drawn, the engine's
//   DLL mapped and the engine ready, and how long the PC had been on (a cold start or not);
// - each file's jumps, when it ends: arrows, clicks and drags, the median and the worst until the
//   new picture, and where the file was (this PC's disk, an external one, the network);
// - with `--log`, a line a minute: what Cue was doing, its share of the processor, the decoding,
//   smoothing, the charger or the battery and how much it fell;
// - a change of screen scale (the window taken to another screen): how long the window took to fit
//   it, how many times it was resized and the interface's size changed.
// Nothing here changes what Cue does or shows. Also here: Windows' default sound output, so a change
// in the list of outputs that leaves it where it was does not reopen the film's sound.
#include <mmdeviceapi.h>

#include <cmath>
#include <string>

#include "../core/util.h"
#include "app.h"
#include "platform.h"
#include "sub_sync.h"

namespace {
double filetime_ms(const FILETIME& f) {
  ULARGE_INTEGER v;
  v.LowPart = f.dwLowDateTime;
  v.HighPart = f.dwHighDateTime;
  return v.QuadPart / 10000.0;
}
ULONGLONG process_cpu_100ns() {
  FILETIME c, e, k, u;
  if (!GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) return 0;
  ULARGE_INTEGER a, b;
  a.LowPart = k.dwLowDateTime; a.HighPart = k.dwHighDateTime;
  b.LowPart = u.dwLowDateTime; b.HighPart = u.dwHighDateTime;
  return a.QuadPart + b.QuadPart;
}
std::string ms_text(double ms) { return std::to_string((long long)std::llround(ms)) + " ms"; }
const char* place_name(subsync::Place p) {
  switch (p) {
    case subsync::Place::ThisPc: return "this PC's disk";
    case subsync::Place::External: return "an external disk";
    case subsync::Place::Network: return "the network";
    case subsync::Place::CloudOnly: return "the cloud";
  }
  return "";
}
}  // namespace

// ── the start ───────────────────────────────────────────────────────
void App::say_startup(bool engine_ok) {
  if (startup_said_) return;
  startup_said_ = true;
  FILETIME created, e, k, u, now_ft;
  std::string before;
  if (GetProcessTimes(GetCurrentProcess(), &created, &e, &k, &u)) {
    GetSystemTimePreciseAsFileTime(&now_ft);
    const double since_process = filetime_ms(now_ft) - filetime_ms(created);
    const double before_code = since_process - now() * 1000.0;  // now() counts from init's first line
    if (before_code >= 0 && before_code < 600000) before = "Cue's code began " + ms_text(before_code) + " after Windows started it, ";
  }
  std::string s = "startup: " + before;
  if (window_drawn_at_ >= 0) s += "window drawn at +" + ms_text(window_drawn_at_ * 1000) + ", ";
  if (engine_dll_ms_ >= 0) s += "engine DLL mapped in " + ms_text(engine_dll_ms_) + ", ";
  s += std::string(engine_ok ? "engine ready" : "engine failed") + " at +" + ms_text(now() * 1000);
  s += "; the PC on for " + std::to_string((long long)(GetTickCount64() / 60000)) + " min";
  log(s);
}

// ── the jumps ───────────────────────────────────────────────────────
void App::seek_asked(SeekClock::Kind k) {
  if (!loaded_) return;
  seek_clock_.asked(k, now());
}

void App::say_seeks() {
  seek_clock_.drop();
  if (seek_clock_.any()) log(seek_clock_.summary(audio_only_ ? std::string("music") : place_name(film_place(path_))));
  seek_clock_.clear();
}

// ── a minute of use (with --log) ────────────────────────────────────
void App::usage_tick() {
  if (!engine_log_ || closing_app_) return;
  using usage::State;
  State st = State::Home;
  if (IsIconic(hwnd_)) st = State::Minimized;
  else if (mode_ == Mode::Play && loaded_) st = mini_player_ ? State::Mini : audio_only_ ? State::Music : play_.in.paused ? State::Paused : State::Playing;
  ++usage_.states[(int)st];
  const double t = now();
  const ULONGLONG cpu = process_cpu_100ns();
  // the film's lost frames so far (they count from 0 again at each file: a new file starts over)
  const bool film = mode_ == Mode::Play && loaded_ && !audio_only_;
  const double lost = film ? lost_frames() : -1;
  if (usage_.at < 0) { usage_.at = t; usage_.cpu = cpu; usage_.lost = lost; usage_.lost_path = film ? path_ : std::string(); return; }
  if (t - usage_.at < 59.5) return;
  usage::Minute m;
  int most = 0;
  for (int i = 0; i < 6; ++i) if (usage_.states[i] > usage_.states[most]) most = i;
  m.state = (State)most;
  m.smooth = smooth_on_;
  if (mode_ == Mode::Play && loaded_ && !audio_only_) m.decode = hwdec_.empty() || hwdec_ == "no" ? "software" : hwdec_;
  m.cpu_seconds = (cpu - usage_.cpu) / 1e7;
  m.wall_seconds = t - usage_.at;
  SYSTEM_INFO si{};
  GetSystemInfo(&si);
  m.cores = (int)std::max<DWORD>(1, si.dwNumberOfProcessors);
  SYSTEM_POWER_STATUS ps{};
  if (GetSystemPowerStatus(&ps)) {
    m.power = ps.ACLineStatus == 0 ? 0 : ps.ACLineStatus == 1 ? 1 : -1;
    m.battery = (ps.BatteryFlag & 128) || ps.BatteryLifePercent > 100 ? -1 : ps.BatteryLifePercent;
    m.saver = ps.SystemStatusFlag == 1;
  }
  m.battery_before = m.power == 0 ? usage_.battery : -1;
  if (film) m.frames_lost = usage_.lost >= 0 && usage_.lost_path == path_ && lost >= usage_.lost ? lost - usage_.lost : lost;
  log(usage::line(m));
  usage_.lost = lost;
  usage_.lost_path = film ? path_ : std::string();
  usage_.battery = m.power == 0 ? m.battery : -1;
  usage_.at = t;
  usage_.cpu = cpu;
  for (int& n : usage_.states) n = 0;
}

// ── a change of screen scale ────────────────────────────────────────
void App::dpi_change_settled() {
  KillTimer(hwnd_, T_DPI);
  if (dpi_change_.at < 0) return;
  log("screen scale " + std::to_string(dpi_change_.from * 100 / 96) + "% -> " + std::to_string(dpi_change_.to * 100 / 96) +
      "%: the window fitted in " + ms_text(dpi_change_.handler_ms) + ", resized " + std::to_string(dpi_change_.sizes) +
      " times, the interface's size " + (dpi_change_.scales ? "changed " + std::to_string(dpi_change_.scales) + " times" : std::string("kept")) +
      " (" + std::to_string(dpi_change_.from_s).substr(0, 4) + " -> " + std::to_string(s_).substr(0, 4) + ")");
  dpi_change_.at = -1;
}

// ── Windows' default sound output ───────────────────────────────────
// true when it is not the one seen last time (or cannot be told: then as before, the sound reopens)
bool App::default_output_changed() {
  std::wstring id;
  IMMDeviceEnumerator* en = nullptr;
  if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER, __uuidof(IMMDeviceEnumerator), (void**)&en)) && en) {
    IMMDevice* dev = nullptr;
    if (SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eMultimedia, &dev)) && dev) {
      LPWSTR s = nullptr;
      if (SUCCEEDED(dev->GetId(&s)) && s) { id = s; CoTaskMemFree(s); }
      dev->Release();
    }
    en->Release();
  }
  if (id.empty()) { default_output_.clear(); return true; }
  const bool changed = default_output_.empty() || id != default_output_;
  default_output_ = id;
  return changed;
}
