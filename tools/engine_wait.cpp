// How long the window's thread is held when it asks the engine something and waits for the answer
// (1.5, 7/12, Biel: "o vídeo responder na hora" on a weak PC). Cue's window thread never decodes,
// but a call that waits for the engine's answer (mpv_get_property, mpv_set_property, a command
// list) waits for the engine's core to be free: while the core seeks, reads the disk or rebuilds a
// filter, the window cannot draw or take a click. This runs the engine with Cue's own options
// (src/win/app.cpp, start_engine), the processor decoding, and does the asking Cue's window does
// at the moments it does it:
//   - right after each arrow step lands (App::seek_landed, the "step to ... landed" of cue.log);
//   - the file's info page (App::refresh_file_info, 15 answers);
//   - a subtitle chosen in the menu (App::subtitle_selection_reply);
//   - and, as a background measure, one question every 100 ms while the film plays.
// Each is timed both ways: waiting for the answer (what Cue did) and asking without waiting
// (mpv_get_property_async: the window goes on; the answer comes as an event).
// With tools/slow-disk's slowhd.so in LD_PRELOAD the film can sit on a simulated external disk.
//   g++ -std=c++20 -O2 tools/engine_wait.cpp -lmpv -lpthread -o build/engine_wait
//   taskset -c 0,1 build/engine_wait film.mkv [external] [drawn]
// "drawn": the engine draws its picture (vo=gpu-next) instead of only decoding it; under Xvfb on
// Linux that drawing is done by the processor (llvmpipe), as on a PC whose graphics fall back to
// Windows' software renderer, the heaviest case for the engine's own clock.
#include <mpv/client.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using Clock = std::chrono::steady_clock;
static double ms_since(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }

static mpv_handle* m;

struct Stat {
  const char* name;
  std::vector<double> v;
  void add(double x) { v.push_back(x); }
  void print() const {
    if (v.empty()) { std::printf("%-46s (nada)\n", name); return; }
    std::vector<double> s = v;
    std::sort(s.begin(), s.end());
    int over16 = 0;
    for (double x : s) over16 += x > 16;
    std::printf("%-46s mediana %6.1f ms  p90 %6.1f  pior %6.1f  (%d de %zu acima de 16 ms)\n", name, s[s.size() / 2],
                s[std::min(s.size() - 1, s.size() * 9 / 10)], s.back(), over16, s.size());
  }
};

static Stat sync_landed{"seta: hora lida esperando (antes)", {}}, async_landed{"seta: hora pedida sem esperar (depois)", {}},
    sync_click{"clique longe: hora lida esperando (antes)", {}}, async_click{"clique longe: sem esperar (depois)", {}},
    sync_info{"página de informações, 15 respostas (antes)", {}}, async_info{"página de informações, sem esperar (depois)", {}},
    sync_sid{"legenda escolhida: sid lido esperando (antes)", {}}, async_sid{"legenda escolhida: sem esperar (depois)", {}},
    idle_get{"tocando: uma pergunta qualquer, esperando", {}}, step_time{"seta: até a imagem nova", {}};

static uint64_t next_id = 1000;
static double get_sync(const char* k) {
  double v = -1;
  mpv_get_property(m, k, MPV_FORMAT_DOUBLE, &v);
  return v;
}
static double timed_sync(const char* k) {
  const auto t = Clock::now();
  get_sync(k);
  return ms_since(t);
}
static double timed_async(const char* k, mpv_format f = MPV_FORMAT_DOUBLE) {
  const auto t = Clock::now();
  mpv_get_property_async(m, ++next_id, k, f);
  return ms_since(t);
}

// waits for an event, the "window" checking in every ~16 ms as Cue's does; true if it came
static bool wait_for(mpv_event_id id, double secs) {
  const auto t = Clock::now();
  while (ms_since(t) < secs * 1000) {
    mpv_event* e = mpv_wait_event(m, 0.016);
    if (e->event_id == id) return true;
    if (e->event_id == MPV_EVENT_END_FILE) {
      auto* ef = (mpv_event_end_file*)e->data;
      if (ef && ef->reason == MPV_END_FILE_REASON_ERROR) return false;
    }
  }
  return false;
}

static void play(double s, bool sample) {
  const auto t = Clock::now();
  auto last = Clock::now();
  while (ms_since(t) < s * 1000) {
    mpv_wait_event(m, 0.016);
    if (sample && ms_since(last) >= 100) { last = Clock::now(); idle_get.add(timed_sync("time-pos")); }
  }
}

// one jump, then the question Cue's window asks the moment it lands, both ways (alternating)
static void jump(double to, const char* how, Stat& sync, Stat& async, bool use_sync, Stat* until_picture) {
  char num[64];
  std::snprintf(num, sizeof num, "%.3f", to);
  const char* cmd[] = {"seek", num, how, nullptr};
  const auto t = Clock::now();
  if (mpv_command_async(m, 0, cmd) < 0) return;
  if (!wait_for(MPV_EVENT_PLAYBACK_RESTART, 30)) return;
  if (until_picture) until_picture->add(ms_since(t));
  if (use_sync) sync.add(timed_sync("time-pos"));
  else async.add(timed_async("time-pos"));
}

static const char* kInfo[] = {"file-size", "duration", "file-format", "current-tracks/video/demux-w", "current-tracks/video/demux-h",
                              "video-params/w", "video-params/h", "current-tracks/video/demux-fps", "current-tracks/video/codec",
                              "current-tracks/audio/codec", "audio-params/hr-channels", "audio-params/channel-count",
                              "audio-params/samplerate", "metadata/by-key/title", "chapter-list/count"};

int main(int argc, char** argv) {
  if (argc < 2) { std::fprintf(stderr, "engine_wait film [external]\n"); return 2; }
  bool external = false, drawn = false;
  for (int i = 2; i < argc; ++i) {
    if (!std::strcmp(argv[i], "external")) external = true;
    if (!std::strcmp(argv[i], "drawn")) drawn = true;  // the picture really drawn (vo=gpu-next; under Xvfb: by the processor)
  }
  m = mpv_create();
  auto o = [&](const char* k, const std::string& v) { mpv_set_option_string(m, k, v.c_str()); };
  o("config", "no"); o("terminal", "no"); o("msg-level", "all=no");
  o("vo", drawn ? "gpu-next" : "null"); o("ao", "null");
  if (drawn) { o("gpu-sw", "yes"); o("gpu-api", "opengl"); o("gpu-context", "x11egl"); o("scale", "bilinear"); o("dscale", "bilinear"); o("dither", "no"); }  // (the light path, device_tier.h)
  o("hwdec", "no");
  o("demuxer-max-bytes", "33554432"); o("demuxer-max-back-bytes", "12582912");
  o("demuxer-seekable-cache", "yes"); o("idle", "yes"); o("keep-open", "yes"); o("hr-seek", "yes");
  o("audio-buffer", "0.25"); o("video-sync", "display-resample"); o("display-fps-override", "60");
  o("load-scripts", "no"); o("ytdl", "no"); o("input-default-bindings", "no");
  if (mpv_initialize(m) < 0) return 1;
  if (external) mpv_set_property_string(m, "file-local-options/demuxer-readahead-secs", "20");
  const char* load[] = {"loadfile", argv[1], nullptr};
  mpv_command(m, load);
  if (!wait_for(MPV_EVENT_PLAYBACK_RESTART, 60)) { std::fprintf(stderr, "could not open\n"); return 1; }
  const double dur = std::max(10.0, get_sync("duration"));
  play(2.0, true);
  // arrows: 5 s forward and back, as fast as a person taps (0.5 s apart), 12 times each way
  for (int i = 0; i < 24; ++i) {
    const double pos = get_sync("time-pos");
    const double to = (i % 4 < 2) ? pos + 5 : std::max(0.0, pos - 5);
    jump(to, "absolute+exact", sync_landed, async_landed, i % 2 == 0, &step_time);
    play(0.5, false);
  }
  play(2.0, true);
  // clicks far away on the timeline
  for (int i = 0; i < 10; ++i) {
    jump(dur * (0.1 + 0.08 * i), "absolute+exact", sync_click, async_click, i % 2 == 0, nullptr);
    play(1.0, true);
  }
  // the info page, opened while the film plays
  for (int i = 0; i < 10; ++i) {
    const auto t = Clock::now();
    if (i % 2 == 0) {
      for (const char* k : kInfo) { char* s = mpv_get_property_string(m, k); if (s) mpv_free(s); }
      sync_info.add(ms_since(t));
    } else {
      for (const char* k : kInfo) mpv_get_property_async(m, ++next_id, k, MPV_FORMAT_NODE);
      async_info.add(ms_since(t));
    }
    play(0.7, true);
  }
  // a subtitle chosen (the film has none: "sid no" is still a full command round)
  for (int i = 0; i < 10; ++i) {
    const char* sc[] = {"set", "sid", "no", nullptr};
    mpv_command_async(m, 7, sc);
    // Cue reads the result once the command's reply is in
    const auto t = Clock::now();
    while (ms_since(t) < 2000) { mpv_event* e = mpv_wait_event(m, 0.016); if (e->event_id == MPV_EVENT_COMMAND_REPLY && e->reply_userdata == 7) break; }
    if (i % 2 == 0) { const auto u = Clock::now(); char* s = mpv_get_property_string(m, "sid"); if (s) mpv_free(s); sync_sid.add(ms_since(u)); }
    else async_sid.add(timed_async("sid", MPV_FORMAT_STRING));
    play(0.5, true);
  }
  std::printf("%s (%s%s)\n", argv[1], external ? "disco externo" : "disco do PC", drawn ? ", imagem desenhada" : "");
  for (const Stat* s : {&step_time, &sync_landed, &async_landed, &sync_click, &async_click, &sync_info, &async_info, &sync_sid, &async_sid, &idle_get})
    s->print();
  mpv_terminate_destroy(m);
  return 0;
}
