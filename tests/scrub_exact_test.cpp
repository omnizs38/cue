// (1.5, Biel 30/11: dragging the timeline "fica dando umas puladinhas") a fast hand gets the quick
// keyframe pictures; a slow hand, or one resting while it still holds, the exact frame under it.
// Music never asks for either while dragging (one exact jump on release, as before).
#define private public
#include "../src/ui/play.h"
#undef private
#include <cassert>
#include <cstdio>

int main() {
  int n = 0;
  for (bool audio : {false, true}) {
    PlayView p;
    p.in.audio_only = audio;
    p.in.dur = 2 * 3600;  // a two-hour film: a pixel is several seconds
    p.resize(1280, 720, 2);
    p.reset(0);
    for (int i = 0; i < 60; ++i) p.tick(i / 60.0, 1.0 / 60);
    const auto& dock = p.layers[PlayView::L_DOCK];
    const int left = dock.x + 130, right = dock.x + dock.c.w - 130, y = dock.y + 56;
    int quick = 0, exact = 0, commit = 0;
    double last_exact = -1;
    auto count = [&] {
      for (auto a : p.take_actions()) {
        quick += a.a == PA::SeekAbs;
        if (a.a == PA::SeekScrubExact) { ++exact; last_exact = a.v; }
        commit += a.a == PA::SeekAbsExact;
      }
    };
    double t = 1;
    p.take_actions();
    p.mouse_move(left, y, t);
    p.mouse_down(left, y, t);
    count();
    // fast: across the whole film in a third of a second
    for (int i = 1; i <= 20; ++i) {
      t += 1 / 60.0;
      p.tick(t, 1 / 60.0);
      p.mouse_move(left + (right - left) / 2 * i / 20, y, t);
      count();
    }
    if (audio) assert(quick == 0 && exact == 0);
    else assert(quick > 5 && exact == 0);
    ++n;
    // resting, still held: the exact frame under the hand, once
    const int before = exact;
    for (int i = 0; i < 12; ++i) { t += 1 / 60.0; p.tick(t, 1 / 60.0); count(); }
    if (!audio) assert(exact == before + 1 && last_exact == p.scrub_t_);
    else assert(exact == 0);
    ++n;
    for (int i = 0; i < 30; ++i) { t += 1 / 60.0; p.tick(t, 1 / 60.0); count(); }
    assert(exact == (audio ? 0 : before + 1)); ++n;  // (not again while it rests)
    // slow: a pixel at a time, the exact frame each time (no keyframe hops behind the hand)
    const int q0 = quick, e0 = exact;
    const int x0 = left + (right - left) / 2;
    for (int i = 1; i <= 20; ++i) {
      t += 0.1;
      p.tick(t, 0.1);
      p.mouse_move(x0 + i, y, t);
      count();
    }
    if (!audio) assert(exact - e0 >= 18 && quick == q0);
    else assert(exact == 0 && quick == 0);
    ++n;
    // let go: one exact jump, as always
    p.mouse_up(x0 + 20, y, t);
    count();
    assert(commit == 1); ++n;
  }
  std::printf("Timeline drag: fast hand quick keyframe pictures, slow or resting hand the exact frame, music neither, one exact jump on release (%d checks) passed\n", n);
}
