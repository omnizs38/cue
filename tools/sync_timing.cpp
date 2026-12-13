// How long the subtitle sync listens (1.5, Biel: "quanto tempo essa escuta leva de verdade"):
// the same work as Cue's sync helper (src/win/sub_sync.cpp: one engine, a `loadfile` a stretch with
// its own start and end, the sound into a small file of 8 kHz mono samples, the analysis of
// src/core/sub_sync_plan), on Linux, with the system's libmpv. Prints the time of each part:
// the engine starting, each stretch heard, the analysis, and the whole. With tools/slow-disk's
// slowhd.so in LD_PRELOAD the film can sit on a simulated external disk, a pen drive or a network.
//   g++ -std=c++20 -O2 tools/sync_timing.cpp <core objects> -lmpv -o build/sync_timing
//   build/sync_timing film.mkv subtitle.srt [whole]
#include <mpv/client.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <vector>
#include "../src/core/sub_ref.h"
#include "../src/core/sub_sync.h"
#include "../src/core/sub_sync_plan.h"

using Clock = std::chrono::steady_clock;
static double since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }

class LinuxEngineSound final : public subsync::SoundSource {
 public:
  explicit LinuxEngineSound(std::string film) : film_(std::move(film)) {}
  ~LinuxEngineSound() override { if (m_) mpv_terminate_destroy(m_); std::remove(pcm(0).c_str()); std::remove(pcm(1).c_str()); }
  double duration() override { if (dur_ <= 0 && !broken_) play(0, 0.2, nullptr); return dur_; }
  bool listen(double start, double seconds, const std::function<void(const int16_t*, size_t)>& hear) override {
    const auto t = Clock::now();
    const bool ok = play(start, seconds, &hear);
    stretches.push_back({start, seconds, since(t)});
    return ok;
  }
  struct Heard { double start, seconds, took; };
  std::vector<Heard> stretches;
  double engine_start = 0;

 private:
  std::string pcm(int i) const { return std::string("/tmp/cue-sync-timing") + (i ? ".b.pcm" : ".a.pcm"); }
  bool boot() {
    const auto t0 = Clock::now();
    m_ = mpv_create();
    if (!m_) return false;
    auto o = [&](const char* k, const std::string& v) { mpv_set_option_string(m_, k, v.c_str()); };
    o("config", "no"); o("terminal", "no"); o("msg-level", "all=no"); o("idle", "yes");
    o("vid", "no"); o("sid", "no"); o("sub-auto", "no"); o("audio-file-auto", "no"); o("cover-art-auto", "no");
    o("load-scripts", "no"); o("ytdl", "no"); o("osd-level", "0"); o("input-default-bindings", "no");
    o("cache", "no"); o("demuxer-readahead-secs", "1"); o("hr-seek", "yes"); o("replaygain", "no");
    o("ao", "pcm"); o("ao-pcm-file", pcm(0)); o("ao-pcm-waveheader", "no");
    o("audio-format", "s16"); o("audio-samplerate", std::to_string(subsync::kRate)); o("audio-channels", "mono");
    o("untimed", "yes"); o("volume", "100"); o("volume-max", "100"); o("gapless-audio", "no");
    if (mpv_initialize(m_) < 0) return false;
    engine_start = since(t0);
    return true;
  }
  bool play(double start, double seconds, const std::function<void(const int16_t*, size_t)>* hear) {
    if (broken_) return false;
    if (!m_ && !boot()) { broken_ = true; return false; }
    turn_ ^= 1;
    const std::string file = pcm(turn_);
    std::remove(file.c_str());
    char num[64];
    mpv_set_property_string(m_, "ao-pcm-file", file.c_str());
    std::snprintf(num, sizeof num, "%.3f", std::max(0.0, start)); mpv_set_property_string(m_, "start", num);
    std::snprintf(num, sizeof num, "%.3f", std::max(0.0, start) + std::max(0.1, seconds)); mpv_set_property_string(m_, "end", num);
    const char* cmd[] = {"loadfile", film_.c_str(), nullptr};
    bool ended = false, failed = mpv_command(m_, cmd) < 0;
    while (!failed && !ended) {
      mpv_event* e = mpv_wait_event(m_, 1.0);
      if (e->event_id == MPV_EVENT_FILE_LOADED && dur_ <= 0) { double d = 0; mpv_get_property(m_, "duration", MPV_FORMAT_DOUBLE, &d); dur_ = d; }
      else if (e->event_id == MPV_EVENT_END_FILE) { auto* ef = (mpv_event_end_file*)e->data; ended = true; failed = ef && ef->reason == MPV_END_FILE_REASON_ERROR; }
      else if (e->event_id == MPV_EVENT_SHUTDOWN) { failed = broken_ = true; }
    }
    size_t got = 0;
    if (!failed && hear) {
      std::ifstream f(file, std::ios::binary);
      std::vector<int16_t> piece(16384);
      while (f.read(reinterpret_cast<char*>(piece.data()), (std::streamsize)piece.size() * 2) || f.gcount() > 1) {
        const size_t n = (size_t)f.gcount() / 2;
        (*hear)(piece.data(), n);
        got += n;
      }
    }
    std::remove(file.c_str());
    return !failed && (!hear || got > 0);
  }
  std::string film_;
  mpv_handle* m_ = nullptr;
  double dur_ = 0;
  bool broken_ = false;
  int turn_ = 1;
};

int main(int argc, char** argv) {
  if (argc < 3) { std::fprintf(stderr, "sync_timing film subtitle [whole]\n"); return 2; }
  const auto t0 = Clock::now();
  std::ifstream sf(argv[2], std::ios::binary);
  const std::string bytes((std::istreambuf_iterator<char>(sf)), std::istreambuf_iterator<char>());
  subsync::Subtitle sub;
  if (!subsync::parse_subtitle(bytes, sub)) { std::fprintf(stderr, "subtitle?\n"); return 3; }
  subsync::Request rq;
  rq.whole = argc > 3 && !std::strcmp(argv[3], "whole");
  std::vector<subref::Track> tracks;
  const auto t1 = Clock::now();
  subref::read_tracks(argv[1], tracks, nullptr, false);
  const double t_tracks = since(t1);
  LinuxEngineSound engine(argv[1]);
  const auto t2 = Clock::now();
  const subsync::Outcome o = subsync::analyse(sub, tracks, -1, engine, rq);
  const double t_analyse = since(t2);
  double heard = 0, listening = 0;
  for (auto& h : engine.stretches) { heard += h.seconds; listening += h.took; }
  std::printf("verdict=%s parts=%zu heard=%.0fs\n", subsync::verdict_name(o.verdict), engine.stretches.size(), heard);
  std::printf("tracks=%.3fs engine_start=%.3fs listening=%.3fs analysis=%.3fs total=%.3fs\n", t_tracks, engine.engine_start, listening,
              t_analyse - listening - engine.engine_start, since(t0));
  for (auto& h : engine.stretches) std::printf("  stretch at %6.0fs, %3.0fs heard in %.3fs\n", h.start, h.seconds, h.took);
}
