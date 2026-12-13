// The small interface size (1.5, Biel 9/12, 11h42, his choice "A" with a floor): the standard size a
// step down, everywhere, "a interface toda no pequeno (barra, home, menus)". 4 is 3, 3 is 2, 2 is
// 1.5, never under 1.5; where the standard is 1.5 (or less, a window too small for more), the small
// size is the same. On every screen of tools/scale_screens.h, in every window a film or a song opens
// in, while an edge is dragged, in the mini players, in music's small and wide windows, at the
// reference window (the home's Settings, the smallest windows):
//  * the small size is exactly small_of(standard) (the window's own scale, the film's bar, the
//    mini players, music's compact, Micro, strip and wide windows)
//  * the standard, large and larger sizes are what they were (a fingerprint of 182,178 values taken
//    before the change, teste-36)
//  * on Biel's 4K at 175% and the notebook's Full HD at 125%, the sizes he will see
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#define private public
#include "../src/ui/play.h"
#undef private
#include "../tools/scale_screens.h"

static void same(double small, double standard, const char* what, const char* screen, int w, int h) {
  const double want = small_of(standard);
  if (small != want) std::fprintf(stderr, "FAIL %s %s %dx%d: small %.1f, standard %.1f (want %.1f)\n", what, screen, w, h, small, standard, want);
  assert(small == want);
  // the rule itself: never over the standard, never under 1.5 when the standard has more, a whole step
  assert(small <= standard);
  if (standard >= 2) assert(small >= 1.5 && standard - small <= 1);
  if (standard <= 1.5) assert(small == standard);
  if (standard >= 3) assert(small == standard - 1);
}

int main() {
  // small_of
  assert(small_of(4) == 3 && small_of(3) == 2 && small_of(2) == 1.5 && small_of(1.5) == 1.5 && small_of(1) == 1);
  assert(small_of(7) == 6 && small_of(5) == 4);

  long checked = 0;
  for (const Screen& sc : survey_screens()) {
    const unsigned dpi = sc.dpi();
    const int aw = sc.w, ah = sc.work_h();
    // the reference window and the home's Settings floor
    same(ui_base_scale(dpi, -1), ui_base_scale(dpi, kDefaultUiSize), "base", sc.name, 0, 0);
    assert(home_floor_scale(dpi, kDefaultUiSize) == ui_base_scale_steps(dpi, -1));  // (the other sizes: as before)
    assert(home_floor_scale(dpi, -1) <= ui_base_scale(dpi, -1));  // (the small size's sheet across, in its own pixels)
    // every window of the survey, the snap layouts, square and feed videos
    std::vector<WindowCase> ws = survey_windows(sc);
    const double bs = ui_base_scale(dpi, kDefaultUiSize);
    const auto sq = video_window_size(1.0, aw, ah, (int)dpi, bs), feed = video_window_size(0.8, aw, ah, (int)dpi, bs);
    ws.push_back({"quadrado", sq.w, sq.h});
    ws.push_back({"feed", feed.w, feed.h});
    ws.push_back({"um quarto", aw / 2, ah / 2});
    ws.push_back({"um terco", aw / 3, ah});
    ws.push_back({"dois tercos", aw * 2 / 3, ah});
    for (const WindowCase& w : ws) {
      same(ui_scale(dpi, w.cw, w.ch, -1), ui_scale(dpi, w.cw, w.ch, kDefaultUiSize), "window", sc.name, w.cw, w.ch);
      same(survey_play_scale(dpi, w.cw, w.ch, -1, 0, aw), survey_play_scale(dpi, w.cw, w.ch, kDefaultUiSize, 0, aw), "bar", sc.name, w.cw, w.ch);
      checked += 2;
    }
    // dragging an edge: the width (maximized height, half of it, a 500 px strip), the height
    const int minw = (int)(240 * ui_window_base_scale(dpi, kDefaultUiSize)), minh = (int)(135 * ui_window_base_scale(dpi, kDefaultUiSize));
    for (int h : {ah, std::max(minh, ah / 2), std::min(ah, 500)})
      for (int w = minw; w <= aw; w += 24) {
        const double s2 = ui_scale(dpi, w, h, kDefaultUiSize);
        same(ui_scale(dpi, w, h, -1), s2, "window", sc.name, w, h);
        same(survey_play_scale(dpi, w, h, -1, 0, aw), survey_play_scale(dpi, w, h, kDefaultUiSize, 0, aw), "bar", sc.name, w, h);
        // the mini players (a film's and a song's card) and music's windows
        same(mini_scale(dpi, w, h, -1, false), mini_scale(dpi, w, h, kDefaultUiSize, false), "mini film", sc.name, w, h);
        same(mini_scale(dpi, w, h, -1, true), mini_scale(dpi, w, h, kDefaultUiSize, true), "mini song", sc.name, w, h);
        same(music_small_scale(dpi, w, h, -1, false), music_small_scale(dpi, w, h, kDefaultUiSize, false), "music micro", sc.name, w, h);
        same(music_small_scale(dpi, w, h, -1, true), music_small_scale(dpi, w, h, kDefaultUiSize, true), "music strip", sc.name, w, h);
        same(music_wide_scale(dpi, w, h, -1), music_wide_scale(dpi, w, h, kDefaultUiSize), "music wide", sc.name, w, h);
        same(music_compact_scale_for(dpi, ui_scale(dpi, w, h, -1), w, h, -1), music_compact_scale_for(dpi, s2, w, h, kDefaultUiSize), "music compact", sc.name, w, h);
        checked += 8;
      }
    for (int w : {aw, std::max(minw, aw / 2)})
      for (int h = minh; h <= ah; h += 24) {
        same(ui_scale(dpi, w, h, -1), ui_scale(dpi, w, h, kDefaultUiSize), "window", sc.name, w, h);
        same(survey_play_scale(dpi, w, h, -1, 0, aw), survey_play_scale(dpi, w, h, kDefaultUiSize, 0, aw), "bar", sc.name, w, h);
        checked += 2;
      }
  }

  // the standard, large and larger sizes: what they were in teste-36, value for value (the same sums
  // over the same windows and drags, taken before the change)
  {
    uint64_t hsh = 1469598103934665603ull;
    long n = 0;
    auto mix = [&](double v) {
      const int64_t q = (int64_t)std::llround(v * 4);
      for (int b = 0; b < 8; ++b) { hsh ^= (uint64_t)((q >> (8 * b)) & 0xff); hsh *= 1099511628211ull; }
      ++n;
    };
    for (const Screen& sc : survey_screens()) {
      const unsigned dpi = sc.dpi();
      const int aw = sc.w, ah = sc.work_h();
      const int minw = (int)(240 * ui_window_base_scale(dpi, kDefaultUiSize)), minh = (int)(135 * ui_window_base_scale(dpi, kDefaultUiSize));
      for (int c : {2, 0, 3}) {
        mix(ui_base_scale(dpi, c));
        for (int hh : {ah, std::max(minh, ah / 2), std::min(ah, 500)})
          for (int w = minw; w <= aw; w += 24) {
            mix(ui_scale(dpi, w, hh, c));
            mix(survey_play_scale(dpi, w, hh, c, 0, aw));
            mix(mini_scale(dpi, w, hh, c, false));
            mix(mini_scale(dpi, w, hh, c, true));
            mix(music_small_scale(dpi, w, hh, c, false));
            mix(music_small_scale(dpi, w, hh, c, true));
            mix(music_wide_scale(dpi, w, hh, c));
            mix(music_compact_scale(ui_scale(dpi, w, hh, c), w, hh, c, ui_base_scale(dpi, c)));
          }
        for (int w : {aw, std::max(minw, aw / 2)})
          for (int hh = minh; hh <= ah; hh += 24) {
            mix(ui_scale(dpi, w, hh, c));
            mix(survey_play_scale(dpi, w, hh, c, 0, aw));
          }
      }
    }
    if (hsh != 0x785d236d4de0f95full || n != 182178) std::fprintf(stderr, "FAIL the other sizes changed: %016llx %ld\n", (unsigned long long)hsh, n);
    assert(hsh == 0x785d236d4de0f95full && n == 182178);  // (1.5, 10/12: the mini players at 1.4.2's pixel)
  }

  // Biel's 4K at 175% (the work area 3840 x 2076): the bar and the window's own scale, small / standard
  {
    const unsigned dpi = 168;
    auto bar = [&](int w, int h, int c) { return survey_play_scale(dpi, w, h, c, 0, 3840); };
    assert(bar(3840, 2076, -1) == 3 && bar(3840, 2076, 2) == 4);  // maximized
    assert(bar(2573, 1447, -1) == 2 && bar(2573, 1447, 2) == 3);  // a film's window
    assert(bar(1920, 2076, -1) == 2 && bar(1920, 2076, 2) == 3);  // half the screen (it was 3 and 3)
    assert(bar(1280, 2076, -1) == 2 && bar(1280, 2076, 2) == 3);  // a third (it was 3 and 3)
    assert(bar(1920, 1038, -1) == 2 && bar(1920, 1038, 2) == 3);  // a quarter
    assert(bar(981, 1744, -1) == 2 && bar(981, 1744, 2) == 3);    // a phone video
    assert(bar(800, 450, -1) == 1.5 && bar(800, 450, 2) == 2);    // the smallest window (it was 2 and 2)
    assert(ui_scale(dpi, 2573, 1447, -1) == 2 && ui_scale(dpi, 3840, 2076, -1) == 3);  // the home
  }
  // the notebook's Full HD at 125% (1920 x 1020): the small size 1.5 everywhere, as before
  {
    const unsigned dpi = 120;
    for (auto wh : {std::pair{1920, 1020}, {1286, 724}, {960, 1020}, {640, 1020}, {960, 510}, {482, 857}, {640, 360}})
      assert(survey_play_scale(dpi, wh.first, wh.second, -1, 0, 1920) == 1.5 && ui_scale(dpi, wh.first, wh.second, -1) == 1.5);
  }
  std::printf("small_size_test: %ld sizes on %zu screens (windows, snap layouts, drags, mini players, music), the small size the standard a step down, never under 1.5; the standard, large and larger sizes as they were (182178 values)\n",
              checked, survey_screens().size());
}
