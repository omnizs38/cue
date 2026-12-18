// (1.5, Biel 6/12) A recording whose first track already holds the others (OBS: track 1 with
// everything, the others each sound on its own): only the first plays. Made-up sounds stand for the
// game, the microphone and a call; the recorder's own coding is a little noise on each track.
#include "../src/core/track_mix.h"
#include "../src/core/audio_mode.h"

#include "source_root.h"

#include <cassert>
#include <fstream>
#include <sstream>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>

using track_mix::Verdict;
using track_mix::Window;

namespace {

constexpr int kN = (int)(track_mix::kWindowSeconds * track_mix::kRate);

// a "game": noise and two tones that wander; a "voice": bursts of a buzzing sound, a third of a
// second on, a fifth off, like syllables; a "call": another voice
std::vector<double> game(unsigned seed) {
  std::mt19937 r(seed);
  std::normal_distribution<double> g(0, 1);
  std::vector<double> v(kN);
  double ph1 = 0, ph2 = 0;
  for (int i = 0; i < kN; ++i) {
    ph1 += 2 * M_PI * (220 + 40 * std::sin(i * 0.0007)) / track_mix::kRate;
    ph2 += 2 * M_PI * (660 + 90 * std::sin(i * 0.0003)) / track_mix::kRate;
    v[i] = 2500 * std::sin(ph1) + 1500 * std::sin(ph2) + 1200 * g(r);
  }
  return v;
}
std::vector<double> voice(unsigned seed, double level) {
  std::mt19937 r(seed);
  std::normal_distribution<double> g(0, 1);
  std::vector<double> v(kN);
  double ph = 0, lp = 0;
  const int on = track_mix::kRate / 3, off = track_mix::kRate / 5;
  for (int i = 0; i < kN; ++i) {
    const bool speaking = (i % (on + off)) < on;
    ph += 2 * M_PI * (140 + 30 * std::sin(i * 0.002 + seed)) / track_mix::kRate;
    lp = 0.7 * lp + 0.3 * g(r);
    v[i] = speaking ? level * (std::sin(ph) + 0.6 * std::sin(3 * ph) + 0.8 * lp) : 0;
  }
  return v;
}
std::vector<int16_t> track(const std::vector<std::vector<double>>& parts, int lag, unsigned noise_seed, double noise = 60) {
  std::mt19937 r(noise_seed);
  std::normal_distribution<double> g(0, 1);
  std::vector<int16_t> out(kN);
  for (int i = 0; i < kN; ++i) {
    double s = 0;
    const int j = std::clamp(i - lag, 0, kN - 1);
    for (const auto& p : parts) s += p[(size_t)j];
    s += noise * g(r);  // (the recorder's coding)
    out[(size_t)i] = (int16_t)std::clamp(std::lround(s), -32768L, 32767L);
  }
  return out;
}
std::vector<double> scaled(std::vector<double> v, double k) { for (auto& x : v) x *= k; return v; }

}  // namespace

int main(int, char** argv) {
  int n = 0;
  const auto g = game(1), mic = voice(2, 3000), call = voice(3, 2500), quiet_mic = voice(4, 300);
  const std::vector<double> silence(kN, 0);

  // OBS as most people set it: track 1 everything, 2 the microphone, 3 the game, 4 the call
  {
    Window w{track({g, mic, call}, 0, 10), track({mic}, 37, 11), track({g}, -12, 12), track({call}, 5, 13)};
    const Verdict v = track_mix::judge({w});
    assert(v.known && v.first_alone()); ++n;
    for (size_t k = 1; k < 4; ++k) assert(std::fabs(v.ratio[k] - 1) < 0.15);
    ++n;
  }
  // OBS's default: every source on every track, so the tracks are the same sound
  {
    const auto t = track({g, mic}, 0, 20);
    const Verdict v = track_mix::judge({Window{t, track({g, mic}, 0, 21), track({g, mic}, 0, 22)}});
    assert(v.first_alone()); ++n;
  }
  // no track with everything: the game on one, the microphone on the other, both play
  {
    const Verdict v = track_mix::judge({Window{track({g}, 0, 30), track({mic}, 0, 31)}});
    assert(v.known && !v.first_alone() && v.plays() == (std::vector<int>{0, 1})); ++n;
    assert(std::fabs(v.ratio[1]) < 0.2); ++n;
  }
  // the first holds the game and the microphone, not the call: the call plays with it
  {
    const Verdict v = track_mix::judge({Window{track({g, mic}, 0, 40), track({mic}, 0, 41), track({call}, 0, 42)}});
    assert(v.known && v.plays() == (std::vector<int>{0, 2})); ++n;
  }
  // a microphone that never spoke in what was heard: nothing to tell, it stays in the mix
  {
    const Verdict v = track_mix::judge({Window{track({g}, 0, 50), track({silence}, 0, 51, 0)}});
    assert(!v.known && v.held[1] == -1 && v.plays() == (std::vector<int>{0, 1})); ++n;
  }
  // a quiet microphone under a loud game (20 dB down): still found in the first
  {
    const Verdict v = track_mix::judge({Window{track({g, quiet_mic}, 0, 60), track({quiet_mic}, 3, 61)}});
    assert(v.first_alone()); ++n;
  }
  // a stereo first track folded to one channel against a mono microphone: read up to ~1.41
  {
    const Verdict v = track_mix::judge({Window{track({g, scaled(mic, 1.41)}, 0, 70), track({mic}, 0, 71)}});
    assert(v.first_alone()); ++n;
  }
  // a third of the level is not "the same sound" (not what a recorder writes)
  {
    assert(!track_mix::judge({Window{track({g, scaled(mic, 0.3)}, 0, 82), track({mic}, 0, 83)}}).first_alone()); ++n;
  }
  // a steady tone half a period away: lined up the right way (not read as opposite)
  {
    std::vector<int16_t> a(kN), b(kN);
    for (int i = 0; i < kN; ++i) {
      a[(size_t)i] = (int16_t)(8000 * std::sin(2 * M_PI * 150 * i / track_mix::kRate));
      b[(size_t)i] = (int16_t)(8000 * std::sin(2 * M_PI * 150 * (i + 5) / track_mix::kRate));
    }
    const Verdict v = track_mix::judge({Window{a, b}});
    assert(v.first_alone() && v.ratio[1] > 0.9); ++n;
  }
  // 50 ms apart (two decoders that started differently): still lined up
  {
    assert(track_mix::judge({Window{track({g, mic}, 0, 90), track({mic}, 400, 91)}}).first_alone()); ++n;
    assert(track_mix::best_lag(track({mic}, 0, 92, 0), track({mic}, 123, 93, 0), 480) == 123); ++n;
  }
  // several windows: a microphone silent in one and speaking in the others is still told
  {
    Window quiet{track({g}, 0, 100), track({silence}, 0, 101, 0)};
    Window talk{track({g, mic}, 0, 102), track({mic}, 0, 103)};
    assert(track_mix::judge({quiet, talk, talk}).first_alone()); ++n;
    // and a first track silent in a window says nothing there
    Window mute{track({silence}, 0, 104, 0), track({mic}, 0, 105)};
    assert(track_mix::judge({mute, talk}).first_alone()); ++n;
    assert(!track_mix::judge({mute}).known); ++n;
  }
  // what could not be read: nothing known (the app keeps the mix, as before)
  {
    assert(!track_mix::judge({}).known); ++n;
    assert(!track_mix::judge({Window{track({g}, 0, 110)}}).known); ++n;            // (one track)
    assert(!track_mix::judge({Window{std::vector<int16_t>(100), track({mic}, 0, 111)}}).known); ++n;  // (too short)
  }
  // the answer written and read back; anything else read as nothing
  {
    Verdict v;
    v.known = true;
    v.held = {1, 1, 0, -1};
    Verdict back;
    assert(track_mix::decode(track_mix::encode(v), back) && back.known && back.held == v.held && back.plays() == (std::vector<int>{0, 2, 3})); ++n;
    for (const char* bad : {"", "known=1 held=0,1\n", "known=2 held=1,1\n", "known=1 held=1\n", "held=1,1", "known=1 held=1,7\n",
                            "known=1 held=1,,\n"})
      assert(!track_mix::decode(bad, back) || !back.known);
    ++n;
    std::mt19937 r(7);
    for (int i = 0; i < 20000; ++i) {
      std::string s = "known=1 held=";
      for (int k = 0, len = (int)(r() % 12); k < len; ++k) s += "-01,x\n "[r() % 7];
      Verdict x;
      if (track_mix::decode(s, x) && x.known) assert(x.held.size() >= 2 && x.held[0] == 1 && x.held.size() <= 33);
    }
    ++n;
  }
  // where to listen: spread over a recording, inside it; a short one from its start
  {
    assert(track_mix::windows_for(10) == std::vector<double>{0}); ++n;
    assert(track_mix::windows_for(0) == std::vector<double>{0}); ++n;
    for (double d : {30.0, 600.0, 7200.0})
      for (double at : track_mix::windows_for(d)) assert(at >= 0 && at + track_mix::kWindowSeconds <= d);
    ++n;
  }
  // the cost: three windows of four tracks (what the helper hears) in well under a second
  {
    Window w{track({g, mic, call}, 0, 120), track({mic}, 37, 121), track({g}, -12, 122), track({call}, 5, 123)};
    const auto t0 = std::chrono::steady_clock::now();
    const Verdict v = track_mix::judge({w, w, w});
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    assert(v.first_alone());
    std::printf("track_mix: 3 windows of 4 tracks judged in %.0f ms\n", ms);
    assert(ms < 1500); ++n;
  }
  // (GitHub #25, section 12) a film's dubs never get here: a word that is only part of a title is
  // not a recorder's name ("The.Lobster", "Jobs"), and a track named for a language is a dub
  {
    Track a; a.type = "audio"; a.channels = 2; a.codec = "aac";
    Track b = a; a.id = 1; b.id = 2;
    assert(!looks_like_multitrack_recording({a, b}, "The.Lobster.2015.1080p.mkv")); ++n;
    assert(!looks_like_multitrack_recording({a, b}, "Jobs.2013.720p.mkv")); ++n;
    assert(!looks_like_multitrack_recording({a, b}, "Robson.Crusoe.mkv")); ++n;
    assert(looks_like_multitrack_recording({a, b}, "obs 2026-12-01.mkv")); ++n;
    assert(looks_like_multitrack_recording({a, b}, "OBS_clip.mp4")); ++n;
    Track pt = a, en = b;
    pt.title = "Português"; en.title = "English";
    assert(!looks_like_multitrack_recording({pt, en}, "2026-11-30 21-14-03.mkv")); ++n;
    pt.title = "Dublado"; en.title = "Legendado";
    assert(!looks_like_multitrack_recording({pt, en}, "2026-11-30 21-14-03.mkv")); ++n;
  }
  // the app's side, read in its code: the comparison runs in the sound helper (one way to start a
  // helper, in its job), only for a file on this PC's disks, and never overrides the person
  {
    const auto root = source_root(argv[0]);
    auto read = [&](const char* p) {
      std::ifstream f(root / p, std::ios::binary);
      std::stringstream b;
      b << f.rdbuf();
      return b.str();
    };
    const std::string sound = read("src/win/sound_parts.cpp"), app = read("src/win/app.cpp"), main = read("src/win/main.cpp");
    size_t creates = 0;
    for (size_t at = sound.find("CreateProcessW("); at != std::string::npos; at = sound.find("CreateProcessW(", at + 1)) ++creates;
    assert(creates == 1 && sound.find("helper_job::create()") < sound.find("CreateProcessW(") &&
           sound.find("AssignProcessToJobObject") < sound.find("ResumeThread(pi.hThread)")); ++n;
    assert(sound.find("cloud_only_attributes(attrs)") != std::string::npos && sound.find("DRIVE_FIXED || kind == DRIVE_REMOVABLE") != std::string::npos); ++n;
    assert(sound.find("L\"\\\\sound-mix\" + process_file_suffix() + L\".tmp\"") != std::string::npos); ++n;
    assert(main.find("if (args[i + 3] == \"mix\") return sound_mix_main(") != std::string::npos); ++n;
    // only while the person has not chosen: no saved choice, the first track still alone
    assert(app.find("!amix_ && play_.in.aid == w.parts[0] && (!r || r->aid < 0)") != std::string::npos); ++n;
    assert(app.find("looks_like_multitrack_recording(audios,") < app.find("track_mix_finder_.request(path_, parts,")); ++n;
  }
  std::printf("track_mix: a recording's first track that already holds the others plays alone (%d checks) passed\n", n);
}
