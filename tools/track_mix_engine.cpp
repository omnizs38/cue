// (1.5, Biel 6/12) The comparison of a recording's tracks (track_mix.h) on real files decoded by the
// real engine, with the sound helper's options (win/sound_parts.cpp read_sound: 8 kHz, one channel,
// 16 bits, as fast as it decodes): recordings made by ffmpeg the way OBS writes them (AAC, the first
// track with everything, then each sound on its own; or no track with everything).
//   tools/track_mix_engine.sh   (makes the files, builds this, runs it)
#include <mpv/client.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "../src/core/track_mix.h"

static bool read_track(const std::string& file, double start, double seconds, int aid, std::vector<int16_t>& out) {
  const std::string pcm = "/tmp/track-mix-engine.pcm";
  std::remove(pcm.c_str());
  mpv_handle* m = mpv_create();
  auto o = [&](const char* k, const std::string& v) { mpv_set_option_string(m, k, v.c_str()); };
  o("config", "no"); o("terminal", "no"); o("msg-level", "all=no"); o("idle", "yes");
  o("vid", "no"); o("sid", "no"); o("sub-auto", "no"); o("audio-file-auto", "no"); o("cover-art-auto", "no");
  o("load-scripts", "no"); o("ytdl", "no"); o("osd-level", "0"); o("input-default-bindings", "no");
  o("cache", "no"); o("demuxer-readahead-secs", "1"); o("hr-seek", "yes"); o("replaygain", "no");
  o("ao", "pcm"); o("ao-pcm-file", pcm); o("ao-pcm-waveheader", "no");
  o("audio-format", "s16"); o("audio-samplerate", "8000"); o("audio-channels", "mono");
  o("untimed", "yes"); o("volume", "100"); o("volume-max", "100");
  o("aid", std::to_string(aid));
  o("start", std::to_string(start));
  o("length", std::to_string(seconds));
  mpv_initialize(m);
  const char* cmd[] = {"loadfile", file.c_str(), nullptr};
  mpv_command(m, cmd);
  bool ended = false, failed = false;
  while (!ended) {
    mpv_event* e = mpv_wait_event(m, 5);
    if (e->event_id == MPV_EVENT_NONE) { failed = true; break; }
    if (e->event_id == MPV_EVENT_END_FILE) { ended = true; failed = ((mpv_event_end_file*)e->data)->reason == MPV_END_FILE_REASON_ERROR; }
  }
  mpv_terminate_destroy(m);
  std::ifstream f(pcm, std::ios::binary);
  const std::string bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  out.resize(bytes.size() / 2);
  std::memcpy(out.data(), bytes.data(), out.size() * 2);
  return !failed && out.size() > 8000;
}

static track_mix::Verdict judge(const std::string& file, int tracks, double dur) {
  std::vector<track_mix::Window> windows;
  for (double at : track_mix::windows_for(dur)) {
    track_mix::Window w;
    for (int k = 1; k <= tracks; ++k) {
      std::vector<int16_t> pcm;
      if (!read_track(file, at, track_mix::kWindowSeconds, k, pcm)) pcm.clear();
      w.push_back(std::move(pcm));
    }
    windows.push_back(std::move(w));
  }
  return track_mix::judge(windows);
}

int main(int argc, char** argv) {
  const std::string dir = argc > 1 ? argv[1] : "/tmp/track-mix";
  int bad = 0;
  auto check = [&](const char* name, const std::string& file, int tracks, std::vector<int> want) {
    const auto v = judge(dir + "/" + file, tracks, 60);
    std::string ratios;
    for (size_t k = 1; k < v.ratio.size(); ++k) ratios += (k > 1 ? ", " : "") + std::to_string(v.ratio[k]).substr(0, 5);
    const bool ok = v.plays() == want;
    std::string plays;
    for (int k : v.plays()) plays += std::to_string(k + 1) + " ";
    std::printf("%-52s plays tracks %s(ratios %s) %s\n", name, plays.c_str(), ratios.c_str(), ok ? "ok" : "WRONG");
    bad += !ok;
  };
  check("OBS: 1 everything, 2 mic, 3 game, 4 call", "obs-master.mkv", 4, {0});
  check("OBS default: every source on every track", "obs-same.mkv", 3, {0});
  check("no track with everything: 1 game, 2 mic", "obs-parts.mkv", 2, {0, 1});
  check("1 game + mic, 2 mic, 3 call (not in 1)", "obs-partial.mkv", 3, {0, 2});
  check("stereo master, mono mic", "obs-mono-mic.mkv", 2, {0});
  std::printf("%s\n", bad ? "track mix engine: WRONG" : "track mix engine: every recording told right");
  return bad ? 1 : 0;
}
