// The shader warm-up helper: see shader_warm.h.
#include "shader_warm.h"

#include <windows.h>
#include <dwmapi.h>

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

#include "../core/audio_mode.h"
#include "../core/device_tier.h"
#include "../core/version.h"
#include "blur_shader.h"
#include "mpv.h"
#include "platform.h"
#include "shader_warm_media.h"

namespace {

// at most this long for one step: compiling takes a second or so on a slow PC; a drawing the
// graphics cannot compile at all (the engine logs it) is left behind after this
constexpr double kMostStep = 8;

uint64_t fnv1a(const char* s) {
  uint64_t h = 1469598103934665603ull;
  for (; *s; ++s) { h ^= (unsigned char)*s; h *= 1099511628211ull; }
  return h;
}

std::wstring widen_utf8(const std::string& s) {
  if (s.empty()) return {};
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  std::wstring w((size_t)n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
  return w;
}
std::string narrow_utf8(const std::wstring& w) {
  if (w.empty()) return {};
  int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
  std::string s((size_t)n, '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
  return s;
}

bool write_bytes(const std::wstring& path, const unsigned char* data, size_t n) {
  std::ofstream f(path.c_str(), std::ios::binary);
  return f.write((const char*)data, (std::streamsize)n).good();
}

GpuTier tier_from(const std::string& s) {
  if (s == "software") return GpuTier::Software;
  if (s == "integrated") return GpuTier::Light;
  return GpuTier::Full;
}

LRESULT CALLBACK warm_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
  return DefWindowProcW(h, m, w, l);
}

// The engine and the steps
struct Warm {
  Mpv m;
  bool gone = false;  // the engine ended
  std::vector<uint32_t> overlay;

  void pump() {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    for (int i = 0; i < 200; ++i) {
      mpv_event* e = m.wait();
      if (!e || e->event_id == MPV_EVENT_NONE) break;
      if (e->event_id == MPV_EVENT_SHUTDOWN) gone = true;
    }
  }
  // Holds until `done` says the engine drew what this step needs (at least `least` seconds, at most
  // `most`: a slow PC compiles for as long as it takes, a step it cannot draw is left behind).
  bool hold(double least, double most, const std::function<bool()>& done) {
    // its own clock, in steps of at most 50 ms: Cue holds the helper still (suspended) while it
    // plays, and those seconds are not the step's
    double t = 0;
    ULONGLONG last = GetTickCount64();
    for (;;) {
      pump();
      if (gone) return false;
      const ULONGLONG n = GetTickCount64();
      t += std::min(0.05, (n - last) / 1000.0);
      last = n;
      if (t >= least && (!done || done())) return true;
      if (t >= most) return false;
      Sleep(15);
    }
  }
  // the passes of the last picture the engine drew (their descriptions are the shader's //!DESC)
  bool drew(const char* desc) {
    const std::string p = m.get_string("vo-passes");
    return p.find(desc) != std::string::npos;
  }
  bool showing() { return m.get_double("estimated-frame-number", -1) >= 2 || m.get_string("vo-passes").size() > 8; }
  void opts(const std::string& o) { m.cmd({"set", "glsl-shader-opts", o}); }
  // A moment of playing (the frame mixing's shaders), then paused: from here the engine draws one
  // picture for each change (a drawing turned on, a size) instead of 60 a second, so the helper
  // costs the graphics card next to nothing while Cue plays a song beside it (26/11, 23h56)
  void still() {
    hold(0.3, 1, nullptr);
    m.set("pause", "yes");
    hold(0.1, 1, nullptr);
  }
  // The engine's picture of the window, as Cue asks for it when a song goes to the mini player
  // (`screenshot-raw window`, App::step_mini_fx): drawn off the screen, for a picture with no
  // screen's colours, so with shaders of its own; the first mini player stood still 1.2 s making
  // them (0.47 + 0.73 s, the author's test, 26/11, 23h07).
  void shot() { m.cmd({"screenshot-raw", "window"}); pump(); }
  // does the engine draw in this window? (a picture's passes, within 6 s)
  bool first(const std::string& path) {
    m.cmd({"loadfile", path, "replace"});
    return hold(0.2, 6, [&] { return m.get_string("vo-passes").size() > 8; });
  }
  // one of Cue's interface layers, the way Cue sends them (overlay-add, bgra, from memory)
  void layer(int w, int h) {
    overlay.assign((size_t)w * h, 0x80FFFFFFu);
    m.cmd({"overlay-add", "0", "16", "16", "&" + std::to_string((uintptr_t)overlay.data()), "0", "bgra", std::to_string(w),
           std::to_string(h), std::to_string(w * 4)});
  }
  // the engine's own scalers, as Cue's films have them (a song sets its own: see song())
  std::string film_scale, film_dscale;
  void film(const std::string& path, const std::string& sub) {
    // A song's options are the engine's own here (Cue gives them to each song alone): taken back,
    // or the film plays through the song's graph and draws nothing (a film after the songs never
    // drew in the author's test, 26/11, 22h57: "Pad aid1 is not connected to anything")
    m.set("lavfi-complex", "");
    if (!film_scale.empty()) m.set("scale", film_scale);
    if (!film_dscale.empty()) m.set("dscale", film_dscale);
    m.set("pause", "no");
    m.cmd({"loadfile", path, "replace"});
    hold(0.2, kMostStep, [&] { return showing(); });
    still();
    if (!sub.empty()) m.cmd({"sub-add", sub, "select"});
    layer(320, 48);
    const char* plain = "cloud_alpha=0,cue_on=0,cue_ir=-1";
    opts(plain);
    hold(0.3, 3, nullptr);
    // the opening iris, the snap to a song, the subtitle edit's ring, the menus' cloud
    opts("cloud_alpha=0,cue_on=1,cue_dark=0,cue_px=1.0,cue_gray=0,cue_ar=10,cue_br=0,cue_cell=5,cue_ir=0.5");
    hold(0.15, kMostStep, [&] { return drew("Cue snap"); });
    opts("cloud_alpha=0,cue_on=1,cue_dark=0.4,cue_px=12,cue_gray=0.8,cue_ar=10,cue_br=0,cue_ir=-1");
    hold(0.15, kMostStep, [&] { return drew("Cue snap"); });
    opts("cloud_alpha=0,cue_on=1,cue_dark=0.32,cue_px=1.0,cue_gray=1,cue_cell=8,cue_ax=0.5,cue_ay=0.8,cue_ar=0.5,cue_bx=0.5,"
         "cue_by=0.8,cue_br=0,cue_ir=-1");
    hold(0.15, kMostStep, [&] { return drew("Cue snap"); });
    opts("cloud_alpha=0.8,cloud_x=0.5,cloud_y=0.5,cloud_rx=0.3,cloud_ry=0.3,cloud_sx=1,cloud_sy=1,cue_on=0,cue_ir=-1");
    hold(0.15, kMostStep, [&] { return drew("Cue cloud"); });
    // (1.5) the film's picture adjusted ("imagem"): a light other than the file's is one line more
    // in the engine's main pass, the detail a pass of its own; both made here, so the first touch
    // of a slider never waits for them
    m.set("gamma", "10");
    m.set("contrast", "9");
    opts(std::string(plain) + ",sharp=0.5");
    hold(0.15, kMostStep, [&] { return drew("Cue picture detail"); });
    m.set("gamma", "0");
    m.set("contrast", "0");
    opts(plain);
    // larger and smaller than the window, in small steps: the engine's scaling shaders change
    // with the size (how many of the film's pixels it reads for each one it draws). A film is
    // drawn at many sizes: windows of every size, the passage to a song zooming its last picture
    for (int i = -24; i <= 20; ++i) {
      char z[32];
      std::snprintf(z, sizeof z, "%.3f", i * 0.05);
      m.set("video-zoom", z);
      hold(0.1, 3, nullptr);
    }
    m.set("video-zoom", "0");
  }
  // the framing Cue gives a song in this window (App::step_music_view): the scale the engine draws
  // the cover at decides which of its scaling shaders it needs
  MpvFraming framing{};
  void frame() {
    char b[3][32];
    std::snprintf(b[0], 32, "%.5f", framing.zoom);
    std::snprintf(b[1], 32, "%.6f", framing.pan_x);
    std::snprintf(b[2], 32, "%.6f", framing.pan_y);
    m.set("video-zoom", b[0]);
    m.set("video-pan-x", b[1]);
    m.set("video-pan-y", b[2]);
  }
  // `sweep`: also the sizes around Cue's framing (the scaling shaders, small); without it, only the
  // passes (the cover's light: the long ones), so the three kinds of song are ready sooner
  void song(const std::string& path, GpuTier gpu, int look, bool mono, int fps, bool sweep) {
    const bool cover = look != 1;
    if (film_scale.empty()) { film_scale = m.get_string("scale"); film_dscale = m.get_string("dscale"); }
    // set before the song opens, as Cue does with each song's own options
    m.set("lavfi-complex", audio_waveform_graph(1, cover ? 1 : 0, MusicScene::wide(), look, fps));
    m.set("scale", music_scale(gpu, cover));
    m.set("dscale", music_dscale(gpu, cover));
    m.set("pause", "no");
    m.cmd({"loadfile", path, "replace"});
    frame();
    hold(0.3, kMostStep, [&] { return showing(); });
    still();
    layer(320, 48);
    const std::string base = std::string("cloud_alpha=0,cue_on=0,cue_ir=-1,mono=") + (mono ? "1" : "0") +
                             ",cov_x=0.5,cov_y=0.4,cov_hw=0.15,cov_rx=0.01,cov_ry=0.01,cov_k=1";
    // the cover with its edges, then its light, the room's glow, the card's wings
    opts(base + ",cov_on=" + (cover ? "1" : "0") + ",edge_on=1,veil=0.2");
    hold(0.15, kMostStep, [&] { return drew("Cue music cover"); });
    shot();
    opts(base + ",cov_on=1,lit_on=1,lit_x=0.5,lit_y=0.4,lit_hw=0.15,lit_k=1,lit_e=1,lit_s=1,lit_br=1,lit_t=0.5,lit_cov=1");
    hold(0.15, kMostStep, [&] { return drew("Cue music light"); });
    shot();
    opts(base + ",cov_on=1,lit_on=0,bg_on=1,bg_x=0.5,bg_y=0.4,bg_hw=0.15,bg_k=1,bg_sx=1");
    hold(0.15, kMostStep, [&] { return drew("Cue music room light"); });
    shot();
    opts(base + ",cov_on=1,wing_on=1,wing_all=1,wing_x=0.5,wing_y=0.4,wing_hw=0.15");
    hold(0.15, kMostStep, [&] { return drew("Cue music card"); });
    shot();
    // a song's own passage (the snap from it) and the menus' cloud over it
    opts(base + ",cov_on=1,cue_on=1,cue_dark=0.4,cue_px=12,cue_gray=0.8,cue_ar=10,cue_br=0");
    hold(0.15, kMostStep, [&] { return drew("Cue snap"); });
    shot();
    opts(base + ",cov_on=1,cloud_alpha=0.8,cloud_x=0.5,cloud_y=0.5,cloud_rx=0.3,cloud_ry=0.3,cloud_sx=1,cloud_sy=1");
    hold(0.15, kMostStep, [&] { return drew("Cue cloud"); });
    opts(base + ",cov_on=1");
    if (!sweep) return;
    // around that size, in small steps (the window a little bigger or smaller, the bar or the list
    // taking room): the engine's scaling shaders change with the number of pixels it reads for
    // each one it draws, so a near size can need its own
    for (int i = -12; i <= 22; ++i) {
      char z[32];
      std::snprintf(z, sizeof z, "%.5f", framing.zoom + i * 0.04);
      m.set("video-zoom", z);
      hold(0.12, 3, nullptr);
    }
    frame();
  }
};

}  // namespace

std::string shader_warm_mark(const std::string& gpu_tier) {
  char b[160];
  std::snprintf(b, sizeof b, "cue-shader-warm %d %s %016llx %s", kShaderWarmSteps, CUE_VERSION,
                (unsigned long long)fnv1a(kBlurCloudShader), gpu_tier.c_str());
  return b;
}

// Cue.exe --shader-warm <shader-cache folder> <shader file> tier=<…> look=<0|1|2> mono=<0|1> fps=<n>
//                       w=<px> h=<px> smooth=<0|1> frame=<MusicFrame> top=<px> [log=<engine log>]
// 0: done (warm.txt written); 2: the engine could not start; 3: it ended before the steps did.
int shader_warm_main(const std::vector<std::string>& args) {
  if (args.size() < 2) return 2;
  std::wstring cache = widen_utf8(args[0]), hook = widen_utf8(args[1]);
  std::string tier = "dedicated", log;
  int look = 0, fps = 60, w = 1280, h = 720;
  bool mono = false, smooth = false;
  int music_frame = (int)MusicFrame::Centre, top = -1;
  int at_x = INT_MIN, at_y = INT_MIN;
  for (size_t i = 2; i < args.size(); ++i) {
    const std::string& a = args[i];
    auto val = [&](const char* k) -> const char* { size_t n = std::strlen(k); return a.compare(0, n, k) == 0 ? a.c_str() + n : nullptr; };
    if (auto v = val("tier=")) tier = v;
    else if (auto v = val("look=")) look = std::atoi(v);
    else if (auto v = val("mono=")) mono = std::atoi(v) != 0;
    else if (auto v = val("fps=")) fps = std::atoi(v);
    else if (auto v = val("w=")) w = std::atoi(v);
    else if (auto v = val("h=")) h = std::atoi(v);
    else if (auto v = val("smooth=")) smooth = std::atoi(v) != 0;
    else if (auto v = val("log=")) log = v;
    else if (auto v = val("frame=")) music_frame = std::atoi(v);
    else if (auto v = val("top=")) top = std::atoi(v);
    else if (auto v = val("x=")) at_x = std::atoi(v);
    else if (auto v = val("y=")) at_y = std::atoi(v);
  }
  w = std::max(320, std::min(w, 7680));
  h = std::max(240, std::min(h, 4320));
  const GpuTier gpu = tier_from(tier);
  if (gpu == GpuTier::Software) return 0;  // nothing to prepare: the processor draws

  SetPriorityClass(GetCurrentProcess(), IDLE_PRIORITY_CLASS);
  // Cue holds it still (suspended) while it plays: its window, hidden as it is, never becomes
  // Windows' "not responding" ghost
  DisableProcessWindowsGhosting();
  // and the lowest on the graphics card: a film playing in Cue comes first
  // (D3DKMTSetProcessSchedulingPriorityClass, gdi32, D3DKMT_SCHEDULINGPRIORITYCLASS_IDLE = 0)
  if (HMODULE gdi = GetModuleHandleW(L"gdi32.dll")) {
    using SetPrio = LONG(APIENTRY*)(HANDLE, int);
    if (auto f = reinterpret_cast<SetPrio>(reinterpret_cast<void*>(GetProcAddress(gdi, "D3DKMTSetProcessSchedulingPriorityClass"))))
      f(GetCurrentProcess(), 0);
  }

  // the media, in a folder of its own in %TEMP%
  wchar_t tmp[MAX_PATH];
  GetTempPathW(MAX_PATH, tmp);
  const std::wstring dir = std::wstring(tmp) + L"cue-shader-warm-" + std::to_wstring(GetCurrentProcessId());
  CreateDirectoryW(dir.c_str(), nullptr);
  struct File { const wchar_t* name; const unsigned char* data; size_t n; };
  const File files[] = {{L"film8.mp4", shader_warm_media::film8_mp4, sizeof shader_warm_media::film8_mp4},
                        {L"film10.mp4", shader_warm_media::film10_mp4, sizeof shader_warm_media::film10_mp4},
                        {L"song.mp3", shader_warm_media::song_mp3, sizeof shader_warm_media::song_mp3},
                        {L"song-png.mp3", shader_warm_media::song_png_mp3, sizeof shader_warm_media::song_png_mp3},
                        {L"sub.srt", shader_warm_media::sub_srt, sizeof shader_warm_media::sub_srt}};
  auto cleanup = [&] {
    for (auto& f : files) DeleteFileW((dir + L"\\" + f.name).c_str());
    RemoveDirectoryW(dir.c_str());
  };
  for (auto& f : files)
    if (!write_bytes(dir + L"\\" + f.name, f.data, f.n)) { cleanup(); return 2; }
  auto at = [&](const wchar_t* n) { return narrow_utf8(dir + L"\\" + n); };

  // A window on the screen Cue's picture is on, behind it and cloaked (never shown, never in the
  // taskbar or Alt+Tab, never taking the focus). On that screen, the engine's shaders are the
  // ones Cue's will be: a window out of every screen (1.4.2's first try) got the plain 8-bit
  // picture with no light measures of the screen, and of its 100 shaders Cue found 8 (the
  // author's 4K 10-bit screen, 26/11, 22h26). Where cloaking is not there (Wine), out of sight.
  WNDCLASSW wc{};
  wc.lpfnWndProc = warm_proc;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.lpszClassName = L"tinyoffice.Cue.warm";
  wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
  RegisterClassW(&wc);
  const int away_x = GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN) + 64;
  const int away_y = GetSystemMetrics(SM_YVIRTUALSCREEN);
  const bool on_cue = at_x != INT_MIN && at_y != INT_MIN;
  HWND win = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName, L"", WS_POPUP, on_cue ? at_x : away_x,
                             on_cue ? at_y : away_y, w, h, nullptr, nullptr, wc.hInstance, nullptr);
  if (!win) { cleanup(); return 2; }
  BOOL cloak = TRUE;
  const bool cloaked = on_cue && SUCCEEDED(DwmSetWindowAttribute(win, DWMWA_CLOAK, &cloak, sizeof cloak));
  if (!cloaked) SetWindowPos(win, nullptr, away_x, away_y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
  SetWindowPos(win, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
  Warm warm;
  {
    const MusicScene scene = MusicScene::wide();
    const MusicView v = music_view(scene, (MusicFrame)std::clamp(music_frame, 0, (int)MusicFrame::Strip), w, h, top > 0 ? top : h);
    warm.framing = mpv_framing(scene, v, w, h);
  }
  std::string err;
  if (!warm.m.load(exe_dir(), &err) || !warm.m.create(win, WM_APP + 1, (int64_t)(intptr_t)win, &err)) {
    DestroyWindow(win);
    cleanup();
    return 2;
  }
  auto o = [&](const char* k, const std::string& v) { warm.m.option(k, v); };
  // the options of Cue's engine that shape its shaders (App::start_engine), and nothing heard
  o("config", "no");
  o("terminal", "no");
  o("vo", "gpu-next");
  o("glsl-shaders", narrow_utf8(hook));
  o("hwdec", "auto-safe");
  o("hwdec-extra-frames", "4");
  o("idle", "yes");
  o("force-window", "yes");
  o("keep-open", "always");
  o("osc", "no");
  // (1.5, security) a file opened on its own (no one chose it) is read alone: nothing it points to
  // (a playlist's entries, another file, a network address) is opened. mpv's manual advises this
  // for files scanned automatically, as thumbnails are
  o("access-references", "no");
  o("load-scripts", "no");
  o("load-stats-overlay", "no");
  o("load-console", "no");
  o("load-auto-profiles", "no");
  o("ytdl", "no");
  o("input-default-bindings", "no");
  o("input-builtin-bindings", "no");
  o("input-vo-keyboard", "no");
  o("input-cursor", "no");
  o("video-sync", "display-resample");
  o("tscale", "oversample");
  o("interpolation", smooth ? "yes" : "no");
  o("hdr-compute-peak", "no");
  for (const auto& r : render_options(gpu)) o(r.name, r.value);
  o("embeddedfonts", "yes");
  o("sub-fonts-dir", narrow_utf8(exe_dir() + L"\\fonts"));
  o("gpu-shader-cache-dir", narrow_utf8(cache));
  o("ao", "null");
  o("mute", "yes");
  o("osd-level", "1");
  o("msg-level", "all=error");
  if (!log.empty()) { o("log-file", log); o("msg-level", "all=v,vo=debug"); }
  if (warm.m.api().initialize(warm.m.handle()) < 0) {
    warm.m.destroy();
    DestroyWindow(win);
    cleanup();
    return 2;
  }

  // The steps, the songs first (their light is the longest to prepare: 0.4 and 0.7 s, twice, on
  // the author's PC; the films' are short): the person's look with a JPEG cover and a PNG one
  // (each kind of picture brings its own colours, and the shaders change with them), the other
  // look, then an 8-bit film scaled up and a 10-bit one scaled down.
  // A cloaked window the engine does not draw in (a Windows that does not paint it): out of sight.
  if (cloaked && !warm.first(at(L"song.mp3"))) {
    BOOL off = FALSE;
    DwmSetWindowAttribute(win, DWMWA_CLOAK, &off, sizeof off);
    SetWindowPos(win, nullptr, away_x, away_y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
  }
  // (the passes of the three first, some 10 s: a warm-up ended early by a film had done only the
  // JPEG song, and the next PNG one stood still 1.3 s, the author's test, 26/11, 23h20)
  const int other = look == 1 ? 0 : 1;
  if (!warm.gone) warm.song(at(L"song.mp3"), gpu, look, mono, fps, false);
  if (!warm.gone && look != 1) warm.song(at(L"song-png.mp3"), gpu, look, mono, fps, false);
  if (!warm.gone) warm.song(at(L"song.mp3"), gpu, other, mono, fps, false);
  if (!warm.gone) warm.song(at(L"song.mp3"), gpu, look, mono, fps, true);
  if (!warm.gone && look != 1) warm.song(at(L"song-png.mp3"), gpu, look, mono, fps, true);
  // The songs are what matters (the films' few shaders take a fifth of a second): written as done
  // already, so a warm-up ended during the films is not made again at the next start. (The engine
  // writes each shader as it is made, `cache_save_obj` in its log; a moment for the last ones.)
  auto mark = [&] {
    std::ofstream f((cache + L"\\warm.txt").c_str(), std::ios::binary);
    f << shader_warm_mark(tier) << "\n";
    return f.good();
  };
  if (!warm.gone) warm.hold(0.3, 1, nullptr);
  bool marked = !warm.gone && mark();
  if (!warm.gone) warm.film(at(L"film8.mp4"), at(L"sub.srt"));
  if (!warm.gone) warm.film(at(L"film10.mp4"), "");
  const bool whole = !warm.gone;
  warm.m.cmd({"stop"});
  warm.hold(0.5, 2, nullptr);
  // The engine writes its compiled shaders to the folder when its renderer is refreshed and when
  // it ends, not one by one: ended at once, half of them were lost, the largest (the song's cover
  // and light, 0.4 to 0.7 s each on the author's PC) among them (his engine log, 26/11, 22h20).
  // So: a refresh (another scaler), then the engine's own ending, waited for up to 8 s.
  warm.m.set("dscale", "bilinear");
  warm.hold(0.6, 2, nullptr);
  HANDLE ender = CreateThread(nullptr, 0, [](void* p) -> DWORD { static_cast<Mpv*>(p)->destroy(); return 0; }, &warm.m, 0, nullptr);
  const bool ended = ender && WaitForSingleObject(ender, 8000) == WAIT_OBJECT_0;
  if (whole) marked = mark() || marked;
  cleanup();
  TerminateProcess(GetCurrentProcess(), !marked ? 3 : ended ? 0 : 5);  // 5: marked, the engine never ended (Wine)
  return marked ? 0 : 3;
}
