// (1.5, "desempenho e usabilidade") The measures Cue writes in cue.log for the person who tests it
// (src/core/seek_clock.h, src/core/usage_line.h, src/win/app_measure.cpp): a jump timed from the
// first unanswered ask to its picture, a drag counted once per picture, nothing kept from a jump that
// never landed; the minute's line with the processor's share and the battery; and the app wired to
// them. Also the round's two invisible fixes: the sound reopened only when Windows' default output
// moved, and the room a network film keeps behind it for a step back (src/core/back_ring.h).
#include <cassert>
#include <cmath>
#include <limits>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "../src/core/back_ring.h"
#include "../src/core/seek_clock.h"
#include "../src/core/usage_line.h"

static int checks = 0;
#define CHECK(x) do { assert(x); ++checks; } while (0)

static std::string read(const char* p) {
  std::ifstream f(p, std::ios::binary);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}

int main() {
  {
    SeekClock c;
    CHECK(!c.any());
    CHECK(c.summary("x").empty());
    CHECK(!c.landed(1.0));  // nothing asked: the file's own start is not a jump
    c.asked(SeekClock::Arrow, 10.0);
    CHECK(c.landed(10.12));
    CHECK(c.count(SeekClock::Arrow) == 1);
    CHECK(std::abs(c.median(SeekClock::Arrow) - 120) < 0.01);
    // asked again before the first landed: timed from the first ask, counted under the newest kind
    c.asked(SeekClock::Arrow, 20.0);
    c.asked(SeekClock::Click, 20.3);
    CHECK(c.landed(20.5));
    CHECK(c.count(SeekClock::Click) == 1 && c.count(SeekClock::Arrow) == 1);
    CHECK(std::abs(c.worst(SeekClock::Click) - 500) < 0.01);
    // a landing with nothing in flight (another restart: a track change) is not counted
    CHECK(!c.landed(21.0));
    // a jump that never lands (a new file) is dropped, not counted
    c.asked(SeekClock::Arrow, 30.0);
    c.drop();
    CHECK(!c.landed(31.0));
    CHECK(c.count(SeekClock::Arrow) == 1);
    // a drag: many pictures, each one counted
    for (int i = 0; i < 40; ++i) { c.asked(SeekClock::Drag, 40.0 + i); c.landed(40.0 + i + 0.05); }
    CHECK(c.count(SeekClock::Drag) == 40);
    CHECK(std::abs(c.median(SeekClock::Drag) - 50) < 0.5);
    const std::string s = c.summary("an external disk");
    CHECK(s.find("seeks (an external disk): arrows 1, median 120 ms, worst 120 ms") == 0);
    CHECK(s.find("; clicks 1, median 500 ms") != std::string::npos);
    CHECK(s.find("; drag 40, median 50 ms") != std::string::npos);
    // a clock gone wrong, never a number
    c.asked(SeekClock::Arrow, 50.0);
    CHECK(!c.landed(49.0));
    c.clear();
    CHECK(!c.any());
    // bounded: a long drag keeps at most kKeep times, counts them all
    for (int i = 0; i < 2000; ++i) { c.asked(SeekClock::Drag, i); c.landed(i + 0.01); }
    CHECK(c.count(SeekClock::Drag) == 2000);
    // median of an even count is the middle two's mean
    SeekClock e;
    for (double ms : {100.0, 200.0}) { e.asked(SeekClock::Arrow, 0); e.landed(ms / 1000); }
    CHECK(std::abs(e.median(SeekClock::Arrow) - 150) < 0.01);
  }
  {
    using namespace usage;
    CHECK(cpu_share(6, 60, 8) == 1.25);
    CHECK(cpu_share(1, 0, 8) == 0);
    CHECK(cpu_share(-1, 60, 8) == 0);
    CHECK(cpu_share(1e9, 60, 8) == 100);
    Minute m;
    m.state = State::Playing; m.decode = "d3d11va"; m.smooth = true;
    m.cpu_seconds = 3; m.wall_seconds = 60; m.cores = 8;
    m.power = 0; m.battery = 71; m.battery_before = 74;
    CHECK(line(m) == "usage: playing, decode d3d11va, smooth on, cpu 0.6% of 8 threads, battery 71% (-3 since the last line)");
    m.battery_before = -1; m.saver = true;
    CHECK(line(m) == "usage: playing, decode d3d11va, smooth on, cpu 0.6% of 8 threads, battery 71%, saver on");
    m.state = State::Home; m.power = 1; m.battery = -1;
    CHECK(line(m) == "usage: home, cpu 0.6% of 8 threads, mains");
    m.battery = 80;
    CHECK(line(m) == "usage: home, cpu 0.6% of 8 threads, charger");
    m.state = State::Minimized; m.decode = "software"; m.smooth = false; m.power = -1;
    CHECK(line(m) == "usage: minimized, decode software, smooth off, cpu 0.6% of 8 threads");
    // (1.5, 7/12) the frames a film lost over the minute, when it says
    m.frames_lost = 37;
    CHECK(line(m) == "usage: minimized, decode software, smooth off, cpu 0.6% of 8 threads, frames lost 37");
    m.state = State::Home;
    CHECK(line(m) == "usage: home, cpu 0.6% of 8 threads");
  }
  {
    // the app: each kind of jump asked where it is sent, landed at the engine's restart, said at the
    // file's end; the minute's line only with --log; the start said once; the sound reopened only
    // when the default output moved (and still when it was lost)
    const std::string app = read("src/win/app.cpp"), m = read("src/win/app_measure.cpp");
    CHECK(app.find("seek_asked(SeekClock::Arrow);\n        seek_soft({\"seek\", std::to_string(seek_hold_)") != std::string::npos);
    CHECK(app.find("seek_asked(SeekClock::Click);\n        seek_soft({\"seek\", std::to_string(a.v)") != std::string::npos);
    CHECK(app.find("seek_asked(SeekClock::Drag);\n        seek_dispatch_.request(") != std::string::npos);
    CHECK(app.find("case PA::SeekScrubExact: seek_asked(SeekClock::Drag); scrub_exact(a.v);") != std::string::npos);
    CHECK(app.find("case MPV_EVENT_PLAYBACK_RESTART:\n        seek_clock_.landed(now());") != std::string::npos);
    CHECK(app.find("if (loaded_) say_seeks(); else seek_clock_.clear();") != std::string::npos);
    CHECK(app.find("if (engine_log_) SetTimer(hwnd_, T_USAGE, 5000, nullptr);") != std::string::npos);
    CHECK(m.find("if (!engine_log_ || closing_app_) return;") != std::string::npos);
    CHECK(m.find("if (startup_said_) return;") != std::string::npos);
    CHECK(app.find("if (!ao_.empty() && default_output_changed()) { log(\"sound devices changed: output reopened\"); mpv_.cmd({\"ao-reload\"}); }") != std::string::npos);
    // a lost output is brought back as before, whatever the default
    const size_t lost = app.find("const std::string aid = mpv_.get_string(\"aid\");\n  if (!aid.empty() && aid != \"no\") mpv_.cmd({\"ao-reload\"});");
    CHECK(lost != std::string::npos);
    // the default unknown (no output at all, an error): reopened as before
    CHECK(m.find("if (id.empty()) { default_output_.clear(); return true; }") != std::string::npos);
    // nothing of it names a file in cue.log (only where it was: a disk, the network)
    CHECK(m.find("log(seek_clock_.summary(audio_only_ ? std::string(\"music\") : place_name(film_place(path_))));") != std::string::npos);
  }
  // (back_ring.h) the room behind a network film: 15 s of it, never less than the 12 MiB of before, at most 64
  using back_ring::kMiB;
  CHECK(back_ring::for_film(0, 100) == 0);
  CHECK(back_ring::for_film(1000, 0) == 0);
  CHECK(back_ring::for_film(1000, std::numeric_limits<double>::infinity()) == 0);
  CHECK(back_ring::for_film((int64_t)(1.0e6 * 5400), 5400) == 15 * kMiB);  // 8 Mbit/s: 15 MB, a little more than 12 MiB
  CHECK(back_ring::for_film((int64_t)(0.5e6 * 5400), 5400) == 0);  // 4 Mbit/s: 7.5 MB, the 12 MiB stay
  CHECK(back_ring::for_film((int64_t)(5.0e6 * 240), 240) == 64 * kMiB);  // 40 Mbit/s (the 4K measured): 75 MB, held at 64 MiB
  CHECK(back_ring::for_film((int64_t)(2.0e6 * 600), 600) == 29 * kMiB);  // 16 Mbit/s: 30 MB = 28.6 MiB, rounded up
  CHECK(back_ring::for_film((int64_t)(1e9 * 100), 100) == 64 * kMiB);    // never more than 64 MiB

  {
    const std::string app = read("src/win/app.cpp");
    // asked only for a film (not music) on the network, its size asked without waiting, file-local;
    // every other file keeps the 12 MiB of before
    CHECK(app.find("if (!had && in.dur > 0 && loaded_ && !audio_only_ && network_path(path_))\n        mpv_.api().get_property_async(mpv_.handle(), kReplyFileSize, \"file-size\", MPV_FORMAT_INT64);") != std::string::npos);
    CHECK(app.find("mpv_.set_async(\"file-local-options/demuxer-max-back-bytes\"") != std::string::npos);
    CHECK(app.find("o(\"demuxer-max-back-bytes\", \"12582912\");") != std::string::npos);
    // a network drive told by Windows' drive kind, never by asking the drive
    const size_t f = app.find("bool App::network_path(const std::string& path) {");
    CHECK(f != std::string::npos);
    const std::string body = app.substr(f, app.find("\n}\n", f) - f);
    CHECK(body.find("GetDriveTypeW(root) == DRIVE_REMOTE") != std::string::npos && body.find("GetFileAttributes") == std::string::npos);
  }
  std::printf("Measures for cue.log: jumps timed from the first ask to their picture, a drag per picture, nothing from a jump that never landed; the minute's processor and battery; the sound reopened only when the default output moved; a network film keeps 15 s behind it (%d checks) passed\n", checks);
  return 0;
}
