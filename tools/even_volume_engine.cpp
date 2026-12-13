// (1.5, Biel 6/12) "volume equilibrado" through the real engine (the Linux libmpv, no sound card:
// ao=null), in the ways it can be pushed: turned on and off fast while a film plays, the sound
// device reopened under it (a headset leaving and coming back, Bluetooth), the audio track switched
// (stereo, 5.1, mono), a video without sound, a song. Each case says whether the engine refused a
// command, dropped the filter, or stopped the sound.
//   g++ -std=c++20 -O2 tools/even_volume_engine.cpp -lmpv -o /tmp/even_engine && /tmp/even_engine /tmp/even-media
// The media are made with ffmpeg first (tools/even_volume_engine.sh does both).
#include <mpv/client.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "../src/core/audio_mode.h"

namespace {

struct Run {
  mpv_handle* h = nullptr;
  int refused = 0, filter_failed = 0, played_errors = 0;
  std::vector<std::string> notes;
  explicit Run(const std::string& file) {
    h = mpv_create();
    mpv_set_option_string(h, "vo", "null");
    mpv_set_option_string(h, "ao", "null");
    mpv_set_option_string(h, "config", "no");
    mpv_set_option_string(h, "terminal", "no");
    mpv_request_log_messages(h, "warn");
    mpv_initialize(h);
    const char* cmd[] = {"loadfile", file.c_str(), nullptr};
    mpv_command(h, cmd);
    wait_for(MPV_EVENT_PLAYBACK_RESTART, 5);
  }
  ~Run() { mpv_terminate_destroy(h); }
  // reads events for `seconds`, counting the engine's complaints; true if `want` came
  bool wait_for(mpv_event_id want, double seconds) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    bool got = false;
    while (std::chrono::steady_clock::now() < until) {
      mpv_event* e = mpv_wait_event(h, 0.02);
      if (e->event_id == MPV_EVENT_NONE) continue;
      if (e->event_id == want) got = true;
      if (e->event_id == MPV_EVENT_COMMAND_REPLY && e->error < 0) ++refused;
      if (e->event_id == MPV_EVENT_LOG_MESSAGE) {
        auto* m = (mpv_event_log_message*)e->data;
        const std::string text = m->text;
        if (text.find("Disabling filter") != std::string::npos || text.find("failed") != std::string::npos ||
            text.find("Error") != std::string::npos || text.find("error") != std::string::npos) {
          ++filter_failed;
          if (notes.size() < 4) notes.push_back(std::string(m->prefix) + ": " + text);
        }
      }
      if (e->event_id == MPV_EVENT_END_FILE) {
        auto* ef = (mpv_event_end_file*)e->data;
        if (ef->reason == MPV_END_FILE_REASON_ERROR) ++played_errors;
      }
      if (got && want != MPV_EVENT_NONE) break;
    }
    return got;
  }
  void cmd(std::vector<std::string> args, uint64_t reply = 1) {
    std::vector<const char*> a;
    for (auto& s : args) a.push_back(s.c_str());
    a.push_back(nullptr);
    if (mpv_command_async(h, reply, a.data()) < 0) ++refused;
  }
  void even(bool on) { cmd({"set", "file-local-options/af", on ? even_volume_af() : ""}); }
  double audio_pts() {
    double v = -1;
    if (mpv_get_property(h, "audio-pts", MPV_FORMAT_DOUBLE, &v) < 0) return -1;
    return v;
  }
  std::string af() {
    char* s = mpv_get_property_string(h, "af");
    std::string out = s ? s : "";
    mpv_free(s);
    return out;
  }
  // the sound goes on: its clock moves over half a second
  bool sounding() {
    const double a = audio_pts();
    wait_for(MPV_EVENT_NONE, 0.6);
    const double b = audio_pts();
    return a >= 0 && b > a + 0.3;
  }
};

int report(const char* name, Run& r, bool ok) {
  std::printf("%-58s %s  (refused %d, filter complaints %d, play errors %d)\n", name, ok ? "ok" : "FAILED", r.refused, r.filter_failed,
              r.played_errors);
  for (auto& n : r.notes) std::printf("    %s", n.c_str());
  return ok ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
  const std::string dir = argc > 1 ? argv[1] : "/tmp/even-media";
  int bad = 0;
  {  // on, off, on... 60 times, 5 ms apart, while it plays: ends as the last said, sound going on
    Run r(dir + "/stereo.mkv");
    for (int i = 0; i < 60; ++i) {
      r.even(i % 2 == 0);
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    r.wait_for(MPV_EVENT_NONE, 0.5);
    const bool last_off = r.af().find("cueeven") == std::string::npos;  // (60: the last was "off")
    r.even(true);
    r.wait_for(MPV_EVENT_NONE, 0.3);
    bad += report("on/off 60 times fast, then on", r, last_off && r.af().find("cueeven") != std::string::npos && r.sounding() && !r.refused);
  }
  {  // the sound device reopened under it (Windows' default output changed, a headset back)
    Run r(dir + "/stereo.mkv");
    r.even(true);
    r.wait_for(MPV_EVENT_NONE, 0.3);
    for (int i = 0; i < 5; ++i) {
      r.cmd({"ao-reload"});
      r.wait_for(MPV_EVENT_NONE, 0.2);
    }
    r.wait_for(MPV_EVENT_NONE, 1.0);  // (the engine takes about half a second to open the device again)
    bad += report("ao-reload 5 times with it on", r, r.af().find("cueeven") != std::string::npos && r.sounding() && !r.refused);
  }
  {  // the audio track switched: stereo -> 5.1 -> mono -> stereo, with it on
    Run r(dir + "/three-tracks.mkv");
    r.even(true);
    r.wait_for(MPV_EVENT_NONE, 0.3);
    bool all = true;
    for (const char* aid : {"2", "3", "1", "2"}) {
      r.cmd({"set", "aid", aid});
      r.wait_for(MPV_EVENT_NONE, 0.3);
      all = all && r.sounding();
    }
    bad += report("audio track switched (stereo, 5.1, mono) with it on", r, all && !r.refused && r.af().find("cueeven") != std::string::npos);
  }
  {  // the tracks of a recording together (lavfi-complex) with it on
    Run r(dir + "/three-tracks.mkv");
    r.cmd({"set", "lavfi-complex", audio_mix_graph({1, 2, 3}, false)});
    r.wait_for(MPV_EVENT_NONE, 0.3);
    r.even(true);
    r.wait_for(MPV_EVENT_NONE, 0.3);
    bad += report("three tracks together, then it on", r, r.sounding() && !r.refused);
  }
  {  // a video without sound: the setting is taken, nothing breaks
    Run r(dir + "/no-sound.mkv");
    r.even(true);
    r.wait_for(MPV_EVENT_NONE, 0.5);
    double t0 = -1, t1 = -1;
    mpv_get_property(r.h, "time-pos", MPV_FORMAT_DOUBLE, &t0);
    r.wait_for(MPV_EVENT_NONE, 0.6);
    mpv_get_property(r.h, "time-pos", MPV_FORMAT_DOUBLE, &t1);
    bad += report("a video without sound, it on", r, !r.refused && !r.played_errors && t1 > t0);
  }
  {  // (7/12) put in mid-film, the sound keeps its clock: a side-chain compressor numbered its sound
     // from zero, and the engine heard a jump back to the film's start
    Run r(dir + "/stereo.mkv");
    r.wait_for(MPV_EVENT_NONE, 1.0);
    const double before = r.audio_pts();
    r.even(true);
    r.wait_for(MPV_EVENT_NONE, 0.5);
    const double after = r.audio_pts();
    bad += report("put in mid-film, the sound's clock goes on", r, before > 0.5 && after > before && after < before + 1.5 && r.sounding());
  }
  {  // paused, turned on, played
    Run r(dir + "/surround.mkv");
    r.cmd({"set", "pause", "yes"});
    r.wait_for(MPV_EVENT_NONE, 0.2);
    r.even(true);
    r.wait_for(MPV_EVENT_NONE, 0.2);
    r.cmd({"set", "pause", "no"});
    r.wait_for(MPV_EVENT_NONE, 0.2);
    bad += report("5.1 film paused, on, played", r, r.sounding() && !r.refused);
  }
  {  // a jump right after turning it on (the app sends the change first: flush_in_place)
    Run r(dir + "/stereo.mkv");
    r.even(true);
    r.cmd({"seek", "10", "absolute+exact"});
    r.wait_for(MPV_EVENT_PLAYBACK_RESTART, 2);
    bad += report("on, then a jump at once", r, r.sounding() && !r.refused && r.af().find("cueeven") != std::string::npos);
  }
  {  // a song: it never gets the filter from Cue (even_wanted), and the engine plays it as before
    Run r(dir + "/song.flac");
    bad += report("a song, untouched", r, r.sounding() && r.af().empty());
  }
  std::printf("%s\n", bad ? "even volume engine: FAILURES" : "even volume engine: every case ok");
  return bad ? 1 : 0;
}
