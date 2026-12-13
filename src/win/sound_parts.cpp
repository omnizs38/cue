#include "sound_parts.h"
#include "helper_job.h"
#include "../core/detached_thread.h"

#include <algorithm>
#include <cstring>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>

#include "../core/file_io.h"
#include "../core/util.h"
#include "mpv.h"
#include "platform.h"

namespace {

std::string read_file(const std::wstring& path) {
  std::ifstream f(std::filesystem::path(path), std::ios::binary);
  if (!f) return {};
  return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

// `seconds` of the film's sound from `start`, as the engine plays it into a file of plain samples
// (8 kHz, one channel, 16 bits) as fast as it can decode, nothing on screen or in the speakers.
// `dur`: the film's length, when asked for.
bool read_sound(const std::string& path, double start, double seconds, const std::wstring& pcm_path,
                std::vector<int16_t>& out, double* dur, const std::wstring& log_file = {}, int64_t aid = 0) {
  out.clear();
  DeleteFileW(pcm_path.c_str());
  Mpv m;
  std::string err;
  if (!m.load(exe_dir(), &err) || !m.create(nullptr, 0, 0, &err)) return false;
  auto o = [&](const char* k, const std::string& v) { m.option(k, v); };
  o("config", "no"); o("terminal", "no"); o("msg-level", "all=no"); o("idle", "yes");
  o("vid", "no"); o("sid", "no"); o("sub-auto", "no"); o("audio-file-auto", "no"); o("cover-art-auto", "no");
  o("load-scripts", "no"); o("ytdl", "no"); o("osd-level", "0"); o("input-default-bindings", "no");
  o("cache", "no"); o("demuxer-readahead-secs", "1"); o("hr-seek", "yes"); o("replaygain", "no");
  o("ao", "pcm"); o("ao-pcm-file", narrow(pcm_path)); o("ao-pcm-waveheader", "no");
  o("audio-format", "s16"); o("audio-samplerate", std::to_string(intro::kRate)); o("audio-channels", "mono");
  o("untimed", "yes"); o("volume", "100"); o("volume-max", "100");
  if (aid > 0) o("aid", std::to_string(aid));  // (1.5, track_mix.h: one track of a recording in parts)
  char num[64];
  std::snprintf(num, sizeof num, "%.3f", std::max(0.0, start));
  o("start", num);
  std::snprintf(num, sizeof num, "%.3f", std::max(1.0, seconds));
  o("length", num);
  if (!log_file.empty()) { o("msg-level", "all=v"); o("log-file", narrow(log_file)); }  // (the self-check's probe)
  if (m.api().initialize(m.handle()) < 0) { m.destroy(); return false; }
  const char* cmd[] = {"loadfile", path.c_str(), nullptr};
  bool ended = false, failed = m.api().command(m.handle(), cmd) < 0;
  const ULONGLONG until = GetTickCount64() + 120000;  // never more than two minutes for a few minutes of sound
  while (!failed && !ended && GetTickCount64() < until) {
    mpv_event* e = m.api().wait_event(m.handle(), 1.0);
    if (!e) continue;
    if (e->event_id == MPV_EVENT_FILE_LOADED && dur) *dur = m.get_double("duration", 0);
    else if (e->event_id == MPV_EVENT_END_FILE) {
      auto* ef = static_cast<mpv_event_end_file*>(e->data);
      ended = true;
      failed = ef && ef->reason == MPV_END_FILE_REASON_ERROR;
    } else if (e->event_id == MPV_EVENT_SHUTDOWN) failed = true;
  }
  m.destroy();  // (the samples' file is complete once the engine is gone)
  const std::string bytes = read_file(pcm_path);
  DeleteFileW(pcm_path.c_str());
  if (failed || !ended || bytes.size() < 2) return false;
  out.resize(bytes.size() / 2);
  std::memcpy(out.data(), bytes.data(), out.size() * 2);
  return true;
}

// (1.5) Every sound helper starts here: this same Cue.exe, without a window, made suspended, put in
// the helpers' job (helper_job.h: ends with Cue, one process, no clipboard, a memory limit) and only
// then let run, at idle priority. `started` keeps the process for a stop() (false: Cue is closing,
// it ends now); `ended` forgets it. The helper's exit code (1 when it could not start or was ended)
DWORD run_sound_helper(std::wstring cmd, DWORD wait_ms, const std::function<bool(HANDLE)>& started, const std::function<void()>& ended) {
  wchar_t exe[32768]{};
  const DWORD len = GetModuleFileNameW(nullptr, exe, 32768);
  if (!len || len >= 32768) return 1;
  cmd = L"\"" + std::wstring(exe) + L"\" " + cmd;
  STARTUPINFOW si{sizeof si};
  si.dwFlags = STARTF_FORCEOFFFEEDBACK;  // no spinning "working in background" pointer
  PROCESS_INFORMATION pi{};
  HANDLE job = helper_job::create();  // (ends with Cue; one process, no clipboard: helper_job.h)
  if (!CreateProcessW(exe, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED | IDLE_PRIORITY_CLASS,
                      nullptr, nullptr, &si, &pi)) {
    if (job) CloseHandle(job);
    return 1;
  }
  if (job) AssignProcessToJobObject(job, pi.hProcess);
  if (!started(pi.hProcess)) TerminateProcess(pi.hProcess, 1);
  ResumeThread(pi.hThread);
  CloseHandle(pi.hThread);
  WaitForSingleObject(pi.hProcess, wait_ms);
  DWORD code = 1;
  if (!GetExitCodeProcess(pi.hProcess, &code) || code == STILL_ACTIVE) { TerminateProcess(pi.hProcess, 1); code = 1; }
  ended();
  CloseHandle(pi.hProcess);
  if (job) CloseHandle(job);
  return code;
}

}  // namespace

// (1.5, self_check.cpp) a second of sound read as the sound's helper reads a film: a small WAV
// written in %TEMP% (a tone, 2 s), read through the engine. The engine's log goes to `log` (the
// self-check puts it beside Cue.exe, for a failure to be read)
bool read_sound_probe(const std::wstring& log) {
  wchar_t tmp[MAX_PATH + 1] = {};
  GetTempPathW(MAX_PATH, tmp);
  const std::wstring base = std::wstring(tmp) + L"cue-probe-" + std::to_wstring(GetCurrentProcessId());
  const std::wstring wav = base + L".wav";
  {
    const int rate = 44100, n = rate * 2;
    std::string b = "RIFF";
    auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) b += (char)(v >> (8 * i) & 255); };
    auto u16 = [&](uint16_t v) { b += (char)(v & 255); b += (char)(v >> 8); };
    u32(36 + n * 2); b += "WAVEfmt "; u32(16); u16(1); u16(1); u32(rate); u32(rate * 2); u16(2); u16(16);
    b += "data"; u32(n * 2);
    for (int i = 0; i < n; ++i) u16((uint16_t)(int16_t)(8000 * std::sin(2 * 3.14159265 * 440 * i / rate)));
    std::ofstream f(std::filesystem::path(wav), std::ios::binary | std::ios::trunc);
    if (!f.write(b.data(), (std::streamsize)b.size())) return false;
  }
  std::vector<int16_t> pcm;
  double dur = 0;
  const bool ok = read_sound(narrow(wav), 0, 1, base + L".pcm", pcm, &dur, log);
  DeleteFileW(wav.c_str());
  return ok && pcm.size() > (size_t)intro::kRate / 2;
}

int sound_print_main(const std::string& path, const std::wstring& out, bool tail, double dur) {
  // after everything else on the PC: the processor and the disk
  SetPriorityClass(GetCurrentProcess(), IDLE_PRIORITY_CLASS);
  SetPriorityClass(GetCurrentProcess(), PROCESS_MODE_BACKGROUND_BEGIN);
  intro::EpisodePrints e;
  std::vector<int16_t> pcm;
  const std::wstring pcm_path = out + L".pcm";
  if (!tail) {
    // the first minutes (where an opening is), and the film's length
    if (!read_sound(path, 0, intro::kHeadSeconds + 1, pcm_path, pcm, &dur)) return 2;
    if (!(dur >= intro::kMinFilm)) return 3;
    const size_t head = std::min(pcm.size(), (size_t)(intro::head_seconds(dur) * intro::kRate));
    e.head = intro::make_print(pcm.data(), head, 0);
  } else {
    // the last ones (where an ending is), the length known from the first read
    if (!(dur >= intro::kMinFilm)) return 3;
    const double from = intro::tail_start(dur);
    if (!read_sound(path, from, dur - from + 1, pcm_path, pcm, nullptr)) return 4;
    e.tail = intro::make_print(pcm.data(), pcm.size(), from);
  }
  e.dur = dur;
  const std::string bytes = intro::encode(e);
  const std::wstring tmp = out + L".part";
  {
    std::ofstream f(std::filesystem::path(tmp), std::ios::binary | std::ios::trunc);
    if (!f.write(bytes.data(), (std::streamsize)bytes.size())) return 5;
  }
  return MoveFileExW(tmp.c_str(), out.c_str(), MOVEFILE_REPLACE_EXISTING) ? 0 : 6;
}

// (1.5, track_mix.h) the helper's side: a few seconds of each track, from a few places of the
// recording, and which of them the first one already holds. ids: the engine's track ids, the first
// track first. Written as track_mix::encode says; 0 when written
int sound_mix_main(const std::string& path, const std::wstring& out, const std::string& spec) {
  SetPriorityClass(GetCurrentProcess(), IDLE_PRIORITY_CLASS);
  SetPriorityClass(GetCurrentProcess(), PROCESS_MODE_BACKGROUND_BEGIN);
  // "1,2,3@5400000": the tracks, and the recording's length in ms
  std::vector<int64_t> ids;
  double dur = 0;
  {
    const size_t at = spec.find('@');
    const std::string list = spec.substr(0, at);
    if (at != std::string::npos) dur = std::atof(spec.c_str() + at + 1) / 1000;
    for (size_t i = 0; i < list.size();) {
      size_t e = list.find(',', i);
      if (e == std::string::npos) e = list.size();
      const long long id = std::atoll(list.substr(i, e - i).c_str());
      if (id > 0 && id < 1000) ids.push_back(id);
      i = e + 1;
    }
  }
  if (ids.size() < 2 || ids.size() > 8) return 2;
  std::vector<track_mix::Window> windows;
  const std::wstring pcm_path = out + L".pcm";
  for (double at : track_mix::windows_for(dur)) {
    track_mix::Window w;
    for (int64_t id : ids) {
      std::vector<int16_t> pcm;
      if (!read_sound(path, at, track_mix::kWindowSeconds, pcm_path, pcm, nullptr, {}, id)) pcm.clear();
      w.push_back(std::move(pcm));
    }
    if (w[0].empty()) return 3;  // (the first track could not be read: nothing to tell)
    windows.push_back(std::move(w));
  }
  const std::string bytes = track_mix::encode(track_mix::judge(windows));
  const std::wstring tmp = out + L".part";
  {
    std::ofstream f(std::filesystem::path(tmp), std::ios::binary | std::ios::trunc);
    if (!f.write(bytes.data(), (std::streamsize)bytes.size())) return 5;
  }
  return MoveFileExW(tmp.c_str(), out.c_str(), MOVEFILE_REPLACE_EXISTING) ? 0 : 6;
}

TrackMixFinder::~TrackMixFinder() { stop(); }

void TrackMixFinder::init(const std::wstring& folder, HWND hwnd, UINT msg) {
  std::lock_guard<std::mutex> lock(mu_);
  folder_ = folder;
  hwnd_ = hwnd;
  msg_ = msg;
}

bool TrackMixFinder::known(const std::string& path, track_mix::Verdict& v) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = found_.find(path);
  if (it == found_.end()) return false;
  v = it->second;
  return true;
}

void TrackMixFinder::request(const std::string& path, const std::vector<int64_t>& ids, double dur, uint64_t gen) {
  std::lock_guard<std::mutex> lock(mu_);
  if (quit_ || folder_.empty() || ids.size() < 2) return;
  next_ = std::make_unique<Job>(Job{path, ids, dur, gen});
  if (!worker_.joinable()) {
    try { worker_ = std::thread([this] { run(); }); } catch (...) { next_.reset(); return; }
  }
  cv_.notify_one();
}

void TrackMixFinder::stop() {
  {
    std::lock_guard<std::mutex> lock(mu_);
    quit_ = true;
    next_.reset();
    if (helper_) TerminateProcess(helper_, 1);
  }
  cv_.notify_one();
  if (worker_.joinable()) worker_.join();
}

void TrackMixFinder::run() {
  SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
  for (;;) {
    std::unique_ptr<Job> job;
    {
      std::unique_lock<std::mutex> lock(mu_);
      cv_.wait(lock, [&] { return quit_ || next_; });
      if (quit_) return;
      job = std::move(next_);
    }
    auto* a = new Answer;
    a->path = job->path;
    a->gen = job->gen;
    const ULONGLONG t0 = GetTickCount64();
    // only a file on this PC's disks, there now and not only in the cloud (never brought down to be
    // listened to); never over the network (a share can take long, and the mix plays meanwhile)
    const std::wstring w = widen(job->path);
    const DWORD attrs = GetFileAttributesW(w.c_str());
    bool local = false;
    if (w.size() >= 3 && w[1] == L':' && (w[2] == L'\\' || w[2] == L'/')) {
      const wchar_t root[4] = {w[0], L':', L'\\', 0};
      const UINT kind = GetDriveTypeW(root);
      local = kind == DRIVE_FIXED || kind == DRIVE_REMOVABLE;
    }
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) a->why = "the file is not there";
    else if (cloud_only_attributes(attrs)) a->why = "the file is only in the cloud";
    else if (!local) a->why = "not on this PC's disks";
    else {
      const std::wstring result = folder_ + L"\\sound-mix.tmp";
      DeleteFileW(result.c_str());
      std::wstring spec;
      for (size_t i = 0; i < job->ids.size(); ++i) spec += (i ? L"," : L"") + std::to_wstring((long long)job->ids[i]);
      spec += L"@" + std::to_wstring((long long)std::llround(std::max(0.0, job->dur) * 1000));
      a->code = (int)run_sound_helper(
          L"--sound-print \"" + result + L"\" \"" + w + L"\" mix " + spec, 2 * 60 * 1000,
          [&](HANDLE h) {
            std::lock_guard<std::mutex> lock(mu_);
            helper_ = h;
            return !quit_;
          },
          [&] {
            std::lock_guard<std::mutex> lock(mu_);
            helper_ = nullptr;
          });
      const std::string bytes = a->code == 0 ? read_file(result) : std::string();
      DeleteFileW(result.c_str());
      if (a->code != 0) a->why = "the helper ended with code " + std::to_string(a->code);
      else if (!track_mix::decode(bytes, a->verdict)) a->why = "the helper's answer could not be read";
      else if (!a->verdict.known) a->why = "nothing heard on the other tracks";
    }
    a->ms = (int)(GetTickCount64() - t0);
    HWND hwnd;
    UINT msg;
    {
      std::lock_guard<std::mutex> lock(mu_);
      if (quit_) { delete a; return; }
      if (a->verdict.known) {
        if (found_.size() > 64) found_.clear();
        found_[a->path] = a->verdict;
      }
      hwnd = hwnd_;
      msg = msg_;
    }
    if (!hwnd || !PostMessageW(hwnd, msg, 2, (LPARAM)a)) delete a;
  }
}

SoundFinder::~SoundFinder() { stop(); }

void SoundFinder::init(const std::wstring& folder, HWND hwnd, UINT msg) {
  std::lock_guard<std::mutex> lock(mu_);
  folder_ = folder;
  hwnd_ = hwnd;
  msg_ = msg;
}

std::string SoundFinder::identity(const std::string& path) {
  WIN32_FILE_ATTRIBUTE_DATA a{};
  if (!GetFileAttributesExW(widen(path).c_str(), GetFileExInfoStandard, &a)) return {};
  return path + "|" + std::to_string(((uint64_t)a.nFileSizeHigh << 32) | a.nFileSizeLow) + "|" +
         std::to_string(((uint64_t)a.ftLastWriteTime.dwHighDateTime << 32) | a.ftLastWriteTime.dwLowDateTime);
}

void SoundFinder::load_locked() {
  if (loaded_ || folder_.empty()) return;
  loaded_ = true;
  const std::string text = read_file(folder_ + L"\\sound-parts.txt");
  for (size_t at = 0; at < text.size();) {
    size_t end = text.find('\n', at);
    if (end == std::string::npos) end = text.size();
    const std::string line = text.substr(at, end - at);
    at = end + 1;
    const size_t tab = line.find('\t');
    if (tab == std::string::npos) continue;
    std::vector<SkipPart> parts;
    if (intro::decode_parts(line.substr(tab + 1), parts)) found_[line.substr(0, tab)] = line.substr(tab + 1);
  }
}

void SoundFinder::save_locked() {
  if (folder_.empty()) return;
  // at most a few thousand files remembered (about 150 kB): the oldest names go first
  while (found_.size() > 3000) found_.erase(found_.begin());
  std::string text;
  for (auto& [id, parts] : found_) text += id + "\t" + parts + "\n";
  const std::wstring path = folder_ + L"\\sound-parts.txt", tmp = path + L".tmp";
  {
    std::ofstream f(std::filesystem::path(tmp), std::ios::binary | std::ios::trunc);
    if (!f.write(text.data(), (std::streamsize)text.size())) return;
  }
  MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
}

void SoundFinder::keep_identity_locked(const std::string& path, const std::string& id) {
  if (ids_.size() > 64) ids_.clear();  // (one a film opened: a long evening's worth)
  ids_[path] = id;
}

void SoundFinder::look_up(const std::string& path) {
  try {
    start_detached([this, path] {
      auto* r = new LookUp{path, false};
      const std::wstring w = widen(path);
      const DWORD a = GetFileAttributesW(w.c_str());
      r->reachable = a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY) && !cloud_only_attributes(a);
      const std::string id = r->reachable ? identity(path) : std::string();
      HWND hwnd;
      UINT msg;
      {
        std::lock_guard<std::mutex> lock(mu_);
        if (!id.empty()) keep_identity_locked(path, id);
        load_locked();  // (sound-parts.txt read here, not on the window's thread)
        hwnd = quit_ ? nullptr : hwnd_;
        msg = msg_;
      }
      if (!hwnd || !PostMessageW(hwnd, msg, 1, (LPARAM)r)) delete r;
    });
  } catch (...) {}
}

bool SoundFinder::known(const std::string& path, std::vector<SkipPart>& parts) {
  parts.clear();
  std::lock_guard<std::mutex> lock(mu_);
  auto kept = ids_.find(path);
  if (kept == ids_.end() || kept->second.empty()) return false;
  const std::string& id = kept->second;
  load_locked();
  auto it = found_.find(id);
  if (it != found_.end()) return intro::decode_parts(it->second, parts);
  auto early = early_.find(id);  // the opening, found before the ending is looked for
  return early != early_.end() && intro::decode_parts(early->second, parts);
}

void SoundFinder::request(const std::string& path, const std::string& partner) {
  std::lock_guard<std::mutex> lock(mu_);
  if (quit_ || folder_.empty()) return;
  next_ = std::make_unique<Job>(Job{path, partner});
  if (!worker_.joinable()) {
    try { worker_ = std::thread([this] { run(); }); } catch (...) { next_.reset(); return; }
  }
  cv_.notify_one();
}

void SoundFinder::stop() {
  {
    std::lock_guard<std::mutex> lock(mu_);
    quit_ = true;
    next_.reset();
    if (helper_) TerminateProcess(helper_, 1);
  }
  cv_.notify_one();
  if (worker_.joinable()) worker_.join();
}

bool SoundFinder::prints_of(const std::string& path, bool tail, double dur, intro::EpisodePrints& out) {
  const std::string file = identity(path);
  if (file.empty()) return false;
  const std::string id = file + (tail ? "#tail" : "#head");
  {
    std::lock_guard<std::mutex> lock(mu_);
    if (failed_.count(id)) return false;
    for (auto& [k, p] : prints_) if (k == id) { out = *p; return true; }
  }
  // the helper (run_sound_helper: this same Cue.exe, without a window, in a job that ends with Cue)
  const std::wstring result = folder_ + L"\\sound-print.tmp";
  DeleteFileW(result.c_str());
  std::wstring cmd = L"--sound-print \"" + result + L"\" \"" + widen(path) + L"\" " +
                     (tail ? L"tail " + std::to_wstring((long long)std::llround(dur * 1000)) : std::wstring(L"head 0"));
  const DWORD code = run_sound_helper(
      cmd, 5 * 60 * 1000,
      [&](HANDLE h) {
        std::lock_guard<std::mutex> lock(mu_);
        helper_ = h;
        return !quit_;
      },
      [&] {
        std::lock_guard<std::mutex> lock(mu_);
        helper_ = nullptr;
      });
  const std::string bytes = code == 0 ? read_file(result) : std::string();
  DeleteFileW(result.c_str());
  auto p = std::make_shared<intro::EpisodePrints>();
  std::lock_guard<std::mutex> lock(mu_);
  if (quit_) return false;
  if (!intro::decode(bytes, *p)) {
    if (code != 3) failed_.insert(id);  // (3: too short to look at; the caller remembers that)
    return false;
  }
  prints_.emplace_front(id, p);
  while (prints_.size() > 4) prints_.pop_back();
  out = *p;
  return true;
}

void SoundFinder::run() {
  // the comparison (a tenth of a second or two of arithmetic) waits for everything else too
  SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
  for (;;) {
    std::unique_ptr<Job> job;
    {
      std::unique_lock<std::mutex> lock(mu_);
      cv_.wait(lock, [&] { return quit_ || next_; });
      if (quit_) return;
      job = std::move(next_);
      load_locked();
    }
    // both there, and not only in the cloud (never brought down to be listened to): asked here,
    // not on the window's thread (18d)
    auto here = [](const std::string& p) {
      const DWORD a = GetFileAttributesW(widen(p).c_str());
      return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY) && !cloud_only_attributes(a);
    };
    if (!here(job->path) || !here(job->partner)) continue;
    const std::string ia = identity(job->path), ib = identity(job->partner);
    if (ia.empty() || ib.empty()) continue;
    {
      std::lock_guard<std::mutex> lock(mu_);
      keep_identity_locked(job->path, ia);
      keep_identity_locked(job->partner, ib);
      if (found_.count(ia)) { if (hwnd_) PostMessageW(hwnd_, msg_, 0, 0); continue; }
    }
    // first the openings (the film playing may be in its own right now), then the endings
    intro::EpisodePrints a, b, ta, tb;
    if (!prints_of(job->path, false, 0, a) || !prints_of(job->partner, false, 0, b)) continue;
    std::vector<SkipPart> pa, pb;
    intro::shared_parts(a, b, pa, pb);
    {
      std::lock_guard<std::mutex> lock(mu_);
      if (quit_) return;
      early_[ia] = intro::encode_parts(pa);
      if (!pb.empty()) early_[ib] = intro::encode_parts(pb);
      if (hwnd_) PostMessageW(hwnd_, msg_, 0, 0);
    }
    if (prints_of(job->path, true, a.dur, ta) && prints_of(job->partner, true, b.dur, tb)) {
      a.tail = std::move(ta.tail);
      b.tail = std::move(tb.tail);
      intro::shared_parts(a, b, pa, pb);
    }
    std::lock_guard<std::mutex> lock(mu_);
    if (quit_) return;
    early_.erase(ia);
    early_.erase(ib);
    found_[ia] = intro::encode_parts(pa);
    // the partner's own: kept only when found (one episode without a match says little of it)
    if (!pb.empty() && !found_.count(ib)) found_[ib] = intro::encode_parts(pb);
    save_locked();
    if (hwnd_) PostMessageW(hwnd_, msg_, 0, 0);
  }
}
