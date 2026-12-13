#include "sub_sync.h"

#include <psapi.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <thread>

#include "helper_job.h"
#include "../core/detached_thread.h"
#include "../core/file_io.h"
#include "../core/sub_ref.h"
#include "../core/sub_sync_cache.h"
#include "mpv.h"
#include "platform.h"
#include "sub_sync_scratch.h"

namespace {

using Clock = std::chrono::steady_clock;
double since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }

std::string read_file(const std::wstring& path) {
  std::ifstream f(std::filesystem::path(path), std::ios::binary);
  if (!f) return {};
  return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

bool write_file(const std::wstring& path, const std::string& bytes) {
  const std::wstring tmp = path + L".part";
  {
    std::ofstream f(std::filesystem::path(tmp), std::ios::binary | std::ios::trunc);
    if (!f.write(bytes.data(), (std::streamsize)bytes.size())) return false;
  }
  return MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

// The film's sound through one engine for the whole analysis: each stretch is one `loadfile` of
// the same engine with its own start and end (the engine starts once, ~0.25 s, instead of once a
// stretch), played as fast as it decodes into a small file of plain samples (8 kHz mono s16: 1.4
// MB for 90 s), which is read in pieces, handed to the detector and deleted. Two such files take
// turns, and the audio output is closed at the end of every stretch (gapless-audio=no), so a
// stretch's file is whole once the engine lets go of it.
class EngineSound final : public subsync::SoundSource {
 public:
  EngineSound(std::string film, std::wstring scratch) : film_(std::move(film)), scratch_(std::move(scratch)) {}
  ~EngineSound() override {
    if (m_.ready()) m_.destroy();
    DeleteFileW(pcm(0).c_str());
    DeleteFileW(pcm(1).c_str());
  }
  double duration() override {
    if (dur_ <= 0 && !broken_) play(0, 0.2, nullptr);  // (only when the caller did not know it)
    return dur_;
  }
  bool listen(double start, double seconds, const std::function<void(const int16_t*, size_t)>& hear) override {
    return play(start, seconds, &hear);
  }
  int loads = 0;
  double engine_start = 0;  // seconds to start the engine (once)

 private:
  std::wstring pcm(int i) const { return scratch_ + widen(subsync::kScratchSamples[i ? 1 : 0]); }

  bool boot() {
    const auto t0 = Clock::now();
    std::string err;
    if (!m_.load(exe_dir(), &err) || !m_.create(nullptr, 0, 0, &err)) return false;
    auto o = [&](const char* k, const std::string& v) { m_.option(k, v); };
    o("config", "no"); o("terminal", "no"); o("msg-level", "all=no"); o("idle", "yes");
    o("vid", "no"); o("sid", "no"); o("sub-auto", "no"); o("audio-file-auto", "no"); o("cover-art-auto", "no");
    o("load-scripts", "no"); o("ytdl", "no"); o("osd-level", "0"); o("input-default-bindings", "no");
    o("cache", "no"); o("demuxer-readahead-secs", "1"); o("hr-seek", "yes"); o("replaygain", "no");
    o("ao", "pcm"); o("ao-pcm-file", narrow(pcm(0))); o("ao-pcm-waveheader", "no");
    o("audio-format", "s16"); o("audio-samplerate", std::to_string(subsync::kRate)); o("audio-channels", "mono");
    o("untimed", "yes"); o("volume", "100"); o("volume-max", "100");
    o("gapless-audio", "no");  // (the output closes at each stretch's end: its file is then whole)
    if (m_.api().initialize(m_.handle()) < 0) { m_.destroy(); return false; }
    engine_start = since(t0);
    return true;
  }

  bool play(double start, double seconds, const std::function<void(const int16_t*, size_t)>* hear) {
    if (broken_) return false;
    if (!m_.ready() && !boot()) { broken_ = true; return false; }
    turn_ ^= 1;
    const std::wstring file = pcm(turn_);
    DeleteFileW(file.c_str());
    char num[64];
    m_.set("ao-pcm-file", narrow(file));
    std::snprintf(num, sizeof num, "%.3f", std::max(0.0, start));
    m_.set("start", num);
    std::snprintf(num, sizeof num, "%.3f", std::max(0.0, start) + std::max(0.1, seconds));
    m_.set("end", num);
    const char* cmd[] = {"loadfile", film_.c_str(), nullptr};
    ++loads;
    bool ended = false, failed = m_.api().command(m_.handle(), cmd) < 0;
    // never more than two minutes beyond the stretch itself (a stuck engine: the analysis ends)
    const auto until = Clock::now() + std::chrono::seconds(120 + (long long)seconds);
    while (!failed && !ended && Clock::now() < until) {
      mpv_event* e = m_.api().wait_event(m_.handle(), 1.0);
      if (!e) continue;
      if (e->event_id == MPV_EVENT_FILE_LOADED && dur_ <= 0) dur_ = m_.get_double("duration", 0);
      else if (e->event_id == MPV_EVENT_END_FILE) {
        auto* ef = static_cast<mpv_event_end_file*>(e->data);
        ended = true;
        failed = ef && ef->reason == MPV_END_FILE_REASON_ERROR;
      } else if (e->event_id == MPV_EVENT_SHUTDOWN) { failed = true; broken_ = true; }
    }
    if (!ended) { broken_ = true; return false; }
    // the stretch's samples, once the engine has let go of its file (opened with no one else writing)
    HANDLE f = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 300 && f == INVALID_HANDLE_VALUE; ++i) {
      f = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
      if (f == INVALID_HANDLE_VALUE) {
        if (GetLastError() != ERROR_SHARING_VIOLATION) break;
        Sleep(10);
      }
    }
    if (f == INVALID_HANDLE_VALUE) return false;
    size_t got = 0;
    if (!failed && hear) {
      std::vector<int16_t> piece(16384);  // (32 kB at a time: heard and dropped)
      DWORD n = 0;
      unsigned odd = 0;  // (a read that ends between the two bytes of a sample)
      while (ReadFile(f, reinterpret_cast<char*>(piece.data()) + odd, (DWORD)(piece.size() * 2 - odd), &n, nullptr) && n) {
        const size_t bytes = n + odd;
        const size_t samples = bytes / 2;
        (*hear)(piece.data(), samples);
        got += samples;
        odd = (unsigned)(bytes % 2);
        if (odd) std::memmove(piece.data(), reinterpret_cast<char*>(piece.data()) + samples * 2, 1);
      }
    }
    CloseHandle(f);
    DeleteFileW(file.c_str());
    return !failed && (!hear || got > 0);
  }

  std::string film_;
  std::wstring scratch_;
  Mpv m_;
  double dur_ = 0;
  bool broken_ = false;
  int turn_ = 1;
};

std::string option(const std::vector<std::string>& options, const char* key, const std::string& def = {}) {
  const std::string k = std::string(key) + "=";
  for (auto& o : options) if (o.rfind(k, 0) == 0) return o.substr(k.size());
  return def;
}

// (measuring only: pcm-out=) the film's sound as heard, kept on the side for the fine pass's work
// outside the app: 8 kHz, one byte a sample (G.711 mu-law: half of the samples' size, enough for
// a speech detector), each stretch at its own place in the film
class TapSound final : public subsync::SoundSource {
 public:
  explicit TapSound(subsync::SoundSource& inner) : in_(inner) {}
  double duration() override { return in_.duration(); }
  bool listen(double start, double seconds, const std::function<void(const int16_t*, size_t)>& hear) override {
    size_t at = (size_t)std::llround(std::max(0.0, start) * subsync::kRate);
    return in_.listen(start, seconds, [&](const int16_t* pcm, size_t n) {
      if (at + n > kMost) n = at < kMost ? kMost - at : 0;
      if (at + n > bytes.size()) bytes.resize(at + n, 0xFF);  // (0xFF: mu-law silence)
      for (size_t i = 0; i < n; ++i) bytes[at + i] = mulaw(pcm[i]);
      at += n;
      hear(pcm, n);
    });
  }
  std::string bytes;

 private:
  static constexpr size_t kMost = (size_t)4 * 3600 * subsync::kRate;  // (4 h at most)
  static uint8_t mulaw(int16_t v) {
    int x = v, sign = 0;
    if (x < 0) { x = -x; sign = 0x80; }
    x = std::min(x, 32635) + 0x84;
    int exp = 7;
    for (int m = 0x4000; (x & m) == 0 && exp > 0; m >>= 1) --exp;
    const int mant = (x >> (exp + 3)) & 0x0F;
    return (uint8_t)~(sign | (exp << 4) | mant);
  }
  subsync::SoundSource& in_;
};

}  // namespace

int sub_sync_main(const std::string& out, const std::string& film, const std::string& subname,
                  const std::vector<std::string>& options) {
  // after everything else on the PC: the processor and the disk
  SetPriorityClass(GetCurrentProcess(), IDLE_PRIORITY_CLASS);
  SetPriorityClass(GetCurrentProcess(), PROCESS_MODE_BACKGROUND_BEGIN);
  const auto t0 = Clock::now();
  const std::wstring out_w = widen(out);

  subsync::Request rq;
  rq.whole = option(options, "mode") == "whole";
  rq.use_tracks = option(options, "tracks", "auto") != "off";
  rq.cuts = option(options, "cuts", "1") != "0";
  rq.film_seconds = std::atof(option(options, "dur", "0").c_str());

  // the film's own subtitle tracks (only their index and times are read, nothing decoded)
  std::vector<subref::Track> tracks;
  subref::ReadStats st;
  const auto t1 = Clock::now();
  const bool own = subname.rfind("track:", 0) == 0;
  if (rq.use_tracks || own) subref::read_tracks(film, tracks, &st, false);
  const double t_tracks = since(t1);

  subsync::Subtitle sub;
  int own_track = -1;
  if (own) {
    own_track = subname == "track:auto" ? subref::best_reference(tracks) : -1;
    if (subname.rfind("track:#", 0) == 0) {  // by the track's own number in the file (the app's way)
      const int number = std::atoi(subname.c_str() + 7);
      for (int i = 0; i < (int)tracks.size(); ++i) if (tracks[(size_t)i].number == number) own_track = i;
    } else if (subname != "track:auto") {
      own_track = std::atoi(subname.c_str() + 6);
    }
    if (own_track < 0 || own_track >= (int)tracks.size()) return 3;
    sub = subref::as_subtitle(tracks[(size_t)own_track]);
  } else if (!subsync::parse_subtitle(read_file(widen(subname)), sub)) {
    return 3;
  }
  // (for measuring: a known error, a wrong subtitle, a bad track)
  if (const double s = std::atof(option(options, "shift", "0").c_str()); s != 0)
    for (auto& c : sub.cues) { c.start += s; c.end += s; }
  subsync::shuffle_rhythm(sub, std::atoi(option(options, "shuffle", "0").c_str()));
  if (const double s = std::atof(option(options, "ref-shift", "0").c_str()); s != 0)
    for (int i = 0; i < (int)tracks.size(); ++i)
      if (i != own_track) for (auto& c : tracks[(size_t)i].cues) { c.start += s; c.end += s; }

  // (measuring the fine pass: the subtitle given is taken as right, each line moved by up to 1 s)
  const int jitter = std::atoi(option(options, "jitter", "0").c_str());
  const subsync::Subtitle right = sub;
  if (jitter > 0) subsync::jitter_lines(sub, jitter, subsync::kFineMax);

  // (1.5, 8/12) from here to the end the scratch files (the samples, the answer) are this helper's:
  // the lock is held until it ends, so Cue's tidy at start never deletes them from under it
  // (sub_sync_scratch.h). Another helper still at work (a Cue closing as a new one opens) is waited
  // for; past kHelperWait nothing is touched, and the sync is tried again later. A lock Windows
  // will not make: as before 1.5
  subsync_scratch::Lock scratch;
  if (scratch.made() && !scratch.take(subsync_scratch::kHelperWait)) return 4;
  EngineSound engine(film, out_w);
  TapSound tap(engine);
  const std::string pcm_out = option(options, "pcm-out");
  subsync::SoundSource& sound = pcm_out.empty() ? (subsync::SoundSource&)engine : (subsync::SoundSource&)tap;
  subsync::Outcome o = subsync::analyse(sub, tracks, own_track, sound, rq);
  if (!pcm_out.empty()) write_file(widen(pcm_out), tap.bytes);

  // a corrected copy may follow (cuts, or the fine pass after the whole film): one of the film's
  // own tracks was read with times only, so its words are read now (that track only), the same
  // lines in the same order, or no copy (before 1.4.2 section 21 a copy of an own track had no words)
  const bool sure = o.verdict == subsync::Verdict::Apply || o.verdict == subsync::Verdict::Right;
  const bool may_copy = (o.verdict == subsync::Verdict::Apply && o.has_cuts()) || (sure && !o.speech.empty());
  subsync::Subtitle words = sub;
  bool have_words = !own;
  if (own && may_copy && own_track >= 0 && own_track < (int)tracks.size() && !option(options, "shift", "").size() &&
      std::atoi(option(options, "shuffle", "0").c_str()) == 0 && jitter == 0) {
    std::vector<subref::Track> again;
    const int number = tracks[(size_t)own_track].number;
    if (subref::read_tracks(film, again, nullptr, true, number))
      for (auto& t : again) {
        if (t.number != number) continue;
        subsync::Subtitle w = subref::as_subtitle(t);
        bool same = w.cues.size() == sub.cues.size();
        for (size_t i = 0; same && i < w.cues.size(); ++i)
          same = std::fabs(w.cues[i].start - sub.cues[i].start) < 0.002 && std::fabs(w.cues[i].end - sub.cues[i].end) < 0.002;
        if (same) { words = std::move(w); have_words = true; }
      }
  }
  const subsync::Fine fine = subsync::fine_pass(words, o);

  std::string text = subsync::encode(o);
  const std::string copy = option(options, "copy");
  if (!copy.empty() && have_words && ((o.verdict == subsync::Verdict::Apply && o.has_cuts()) || o.has_fine())) {
    const std::string ext = words.format == subsync::SubFormat::Ass ? ".ass" : words.format == subsync::SubFormat::Vtt ? ".vtt" : ".srt";
    std::string body;
    if (fine.lines.size() == words.cues.size()) {
      std::vector<double> a, b;
      for (auto& l : fine.lines) { a.push_back(l.start); b.push_back(l.end); }
      body = subsync::retimed_copy(words, a, b);
    } else {
      body = subsync::corrected_copy(words, o.fit.ratio, o.cuts);
    }
    if (write_file(widen(copy + ext), body)) text += "copy=" + copy + ext + "\n";
  }
  // how it went (for measuring; the app reads only the answer above)
  FILETIME c{}, e{}, k{}, u{};
  double cpu = 0;
  if (GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) {
    auto t = [](FILETIME f) { return (((uint64_t)f.dwHighDateTime << 32) | f.dwLowDateTime) / 1e7; };
    cpu = t(k) + t(u);
  }
  PROCESS_MEMORY_COUNTERS pm{};
  pm.cb = sizeof pm;
  const double peak = GetProcessMemoryInfo(GetCurrentProcess(), &pm, sizeof pm) ? pm.PeakWorkingSetSize / 1048576.0 : 0;
  char b[512];
  std::snprintf(b, sizeof b,
                "lines=%zu\nspeech_lines=%zu\ntracks=%zu\nt_tracks=%.3f\ntracks_read_mb=%.2f\ntracks_from_index=%d\n"
                "engine_start=%.3f\nloads=%d\nt_total=%.3f\ncpu=%.3f\npeak_mb=%.1f\n",
                sub.cues.size(), subsync::speech_cues(sub), tracks.size(), t_tracks, st.bytes_read / 1048576.0,
                st.from_index ? 1 : 0, engine.engine_start, engine.loads, since(t0), cpu, peak);
  text += b;
  // (measuring only: sub-out=) the subtitle as it was read, with its words, at its own times
  if (const std::string so = option(options, "sub-out"); !so.empty() && jitter == 0) {
    std::vector<double> a, b;
    for (auto& c : words.cues) { a.push_back(c.start); b.push_back(c.end); }
    write_file(widen(so), subsync::retimed_copy(words, a, b));
  }
  if (jitter > 0 && fine.lines.size() == sub.cues.size()) {
    // (the subtitle given is right as it is, at film time; the messed one where the whole subtitle
    // was put before the fine pass: a delay found for it counts in "before")
    const subsync::Subtitle messed = o.verdict == subsync::Verdict::Right
                                         ? sub
                                         : subsync::at_film_times(sub, o.fit.ratio, o.has_cuts() ? o.cuts : subsync::Cuts{}, o.fit.delay);
    const subsync::FineScore sc = subsync::fine_score(right, messed, fine);
    std::snprintf(b, sizeof b,
                  "fine_lines=%zu\nfine_better=%zu\nfine_same=%zu\nfine_worse=%zu\nfine_worse_visible=%zu\n"
                  "fine_err_before=%.3f\nfine_err_after=%.3f\nfine_worst=%.3f\nfine_cut_before=%zu\nfine_cut_after=%zu\n",
                  sc.lines, sc.better, sc.same, sc.worse, sc.worse_visible, sc.before, sc.after, sc.worst, sc.cut_before, sc.cut_after);
    text += b;
  }
  if (const std::string lines = option(options, "fine-lines"); !lines.empty() && fine.lines.size() == words.cues.size()) {
    // (measuring: every line that moved or grew, with its words, to look at by ear)
    std::string l = "line\tstart\tend\tnew_start\tnew_end\ttext\n";
    const subsync::Subtitle at = o.verdict == subsync::Verdict::Right ? words : subsync::at_film_times(words, o.fit.ratio, o.has_cuts() ? o.cuts : subsync::Cuts{}, o.fit.delay);
    for (size_t i = 0; i < fine.lines.size(); ++i) {
      if (!fine.lines[i].moved && !fine.lines[i].grew) continue;
      std::string t = words.cues[i].text;
      for (char& ch : t) if (ch == '\n' || ch == '\r' || ch == '\t') ch = ' ';
      char row[160];
      std::snprintf(row, sizeof row, "%zu\t%.2f\t%.2f\t%.2f\t%.2f\t", i + 1, at.cues[i].start, at.cues[i].end, fine.lines[i].start, fine.lines[i].end);
      l += row + t + "\n";
    }
    write_file(widen(lines), l);
  }
  if (o.ref_track >= 0 && o.ref_track < (int)tracks.size()) {
    const auto& t = tracks[(size_t)o.ref_track];
    text += "ref_codec=" + t.codec + "\nref_language=" + t.language + "\n";
  }
  if (!write_file(out_w, text)) return 5;
  return o.verdict == subsync::Verdict::Failed ? 2 : 0;
}

subsync::Place film_place(const std::string& path) {
  using subsync::Place;
  if (path.find("://") != std::string::npos) return Place::Network;
  const std::wstring w = widen(path);
  if (w.size() < 3 || w[1] != L':' || (w[2] != L'\\' && w[2] != L'/')) return Place::Network;  // (\\server\share...)
  const wchar_t root[4] = {w[0], L':', L'\\', 0};
  const UINT drive = GetDriveTypeW(root);
  if (drive == DRIVE_REMOVABLE || drive == DRIVE_CDROM) return Place::External;
  if (drive != DRIVE_FIXED) return Place::Network;
  if (on_external_drive(path)) return Place::External;
  const DWORD a = GetFileAttributesW(w.c_str());
  if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY)) return Place::Network;  // (not there now)
  return cloud_only_attributes(a) ? Place::CloudOnly : Place::ThisPc;
}

// ── the app's side ───────────────────────────────────────────────────
SubSyncer::~SubSyncer() { stop(); }

void SubSyncer::init(const std::wstring& folder, HWND hwnd, UINT msg, const DeviceTier& device) {
  std::lock_guard<std::mutex> lock(mu_);
  folder_ = folder;
  hwnd_ = hwnd;
  msg_ = msg;
  device_ = device;
}

void SubSyncer::request(const Job& job) {
  std::lock_guard<std::mutex> lock(mu_);
  if (quit_ || folder_.empty()) return;
  next_ = std::make_unique<Job>(job);
  if (!worker_.joinable()) {
    try { worker_ = std::thread([this] { run(); }); } catch (...) { next_.reset(); return; }
  }
  cv_.notify_one();
}

void SubSyncer::cancel() {
  std::lock_guard<std::mutex> lock(mu_);
  next_.reset();
  cancelled_ = true;
  if (helper_) TerminateProcess(helper_, 1);
}

void SubSyncer::stop() {
  {
    std::lock_guard<std::mutex> lock(mu_);
    quit_ = true;
    next_.reset();
    if (helper_) TerminateProcess(helper_, 1);
  }
  cv_.notify_one();
  if (worker_.joinable()) worker_.join();
}

bool SubSyncer::run_helper(const Job& job, Answer& a) {
  wchar_t exe[32768]{};
  const DWORD len = GetModuleFileNameW(nullptr, exe, 32768);
  if (!len || len >= 32768) return false;
  const std::wstring result = folder_ + L"\\sub-sync" + process_file_suffix() + L".tmp";
  // (1.5, 8/12) a name never used before (subsync::copy_stem: the session's number alone repeated
  // from one start to the next, and a film opened with another one's lines)
  FILETIME ft{};
  GetSystemTimePreciseAsFileTime(&ft);
  const uint64_t moment = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
  const std::wstring copy = folder_ + L"\\" + widen(subsync::copy_stem(moment, GetCurrentProcessId(), job.id));
  DeleteFileW(result.c_str());
  wchar_t dur[64];
  std::swprintf(dur, 64, L"%.3f", job.film_seconds);
  std::wstring cmd = L"\"" + std::wstring(exe) + L"\" --sub-sync \"" + result + L"\" \"" + widen(job.film) + L"\" \"" +
                     widen(job.sub) + L"\" mode=" + (job.whole ? L"whole" : L"quick") + L" dur=" + dur +
                     L" tracks=" + (job.use_tracks ? L"auto" : L"off") + L" \"copy=" + copy + L"\"";
  STARTUPINFOW si{sizeof si};
  si.dwFlags = STARTF_FORCEOFFFEEDBACK;  // no spinning "working in background" pointer
  PROCESS_INFORMATION pi{};
  HANDLE jobh = helper_job::create();  // (ends with Cue; one process, no clipboard: helper_job.h)
  if (!CreateProcessW(exe, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED | IDLE_PRIORITY_CLASS,
                      nullptr, nullptr, &si, &pi)) {
    if (jobh) CloseHandle(jobh);
    return false;
  }
  if (jobh) AssignProcessToJobObject(jobh, pi.hProcess);
  {
    std::lock_guard<std::mutex> lock(mu_);
    helper_ = pi.hProcess;
    if (quit_ || cancelled_) TerminateProcess(pi.hProcess, 1);
  }
  ResumeThread(pi.hThread);
  CloseHandle(pi.hThread);
  // watched by its progress (what it reads and writes), not by a clock: a slow disk takes the
  // time it needs, a hang is ended after kStall (sub_sync_cache.h)
  subsync::Watch watch;
  const auto t0 = Clock::now();
  for (;;) {
    if (WaitForSingleObject(pi.hProcess, 2000) != WAIT_TIMEOUT) break;
    IO_COUNTERS io{};
    const uint64_t moved = GetProcessIoCounters(pi.hProcess, &io) ? io.ReadTransferCount + io.WriteTransferCount + io.OtherTransferCount : 0;
    if (subsync::watch_ends(watch, since(t0), moved, job.whole)) {
      a.why = since(t0) > (job.whole ? subsync::kLongest : subsync::kLongestStretches) ? "the helper took too long" : "the helper stalled";
      TerminateProcess(pi.hProcess, 1);
      WaitForSingleObject(pi.hProcess, 5000);
      break;
    }
  }
  DWORD code = 1;
  if (!GetExitCodeProcess(pi.hProcess, &code) || code == STILL_ACTIVE) { TerminateProcess(pi.hProcess, 1); code = 1; }
  {
    std::lock_guard<std::mutex> lock(mu_);
    helper_ = nullptr;
  }
  CloseHandle(pi.hProcess);
  if (jobh) CloseHandle(jobh);
  const std::string text = code == 0 || code == 2 ? read_file(result) : std::string();
  DeleteFileW(result.c_str());
  a.code = (int)code;
  if (!subsync::decode(text, a.outcome)) return false;
  const size_t at = text.find("\ncopy=");
  if (at != std::string::npos) {
    const size_t end = text.find('\n', at + 6);
    a.copy = widen(text.substr(at + 6, end == std::string::npos ? std::string::npos : end - at - 6));
  }
  return true;
}

// (1.5, stability) started as Cue's other short workers are (core/detached_thread.h: never through
// std::thread's detach, the MinGW thread library's rare crash at a worker's start), and nothing
// of it can end Cue: a worker Windows will not make, or one that fails, only leaves the copies
// for the next start
void SubSyncer::tidy(std::vector<std::string> keep) {
  const std::wstring folder = folder_;
  try {
  start_detached([folder, keep = std::move(keep)]() noexcept {
    try {
    SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
    std::vector<subsync::FoundCopy> found;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(std::filesystem::path(folder), ec), end; !ec && it != end; it.increment(ec)) {
      const std::wstring name = it->path().filename().wstring();
      if (name.rfind(L"sub-sync-copy-", 0) != 0 || !it->is_regular_file(ec)) continue;
      subsync::FoundCopy f;
      f.path = narrow(it->path().wstring());
      f.size = it->file_size(ec);
      const auto w = it->last_write_time(ec);
      f.written = (int64_t)std::chrono::duration_cast<std::chrono::seconds>(w.time_since_epoch()).count();
      found.push_back(f);
    }
    for (const std::string& p : subsync::copies_to_delete(found, keep)) DeleteFileW(widen(p).c_str());
    // (1.5, 8/12) and what a helper ended in the middle left (a film or Cue closed while it listened:
    // its samples, ~200 kB), only while no helper works, of this Cue or another (sub_sync_scratch.h)
    subsync_scratch::clear_leftovers(folder);
    } catch (...) {
    }
  });
  } catch (...) {
  }
}

void SubSyncer::run() {
  // waiting on the helper and reading its answer: after everything else too
  SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
  for (;;) {
    std::unique_ptr<Job> job;
    {
      std::unique_lock<std::mutex> lock(mu_);
      cv_.wait(lock, [&] { return quit_ || next_; });
      if (quit_) return;
      job = std::move(next_);
      cancelled_ = false;
    }
    auto* a = new Answer;
    a->id = job->id;
    // where the film is (asked here, not on the window's thread) and the battery
    SYSTEM_POWER_STATUS ps{};
    const bool power = GetSystemPowerStatus(&ps);
    const bool on_battery = power && ps.ACLineStatus == 0;
    const bool saving = on_battery && ((ps.SystemStatusFlag & 1) || (ps.BatteryLifePercent != 255 && ps.BatteryLifePercent < 20));
    const subsync::Place place = film_place(job->film);
    const subsync::Allowance may = subsync::allowance(device_, place, saving, job->asked, on_battery);
    if (job->whole ? may.whole : may.stretches) {
      a->ran = run_helper(*job, *a);
      if (!a->ran) {
        a->failed = true;
        if (!*a->why) a->why = "the helper failed";
      }
    } else {
      a->why = saving                              ? "saving battery"
             : job->whole && on_battery && device_.sub_sync() ? "the whole film: on battery (it waits for the charger)"
             : !device_.sub_sync()                 ? "this PC is too weak for it"
             : place == subsync::Place::Network    ? "the film is on the network (or not found)"
             : place == subsync::Place::CloudOnly  ? "the whole film: it is in the cloud (not on this PC)"
                                                   : "the whole film: it is on a removable or external drive";
    }
    HWND hwnd;
    UINT msg;
    bool drop;
    {
      std::lock_guard<std::mutex> lock(mu_);
      hwnd = quit_ ? nullptr : hwnd_;
      msg = msg_;
      drop = cancelled_;
    }
    if (drop || !hwnd || !PostMessageW(hwnd, msg, 0, (LPARAM)a)) delete a;
  }
}
