// How long a jump in a film takes until its picture is there (1.5, Biel: "pular no filme: quanto
// demora para a imagem aparecer"): the player's own engine options (src/win/app.cpp, start_engine
// and the file's own: hr-seek, the demuxer's rings, 20 s ahead on an external disk), on Linux with
// the system's libmpv, no window (vo=null: the frames are still decoded, as the jumps need), the
// processor decoding (the case where the graphics card does not take the file). Each jump is
// timed from the command to the engine's playback-restart, the moment the new picture is up.
// With tools/slow-disk's slowhd.so in LD_PRELOAD the film can sit on a simulated external disk,
// a pen drive or a network folder.
//   g++ -std=c++20 -O2 tools/seek_timing.cpp -lmpv -o build/seek_timing
//   build/seek_timing film.mkv [external] [back-mib] [late]
// Prints one line per kind of jump: the arrows (5 s exact, forward and back), a click on the
// timeline far away (exact), a drag (keyframes), each the median and the worst of its runs.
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
static bool wait_for(mpv_event_id id, double secs) {
  const auto t = Clock::now();
  while (ms_since(t) < secs * 1000) {
    mpv_event* e = mpv_wait_event(m, 0.5);
    if (e->event_id == id) return true;
    if (e->event_id == MPV_EVENT_END_FILE) {
      auto* ef = (mpv_event_end_file*)e->data;
      if (ef && ef->reason == MPV_END_FILE_REASON_ERROR) return false;
    }
  }
  return false;
}
static double jump(double to, const char* how) {
  char num[64];
  std::snprintf(num, sizeof num, "%.3f", to);
  const char* cmd[] = {"seek", num, how, nullptr};
  const auto t = Clock::now();
  if (mpv_command_async(m, 0, cmd) < 0) return -1;
  if (!wait_for(MPV_EVENT_PLAYBACK_RESTART, 30)) return -1;
  return ms_since(t);
}

int main(int argc, char** argv) {
  if (argc < 2) { std::fprintf(stderr, "seek_timing film [external] [back-mib]\n"); return 2; }
  const bool external = argc > 2 && std::strcmp(argv[2], "external") == 0;
  const int back_mib = argc > 3 ? std::atoi(argv[3]) : 12;
  // "late": the back ring as Cue sets it, after the file is open (file-local, from its bitrate)
  const bool late = argc > 4 && std::strcmp(argv[4], "late") == 0;
  m = mpv_create();
  auto o = [&](const char* k, const std::string& v) { mpv_set_option_string(m, k, v.c_str()); };
  o("config", "no"); o("terminal", "no"); o("msg-level", "all=no");
  o("vo", "null"); o("ao", "null"); o("hwdec", "no");
  o("demuxer-max-bytes", "33554432");
  o("demuxer-max-back-bytes", std::to_string((long long)(late ? 12 : back_mib) * 1024 * 1024));
  o("demuxer-seekable-cache", "yes");
  o("idle", "yes"); o("keep-open", "yes"); o("hr-seek", "yes"); o("audio-buffer", "0.25");
  o("load-scripts", "no"); o("ytdl", "no"); o("input-default-bindings", "no");
  if (mpv_initialize(m) < 0) return 1;
  if (external) mpv_set_property_string(m, "file-local-options/demuxer-readahead-secs", "20");
  const auto t_open = Clock::now();
  const char* load[] = {"loadfile", argv[1], nullptr};
  mpv_command(m, load);
  if (!wait_for(MPV_EVENT_PLAYBACK_RESTART, 60)) { std::fprintf(stderr, "could not open\n"); return 1; }
  const double opened = ms_since(t_open);
  if (late) mpv_set_property_string(m, "file-local-options/demuxer-max-back-bytes", std::to_string((long long)back_mib * 1024 * 1024).c_str());
  double dur = 0;
  mpv_get_property(m, "duration", MPV_FORMAT_DOUBLE, &dur);
  struct Kind { const char* name; std::vector<double> t; };
  Kind right{"seta para a frente (5 s)", {}}, left{"seta para trás (5 s)", {}}, far{"clique longe na timeline", {}},
      drag{"arrastar (quadro-chave)", {}};
  // the film plays a moment between jumps, as a person's would
  auto play = [&](double s) { const auto t = Clock::now(); while (ms_since(t) < s * 1000) mpv_wait_event(m, 0.05); };
  double at = std::min(60.0, dur * 0.2);
  jump(at, "absolute+exact");
  play(1.5);
  for (int i = 0; i < 6; ++i) {
    double pos = at; mpv_get_property(m, "time-pos", MPV_FORMAT_DOUBLE, &pos);
    right.t.push_back(jump(pos + 5, "absolute+exact")); play(0.8);
    mpv_get_property(m, "time-pos", MPV_FORMAT_DOUBLE, &pos);
    left.t.push_back(jump(std::max(0.0, pos - 5), "absolute+exact")); play(0.8);
  }
  for (int i = 0; i < 6; ++i) {
    const double to = dur * (0.15 + 0.13 * i);
    far.t.push_back(jump(to, "absolute+exact")); play(0.8);
  }
  for (int i = 0; i < 12; ++i) drag.t.push_back(jump(dur * (0.3 + 0.02 * i), "absolute+keyframes"));
  std::printf("abrir: %.0f ms (%s, %d MiB para trás)\n", opened, external ? "disco externo" : "disco do PC", back_mib);
  for (Kind* k : {&right, &left, &far, &drag}) {
    std::vector<double> v = k->t;
    std::sort(v.begin(), v.end());
    std::printf("%-28s mediana %5.0f ms  pior %5.0f ms\n", k->name, v[v.size() / 2], v.back());
  }
  mpv_terminate_destroy(m);
  return 0;
}
