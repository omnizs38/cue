// Persisted IDs: -1 small, 2 standard ("medium" in the code; the default), 0 large, 3 larger (1 was the old 1.5x "larger": read as 3).
constexpr int kDefaultUiSize = 2;
#pragma once
#include <algorithm>
#include <cmath>
constexpr int kUiSizes = 4;
inline int ui_size_index(int choice) { return choice == -1 ? 0 : choice == 2 ? 1 : (choice == 3 || choice == 1) ? 3 : 2; }
inline int ui_size_choice(int index) { constexpr int choices[] = {-1, 2, 0, 3}; return choices[std::clamp(index, 0, kUiSizes - 1)]; }
inline int next_ui_size(int choice, int direction) { return ui_size_choice(ui_size_index(choice) + direction); }

// The interface scale (physical px per art px). A pure function of DPI, window and choice: the
// same window always gets the same size, whatever happened before (no hysteresis), so a video
// never opens at one size and "corrects" itself later.
//   - it grows with the window: in step with it up to a roomy window (1.4x the reference of
//     1280 DIPs wide), then at half the rate, so full screen is a little bigger than the
//     window without taking over the picture (for every choice);
//   - width leads (the dock is a row): a 2.39:1 window is as wide as its 16:9 neighbour and
//     gets the same controls; the height only holds it back when it is under 520 DIPs per 1280 of width (wider than 2.46:1);
//   - a squarer window is measured by its area (as a 16:9 window of the same area), within
//     what its width holds (1000 DIPs per reference step), so 4:3 and 1:1 video keep their size;
//   - the four choices are proportions of that (0.5, 0.75, 1, 1.25: steps of a quarter, so at
//     the reference window they land exactly on 1, 1.5, 2 and 2.5 px per art px), on whole or
//     half art px so the pixel font stays as even as it can be;
//   - every step is at least half an art px bigger than the one before, at any window: a size
//     that looks the same as its neighbour would feel broken;
//   - a window too small for the design canvas (320 x 180 art px) holds it down.
// The base is Windows' own scale (it already weighs pixel density and viewing distance per
// display); the window factor reaches 6x the reference, so a 5K or 8K screen at 100% still
// grows its controls instead of stopping at 4K's.
// choice: persisted id: -1 small, 2 medium, 0 large, 3 larger.
// (1.5, 8/12, the author: "a melhor UI/UX possível, qualidade Apple") From 2 up, whole art px
// only: at 2.5 or 3.5 the pixel font's strokes alternate 2 and 3 px (or 3 and 4), letters uneven
// side by side. A half step's two whole neighbours: the one whose bar (about 41 art px high) takes
// nearer 8% of the window's height, the share it has on the author's 4K at 175% (8.5% in a film's
// window, 7.9% maximized); the larger one only where `cap` (the room the rule has) allows it.
// Below 2, half steps stay (from 1 the next whole step is twice the size). The small and the
// standard sizes only: "grande" and "maior" keep their half steps, the only way four sizes stay
// apart between 2 and 3 art px (whole, "maior" took a quarter of a notebook's film window)
// (1.5, Biel 9/12: "ficou gigante", the half window at 4) Where Cue raises the bar above the
// window's own scale (a half window or a square or a phone video: portrait_scale; music framed
// close or small: music_*_scale), a half step goes DOWN (art_floor): the raise already made it
// bigger, and the nearer-to-8% rule took a tall window's bar a step past it (3.5 -> 4 on his 4K,
// the bar across 80% of the width, bigger than in the wider film window beside it). The window's
// own scale keeps art_settle
constexpr double kBarArtH = 41, kBarShare = 0.08;
inline bool whole_size(int choice) { return ui_size_index(choice) <= 1; }
inline double art_settle(double v, int ch, double cap) {
  if (v < 2 || std::fabs(v - std::round(v)) < 1e-9) return v;
  const double lo = std::floor(v), hi = std::ceil(v);
  if (hi > cap + 1e-9 || ch <= 0) return lo;
  auto off = [&](double x) { return std::fabs(kBarArtH * x / ch - kBarShare); };
  return off(hi) < off(lo) ? hi : lo;
}
inline double art_floor(double v) { return v < 2 ? std::floor(v * 2 + 1e-9) / 2 : std::floor(v + 1e-9); }
inline double art_down(double v) { return v > 2 ? std::max(2.0, std::ceil(v - 1 - 1e-9)) : std::max(1.0, v - 0.5); }
inline double art_next(double v) { return v < 1.5 ? v + 0.5 : v < 2 ? 2.0 : std::floor(v + 1e-9) + 1; }

// (1.5, Biel 9/12, 11h42: his choice "A", with a floor) The small size is the standard one a step
// down, in every window and in all that is drawn in it (the bar, the home, the menus, music, the
// mini players): 4 is 3, 3 is 2, 2 is 1.5, and never under 1.5 (letters of 7 px under it); where
// the standard is 1.5 or less already, the small one is the same. It had rules of its own: equal to
// the standard in some windows, two steps under it in others, so it could not be foreseen (on his 4K
// at 175% the film's window, the bigger one, had a smaller bar than the half screen beside it).
// Taken from the standard, it keeps all of the standard's coherence: it only grows with the window,
// a window inside another never has a bigger one (scale_coherence_test). Before it: the option C of
// 9/12 (1.5 rather than 1 where the standard had 2 or more), now part of this rule
inline double small_of(double standard) { return standard <= 1.5 + 1e-9 ? standard : art_down(standard); }
inline bool small_size(int choice) { return ui_size_index(choice) == 0; }

inline double ui_scale_at(unsigned dpi, double k, int choice) {
  if (dpi < 48) dpi = 96;
  static const double mult[kUiSizes] = {0.5, 0.75, 1.0, 1.25};  // pequena, padrão, grande, maior
  const double v = dpi / 48.0 * k * mult[ui_size_index(choice)] * 2;  // (in half art px)
  // (1.5, Biel 3/12) an ideal exactly between a half and a whole step takes the whole one, from 2 up:
  // 2.25 (Full HD at 150% in every window, and at 125% maximized or full screen) was 2.5, a half
  // pixel (the pixel font's strokes 2 or 3 px wide) and controls a quarter bigger on the screen than
  // on Biel's 4K at 175%; on 2 they are in its proportion and whole
  if (std::fabs(v - std::floor(v) - 0.5) < 1e-6 && std::fmod(std::floor(v), 2.0) == 0 && std::floor(v) / 2 >= 2)
    return std::floor(v) / 2;
  return std::max(1.0, std::round(v) / 2);
}
// The scale of the smallest windows (the reference size): what minimum window sizes use.
inline double ui_base_scale_steps(unsigned dpi, int choice) {
  // (whole from 2 up, as in the reference window: 1280 x 720 DIPs)
  const double v = ui_scale_at(dpi, 1.0, choice);
  return whole_size(choice) ? art_settle(v, (int)std::lround(720.0 * (dpi < 48 ? 96 : dpi) / 96), 1e9) : v;
}
// (the small size: the standard's, a step down: small_of)
inline double ui_base_scale(unsigned dpi, int choice) {
  if (small_size(choice)) return small_of(ui_base_scale_steps(dpi, kDefaultUiSize));
  return ui_base_scale_steps(dpi, choice);
}
// The smallest windows' limits (WM_GETMINMAXINFO): the reference scale on half steps, as before
// whole art px (1.5, 8/12). The rule changes the pixels inside a window, not how small it goes: at
// 175% the smallest film's window stays 800 x 450 px, now at 2 inside (it was 2.5)
inline double ui_window_base_scale(unsigned dpi, int choice) { return ui_scale_at(dpi, 1.0, choice); }
inline double ui_scale_steps(unsigned dpi, int cw, int ch, int choice) {
  if (dpi < 48) dpi = 96;
  double dw = cw * 96.0 / dpi, dh = ch * 96.0 / dpi;  // the window in DIPs
  double k = std::min(dw / 1280.0, dh / 520.0);
  // a squarer window (4:3, 1:1 video) is not a smaller one: at the same area as a 16:9 window it
  // gets the same controls, as long as its width still holds the bar comfortably
  k = std::max(k, std::min(std::sqrt(dw * dh / (1280.0 * 720.0)), dw / 1000.0));
  k = std::clamp(k, 1.0, 6.0);
  // past the size of a roomy window (1.4x the reference) the controls grow at half the rate:
  // in full screen they get bigger than in the window, but less than the picture does
  if (k > 1.4) k = 1.4 + 0.5 * (k - 1.4);
  double s = 0;
  const double room = std::min(cw / 320.0, ch / 180.0);  // (the design canvas: 320 x 180 art px)
  for (int i = 0; i <= ui_size_index(choice); ++i) {
    double si = ui_scale_at(dpi, k, ui_size_choice(i));
    s = i ? std::max(si, i <= 1 ? art_next(s) : s + 0.5) : si;
    // (the height of a 16:9 window of the same width at least: width leads, a 2.39:1 window gets
    // the controls of the 16:9 one)
    if (i <= 1) s = art_settle(s, std::max(ch, (int)std::lround(cw * 9.0 / 16)), room);
    // (1.5, Biel 3/12, his choice "B") the standard size is never 1.5, the half pixel the pixel font
    // shows most (strokes 1 or 2 px wide): a window at 100% that held it gets 2, whole, as the
    // maximized window on the same screen already had (the sizes above it step up with it)
    if (i == 1 && s == 1.5) s = 2.0;
  }
  double fit = std::floor(room * 2) / 2;
  if (fit >= 2 && whole_size(choice)) fit = std::floor(fit);  // (whole from 2 up)
  return std::max(1.0, std::min(s, std::max(1.0, fit)));
}
inline double ui_scale(unsigned dpi, int cw, int ch, int choice) {
  if (small_size(choice)) return small_of(ui_scale_steps(dpi, cw, ch, kDefaultUiSize));
  return ui_scale_steps(dpi, cw, ch, choice);
}
// The smallest pixel the home's Settings, a sheet across, may take before it turns into a column
// (PlayInput::home_floor_s): the smallest interface size's on this screen. As it was for the sizes
// the rule above leaves alone; at the small size, never over that size's own pixel at the reference
// window (at 175% the small size is 1.5 there, under the floor's 2: the sheet turned into a column
// at once)
inline double home_floor_scale(unsigned dpi, int choice) {
  const double was = ui_base_scale_steps(dpi, -1);
  return small_size(choice) ? std::min(was, ui_base_scale(dpi, -1)) : was;
}

// The scale a song's window is told apart at (which of music's compositions: music_frame_for):
// the chosen size's, but never past the default size's (16/11). The compositions are told apart
// by the room in art px, and the large sizes' bigger pixel made every window "small" there: at
// "larger" even a 1920 x 1080 window was the Compacto, without the song's name; and as that pixel
// steps up with a growing window, the name came and went while the window was resized. What the
// composition draws keeps the chosen size.
inline double music_frame_scale(unsigned dpi, int cw, int ch, int choice) {
  return std::min(ui_scale(dpi, cw, ch, choice), ui_scale(dpi, cw, ch, kDefaultUiSize));
}

// Portrait windows recompose the controls into a compact dock about this many px of art wide.
constexpr int kCompactDockW = 204;
// Instead of stretching that dock across the whole width at the landscape scale (tiny icons),
// a portrait window raises the scale until the dock fills a share of the width that follows
// the chosen size: narrower than the window, and bigger.
// The landscape dock's width in px of art (with the subtitles and audio buttons).
constexpr int kLandscapeDockW = 372;
// Clear portrait proportions (through 3:4) keep the compact composition even when
// the screen/size choice leaves a wide art canvas. Near-square desktop windows
// (Windows Snap) only compact when the controls actually lack horizontal room.
constexpr int kRegularDockRoom = kLandscapeDockW + 28;
inline bool compact_video_dock(double s, int cw, int ch) {
  return ch >= cw * (4.0 / 3.0) || (ch >= cw * 1.15 && cw / s < kRegularDockRoom);
}
// A vertical video's bar: about 15% smaller than the rule that sizes it (on a phone video the bar
// and its menus took too much of the picture), in half art px; from 2 px up always at least one
// half step down; never under 1.
constexpr double kPortraitShrink = 0.85;
inline double portrait_shrink(double ps) {
  // (to the half step below unless the one above is within a quarter of it: rounding to the
  // nearest went up too often at large scales, 4.5 -> 4 is only 11% off)
  double shrunk = std::floor(ps * kPortraitShrink * 2 + 0.25) / 2;
  if (shrunk >= ps && ps >= 2) shrunk = ps - 0.5;
  return std::max(1.0, shrunk);
}
// floor (1.5): the screen's standard size for the choice (ui_base_scale). A small portrait window (a
// vertical video on a notebook) has a small window scale, and the 15% off took a whole half step
// from it: the bar came out tiny (Biel, 2/12, "achei mt pequeno no notebook"). It never goes under
// the standard size as long as the compact dock still fits the share of the width it had before
// the 15% off; a bigger window, already over it, is unchanged.
inline double portrait_raise(double s, int cw, int ch, int choice, double floor) {
  if (cw <= 0) return s;
  if (ch >= cw * 1.15 && !compact_video_dock(s, cw, ch)) {
    // (1.5, Biel 8/12, his choice "C") a feed video (4:5) in a window wide enough for the film's bar:
    // that bar, but a size up until it fills a share of the width (the medium size's 80%: at 4K
    // 175% its 1395 px window gets 3, the size a 16:9 film has on that screen; it had 2.5, "ficou
    // muito enxuta"). At most one step up; well under 0.9, so the whole bar fits and nothing folds
    static const double tall[kUiSizes] = {0.68, 0.80, 0.86, 0.88};
    const double want = std::floor(cw * tall[ui_size_index(choice)] / kLandscapeDockW * 2) / 2;
    const double r0 = std::max(s, std::min(want, s + 1));
    return whole_size(choice) ? art_floor(r0) : r0;
  }
  if (ch < cw * 1.15) {
    // a squarish window (1:1 video, 4:3 easing in from 0.75, and a little taller than wide up to
    // 1.15): the landscape dock, but raised until it fills a share of the width, so the controls
    // are not lost under a tall picture. (1.4.2: the shares went up, the medium size's from 0.67
    // to 0.89, a step of art px bigger at 1:1; and a window a little taller than wide gets the
    // same, no longer the vertical video's 15% off: Biel, the bar was small under a 1:1 video.
    // Then, the same day, a step back: in a bigger window 0.89 made the bar 88% of the width and
    // its menus huge; the medium size's 0.70 keeps it about two thirds, Biel's choice "B")
    double t = std::clamp((ch / (double)cw - 0.75) / 0.25, 0.0, 1.0);
    if (t <= 0) return s;
    static const double sq[kUiSizes] = {0.60, 0.70, 0.78, 0.84};  // (well under 0.9: the whole bar fits, nothing folds)
    double want = cw * sq[ui_size_index(choice)] * t / kLandscapeDockW;
    const double r0 = std::max(s, std::min(std::floor(want * 2) / 2, s + 1.5));
    return whole_size(choice) ? art_floor(r0) : r0;
  }
  static const double share[kUiSizes] = {0.72, 0.80, 0.88, 0.94};
  double want = cw * share[ui_size_index(choice)] / kCompactDockW;
  double ps = std::max(s, std::min(std::floor(want * 2) / 2, s + 2));  // whole or half art px, like the medium size
  // then 15% off, whatever set it: the share above, or the window's own scale (a wider portrait
  // window, 4:5 or 3:4, is big enough for its own scale to be the larger one)
  const double shrunk = portrait_shrink(ps);
  if (floor <= 0) return whole_size(choice) ? art_floor(shrunk) : shrunk;
  const double fit = std::floor(cw * share[ui_size_index(choice)] / kCompactDockW * 2) / 2;
  const double r = std::max(shrunk, std::min(floor, fit));
  // (1.5, Biel 3/12) a phone video on a small notebook (1366 x 768, 1280 x 800 at 100%: a window
  // about 340 px wide) never goes down to 1 px (words 7 px high, buttons 16): 1.5 while the dock
  // holds in 92% of the width
  if (r < 1.5 && floor >= 1.5 && cw * 0.92 >= 1.5 * kCompactDockW) return 1.5;
  return whole_size(choice) ? art_floor(r) : r;
}

// The scale of a 16:9 window as tall as this one, on the same screen: what a window that is only
// wider gets. A raised bar (a half window, a phone, square or feed video) never goes past it.
inline double wide_twin_scale(unsigned dpi, int cw, int ch, int choice) {
  return ui_scale(dpi, std::max(cw, (int)std::lround(ch * 16.0 / 9)), ch, choice);
}
// (1.5, Biel 9/12: "não parece que a interface e a escala acompanham") `ceiling`: wide_twin_scale.
// A narrower window never gets a bigger bar than a wider one of the same height: the raises above
// once took a half window's bar past the maximized window's beside it (the small size at 2560 x
// 1440, 100%: 2 in half the screen, 1.5 maximized; "grande" at 1920 x 1200: 3.5 and 3)
inline double portrait_scale(double s, int cw, int ch, int choice, double floor = 0, double ceiling = 0) {
  const double r = portrait_raise(s, cw, ch, choice, floor);
  return ceiling > 0 ? std::max(s, std::min(r, ceiling)) : r;
}

// A film's bar in a window cw x ch, by the rules above (the window's own scale, raised for a tall,
// square or half window, never past a wider window's)
inline double film_bar_raw(unsigned dpi, int cw, int ch, int choice) {
  return portrait_scale(ui_scale(dpi, cw, ch, choice), cw, ch, choice, ui_base_scale(dpi, choice), wide_twin_scale(dpi, cw, ch, choice));
}
// (1.5, Biel 9/12, the fine-tooth pass: "a barra não pode pular para frente e para trás") The film's
// bar as one staircase along the width. Its three raises (a tall window, a nearly square one, one
// lying down), each rounded its own way, took it back and forth as an edge was dragged: on his 4K
// at 175%, the standard size, 3 at 1000 px wide, 4 at 1280 (the "one third" snap layout, bigger
// than half the screen's 3), 3 at 1600, 4 at 2200; the small size 3, 2, 3, 2, 3, 2, 3 from 1000 to
// 2600 px; 338 steps back over 512 drags of 34 screens. At the window's height, the bar of every
// width from the narrowest window (min_w) to the widest the monitor holds (max_w), every 4 px, is
// pooled into the nearest staircase that never steps back (pool adjacent violators), then put on
// the grid: whole from 2 up at the small and standard sizes, half steps otherwise; a tie goes down.
// None steps back now, in width, height or proportion, and no window inside another has the bigger
// bar (the snap layouts of Windows 11 too); his 4K keeps every size it had (scale_coherence_test)
inline double film_bar_scale(unsigned dpi, int cw, int ch, int choice, int min_w, int max_w) {
  // (the small size: the standard's staircase, a step down: small_of)
  if (small_size(choice)) return small_of(film_bar_scale(dpi, cw, ch, kDefaultUiSize, min_w, max_w));
  if (cw <= 0 || ch <= 0) return film_bar_raw(dpi, cw, ch, choice);
  const int step = 4, from = std::max(1, std::min(min_w, cw)), to = std::max(max_w, cw);
  // the staircase for this height is kept: an edge dragged sideways (the height held) reads it
  // again instead of redoing about 800 steps on every size the window passes through
  struct Steps { unsigned dpi = 0; int ch = -1, choice = 0, from = 0, to = 0, n = 0; double val[2048]; int end[2048]; };
  thread_local Steps st;
  if (st.n == 0 || st.dpi != dpi || st.ch != ch || st.choice != choice || st.from != from || st.to != to) {
    static thread_local double wt[2048];
    int n = 0;
    const int stride = std::max(step, (to - from) / 2000 + 1);
    for (int x = from;; x += stride) {
      const int xx = std::min(x, to);
      if (n < 2048) { st.val[n] = film_bar_raw(dpi, xx, ch, choice); wt[n] = 1; st.end[n] = xx; ++n; }
      while (n > 1 && st.val[n - 2] > st.val[n - 1]) {
        st.val[n - 2] = (st.val[n - 2] * wt[n - 2] + st.val[n - 1] * wt[n - 1]) / (wt[n - 2] + wt[n - 1]);
        wt[n - 2] += wt[n - 1]; st.end[n - 2] = st.end[n - 1]; --n;
      }
      if (xx >= to) break;
    }
    st.dpi = dpi; st.ch = ch; st.choice = choice; st.from = from; st.to = to; st.n = n;
  }
  double v = st.val[st.n - 1];
  for (int k = 0; k < st.n; ++k) if (st.end[k] >= cw) { v = st.val[k]; break; }
  const bool whole = whole_size(choice) && v >= 2 - 1e-9;
  return whole ? std::ceil(v - 0.5 - 1e-9) : std::ceil(v * 2 - 0.5 - 1e-9) / 2;
}

// Music framed close (a small or portrait window, the stacked composition): the window's own scale
// shrinks with a small window (the 320 x 180 canvas a film's bar needs), which left a song's few
// controls tiny. They are given back the screen's standard size (base: what a reference window
// gets), never more (a bigger window must not get bigger words than the wide composition shows),
// as long as the compact bar (204 px of art) fits 80% of the width and a quarter of the height.
constexpr int kMusicCompactW = 204;
inline double music_compact_scale(double s, int cw, int ch, int choice, double base) {
  if (cw <= 0 || ch <= 0) return s;
  double fit = std::floor(std::min(cw * 0.8 / kMusicCompactW, ch / 4.0 / 38.0) * 2) / 2;
  if (!whole_size(choice)) return std::max(s, std::min(base, fit));
  if (fit >= 2) fit = std::floor(fit);
  return std::max(s, art_floor(std::min(base, fit)));
}
// The same as the app gives it (App::play_scale_from): `base` the screen's standard size for the
// choice; the small size, the standard's raise a step down (small_of)
inline double music_compact_scale_for(unsigned dpi, double s, int cw, int ch, int choice) {
  if (small_size(choice)) return std::max(s, small_of(music_compact_scale(1, cw, ch, kDefaultUiSize, ui_base_scale(dpi, kDefaultUiSize))));
  return music_compact_scale(s, cw, ch, choice, ui_base_scale(dpi, choice));
}

// Music's smallest windows (Micro: the cover is the window; the strip): the window's own scale
// shrinks with the window, which left their few controls and words tiny and hard to hit. They get
// the screen's standard size for the chosen interface size, stepped down by half art px only until
// their layout has its room (Micro: 130 art px a side; the strip: 276 x 60)
constexpr int kMicroArt = 130, kStripArtW = 276, kStripArtH = 80;  // (strip: 80 high, so the playback clears the window buttons above it: 15/11)
inline double music_small_scale(unsigned dpi, int cw, int ch, int choice, bool strip) {
  if (small_size(choice)) return small_of(music_small_scale(dpi, cw, ch, kDefaultUiSize, strip));  // (small_of)
  if (cw <= 0 || ch <= 0) return 1;
  const double fit = strip ? std::min(cw / (double)kStripArtW, ch / (double)kStripArtH) : std::min(cw, ch) / (double)kMicroArt;
  const double f = std::floor(fit * 2) / 2;
  if (!whole_size(choice)) return std::max(1.0, std::min(ui_base_scale(dpi, choice), f));
  return std::max(1.0, art_floor(std::min(ui_base_scale(dpi, choice), f)));
}
// the wide and low window (15/11: its window buttons, playback and words came out tiny, the
// window's own scale shrinking with its height): the screen's standard size too, down only until
// its composition has its room (a cover with its wings, the words and the bar: 380 x 124 art px;
// 17/11: 110 high was short of the column's own need, the top strip, the words, the timeline and
// previous · play · next, 26 + 2 + 90 + 6: at the large sizes in a window 220 to 247 px high at
// 100% the playback was cut by the window's foot)
constexpr int kWideArtW = 380, kWideArtH = 124;
inline double music_wide_scale(unsigned dpi, int cw, int ch, int choice) {
  if (small_size(choice)) return small_of(music_wide_scale(dpi, cw, ch, kDefaultUiSize));  // (small_of)
  if (cw <= 0 || ch <= 0) return 1;
  const double fit = std::min(cw / (double)kWideArtW, ch / (double)kWideArtH);
  const double f = std::floor(fit * 2) / 2;
  if (!whole_size(choice)) return std::max(1.0, std::min(ui_base_scale(dpi, choice), f));
  return std::max(1.0, art_floor(std::min(ui_base_scale(dpi, choice), f)));
}

// The mini players are laid out in art px and keep a small window at every interface size: a
// film's needs about 288 x 162 of them (its row of controls, the timeline, the menus over the
// picture), a song's card about 250 x 130 (its title above the playback, the controls under the
// window's buttons). Their pixels are the chosen size's (the screen's base for it, not grown with
// the window), stepped down by half art px until that room is there: at the large sizes the
// controls, the window's buttons and the menus were far too big for the little window, and the
// menus came out at another size than the bar (they had to step down on their own to fit).
constexpr int kMiniFilmW = 288, kMiniFilmH = 162, kCardMinW = 250, kCardMinH = 130;
inline double mini_fit(int cw, int ch, bool song, bool whole = false) {
  if (cw <= 0 || ch <= 0) return 99;
  const int lo = std::min(cw, ch), hi = std::max(cw, ch);  // (a portrait film: its long side is the height)
  const double fit = song ? std::min(cw / (double)kCardMinW, ch / (double)kCardMinH)
                          : std::min(hi / (double)kMiniFilmW, lo / (double)kMiniFilmH);
  const double f = std::floor(fit * 2) / 2;
  return whole && f >= 2 ? std::floor(f) : f;
}
// (1.5, Biel 10/12: "eu gostava do jeito que estava na 1.4.2 o miniplayer") The mini players take
// 1.4.2's pixel: the screen's base on half steps, the ideal rounded as it was (2.5 at 150% and at
// 175%, where 1.5's whole pixels gave 2: the mini player a fifth smaller than it had been, lost in
// its window), stepped down to the window's room. The menus with them, as 1.4.2 had them (the song's "..." at
// 1.5's smaller pixel was "minúsculo", Biel 10/12: as the film's)
inline double mini_scale(unsigned dpi, int cw, int ch, int choice, bool song) {
  if (small_size(choice)) return small_of(mini_scale(dpi, cw, ch, kDefaultUiSize, song));  // (small_of, as before)
  if (dpi < 48) dpi = 96;
  static const double mult[kUiSizes] = {0.5, 0.75, 1.0, 1.25};  // pequena, padrão, grande, maior
  const double base = std::max(1.0, std::round(dpi / 48.0 * mult[ui_size_index(choice)] * 2) / 2);
  return std::max(1.0, std::min(base, mini_fit(cw, ch, song)));
}
// (1.5, Biel 10/12: "deixou muito espremido os textos... na de hoje tá boa a separação") The song's
// mini player holds the same composition on every screen: its long side 336 art px at its pixel
// (as on Biel's 4K at 175%, 840 px at 2.5), never under 480 DIPs. On a 125% screen it was 300 art
// across (600 px at 2), on a 150% one 288: too short for the words and 1.4.2's three rows of
// controls with air between them
constexpr int kCardArtW = 336;
inline int mini_card_long(unsigned dpi, int choice) {
  if (dpi < 48) dpi = 96;
  const double base = mini_scale(dpi, 1 << 15, 1 << 15, choice, true);
  return std::max((int)std::lround(480.0 * dpi / 96), (int)std::lround(kCardArtW * base));
}
