// (1.5, Biel 6/12) A recording made in parts (OBS, the Game Bar, ShadowPlay) often keeps, as its
// first track, everything mixed (the game, the microphone, a call), and on the others each sound on
// its own. Playing all of them together (looks_like_multitrack_recording, audio_mode.h) then
// doubles every sound the first track already has. This finds, from a few seconds of each track
// (8 kHz, one channel, 16 bits: what Cue's sound helper reads), which of the other tracks the
// first one already holds, so only the first plays, plus any track it does not hold.
//
// How: a track the first one holds is in it at about the same level (a recorder adds the sources
// of a track together, each at the same volume it gives them on their own track), so the first
// track's projection on it is about 1: a = <first, other> / <other, other>. A track the first does
// not hold is unrelated to it: a stays near 0. Each other track is lined up with the first within
// kMaxLagMs first (the tracks come from one recorder, but each decoder starts on its own), and
// the windows of sound are taken from a few places of the recording, so a microphone silent for a
// while still has a chance to speak.
//
// Decisions:
//  * held: a in [kHeldLow, kHeldHigh] and the track not silent in what was heard (a stereo track
//    folded to one channel against a mono one can read up to ~1.41, hence the room above 1)
//  * not held: a below kHeldLow (or above kHeldHigh), or the track silent in every window (nothing
//    to tell: it stays in the mix, as before)
//  * only the first track is ever played alone: the decision never adds a track that was not in
//    the mix, and a film's dubs never get here (looks_like_multitrack_recording decides that first)
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace track_mix {

inline constexpr int kRate = 8000;          // samples a second (the helper's)
inline constexpr int kMaxLagMs = 60;        // how far two tracks of one recording may sit apart
inline constexpr double kHeldLow = 0.55, kHeldHigh = 1.6;
inline constexpr double kSilentRms = 40;    // about -58 dBFS: nothing heard
inline constexpr double kWindowSeconds = 8;  // each window of sound read from each track

// one window of each track: tracks[k] holds the samples of track k (k = 0 is the first track)
using Window = std::vector<std::vector<int16_t>>;

struct Verdict {
  bool known = false;          // the first track and at least one other could be heard
  std::vector<int> held;       // for each track: 1 held by the first, 0 not, -1 silent (k = 0: 1)
  std::vector<double> ratio;   // a for each track (1 for the first), for cue.log
  // what plays: the first track, and every one it does not hold (indices)
  std::vector<int> plays() const {
    std::vector<int> out;
    for (size_t k = 0; k < held.size(); ++k)
      if (k == 0 || held[k] != 1) out.push_back((int)k);
    return out;
  }
  bool first_alone() const { return known && plays().size() == 1; }
};

// the lag (in samples, -max..max) at which `b` lines up best with `a`: b[i + lag] ~ a[i]
inline int best_lag(const std::vector<int16_t>& a, const std::vector<int16_t>& b, int max_lag) {
  const size_t n = std::min(a.size(), b.size());
  if (n < (size_t)(4 * max_lag + 1)) return 0;
  // a coarse look on every 4th sample, then the exact one around it
  auto corr = [&](int lag, int step) {
    double s = 0;
    const size_t from = (size_t)max_lag, to = n - (size_t)max_lag;
    for (size_t i = from; i < to; i += (size_t)step) s += (double)a[i] * (double)b[(size_t)((long long)i + lag)];
    return s;
  };
  // (the most alike, not the most opposite: a steady tone half a period away reads as -1)
  int best = 0;
  double top = -1e300;
  for (int lag = -max_lag; lag <= max_lag; lag += 4) {
    const double c = corr(lag, 4);
    if (c > top) { top = c; best = lag; }
  }
  const int around = best;
  top = -1e300;
  for (int lag = std::max(-max_lag, around - 4); lag <= std::min(max_lag, around + 4); ++lag) {
    const double c = corr(lag, 1);
    if (c > top) { top = c; best = lag; }
  }
  return best;
}

inline double rms(const std::vector<int16_t>& v) {
  if (v.empty()) return 0;
  double s = 0;
  for (int16_t x : v) s += (double)x * x;
  return std::sqrt(s / (double)v.size());
}

// The windows heard (each with the same tracks, in the same order). Tracks that could not be read
// in a window are empty there.
inline Verdict judge(const std::vector<Window>& windows) {
  Verdict v;
  size_t n = 0;
  for (const auto& w : windows) n = std::max(n, w.size());
  if (n < 2) return v;
  const int max_lag = kMaxLagMs * kRate / 1000;
  std::vector<double> xy(n, 0), yy(n, 0);
  std::vector<bool> sounded(n, false);
  bool first_heard = false;
  for (const auto& w : windows) {
    if (w.empty() || w[0].size() < (size_t)kRate) continue;  // (less than a second of the first: nothing to compare)
    if (rms(w[0]) < kSilentRms) continue;
    first_heard = true;
    const auto& x = w[0];
    for (size_t k = 1; k < w.size(); ++k) {
      const auto& y = w[k];
      if (y.size() < (size_t)kRate || rms(y) < kSilentRms) continue;
      sounded[k] = true;
      const int lag = best_lag(x, y, max_lag);
      const size_t len = std::min(x.size(), y.size());
      for (size_t i = (size_t)max_lag; i + (size_t)max_lag < len; ++i) {
        const double b = y[(size_t)((long long)i + lag)];
        xy[k] += (double)x[i] * b;
        yy[k] += b * b;
      }
    }
  }
  if (!first_heard) return v;
  v.held.assign(n, -1);
  v.ratio.assign(n, 0);
  v.held[0] = 1;
  v.ratio[0] = 1;
  bool any = false;
  for (size_t k = 1; k < n; ++k) {
    if (!sounded[k] || yy[k] <= 0) continue;
    any = true;
    const double a = xy[k] / yy[k];
    v.ratio[k] = a;
    v.held[k] = a >= kHeldLow && a <= kHeldHigh ? 1 : 0;
  }
  v.known = any;
  return v;
}

// The answer as the helper writes it and the app reads it back: "known=1 held=1,1,0,-1"
inline std::string encode(const Verdict& v) {
  std::string s = "known=" + std::string(v.known ? "1" : "0") + " held=";
  for (size_t k = 0; k < v.held.size(); ++k) s += (k ? "," : "") + std::to_string(v.held[k]);
  return s + "\n";
}
inline bool decode(const std::string& text, Verdict& v) {
  v = {};
  if (text.size() > 400 || text.rfind("known=", 0) != 0 || text.size() < 7) return false;
  if (text[6] != '0' && text[6] != '1') return false;
  v.known = text[6] == '1';
  const size_t at = text.find(" held=");
  if (at == std::string::npos) return false;
  size_t i = at + 6;
  while (i < text.size() && text[i] != '\n') {
    int sign = 1;
    if (text[i] == '-') { sign = -1; ++i; }
    if (i >= text.size() || text[i] < '0' || text[i] > '1') return false;
    v.held.push_back(sign * (text[i] - '0'));
    ++i;
    if (i < text.size() && text[i] == ',') ++i;
    if (v.held.size() > 32) return false;
  }
  if (v.known && (v.held.size() < 2 || v.held[0] != 1)) return false;
  return true;
}

// Where to listen in a recording `dur` seconds long: a few places spread over it (never its very
// start, where a recording is often still quiet); a short one, from its start
inline std::vector<double> windows_for(double dur) {
  if (!(dur > 0) || dur < 3 * kWindowSeconds) return {0};
  std::vector<double> at;
  for (double f : {0.25, 0.55, 0.85}) at.push_back(std::max(0.0, std::min(dur - kWindowSeconds - 1, dur * f)));
  return at;
}

}  // namespace track_mix
