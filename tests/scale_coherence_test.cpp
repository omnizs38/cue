// The bar's size from one window to the next (1.5, Biel 9/12: "não parece que a interface e a escala
// acompanham ... fica gigante"; "uma análise bem completa, também em outras resoluções, como 1080
// por 1920"). On every screen of tools/scale_screens.h (Full HD to 5K, notebooks, tablets,
// ultrawides, monitors on end) and in every window a film opens in there (maximized, full screen,
// half the screen, the smallest, a film's, a phone video's, a square video's, a 4:5 feed video's,
// a monitor on end's top half):
//  * the four sizes in order in every window (small <= standard <= large <= larger)
//  * a window that fits inside another never has the bigger bar, at the small and standard sizes
//  * a raised bar (a half window, a phone, square or feed video) never past the bar of a window
//    that is only wider (wide_twin_scale)
//  * whole art px from 2 up at the small and standard sizes
// and on Biel's 4K at 175% the sizes he saw and chose.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#define private public
#include "../src/ui/play.h"
#undef private
#include "../tools/scale_screens.h"

struct Win { std::string name; int w, h; };

static double film_scale(const Screen& sc, const Win& w, int choice) {
  const double s = ui_scale(sc.dpi(), w.w, w.h, choice);
  return survey_play_scale(sc.dpi(), w.w, w.h, choice, s, sc.w);
}

int main() {
  int windows = 0, pairs = 0;
  for (const Screen& sc : survey_screens()) {
    std::vector<Win> ws;
    for (const WindowCase& wc : survey_windows(sc))
      if (!wc.home) ws.push_back({wc.name, wc.cw, wc.ch});
    const int aw = sc.w, ah = sc.work_h();
    const double bs = ui_base_scale(sc.dpi(), kDefaultUiSize);
    const auto sq = video_window_size(1.0, aw, ah, (int)sc.dpi(), bs), feed = video_window_size(0.8, aw, ah, (int)sc.dpi(), bs);
    ws.push_back({"quadrado 1:1", sq.w, sq.h});
    ws.push_back({"feed 4:5", feed.w, feed.h});
    // (9/12) the snap layouts of Windows 11: a quarter, a third, two thirds
    ws.push_back({"um quarto", aw / 2, ah / 2});
    ws.push_back({"um terco", aw / 3, ah});
    ws.push_back({"dois tercos", aw * 2 / 3, ah});
    for (const Win& w : ws) {
      ++windows;
      double prev = 0;
      for (int i = 0; i < kUiSizes; ++i) {
        const int choice = ui_size_choice(i);
        const double ps = film_scale(sc, w, choice);
        if (ps < prev) std::fprintf(stderr, "FAIL order %s %s %s %.1f < %.1f\n", sc.name, w.name.c_str(), kSizeNames[i], ps, prev);
        assert(ps >= prev);
        prev = ps;
        if (whole_size(choice) && ps >= 2) assert(ps == std::floor(ps));
        // never past a window that is only wider (the same height, 16:9)
        const double twin = wide_twin_scale(sc.dpi(), w.w, w.h, choice), own = ui_scale(sc.dpi(), w.w, w.h, choice);
        if (ps > std::max(own, twin)) std::fprintf(stderr, "FAIL twin %s %s %s %.1f > %.1f\n", sc.name, w.name.c_str(), kSizeNames[i], ps, twin);
        assert(ps <= std::max(own, twin));
      }
    }
    // a window inside another: never the bigger bar (the small and the standard sizes)
    for (const Win& a : ws)
      for (const Win& b : ws) {
        if (&a == &b || a.w > b.w || a.h > b.h) continue;
        ++pairs;
        for (int i = 0; i < 2; ++i) {
          const double pa = film_scale(sc, a, ui_size_choice(i)), pb = film_scale(sc, b, ui_size_choice(i));
          // (none known since the staircase, 9/12)
          const bool known = false;
          if (pa > pb && !known)
            std::fprintf(stderr, "FAIL inside %s %s: %s (%dx%d) %.1f > %s (%dx%d) %.1f\n", sc.name, kSizeNames[i], a.name.c_str(), a.w, a.h, pa,
                         b.name.c_str(), b.w, b.h, pb);
          assert(pa <= pb || known);
        }
      }
  }
  assert(windows > 200 && pairs > 300);

  // (9/12) dragging an edge, on every screen and size: the width with the height held (maximized,
  // half of it, a 500 px strip), the height with the width held, and in proportion (16:9, 1:1,
  // 9:16, 4:5): the bar never steps back; and the small size never at 1 where the standard has 2
  int sweeps = 0;
  for (const Screen& sc : survey_screens()) {
    const unsigned dpi = sc.dpi(); const int aw = sc.w, ah = sc.work_h();
    const int minw = (int)(240 * ui_window_base_scale(dpi, kDefaultUiSize)), minh = (int)(135 * ui_window_base_scale(dpi, kDefaultUiSize));
    for (int i = 0; i < kUiSizes; ++i) {
      const int c = ui_size_choice(i);
      auto bar = [&](int w, int h) { return survey_play_scale(dpi, w, h, c, 0, aw); };
      auto check = [&](const char* what, int w, int h, double& prev) {
        const double v = bar(w, h);
        if (v < prev) std::fprintf(stderr, "FAIL back %s %s %s at %dx%d: %.1f after %.1f\n", sc.name, kSizeNames[i], what, w, h, v, prev);
        assert(v >= prev);
        prev = v;
        if (i == 0 && v < 1.5 && bar(w, h) < 1.5 && survey_play_scale(dpi, w, h, kDefaultUiSize, 0, aw) >= 2) {
          std::fprintf(stderr, "FAIL small at 1 %s %dx%d\n", sc.name, w, h);
          assert(false);
        }
      };
      for (int h : {ah, std::max(minh, ah / 2), std::min(ah, 500)}) { double p = 0; for (int w = minw; w <= aw; w += 24) check("width", w, h, p); ++sweeps; }
      for (int w : {aw, std::max(minw, aw / 2)}) { double p = 0; for (int h = minh; h <= ah; h += 24) check("height", w, h, p); ++sweeps; }
      for (double ar : {16.0 / 9, 1.0, 9.0 / 16, 0.8}) {
        double p = 0;
        for (int w = minw; w <= aw; w += 24) { const int h = (int)(w / ar); if (h > ah) break; if (h >= minh) check("proportion", w, h, p); }
        ++sweeps;
      }
    }
  }

  // (9/12) a menu open while the window is dragged ends where opening it there puts it: "..." takes
  // the buttons the bar folds into it; a menu whose button folded hangs from "...", and goes back
  // over its button when that returns (Full HD at 100%, the small size)
  {
    auto open = [&](PlayView& p, int which, int w, int h) {
      const double s = ui_scale(96, w, h, -1);
      p.in.dur = 5400; p.in.time = 100; p.in.subs = {Track{1, "sub", "por", "", "subrip"}}; p.in.sid = 1; p.in.kind = SubKind::Text;
      p.set_base_scale(s); p.resize(w, h, survey_play_scale(96, w, h, -1, s, 1920));
      double t = 1; p.reset(t); p.changed(t);
      for (int k = 0; k < 10; ++k) { p.activity(t); t += 1 / 60.; p.tick(t, 1 / 60.); }
      p.open_panel_for_preview(which, t);
      for (int k = 0; k < 30; ++k) { p.activity(t); t += 1 / 60.; p.tick(t, 1 / 60.); p.take_actions(); }
    };
    // made narrower (the bar folds: "..." takes buttons); narrower still and then shorter (a smaller
    // bar has room again: a button that went into "..." comes back, and its menu with it)
    struct Path { std::vector<std::pair<int, int>> steps; std::vector<int> menus; };
    std::vector<Path> paths(2);
    for (int w = 1920; w >= 700; w -= 20) paths[0].steps.push_back({w, 1032});
    paths[0].menus = {3, 9, 14};
    for (int w = 1920; w >= 480; w -= 40) paths[1].steps.push_back({w, 1032});
    for (int h = 1032; h >= 632; h -= 40) paths[1].steps.push_back({480, h});
    paths[1].menus = {9, 12, 13, 14};
    for (const Path& path : paths)
      for (int which : path.menus) {
        PlayView kept; open(kept, which, 1920, 1032);
        double t = 2;
        for (auto [w, h] : path.steps) {
          const double s = ui_scale(96, w, h, -1);
          kept.set_base_scale(s); kept.resize(w, h, survey_play_scale(96, w, h, -1, s, 1920));
          for (int k = 0; k < 4; ++k) { kept.activity(t); t += 1 / 60.; kept.tick(t, 1 / 60.); kept.take_actions(); }
        }
        for (int k = 0; k < 30; ++k) { kept.activity(t); t += 1 / 60.; kept.tick(t, 1 / 60.); kept.take_actions(); }
        PlayView fresh; open(fresh, which, path.steps.back().first, path.steps.back().second);
        const Layer &a = kept.layers[PlayView::L_PANEL], &b = fresh.layers[PlayView::L_PANEL];
        if (a.x != b.x || a.y != b.y || a.c.w != b.c.w || a.c.h != b.c.h) std::fprintf(stderr, "FAIL menu %d after the drag: %d,%d %dx%d, opened there %d,%d %dx%d\n", which, a.x, a.y, a.c.w, a.c.h, b.x, b.y, b.c.w, b.c.h);
        assert(a.x == b.x && a.y == b.y && a.c.w == b.c.w && a.c.h == b.c.h);
      }
  }

  // Biel's 4K at 175%: half the screen at the standard size 3 (4 in teste-34, "ficou gigante"; 3.5
  // before whole px); maximized 4 and 3; a phone video's at the small size 2. (9/12, 11h42, his
  // choice "A": the small size a step under the standard everywhere, so half the screen is 2 at the
  // small size, as the film's window beside it; it was 3, the standard's, bigger than the film's 2)
  const unsigned dpi = 168;
  auto at = [&](int w, int h, int choice) { return survey_play_scale(dpi, w, h, choice, ui_scale(dpi, w, h, choice), 3840); };
  assert(at(1920, 2076, kDefaultUiSize) == 3 && at(1900, 2068, kDefaultUiSize) == 3 && at(1920, 2076, -1) == 2);
  assert(at(2573, 1447, kDefaultUiSize) == 3 && at(2573, 1447, -1) == 2 && at(1280, 2076, -1) == 2);
  assert(at(3840, 2076, kDefaultUiSize) == 4 && at(3840, 2076, -1) == 3);
  assert(at(981, 1744, -1) == 2 && at(981, 1744, kDefaultUiSize) == 3);
  // (9/12) the "one third" snap layout at the standard size 3, as half the screen (it was 4)
  assert(at(1280, 2076, kDefaultUiSize) == 3);
  // a monitor on end, Full HD at 100%: a film opens across 90% of the width (two thirds left a
  // 723 x 407 window, its bar a fifth of the height); maximized, the standard size 3 (it was 3.5)
  { const auto f = video_window_size(16.0 / 9, 1080, 1872, 96, ui_base_scale(96, kDefaultUiSize)); assert(f.w == 972 && f.h == 547); }
  assert(survey_play_scale(96, 1080, 1872, kDefaultUiSize, ui_scale(96, 1080, 1872, kDefaultUiSize), 1080) == 3);
  std::printf("scale_coherence_test: %d windows on %zu screens (the snap layouts too), %d pairs inside one another, %d drags: sizes in order, no smaller window with the bigger bar, no step back, no small size at 1 beside a standard 2; menus follow the bar as it folds\n",
              windows, survey_screens().size(), pairs, sweeps);
}
