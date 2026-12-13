#pragma once
#include <algorithm>
#include <string>
#include <vector>

// Audio transport work is clocked independently of rendering and window visibility.
struct SeekFade {
  int stage = 0;  // 1: fade out, 2: wait for playback restart, 3: fade in
  double t0 = 0;
  // (1.5) the command is not a jump (the sound's filters, rebuilt): no restart to wait for, the
  // sound breathes in after a short silence of its own
  bool in_place = false;
  static constexpr double kInPlaceHold = 0.06;
  // (Biel, 1/12: "o tranco do áudio") in place there is no jump to hide, so the sound has time: it
  // goes down over 160 ms and comes back over 450 ms, both eased, a breath rather than a cut
  static constexpr double kInPlaceOut = 0.16, kInPlaceIn = 0.45;
  double out_s() const { return in_place ? kInPlaceOut : .008; }
  double in_s() const { return in_place ? kInPlaceIn : .03; }
  std::vector<std::string> cmd;
  struct Step { double gain = -1; bool dispatch = false; };
  Step step(double now) {
    if (stage == 1) {
      const double k = std::clamp((now - t0) / out_s(), 0.0, 1.0);
      if (k >= 1 - 1e-9) {  // (1e-9: out_from(now, 0) lands here exactly)
        if (in_place) { stage = 3; t0 = now + kInPlaceHold; } else { stage = 2; t0 = now; }
        return {0, true};
      }
      return {in_place ? 1 - k * k * (3 - 2 * k) : 1 - k, false};
    }
    if (stage == 2) {
      if (now - t0 > 1.5) { stage = 3; t0 = now; }
      return {};
    }
    if (stage == 3) {
      const double k = std::clamp((now - t0) / in_s(), 0.0, 1.0);
      if (k >= 1) { stage = 0; in_place = false; }
      return {k * k * (3 - 2 * k), false};
    }
    return {};
  }
  // the fade out begun from `gain` (the sound where it is now), not from full
  void out_from(double now, double gain) { stage = 1; t0 = now - (1 - std::clamp(gain, 0.0, 1.0)) * out_s(); }
  unsigned timer_ms() const { return stage == 2 ? 50 : stage ? 8 : 0; }
};
