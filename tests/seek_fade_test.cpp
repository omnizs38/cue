#include "../src/core/seek_fade.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
  for (const double period : {.008, .010, 1. / 60, .250}) {
    SeekFade f; f.stage = 1; f.t0 = 10;
    int dispatches = 0;
    double gain = 1;
    for (int i = 0; i < 1000 && f.stage; ++i) {
      const auto s = f.step(10 + i * period);
      if (s.gain >= 0) { gain = s.gain; assert(gain >= 0 && gain <= 1); }
      dispatches += s.dispatch;
    }
    assert(dispatches == 1 && f.stage == 0 && gain == 1 && f.timer_ms() == 0);
  }
  SeekFade f; f.stage = 1; f.t0 = 1;
  assert(f.timer_ms() == 8 && f.step(1).gain == 1);
  assert(f.step(1.004).gain > .49 && f.step(1.004).gain < .51);
  assert(f.step(1.009).dispatch && f.stage == 2 && f.timer_ms() == 50);
  assert(!f.step(1.01).dispatch);  // a repeated timer cannot enqueue the seek twice
  // A playback restart releases the envelope without waiting for its watchdog.
  f.stage = 3; f.t0 = 1.02;
  assert(f.step(1.02).gain == 0);
  const double mid = f.step(1.035).gain;
  assert(mid > .49 && mid < .51);
  assert(f.step(1.06).gain == 1 && f.stage == 0);
  f = {}; assert(!f.step(20).dispatch && f.step(20).gain < 0);
  // (29/11) the fade out begins where the sound is: already silent, the command goes at once
  f.out_from(30, 0);
  { const auto s0 = f.step(30); assert(s0.gain == 0 && s0.dispatch && f.stage == 2); }
  f = {}; f.out_from(30, .5);
  { const double g = f.step(30).gain; assert(g > .49 && g < .51); }
  f = {}; f.out_from(30, 1); assert(f.step(30).gain == 1);
  // (1.5) in place (the sound's filters rebuilt, no jump): one command, a short silence of its own,
  // then the breath in, never a wait for a restart that does not come
  {
    SeekFade p; p.in_place = true; p.out_from(40, 1);
    int dispatches = 0, waits = 0;
    double gain = 1, back = -1;
    for (int i = 0; i <= 1000 && p.stage; ++i) {
      const double t = 40 + i * 0.001;
      const auto s = p.step(t);
      dispatches += s.dispatch;
      waits += p.stage == 2;
      if (s.gain >= 0) gain = s.gain;
      if (p.stage == 0 && back < 0) back = t - 40;
    }
    assert(dispatches == 1 && waits == 0 && gain == 1 && p.stage == 0 && !p.in_place);
    assert(back > SeekFade::kInPlaceOut + SeekFade::kInPlaceHold + SeekFade::kInPlaceIn - 0.002 && back < 0.75);
    // (1/12) a breath, not a cut: never more than a tenth of the level in one 8 ms step
    SeekFade q; q.in_place = true; q.stage = 1; q.t0 = 50;
    double last = 1;
    for (double t = 50; q.stage; t += 0.008) { const auto s = q.step(t); if (s.gain >= 0 && !s.dispatch) { assert(std::fabs(s.gain - last) <= 0.1); last = s.gain; } else if (s.dispatch) last = 0; }
  }
  std::puts("Seek audio envelope: timer-only dispatch, one seek, gain recovery, restart, timeout, idle at 8/10/16/250 ms and in place passed");
}
