// A phone video's window (portrait): its bar is raised to a share of the width so the controls are
// not lost under a tall picture. The result is about 15% smaller than in the first 1.3 builds (0.72 to
// 0.94 of the width at the four sizes): the bar and its menus took too much of the picture.
#include "../src/core/ui_scale.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
  const double before[kUiSizes] = {0.72, 0.80, 0.88, 0.94};
  int checked = 0;
  for (int i = 0; i < kUiSizes; ++i) {
    const int choice = ui_size_choice(i);
    for (int cw : {405, 540, 607, 720, 810, 1080, 1440})
      for (double ar : {16.0 / 9, 2.0, 1.5, 1.25, 1.2}) {
        const int ch = (int)std::lround(cw * ar);
        for (double base : {1.0, 2.0, 3.0, 4.0}) {
          if (!compact_video_dock(base, cw, ch)) {
            // a tall but roomy window (a feed video, 4:5) keeps the film's bar, a size up until it
            // fills a share of the width (1.5, Biel's "C"): at most one step, whole or half art
            // px, and the whole bar inside 90% of the width
            const double ps = portrait_scale(base, cw, ch, choice);
            assert(ps >= base && ps <= base + 1 && std::fabs(ps * 2 - std::round(ps * 2)) < 1e-9);
            assert(ps == base || ps * kLandscapeDockW <= cw * 0.9);
            continue;
          }
          const double old_want_b = std::floor(cw * before[i] / kCompactDockW * 2) / 2;
          const double old_ps = std::max(base, std::min(old_want_b, base + 2));
          const double ps = portrait_scale(base, cw, ch, choice);
          assert(ps <= old_ps + 1e-9 && ps >= 1);                       // never bigger than before
          assert(std::fabs(ps * 2 - std::round(ps * 2)) < 1e-9);         // whole or half art px
          // a visible step down from 2 px up, about 15% (half art px allowing), also where the
          // window's own scale set it (a 4:5 or 3:4 window)
          if (old_ps >= 2) {
            // (1.5, Biel 8/12: whole art px from 2 up at the small and standard sizes; 15% of 3 px is
            // under half a pixel, and the nearer whole one may be the same 3)
            assert(ps < old_ps || (whole_size(choice) && ps >= 2));
            // within a half step; a whole one at the small and standard sizes, whole art px from 2 up
            // (1.5, Biel 8/12)
            assert(std::fabs(ps / old_ps - 0.85) <= (whole_size(choice) && ps >= 2 ? 1.0 : 0.5) / old_ps + 1e-9);
          }
        }
        ++checked;
      }
  }
  // (1.5, Biel 8/12, "C") a 4:5 feed video at 4K 175% (a 1395 x 1744 window): the film's bar at
  // 3, the size a 16:9 film has there (it was 2.5); on the notebook (Full HD 125%, 685 x 857) the
  // window is narrow and keeps the vertical video's bar, as before
  assert(portrait_scale(2.5, 1395, 1744, kDefaultUiSize) == 3.0);
  assert(compact_video_dock(2.0, 685, 857));
  // A snapped desktop window a little taller than wide keeps its regular scale.
  assert(portrait_scale(3.0, 1000, 1100, kDefaultUiSize) == 3.0);
  // a 1:1 video: its bar raised to about two thirds of the width (1.4.2, Biel's "B"); 16:9 unchanged
  assert(portrait_scale(2.5, 1675, 1675, kDefaultUiSize) == 3.0 && portrait_scale(2.5, 1675, 942, kDefaultUiSize) == 2.5);
  // (1.5, 2/12: "achei mt pequeno no notebook") a small portrait window never goes under the screen's
  // standard size while the compact dock fits its old share of the width; a big one is unchanged
  for (unsigned dpi : {96u, 120u, 144u, 192u})
    for (int i = 0; i < kUiSizes; ++i) {
      const int choice = ui_size_choice(i);
      const double share[kUiSizes] = {0.72, 0.80, 0.88, 0.94};
      for (int cw : {360, 405, 450, 540, 648, 720, 1080, 1440}) {
        const int ch = cw * 16 / 9;
        const double base = ui_scale(dpi, cw, ch, choice), floor = ui_base_scale(dpi, choice);
        const double was = portrait_scale(base, cw, ch, choice), now = portrait_scale(base, cw, ch, choice, floor);
        const double fit = std::floor(cw * share[i] / kCompactDockW * 2) / 2;
        double rule = std::max(was, std::min(floor, fit));
        // (1.5, Biel 8/12) the small and standard sizes from 2 up: the nearer whole art px (to the
        // bar's 8% of the height), in 92% of the width
        const bool whole = whole_size(choice) && rule >= 2 && rule != std::floor(rule);
        if (whole) rule = art_settle(rule, ch, cw * 0.92 / kCompactDockW);
        // (1.5, 3/12) a small notebook's phone video window: never 1 px while 1.5 holds the dock in 92% of the width
        const bool small = rule < 1.5 && floor >= 1.5 && cw * 0.92 >= 1.5 * kCompactDockW;
        assert(now >= was && now == (small ? 1.5 : rule));
        assert(now == was || now * kCompactDockW <= cw * (small || whole ? 0.92 : share[i]) + 1e-9);  // (raised: the dock still fits)
        assert(std::fabs(now * 2 - std::round(now * 2)) < 1e-9);
      }
    }
  assert(portrait_scale(ui_scale(120, 540, 960, 2), 540, 960, 2, ui_base_scale(120, 2)) == 2.0);  // (Biel's notebook: 1.5 -> 2)
  assert(portrait_scale(ui_scale(96, 1080, 1920, 2), 1080, 1920, 2, ui_base_scale(96, 2)) == portrait_scale(ui_scale(96, 1080, 1920, 2), 1080, 1920, 2));
  // the notebooks of 3/12: 1366 x 768 and 1280 x 800 at 100% (a phone video's window 340 and 355 px wide): 1.5, not 1
  assert(portrait_scale(ui_scale(96, 340, 605, 2), 340, 605, 2, ui_base_scale(96, 2)) == 1.5);
  assert(portrait_scale(ui_scale(96, 355, 632, 2), 355, 632, 2, ui_base_scale(96, 2)) == 1.5);
  std::printf("Portrait bar: %d vertical windows (9:16 to 5:6) at four sizes and four window scales, bar about 15%% smaller passed\n", checked);
}
