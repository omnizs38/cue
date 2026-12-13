// How a film plays on a weak PC (1.5, 7/12, Biel: "quadros perdidos e uso do processador"): the
// engine with Cue's options (src/win/app.cpp, start_engine), the processor decoding (the graphics
// card that does not take the file), for a stretch of the film at normal speed. Prints the
// processor time the engine used (its share of one thread and of the whole PC), the frames lost
// (dropped by the picture's side, dropped by the decoder, shown late), and how far the picture
// fell behind the sound at its worst. With "drawn" the picture is really drawn (vo=gpu-next; under
// Xvfb on Linux, by the processor: the software renderer's case). Any extra "key=value" is given to
// the engine as an option, to compare one setting against another on the same film.
//   g++ -std=c++20 -O2 tools/play_timing.cpp -lmpv -o build/play_timing
//   build/play_timing film.mkv seconds [drawn] [option=value ...]
#include <mpv/client.h>
#include <sys/resource.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using Clock = std::chrono::steady_clock;
static double since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }
static double cpu_seconds() {
  rusage u{};
  getrusage(RUSAGE_SELF, &u);
  return u.ru_utime.tv_sec + u.ru_stime.tv_sec + (u.ru_utime.tv_usec + u.ru_stime.tv_usec) / 1e6;
}

int main(int argc, char** argv) {
  if (argc < 3) { std::fprintf(stderr, "play_timing film seconds [drawn] [option=value ...]\n"); return 2; }
  const double seconds = std::atof(argv[2]);
  bool drawn = false;
  const char* trace = std::getenv("PLAY_TRACE");  // a CSV of the stretch: second, picture behind the sound (ms), frames lost so far
  std::vector<std::pair<std::string, std::string>> extra;
  for (int i = 3; i < argc; ++i) {
    if (!std::strcmp(argv[i], "drawn")) { drawn = true; continue; }
    const char* eq = std::strchr(argv[i], '=');
    if (eq) extra.push_back({std::string(argv[i], (size_t)(eq - argv[i])), std::string(eq + 1)});
  }
  mpv_handle* m = mpv_create();
  auto o = [&](const char* k, const std::string& v) { mpv_set_option_string(m, k, v.c_str()); };
  o("config", "no"); o("terminal", "no"); o("msg-level", "all=no");
  o("vo", drawn ? "gpu-next" : "null"); o("ao", "null");
  if (drawn) { o("gpu-sw", "yes"); o("gpu-api", "opengl"); o("gpu-context", "x11egl"); o("scale", "bilinear"); o("dscale", "bilinear"); o("cscale", "bilinear"); o("dither", "no"); o("correct-downscaling", "no"); o("linear-downscaling", "no"); o("sigmoid-upscaling", "no"); }
  o("hwdec", "no");
  o("demuxer-max-bytes", "33554432"); o("demuxer-max-back-bytes", "12582912");
  o("demuxer-seekable-cache", "yes"); o("idle", "yes"); o("keep-open", "yes"); o("hr-seek", "yes");
  o("audio-buffer", "0.25"); o("video-sync", "audio"); o("display-fps-override", "60");
  o("load-scripts", "no"); o("ytdl", "no"); o("input-default-bindings", "no");
  for (auto& [k, v] : extra) o(k.c_str(), v);
  if (mpv_initialize(m) < 0) return 1;
  const char* load[] = {"loadfile", argv[1], nullptr};
  const auto t_open = Clock::now();
  mpv_command(m, load);
  double first = -1;
  while (since(t_open) < 60) {
    mpv_event* e = mpv_wait_event(m, 0.05);
    if (e->event_id == MPV_EVENT_PLAYBACK_RESTART) { first = since(t_open); break; }
    if (e->event_id == MPV_EVENT_END_FILE) break;
  }
  if (first < 0) { std::fprintf(stderr, "could not open\n"); return 1; }
  // from a few seconds in: the start's own work (opening, the first buffers) is not playing
  const char* sk[] = {"seek", "5", "absolute", nullptr};
  mpv_command(m, sk);
  for (auto t = Clock::now(); since(t) < 1.5;) mpv_wait_event(m, 0.05);
  auto get = [&](const char* k) { double v = 0; mpv_get_property(m, k, MPV_FORMAT_DOUBLE, &v); return v; };
  auto geti = [&](const char* k) { int64_t v = 0; mpv_get_property(m, k, MPV_FORMAT_INT64, &v); return (double)v; };
  const double vo0 = geti("frame-drop-count"), dec0 = geti("decoder-frame-drop-count"), late0 = geti("vo-delayed-frame-count");
  const double pos0 = get("time-pos");
  const double cpu0 = cpu_seconds();
  const auto t0 = Clock::now();
  double worst_av = 0, sum_av = 0;
  int n_av = 0;
  FILE* csv = trace ? std::fopen(trace, "w") : nullptr;
  if (csv) std::fprintf(csv, "s,gap_ms,lost\n");
  while (since(t0) < seconds) {
    mpv_wait_event(m, 0.1);
    const double av = std::fabs(get("avsync"));
    if (std::isfinite(av)) { worst_av = std::max(worst_av, av); sum_av += av; ++n_av; }
    if (csv) std::fprintf(csv, "%.2f,%.0f,%.0f\n", since(t0), std::isfinite(av) ? av * 1000 : 0,
                          geti("frame-drop-count") - vo0 + geti("decoder-frame-drop-count") - dec0);
  }
  if (csv) std::fclose(csv);
  const double wall = since(t0), cpu = cpu_seconds() - cpu0;
  const double played = get("time-pos") - pos0;
  const double fps = get("container-fps");
  const double vo = geti("frame-drop-count") - vo0, dec = geti("decoder-frame-drop-count") - dec0, late = geti("vo-delayed-frame-count") - late0;
  const long threads = sysconf(_SC_NPROCESSORS_ONLN);
  const double frames = played * (fps > 0 ? fps : 24);
  std::printf("%s%s", argv[1], drawn ? " (desenhada)" : "");
  for (auto& [k, v] : extra) std::printf(" %s=%s", k.c_str(), v.c_str());
  std::printf("\n  abriu em %.0f ms; tocou %.1f s do filme em %.1f s; processador %.0f%% de uma thread (%.0f%% das %ld)\n", first * 1000,
              played, wall, cpu / wall * 100, cpu / wall * 100 / threads, threads);
  std::printf("  quadros perdidos: %.0f na imagem + %.0f no decodificador de %.0f (%.1f%%), %.0f atrasados; imagem e som afastados: média %.0f ms, pior %.0f ms\n",
              vo, dec, frames, frames > 0 ? (vo + dec) / frames * 100 : 0, late, n_av ? sum_av / n_av * 1000 : 0, worst_av * 1000);
  mpv_terminate_destroy(m);
  return 0;
}
