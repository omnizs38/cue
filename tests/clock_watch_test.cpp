// The display's clock watched (1.5, a report from a notebook with a 165 Hz screen: a film timed by
// the display ran 9 s in 4 s, ahead of its sound). ClockWatch says so after two measures of 2 s in a
// row 15% or more ahead of the clock, and never for a film in step, one that falls behind (a stall,
// a slow disk: the sound's clock would not help there), one played faster on purpose, seeks, pauses
// or a noisy position. And the picture's gap to the sound: 0.15 s or more ahead for 3 s (after 2 s of
// steady playing) counts, never in step, behind, now and then, or right after a seek. Then the
// engine's own traces (tests/data/clock/, made with tools/clock_traces.sh): the cases it must find
// and the ones it must leave alone. And the app: the watch fed on every position, the engine's own
// warning counted, the screen's films timed by the sound and smoothing not offered there once it fires.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include "../src/core/clock_watch.h"

static std::string read(const char* p) { std::ifstream f(p); std::stringstream s; s << f.rdbuf(); return s.str(); }

// plays `secs` of wall clock at 60 readings a second; returns the wall time it fired (-1: never)
static double play(ClockWatch& w, double& wall, double& pos, double secs, double rate, double speed = 1, bool steady = true, double noise = 0) {
  static std::mt19937 rng(7);
  std::uniform_real_distribution<double> n(-noise, noise);
  for (int i = 0; i < (int)(secs * 60); ++i) {
    wall += 1 / 60.0;
    pos += rate * speed / 60.0;
    if (w.sample(wall, pos + (noise > 0 ? n(rng) : 0), speed, steady)) return wall;
  }
  return -1;
}

int main() {
  int checks = 0;
  {  // in step: never, for half an hour
    ClockWatch w; double wall = 0, pos = 10;
    assert(play(w, wall, pos, 1800, 1.0) < 0); ++checks;
  }
  {  // the report: 9 s of film in 4 s of clock (2.25x): within two measures
    ClockWatch w; double wall = 0, pos = 0;
    const double at = play(w, wall, pos, 30, 2.25);
    assert(at > 0 && at <= 2 * ClockWatch::kWindow + 0.2); ++checks;
    assert(w.rate() > 2.1 && w.rate() < 2.4); ++checks;
  }
  {  // a little ahead (10%, a clock a hair off) and just under the line: never
    for (double r : {1.05, 1.10, 1.14}) { ClockWatch w; double wall = 0, pos = 0; assert(play(w, wall, pos, 600, r) < 0); ++checks; }
  }
  {  // falling behind (a stall, a slow disk, a busy network): never, however far
    for (double r : {0.9, 0.5, 0.1, 0.0}) { ClockWatch w; double wall = 0, pos = 0; assert(play(w, wall, pos, 600, r) < 0); ++checks; }
  }
  {  // played faster on purpose: 1.5x and 2x at their speed are in step
    for (double sp : {1.25, 1.5, 2.0}) { ClockWatch w; double wall = 0, pos = 0; assert(play(w, wall, pos, 600, 1.0, sp) < 0); ++checks; }
  }
  {  // seeks while it plays: the arrows (+5 s, often), a click far ahead, back: never
    ClockWatch w; double wall = 0, pos = 0;
    for (int i = 0; i < 200; ++i) {
      assert(play(w, wall, pos, 0.7, 1.0) < 0);
      pos += (i % 7 == 3) ? -30 : (i % 11 == 5) ? 600 : 5;
    }
    ++checks;
  }
  {  // paused, or seeking (not steady): every pause starts the measure again; a film ahead still fires after
    ClockWatch w; double wall = 0, pos = 0;
    for (int i = 0; i < 50; ++i) { assert(play(w, wall, pos, 1.5, 2.25) < 0); assert(play(w, wall, pos, 0.5, 0, 1, false) < 0); }
    ++checks;
    assert(play(w, wall, pos, 10, 2.25) > 0); ++checks;
  }
  {  // a position that wobbles (the engine's readings come in uneven steps): in step stays in step
    ClockWatch w; double wall = 0, pos = 0;
    assert(play(w, wall, pos, 1200, 1.0, 1, true, 0.08) < 0); ++checks;
  }
  // the gap (sound minus picture, read twice a second), from the engine's traces on a simulated
  // screen: in step it stays within a few hundredths
  auto gaps = [](ClockWatch& w, double& wall, double& pos, double secs, double g, double noise, bool steady = true) {
    static std::mt19937 rng(11);
    std::uniform_real_distribution<double> n(-noise, noise);
    double asked = -1;
    for (int i = 0; i < (int)(secs * 60); ++i) {
      wall += 1 / 60.0; pos += 1 / 60.0;
      w.sample(wall, pos, 1, steady);
      if (wall - asked >= 0.5) { asked = wall; if (w.gap(wall, g + n(rng), steady)) return wall; }
    }
    return -1.0;
  };
  {  // in step (the engine bends the sound to the picture): never, for half an hour
    ClockWatch w; double wall = 0, pos = 0;
    assert(gaps(w, wall, pos, 1800, -0.03, 0.04) < 0); ++checks;
  }
  {  // the picture 0.3 s ahead at the clock's own pace (what the old watch missed): after 2 s + 3 s
    ClockWatch w; double wall = 0, pos = 0;
    const double at = gaps(w, wall, pos, 60, -0.3, 0.03);
    assert(at >= ClockWatch::kSettle + ClockWatch::kGapFor - 0.1 && at <= ClockWatch::kSettle + ClockWatch::kGapFor + 1.1); ++checks;
    assert(w.last_gap() < -0.2); ++checks;
  }
  {  // just under the line, and the picture behind the sound (a slow computer): never
    for (double g : {-0.12, 0.2, 0.8, 3.0}) { ClockWatch w; double wall = 0, pos = 0; assert(gaps(w, wall, pos, 600, g, 0.02) < 0); ++checks; }
  }
  {  // ahead only now and then (2 s of every 3): never; every pause and seek starts the count again
    ClockWatch w; double wall = 0, pos = 0;
    for (int i = 0; i < 100; ++i) { assert(gaps(w, wall, pos, 2, -0.4, 0) < 0); assert(gaps(w, wall, pos, 1, -0.02, 0) < 0); }
    ++checks;
    ClockWatch v; wall = 0; pos = 0;
    for (int i = 0; i < 100; ++i) { assert(gaps(v, wall, pos, 4.5, -0.4, 0) < 0); assert(gaps(v, wall, pos, 0.5, -0.4, 0, false) < 0); }
    ++checks;
    for (int i = 0; i < 100; ++i) { assert(gaps(v, wall, pos, 4.5, -0.4, 0) < 0); pos += 30; }
    ++checks;
  }
  {  // right after a start or a seek the gap is not read (the engine settles it): 2 s
    ClockWatch w; double wall = 0, pos = 0;
    assert(gaps(w, wall, pos, 1.9, -2.0, 0) < 0); ++checks;
  }
  {  // no sound to read, or a reading that is not a number: not a reading
    ClockWatch w; double wall = 0, pos = 0;
    assert(gaps(w, wall, pos, 600, NAN, 0) < 0); ++checks;
  }
  {  // the engine's own traces: found within 8 s, or left alone
    auto replay = [](const std::string& name) {
      std::ifstream f("tests/data/clock/" + name + ".txt");
      assert(f && "tests/data/clock: run tools/clock_traces.sh");
      ClockWatch w; std::string tag, a, paused; double t, p, sp, t0 = -1, asked = -1; int n = 0;
      while (f >> tag >> t >> p >> a >> sp >> paused) {
        ++n;
        if (t0 < 0) t0 = t;
        const bool steady = paused == "no";
        if (w.sample(t, p, sp, steady)) return t - t0;
        if (steady && t - asked >= 0.5) { asked = t; if (w.gap(t, (a == "nan" ? NAN : std::stod(a)) - p, steady)) return t - t0; }
      }
      assert(n > 150);
      return -1.0;
    };
    for (const char* q : {"quiet-holds", "quiet-holds-pokes", "quiet-sound-pokes"}) { assert(replay(q) < 0); ++checks; }
    for (const char* q : {"found-ahead-165", "found-ahead-120", "found-fast-60", "found-fast-plain"}) {
      const double at = replay(q);
      assert(at > 0 && at <= 8); ++checks;
    }
  }
  {  // nonsense in: no harm
    ClockWatch w;
    assert(!w.sample(NAN, 1, 1, true) && !w.sample(1, NAN, 1, true) && !w.sample(1, 1, 0, true) && !w.sample(1, 1, -1, true)); ++checks;
  }
  {  // the app
    const std::string a = read("src/win/app.cpp"), h = read("src/win/app.h");
    assert(h.find("ClockWatch clock_watch_;") != std::string::npos); ++checks;
    // fed on every position, only while the display times the film and it plays steadily
    const size_t t = a.find("case O_TIME:");
    const size_t sample = a.find("clock_watch_.sample(", t);
    assert(t != std::string::npos && sample != std::string::npos && sample < a.find("case ", t + 12)); ++checks;
    assert(a.find("display_timed_steady(); clock_watch_.sample(", t) < sample); ++checks;
    const size_t st = a.find("bool App::display_timed_steady() const");
    assert(st != std::string::npos && a.find("sync_sent_ == \"display-resample\"", st) < a.find("\n}", st)); ++checks;
    // the gap asked for while it plays, and the answer read against the picture's place
    assert(a.find("\"audio-pts\", MPV_FORMAT_DOUBLE", sample) < a.find("case ", t + 12)); ++checks;
    const size_t rep = a.find("e->reply_userdata == kReplyAvGap");
    assert(rep != std::string::npos && a.find("clock_watch_.gap(", rep) < a.find("break;", rep)); ++checks;
    // the engine's own warning counted before the cap on warnings written to cue.log
    const size_t lm = a.find("case MPV_EVENT_LOG_MESSAGE:");
    assert(a.find("esynchron", lm) < a.find("engine_warns_ >= 12", lm)); ++checks;
    // the sound times the film on such a screen, and smoothing is not offered there
    const size_t ss = a.find("void App::send_sync()");
    assert(a.find("!display_clock_trusted()", ss) < a.find("mpv_.set_async(\"file-local-options/video-sync\"", ss)); ++checks;
    const size_t sm = a.find("void App::apply_smooth()");
    assert(a.find("display_clock_trusted()", sm) < a.find("play_.in.smooth_available = helps;", sm)); ++checks;
    // said in cue.log, with what the engine measured; watched again for every file
    assert(a.find("\"display clock: %s on %s;") != std::string::npos && a.find("estimated-display-fps") != std::string::npos); ++checks;
    assert(a.find("clock_watch_.reset(); desync_warns_ = 0;") != std::string::npos); ++checks;
  }
  std::printf("clock_watch_test: %d checks passed (2.25x in two measures, the picture 0.3 s ahead in 5 s, 7 engine traces; in step, behind, faster on purpose, seeks, pauses and noise never)\n", checks);
}
