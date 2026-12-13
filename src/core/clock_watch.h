// (1.5, a report from a notebook with a 165 Hz screen and an RTX 4060, Cue 1.4.2) A film timed by
// the display (`video-sync=display-resample`, Cue's default, and what smoothing needs) on a screen
// whose timing the engine reads wrong: the picture ran ahead of the sound (9 s of film in 4 s of
// clock), the engine warned "Audio/Video desynchronisation detected!" and the sound underran. Timed
// by the sound (`video-sync=audio`) the same film on the same screen played right.
//
// The watch: while a film plays at a steady speed (not paused, not seeking, not dragged), its
// position against the wall clock, in windows of 2 s. Twice in a row 15% or more ahead of the clock
// (a film that runs ahead: a stall, a slow disk or a busy network only make it fall behind, so they
// never count), or the engine's own desync warning while it plays: the display's clock is not to be
// trusted on this screen, and the film is timed by the sound from then on.
//
// (3/12, the same day, after a closer look) The same cause does not always make the film run fast:
// with the engine on a simulated screen whose presents never wait (what a driver's "vertical sync:
// off" or "fast" does to a window), the film kept the clock's pace with its picture 0.3 s ahead of
// the sound, steadily, and the engine never warned (its warning starts at 0.5 s). So the gap itself
// is watched too: the sound's position against the picture's, every half second; the picture 0.15 s
// or more ahead of the sound for 3 s in a row, once the film has played steadily for 2 s, counts the
// same. On a screen that keeps time the gap stays within a few hundredths of a second (the engine
// bends the sound to the picture: that is what this mode is). A picture behind its sound (a slow
// computer) never counts: the sound's clock would not make it faster.
#pragma once
#include <cmath>

class ClockWatch {
 public:
  static constexpr double kWindow = 2.0;   // s of wall clock a measure takes
  static constexpr double kAhead = 1.15;   // the film's rate over the clock that counts as running ahead
  static constexpr int kStrikes = 2;       // measures in a row
  // a position this far from where the clock says (or backwards): a jump, not a drift
  static constexpr double kJump = 1.5;
  static constexpr double kGap = 0.15;     // s the picture is ahead of the sound that counts
  static constexpr double kGapFor = 3.0;   // s in a row
  static constexpr double kSettle = 2.0;   // s of steady playing before the gap is read (a start, a seek)

  void reset() { t0_ = -1; strikes_ = 0; last_t_ = -1; steady_since_ = -1; gap_since_ = -1; }
  // one reading: the wall clock (s), the film's position (s), its speed, and whether it is playing
  // steadily (the caller knows: not paused, not seeking, the film timed by the display). True once
  // the film has run ahead of the clock kStrikes measures in a row.
  bool sample(double wall, double pos, double speed, bool steady) {
    if (!steady || speed <= 0 || !std::isfinite(pos) || !std::isfinite(wall)) { reset(); return false; }
    if (last_t_ >= 0) {
      const double expect = (wall - last_t_) * speed;
      const double moved = pos - last_p_;
      // a seek, a chapter, a new file under it: start again (a drift moves a little each reading)
      if (moved < -0.05 || moved > expect * 4 + kJump) { reset(); }
    }
    last_t_ = wall; last_p_ = pos;
    if (steady_since_ < 0) steady_since_ = wall;
    if (t0_ < 0) { t0_ = wall; p0_ = pos; return false; }
    if (wall - t0_ < kWindow) return false;
    rate_ = (pos - p0_) / ((wall - t0_) * speed);
    strikes_ = rate_ >= kAhead ? strikes_ + 1 : 0;
    t0_ = wall; p0_ = pos;
    return strikes_ >= kStrikes;
  }
  double rate() const { return rate_; }  // the last measure (1: in step with the clock)

  // one reading of the gap: the sound's position minus the picture's (s; negative: the picture is
  // ahead), at the wall clock `wall`, while sample() says the film plays steadily. True once the
  // picture has stayed kGap or more ahead of the sound for kGapFor. A reading that cannot be had
  // (no sound, the engine not answering) is not a reading.
  bool gap(double wall, double g, bool steady) {
    if (!steady) { gap_since_ = -1; return false; }
    if (!std::isfinite(g) || !std::isfinite(wall) || steady_since_ < 0 || wall - steady_since_ < kSettle) return false;
    if (g > -kGap) { gap_since_ = -1; return false; }
    last_gap_ = g;
    if (gap_since_ < 0) gap_since_ = wall;
    return wall - gap_since_ >= kGapFor;
  }
  double last_gap() const { return last_gap_; }  // the last gap that counted (s)

 private:
  double steady_since_ = -1, gap_since_ = -1, last_gap_ = 0;
  double t0_ = -1, p0_ = 0, last_t_ = -1, last_p_ = 0, rate_ = 1;
  int strikes_ = 0;
};
