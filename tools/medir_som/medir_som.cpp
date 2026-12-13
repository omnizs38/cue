// cue-som.exe: the volume normalizer candidates measured on the author's own films, through the
// same engine (libmpv-2.dll beside it) and the same FFmpeg filters Cue would use. Nothing of Cue's
// own code: a measuring tool, outside the app (1.5 study, "normalizador de volume").
//
//   cue-som.exe RESULT.txt CLIPS_DIR FILM [FILM ...]
//
// For each film:
//   1. the whole sound once, as the subtitle sync hears it (8 kHz mono): where people talk (libfvad,
//      the sync's own detector) and where something bursts out far above the talk with talk right
//      after (the "bang, then a whisper" a viewer reaches for the volume over);
//   2. each candidate on the three worst of those moments (60 s each) and one calm minute, at
//      48 kHz stereo float: the talk's level, the bang over the talk, the talk dipping after (and
//      before) the bang, the room lifted in pauses, the gain's fastest step (pops), the peak, the
//      processor time it cost;
//   3. six jumps across the film with each candidate (audio only, real time): how long the sound
//      takes to come back (a filter that looks ahead must be filled again after every jump);
//   4. 24 s around the worst moment, one WAV per candidate, to listen to in Cue.
#ifdef _WIN32
#include <windows.h>
#else  // (the same tool on Linux's libmpv, only to check its sums: the author runs it on Windows)
#include <dlfcn.h>
#include <sys/resource.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <numeric>
#include <string>
#include <vector>

extern "C" {
#include "fvad.h"
}

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

// ── the engine, loaded at run time (the few calls this tool needs) ──
extern "C" {
typedef struct mpv_handle mpv_handle;
typedef struct mpv_event { int event_id; int error; uint64_t reply_userdata; void* data; } mpv_event;
typedef struct mpv_event_end_file { int reason; int error; } mpv_event_end_file;
}
enum { EV_END_FILE = 7, EV_FILE_LOADED = 8, EV_PLAYBACK_RESTART = 21, FMT_DOUBLE = 5, FMT_STRING = 1, END_ERROR = 4 };
static struct {
  mpv_handle* (*create)();
  int (*initialize)(mpv_handle*);
  void (*terminate_destroy)(mpv_handle*);
  int (*set_option_string)(mpv_handle*, const char*, const char*);
  int (*set_property_string)(mpv_handle*, const char*, const char*);
  int (*get_property)(mpv_handle*, const char*, int, void*);
  char* (*get_property_string)(mpv_handle*, const char*);
  void (*free)(void*);
  int (*command)(mpv_handle*, const char**);
  mpv_event* (*wait_event)(mpv_handle*, double);
} E;

#ifdef _WIN32
using Arg = wchar_t;
static bool load_engine() {
  wchar_t me[MAX_PATH];
  GetModuleFileNameW(nullptr, me, MAX_PATH);
  fs::path dll = fs::path(me).parent_path() / L"libmpv-2.dll";
  HMODULE m = LoadLibraryExW(dll.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
  if (!m) return false;
  auto s = [&](auto& f, const char* n) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(reinterpret_cast<void*>(GetProcAddress(m, n))); return f != nullptr; };
  return s(E.create, "mpv_create") && s(E.initialize, "mpv_initialize") && s(E.terminate_destroy, "mpv_terminate_destroy") &&
         s(E.set_option_string, "mpv_set_option_string") && s(E.set_property_string, "mpv_set_property_string") &&
         s(E.get_property, "mpv_get_property") && s(E.get_property_string, "mpv_get_property_string") && s(E.free, "mpv_free") &&
         s(E.command, "mpv_command") && s(E.wait_event, "mpv_wait_event");
}

#else
using Arg = char;
static bool load_engine() {
  void* m = dlopen("libmpv.so.2", RTLD_NOW);
  if (!m) return false;
  auto s = [&](auto& f, const char* n) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(dlsym(m, n)); return f != nullptr; };
  return s(E.create, "mpv_create") && s(E.initialize, "mpv_initialize") && s(E.terminate_destroy, "mpv_terminate_destroy") &&
         s(E.set_option_string, "mpv_set_option_string") && s(E.set_property_string, "mpv_set_property_string") &&
         s(E.get_property, "mpv_get_property") && s(E.get_property_string, "mpv_get_property_string") && s(E.free, "mpv_free") &&
         s(E.command, "mpv_command") && s(E.wait_event, "mpv_wait_event");
}
static void Sleep(unsigned ms) { usleep(ms * 1000); }
#endif

[[maybe_unused]] static std::string utf8(const std::string& s) { return s; }
#ifdef _WIN32
static std::string utf8(const std::wstring& w) {
  if (w.empty()) return {};
  int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
  std::string s(n, '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
  return s;
}

#endif

static double cpu_seconds() {
#ifndef _WIN32
  rusage u{};
  getrusage(RUSAGE_SELF, &u);
  return u.ru_utime.tv_sec + u.ru_utime.tv_usec / 1e6 + u.ru_stime.tv_sec + u.ru_stime.tv_usec / 1e6;
#else
  FILETIME c, x, k, u;
  GetProcessTimes(GetCurrentProcess(), &c, &x, &k, &u);
  auto t = [](FILETIME f) { return ((uint64_t)f.dwHighDateTime << 32 | f.dwLowDateTime) / 1e7; };
  return t(k) + t(u);
#endif
}

static double since(Clock::time_point t0) { return std::chrono::duration<double>(Clock::now() - t0).count(); }

struct Engine {
  mpv_handle* h = nullptr;
  explicit Engine(const std::vector<std::pair<const char*, std::string>>& opts) {
    h = E.create();
    if (!h) return;
    for (auto& [k, v] : std::vector<std::pair<const char*, std::string>>{
             {"config", "no"}, {"terminal", "no"}, {"msg-level", "all=no"}, {"idle", "yes"}, {"vid", "no"},
             {"sid", "no"}, {"sub-auto", "no"}, {"audio-file-auto", "no"}, {"cover-art-auto", "no"},
             {"load-scripts", "no"}, {"ytdl", "no"}, {"input-default-bindings", "no"}, {"replaygain", "no"},
             {"hr-seek", "yes"}, {"gapless-audio", "no"}})
      E.set_option_string(h, k, v.c_str());
    for (auto& [k, v] : opts) E.set_option_string(h, k, v.c_str());
    if (E.initialize(h) < 0) { E.terminate_destroy(h); h = nullptr; }
  }
  ~Engine() { if (h) E.terminate_destroy(h); }
  bool cmd(std::initializer_list<const char*> a) {
    std::vector<const char*> v(a);
    v.push_back(nullptr);
    return E.command(h, v.data()) >= 0;
  }
  // waits for an event (or until `secs`); returns its id, or -1 on time out
  int wait_for(std::initializer_list<int> ids, double secs, int* end_reason = nullptr) {
    auto t0 = Clock::now();
    while (since(t0) < secs) {
      mpv_event* e = E.wait_event(h, 0.5);
      if (!e || e->event_id == 0) continue;
      if (e->event_id == EV_END_FILE && end_reason) *end_reason = e->data ? ((mpv_event_end_file*)e->data)->reason : 0;
      for (int id : ids) if (e->event_id == id) return id;
    }
    return -1;
  }
  std::string str(const char* k) {
    char* s = E.get_property_string(h, k);
    std::string r = s ? s : "";
    if (s) E.free(s);
    return r;
  }
};

// ── the candidates (the same chains as medir-som/medir.py) ──
struct Candidate { const char* name; const char* file; std::string chain; };

static std::vector<Candidate> candidates(const std::string& layout, int channels) {
  // the engine's own downmix, as Cue's sound gets it (not normalized: audio-normalize-downmix=no);
  // a stereo film passes as it is
  const std::string down = "aresample=out_chlayout=stereo:rematrix_maxval=1000";
  std::string front;  // the voice forward: the centre at full, the sides at half (5.1 and 7.1 only)
  if (layout == "5.1") front = "pan=stereo|FL=0.5*FL+1.0*FC+0.35*BL+0.2*LFE|FR=0.5*FR+1.0*FC+0.35*BR+0.2*LFE";
  else if (layout == "5.1(side)") front = "pan=stereo|FL=0.5*FL+1.0*FC+0.35*SL+0.2*LFE|FR=0.5*FR+1.0*FC+0.35*SR+0.2*LFE";
  else if (layout == "7.1") front = "pan=stereo|FL=0.5*FL+1.0*FC+0.3*BL+0.3*SL+0.2*LFE|FR=0.5*FR+1.0*FC+0.3*BR+0.3*SR+0.2*LFE";
  const std::string night = "acompressor=threshold=-30dB:ratio=4:attack=10:release=250:makeup=6dB,alimiter=limit=-1dB:attack=5:release=60:level=0";
  const std::string soft = "acompressor=threshold=-24dB:ratio=3:attack=20:release=400:makeup=4dB,alimiter=limit=-1dB:attack=5:release=60:level=0";
  std::vector<Candidate> c = {
      {"original", "1-original", down},
      {"dynaudnorm padrao", "2-dynaudnorm-padrao", down + ",dynaudnorm"},
      {"dynaudnorm curto", "3-dynaudnorm-curto", down + ",dynaudnorm=f=100:g=7:p=0.9:m=6"},
      {"speechnorm moderado", "4-speechnorm-moderado", down + ",speechnorm=e=6.25:r=0.00001:l=1"},
      {"speechnorm volta rapida", "5-speechnorm-volta-rapida", down + ",speechnorm=e=6.25:r=0.0005:l=1"},
      {"noturno suave", "6-noturno-suave", down + "," + soft},
      {"noturno", "7-noturno", down + "," + night},
      {"loudnorm", "9-loudnorm", down + ",loudnorm=I=-20:LRA=7:TP=-2,aresample=48000"},
  };
  if (channels > 2 && !front.empty())
    c.insert(c.begin() + 7, Candidate{"voz na frente + noturno suave", "8-voz-na-frente-noturno-suave", front + "," + soft});
  return c;
}

// ── sound files the engine writes (ao=pcm) ──
static std::vector<float> read_floats(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  std::vector<char> b((std::istreambuf_iterator<char>(f)), {});
  std::vector<float> v(b.size() / 4);
  if (!v.empty()) std::memcpy(v.data(), b.data(), v.size() * 4);
  return v;
}
static std::vector<int16_t> read_s16(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  std::vector<char> b((std::istreambuf_iterator<char>(f)), {});
  std::vector<int16_t> v(b.size() / 2);
  if (!v.empty()) std::memcpy(v.data(), b.data(), v.size() * 2);
  return v;
}

struct Render { bool ok = false; double cpu = 0, wall = 0; };

// the film from `start` for `secs` through `af`, written to `out` (format, rate, channels)
static Render render(const std::string& film, double start, double secs, const std::string& af, const fs::path& out,
                     const char* format, int rate, const char* channels, bool wav_header) {
  Render r;
  std::error_code ec;
  fs::remove(out, ec);
  char a[32], b[32], rs[16];
  std::snprintf(a, sizeof a, "%.3f", std::max(0.0, start));
  std::snprintf(b, sizeof b, "%.3f", std::max(0.0, start) + secs);
  std::snprintf(rs, sizeof rs, "%d", rate);
  Engine e({{"ao", "pcm"}, {"ao-pcm-file", utf8(out.native())}, {"ao-pcm-waveheader", wav_header ? "yes" : "no"},
            {"audio-format", format}, {"audio-samplerate", rs}, {"audio-channels", channels}, {"untimed", "yes"},
            {"volume", "100"}, {"volume-max", "100"}, {"cache", "no"}, {"demuxer-readahead-secs", "1"},
            {"start", a}, {"end", secs > 0 ? b : "none"}, {"af", af.empty() ? "" : "lavfi=[" + af + "]"}});
  if (!e.h) return r;
  const double c0 = cpu_seconds();
  auto t0 = Clock::now();
  if (!e.cmd({"loadfile", film.c_str()})) return r;
  int reason = -1;
  int id = e.wait_for({EV_END_FILE}, 60.0 * 60 * 3, &reason);
  r.wall = since(t0);
  r.cpu = cpu_seconds() - c0;
  r.ok = id == EV_END_FILE && reason != END_ERROR && fs::exists(out, ec);
  return r;
}

// ── loudness (BS.1770 K weighting at 48 kHz, momentary 400 ms every 100 ms) ──
static std::vector<double> momentary(const std::vector<float>& st) {
  const double b1[] = {1.53512485958697, -2.69169618940638, 1.19839281085285}, a1[] = {1, -1.69065929318241, 0.73248077421585};
  const double b2[] = {1.0, -2.0, 1.0}, a2[] = {1, -1.99004745483398, 0.99007225036621};
  const size_t n = st.size() / 2;
  std::vector<double> p(n);
  for (int ch = 0; ch < 2; ++ch) {
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0, u1 = 0, u2 = 0, z1 = 0, z2 = 0;
    for (size_t i = 0; i < n; ++i) {
      double x = st[i * 2 + ch];
      double y = b1[0] * x + b1[1] * x1 + b1[2] * x2 - a1[1] * y1 - a1[2] * y2;
      x2 = x1; x1 = x; y2 = y1; y1 = y;
      double z = b2[0] * y + b2[1] * u1 + b2[2] * u2 - a2[1] * z1 - a2[2] * z2;
      u2 = u1; u1 = y; z2 = z1; z1 = z;
      p[i] += z * z;
    }
  }
  std::vector<double> c(n + 1, 0);
  for (size_t i = 0; i < n; ++i) c[i + 1] = c[i] + p[i];
  std::vector<double> m;
  const size_t w = 19200, h = 4800;
  for (size_t i = 0; i + w <= n; i += h) m.push_back(-0.691 + 10 * std::log10((c[i + w] - c[i]) / w + 1e-20));
  return m;  // m[k] covers [k*0.1, k*0.1+0.4) s: its middle is k*0.1+0.2
}

// the gain every 10 ms (output over input, where the input is not silent), for the pops
static std::vector<double> gain10(const std::vector<float>& out, const std::vector<float>& in) {
  const size_t n = std::min(out.size(), in.size()) / 2, h = 480;
  std::vector<double> g;
  for (size_t i = 0; i + h <= n; i += h) {
    double so = 0, si = 0;
    for (size_t j = i; j < i + h; ++j) {
      so += out[j * 2] * out[j * 2] + out[j * 2 + 1] * out[j * 2 + 1];
      si += in[j * 2] * in[j * 2] + in[j * 2 + 1] * in[j * 2 + 1];
    }
    si /= h * 2; so /= h * 2;
    g.push_back(si > 1e-5 ? 10 * std::log10((so + 1e-20) / si) : NAN);  // (input over -50 dBFS)
  }
  return g;
}

static double median(std::vector<double> v) {
  v.erase(std::remove_if(v.begin(), v.end(), [](double x) { return std::isnan(x); }), v.end());
  if (v.empty()) return NAN;
  std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
  return v[v.size() / 2];
}

// ── the film as the sync hears it: talk and bangs ──
struct Hearing {
  double dur = 0;
  std::vector<double> level;   // dB every 100 ms (8 kHz mono)
  std::vector<double> speech;  // fraction of each 100 ms with speech
  double talk = NAN;           // the talk's median level
};

static Hearing hear(const std::string& film, const fs::path& tmp, double* secs) {
  Hearing h;
  auto t0 = Clock::now();
  Render r = render(film, 0, 0, "", tmp, "s16", 8000, "mono", false);
  *secs = since(t0);
  if (!r.ok) return h;
  std::vector<int16_t> s = read_s16(tmp);
  std::error_code ec;
  fs::remove(tmp, ec);
  Fvad* v = fvad_new();
  fvad_set_sample_rate(v, 8000);
  fvad_set_mode(v, 2);
  const size_t frame = 80, block = 800;
  for (size_t i = 0; i + block <= s.size(); i += block) {
    double e = 0;
    int sp = 0;
    for (size_t j = i; j < i + block; ++j) e += (double)s[j] * s[j];
    for (size_t j = i; j < i + block; j += frame) sp += fvad_process(v, s.data() + j, frame) == 1;
    h.level.push_back(10 * std::log10(e / block / (32768.0 * 32768.0) + 1e-12));
    h.speech.push_back(sp / 10.0);
  }
  fvad_free(v);
  h.dur = s.size() / 8000.0;
  std::vector<double> t;
  for (size_t k = 0; k < h.level.size(); ++k) if (h.speech[k] >= 0.7) t.push_back(h.level[k]);
  h.talk = median(t);
  return h;
}

struct Moment { double at = 0, end = 0, over = 0; };

// the bangs: far above the talk (the detector takes many bangs for talk too, so only the level
// counts), with talk at its usual level within 6 s after; the worst three, 90 s apart
static std::vector<Moment> bangs(const Hearing& h) {
  std::vector<Moment> all;
  const size_t n = h.level.size();
  for (size_t k = 0; k < n;) {
    if (h.level[k] < h.talk + 12) { ++k; continue; }
    size_t e = k;
    double peak = h.level[k];
    while (e + 1 < n && h.level[e + 1] >= h.talk + 6) peak = std::max(peak, h.level[++e]);
    int talk_after = 0;
    for (size_t j = e + 5; j < std::min(n, e + 60); ++j) talk_after += h.speech[j] >= 0.7 && std::fabs(h.level[j] - h.talk) < 8;
    const double at = k * 0.1, end = (e + 1) * 0.1;
    if (talk_after >= 5 && at > 25 && at + 45 < h.dur) all.push_back({at, end, peak - h.talk});
    k = e + 1;
  }
  std::sort(all.begin(), all.end(), [](const Moment& a, const Moment& b) { return a.over > b.over; });
  std::vector<Moment> pick;
  for (auto& m : all) {
    bool apart = true;
    for (auto& p : pick) apart = apart && std::fabs(p.at - m.at) > 90;
    if (apart) pick.push_back(m);
    if (pick.size() == 3) break;
  }
  return pick;
}

// the calm minute: the most talk, no bang
static double calm_minute(const Hearing& h, const std::vector<Moment>& avoid) {
  double best = -1, at = 30;
  for (size_t k = 0; k + 600 < h.level.size(); k += 50) {
    const double t = k * 0.1;
    bool close_by = false;
    for (auto& m : avoid) close_by = close_by || (t < m.end + 30 && t + 60 > m.at - 30);
    if (close_by) continue;
    double sp = 0, loud = -200;
    for (size_t j = k; j < k + 600; ++j) { sp += h.speech[j]; loud = std::max(loud, h.level[j]); }
    if (loud > h.talk + 10) continue;
    if (sp > best) { best = sp; at = t; }
  }
  return at;
}

struct Scores {
  double after_jump = NAN, talk = NAN, bang_over = NAN, dip_after = NAN, dip_before = NAN, back_after = NAN, pause_lift = NAN,
         talk_spread = NAN, pop = NAN, peak = NAN, cpu_ms_min = NAN;
};

static double speech_at(const Hearing& h, double t) {
  size_t k = (size_t)std::max(0.0, t * 10);
  return k < h.speech.size() ? h.speech[k] : 0;
}

// one stretch of a candidate against the original's same stretch
static void score(const std::vector<float>& out, const std::vector<float>& in, const Hearing& h, double start,
                  const Moment* bang, Scores& s) {
  const auto mo = momentary(out), mi = momentary(in);
  const size_t n = std::min(mo.size(), mi.size());
  std::vector<double> talk, gain_talk, gain_calm, lifts;
  double loud = -200;
  for (size_t k = 0; k < n; ++k) {
    const double t = start + k * 0.1 + 0.2;
    const bool sp = speech_at(h, t) >= 0.7 && speech_at(h, t - 0.1) >= 0.7 && speech_at(h, t + 0.1) >= 0.7;
    const double g = mi[k] > -60 ? mo[k] - mi[k] : NAN;
    const bool in_bang = bang && t >= bang->at - 0.4 && t <= bang->end + 0.4;
    if (sp && !in_bang) { talk.push_back(mo[k]); gain_talk.push_back(g); }
    if (!sp && speech_at(h, t) < 0.1 && mi[k] < h.talk - 6) lifts.push_back(g);
    if (bang && t >= bang->at && t <= bang->end + 0.4) loud = std::max(loud, mo[k]);
    if (sp && (!bang || t < bang->at - 3)) gain_calm.push_back(g);
  }
  s.talk = median(talk);
  const double g0 = median(gain_calm.empty() ? gain_talk : gain_calm);
  // the first 2 s: the filter just started, as after every jump, a new file or a new track
  {
    std::vector<double> first;
    for (size_t k = 2; k < std::min<size_t>(n, 20); ++k) if (mi[k] > -60) first.push_back(mo[k] - mi[k]);
    double worst = 0;
    for (double g : first) if (std::fabs(g - g0) > std::fabs(worst)) worst = g - g0;
    s.after_jump = first.empty() ? NAN : worst;
  }
  if (bang) {
    s.bang_over = loud - s.talk;
    double after = 0, before = 0;
    bool any_after = false, any_before = false;
    s.back_after = 0;
    for (size_t k = 0; k < n; ++k) {
      const double t = start + k * 0.1 + 0.2;
      const bool sp = speech_at(h, t) >= 0.7;
      const double g = mi[k] > -60 ? mo[k] - mi[k] - g0 : NAN;
      if (std::isnan(g) || !sp) continue;
      if (t > bang->end + 0.3 && t < bang->end + 6) {
        after = any_after ? std::min(after, g) : g;
        any_after = true;
        if (g < -1) s.back_after = t - bang->end;  // the last talk still more than 1 dB down
      }
      if (t > bang->at - 3 && t < bang->at - 0.3) { before = any_before ? std::min(before, g) : g; any_before = true; }
    }
    s.dip_after = any_after ? after : NAN;
    s.dip_before = any_before ? before : NAN;
  } else {
    std::vector<double> d;
    for (double g : gain_talk) if (!std::isnan(g)) d.push_back(std::fabs(g - g0));
    s.talk_spread = median(d);
    s.pause_lift = median(lifts) - g0;
  }
  const auto g = gain10(out, in);
  double pop = 0;
  for (size_t k = 1; k < g.size(); ++k) {
    const double t = start + k * 0.01;
    if (bang && t > bang->at - 0.5 && t < bang->end + 0.5) continue;  // (the bang itself is held down fast, on purpose)
    if (!std::isnan(g[k]) && !std::isnan(g[k - 1])) pop = std::max(pop, std::fabs(g[k] - g[k - 1]));
  }
  s.pop = pop;
  float pk = 0;
  for (float x : out) pk = std::max(pk, std::fabs(x));
  s.peak = 20 * std::log10(pk + 1e-12);
}

// six jumps across the film, audio only, in real time: from the command to the sound back
static double jumps_ms(const std::string& film, const std::string& af, double dur) {
  Engine e({{"ao", "null"}, {"audio-channels", "stereo"}, {"af", af.empty() ? "" : "lavfi=[" + af + "]"}});
  if (!e.h || !e.cmd({"loadfile", film.c_str()})) return NAN;
  if (e.wait_for({EV_PLAYBACK_RESTART}, 30) < 0) return NAN;
  std::vector<double> ms;
  for (double f : {0.12, 0.27, 0.41, 0.56, 0.7, 0.84}) {
    char at[32];
    std::snprintf(at, sizeof at, "%.3f", f * dur);
    auto t0 = Clock::now();
    if (!e.cmd({"seek", at, "absolute+exact"})) continue;
    if (e.wait_for({EV_PLAYBACK_RESTART}, 30) < 0) { ms.push_back(30000); continue; }
    ms.push_back(since(t0) * 1000);
    Sleep(400);
  }
  return median(ms);
}

static std::string num(double v, int prec = 1) {
  if (std::isnan(v)) return "-";
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", prec, v);
  return b;
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
  SetConsoleOutputCP(CP_UTF8);
#else
int main(int argc, char** argv) {
#endif
  if (argc < 4) { std::printf("uso: cue-som.exe RESULTADO.txt PASTA-DOS-TRECHOS FILME [FILME...]\n"); return 2; }
  if (!load_engine()) { std::printf("Falta a libmpv-2.dll ao lado do cue-som.exe.\n"); return 1; }
#ifdef _WIN32
  SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
  FILE* rep = _wfopen(argv[1], L"ab");
  wchar_t tmpd[MAX_PATH];
  GetTempPathW(MAX_PATH, tmpd);
  const fs::path tmp = fs::path(tmpd) / L"cue-som";
#else
  FILE* rep = std::fopen(argv[1], "ab");
  const fs::path tmp = fs::temp_directory_path() / "cue-som";
#endif
  if (!rep) return 1;
  const fs::path clips = argv[2];
  std::error_code ec;
  fs::create_directories(tmp, ec);
  auto say = [&](const std::string& s) { std::printf("%s\n", s.c_str()); std::fprintf(rep, "%s\n", s.c_str()); std::fflush(rep); };

  for (int fi = 3; fi < argc; ++fi) {
    const std::string film = utf8(argv[fi]);
    const auto stem = fs::path(argv[fi]).stem().native();
    say("");
    say("-- " + utf8(stem));
    double hear_s = 0;
    Hearing h = hear(film, tmp / "ouvido.pcm", &hear_s);
    if (h.level.empty()) { say("   nao deu para ouvir o som deste filme"); continue; }
    // what the film's sound is (the downmix matters: a 5.1 has the voice alone in the centre)
    std::string layout, chs;
    {
      Engine e({{"ao", "null"}, {"untimed", "yes"}});
      if (e.h && e.cmd({"loadfile", film.c_str()}) && e.wait_for({EV_PLAYBACK_RESTART}, 30) >= 0) {
        layout = e.str("audio-params/channels");
        chs = e.str("audio-params/channel-count");
      }
    }
    const int channels = chs.empty() ? 2 : std::atoi(chs.c_str());
    say("   " + num(h.dur / 60, 0) + " min, som " + (layout.empty() ? "?" : layout) + ", a fala em " + num(h.talk) +
        " dBFS (ouvir o filme inteiro: " + num(hear_s, 0) + " s)");
    const auto ms = bangs(h);
    for (auto& m : ms)
      say("   estrondo em " + num(m.at / 60, 0) + ":" + (std::fmod(m.at, 60) < 10 ? "0" : "") + num(std::fmod(m.at, 60), 0) +
          ", " + num(m.over) + " dB acima da fala, com fala logo depois");
    if (ms.empty()) say("   nenhum estrondo com fala logo depois (o filme nao tem o problema?)");
    const double calm = calm_minute(h, ms);
    auto cands = candidates(layout, channels);

    // the original of each stretch first (what each candidate is compared with)
    struct Stretch { double start; const Moment* bang; std::vector<float> in; };
    std::vector<Stretch> st;
    for (auto& m : ms) st.push_back({std::max(0.0, m.at - 20), &m, {}});
    st.push_back({calm, nullptr, {}});
    double orig_cpu = 0, orig_secs = 0;
    for (auto& s : st) {
      Render r = render(film, s.start, 60, cands[0].chain, tmp / "orig.f32", "float", 48000, "stereo", false);
      if (r.ok) { s.in = read_floats(tmp / "orig.f32"); orig_cpu += r.cpu; orig_secs += s.in.size() / 2 / 48000.0; }
    }
    say("");
    say("   candidato                          fala  estrondo  cai depois  volta  cai antes  pausa sobe  fala varia   pico  apos pulo  processador  pulo");
    say("                                      LUFS  dB s/fala          dB      s         dB          dB          dB   dBFS         dB       ms/min    ms");
    for (size_t ci = 0; ci < cands.size(); ++ci) {
      const auto& c = cands[ci];
      std::vector<Scores> per;
      double cpu = 0, secs = 0;
      for (auto& s : st) {
        if (s.in.empty()) continue;
        std::vector<float> out = s.in;
        if (ci > 0) {
          Render r = render(film, s.start, 60, c.chain, tmp / "cand.f32", "float", 48000, "stereo", false);
          if (!r.ok) continue;
          out = read_floats(tmp / "cand.f32");
          cpu += r.cpu;
        } else {
          cpu = orig_cpu;
        }
        secs += out.size() / 2 / 48000.0;
        Scores sc;
        // (loudnorm's output can start a few ms later: both are cut to the shorter)
        const size_t n = std::min(out.size(), s.in.size());
        std::vector<float> a(out.begin(), out.begin() + n), b(s.in.begin(), s.in.begin() + n);
        score(a, b, h, s.start, s.bang, sc);
        per.push_back(sc);
      }
      if (per.empty()) { say("   " + std::string(c.name) + ": nao rodou"); continue; }
      Scores w;  // the worst of the bang stretches, the calm minute's own
      auto worst = [&](double Scores::*f, bool low) {
        double v = NAN;
        for (auto& p : per) if (!std::isnan(p.*f)) v = std::isnan(v) ? p.*f : low ? std::min(v, p.*f) : std::max(v, p.*f);
        return v;
      };
      w.talk = per.back().talk;
      {
        double v = 0;
        for (auto& p : per) if (!std::isnan(p.after_jump) && std::fabs(p.after_jump) > std::fabs(v)) v = p.after_jump;
        w.after_jump = v;
      }
      w.bang_over = worst(&Scores::bang_over, false);
      w.dip_after = worst(&Scores::dip_after, true);
      w.back_after = worst(&Scores::back_after, false);
      w.dip_before = worst(&Scores::dip_before, true);
      w.pause_lift = per.back().pause_lift;
      w.talk_spread = per.back().talk_spread;
      w.pop = worst(&Scores::pop, false);
      w.peak = worst(&Scores::peak, false);
      const double cpu_min = secs > 0 ? cpu / secs * 60 * 1000 : NAN;  // (with the decoding: compare with the original's)
      const double jump = jumps_ms(film, c.chain, h.dur);
      char line[400];
      std::snprintf(line, sizeof line, "   %-32s %6s %9s %11s %6s %10s %11s %11s %6s %10s %12s %5s", c.name, num(w.talk).c_str(),
                    num(w.bang_over).c_str(), num(w.dip_after).c_str(), num(w.back_after).c_str(), num(w.dip_before).c_str(),
                    num(w.pause_lift).c_str(), num(w.talk_spread).c_str(), num(w.peak).c_str(),
                    num(w.after_jump).c_str(), num(cpu_min, 0).c_str(), num(jump, 0).c_str());
      say(line);
    }
    // the worst moment, to listen to: 24 s, one WAV per candidate
    if (!ms.empty()) {
      const fs::path dir = clips / stem;
      fs::create_directories(dir, ec);
      for (auto& c : cands)
        render(film, std::max(0.0, ms[0].at - 8), 24, c.chain, dir / (std::string(c.file) + ".wav"),
               "s16", 48000, "stereo", true);
      say("   trechos para ouvir: " + utf8(dir.native()));
    }
    for (auto f : {"orig.f32", "cand.f32"}) fs::remove(tmp / f, ec);
  }
  say("");
  fclose(rep);
  return 0;
}
