// The screens and windows of the interface-size survey (1.5): shared by tools/scale_survey.cpp,
// tools/scale_gallery.cpp and tests/screen_sizes_test.cpp, so the numbers, the pictures and the
// test speak of the same windows.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "../src/core/ui_scale.h"
#include "../src/core/video_window.h"

struct Screen {
  const char* name;  // file-name friendly: "fhd-125"
  int w, h, pct;     // resolution and Windows' scale (Settings > Display)
  bool reference = false;  // Biel's 4K at 175%, where the size is as he likes it
  unsigned dpi() const { return (unsigned)std::lround(96 * pct / 100.0); }
  // the taskbar (Windows 11: 48 DIPs, at the bottom) leaves the work area
  int work_h() const { return h - (int)std::lround(48 * pct / 100.0); }
};

inline std::vector<Screen> survey_screens() {
  return {
      {"fhd-100", 1920, 1080, 100}, {"fhd-125", 1920, 1080, 125}, {"fhd-150", 1920, 1080, 150},
      {"1366x768-100", 1366, 768, 100}, {"1536x864-100", 1536, 864, 100},
      {"1280x800-100", 1280, 800, 100}, {"1440x900-100", 1440, 900, 100},
      {"2560x1600-150", 2560, 1600, 150}, {"2560x1600-175", 2560, 1600, 175}, {"2880x1800-200", 2880, 1800, 200},
      {"2560x1440-100", 2560, 1440, 100}, {"2560x1440-150", 2560, 1440, 150},
      {"4k-100", 3840, 2160, 100}, {"4k-150", 3840, 2160, 150},
      {"4k-175-referencia", 3840, 2160, 175, true},
      // (1.5, Biel 9/12: "também em outras resoluções, como 1080 por 1920") monitors on end, ultrawides,
      // 16:10, the tablets' 3:2, 4K at 125 and 200%, 5K
      {"1920x1200-100", 1920, 1200, 100}, {"2560x1440-125", 2560, 1440, 125}, {"4k-125", 3840, 2160, 125}, {"4k-200", 3840, 2160, 200},
      {"5k-200", 5120, 2880, 200}, {"2736x1824-200", 2736, 1824, 200}, {"3440x1440-100", 3440, 1440, 100}, {"2560x1080-100", 2560, 1080, 100},
      {"1080x1920-100", 1080, 1920, 100}, {"1440x2560-100", 1440, 2560, 100}, {"2160x3840-175", 2160, 3840, 175},
  };
}

struct WindowCase {
  const char* name;
  int cw, ch;
  bool fullscreen = false, home = false;
};

// The windows Cue is seen in on a screen: maximized (the work area), full screen, snapped to half
// the screen (Windows + arrow), the smallest a film's window goes (WM_GETMINMAXINFO), the window a
// 16:9 film opens in, the one a phone video (9:16) opens in (video_window.h), and the home's.
inline std::vector<WindowCase> survey_windows(const Screen& sc) {
  const unsigned dpi = sc.dpi();
  const int aw = sc.w, ah = sc.work_h();
  const double bs = ui_base_scale(dpi, kDefaultUiSize);
  const auto film = video_window_size(16.0 / 9, aw, ah, (int)dpi, bs);
  const auto phone = video_window_size(9.0 / 16, aw, ah, (int)dpi, bs);
  const double k = dpi / 96.0;
  int hw = (int)std::lround(std::clamp(aw * 0.67, 960 * k, 1600 * k)), hh = hw * 9 / 16;
  if (hw > aw * 0.9) { hw = (int)(aw * 0.9); hh = hw * 9 / 16; }
  if (hh > ah * 0.84) { hh = (int)(ah * 0.84); hw = hh * 16 / 9; }
  std::vector<WindowCase> ws = {
      {"maximizada", aw, ah},
      {"tela cheia", sc.w, sc.h, true},
      {"metade", aw / 2, ah},
      {"minima", (int)std::lround(320 * ui_window_base_scale(dpi, kDefaultUiSize)), (int)std::lround(180 * ui_window_base_scale(dpi, kDefaultUiSize))},
      {"filme 16:9", film.w, film.h},
      {"celular 9:16", phone.w, phone.h},
      {"home", hw, hh, false, true},
  };
  if (sc.h > sc.w) ws.push_back({"metade de cima", aw, ah / 2});  // (a monitor on end: its top half too)
  return ws;
}

inline const char* const kSizeNames[kUiSizes] = {"pequena", "padrao", "grande", "maior"};

// The film's scale as App::play_scale_from gives it (not a song, not the mini player).
// (1.5, 9/12) the app's film bar: the staircase along the width, from the narrowest window to the
// screen's width (max_w; 0: the widest 16:9 window as tall, for the previews that know no screen)
inline double survey_play_scale(unsigned dpi, int cw, int ch, int choice, double /*s*/, int max_w = 0) {
  const int min_w = (int)(240 * ui_window_base_scale(dpi, kDefaultUiSize));
  return film_bar_scale(dpi, cw, ch, choice, min_w, max_w > 0 ? max_w : std::max(cw, (int)std::lround(ch * 16.0 / 9)));
}

// what the bar and the words come to (needs play.h: included by the caller before this header)
struct Survey { double s = 0, ps = 0; bool half = false; int dock_h = 0, cap = 0, target = 0; };  // target: the bar's smallest button (px)
inline Survey survey(const Screen& sc, const WindowCase& wc, int choice) {
  Survey v;
  v.s = ui_scale(sc.dpi(), wc.cw, wc.ch, choice);
  v.ps = wc.home ? v.s : survey_play_scale(sc.dpi(), wc.cw, wc.ch, choice, v.s, sc.w);
  v.half = v.ps != std::floor(v.ps);
  v.cap = (int)std::lround(7 * v.ps);
  if (!wc.home) {
    PlayView p;
    p.in.dur = 5400; p.in.time = 1869; p.in.fullscreen = wc.fullscreen; p.in.whole_px = whole_size(choice);
    p.set_base_scale(v.s); p.resize(wc.cw, wc.ch, v.ps);
    double t = 1; p.reset(t); p.changed(t);
    for (int i = 0; i < 30; ++i) { p.activity(t); t += 1 / 60.0; p.tick(t, 1 / 60.0); p.take_actions(); }
    v.dock_h = p.dock_rect().h;
    v.target = 1 << 20;
    for (int id : {PlayView::B_VOL, PlayView::B_REW, PlayView::B_PLAY, PlayView::B_FWD, PlayView::B_CC, PlayView::B_FS, PlayView::B_MORE, PlayView::B_LOOP, PlayView::B_QUEUE}) {
      const Rect r = p.slot_rect(id);
      if (r.w > 0 && r.h > 0) v.target = std::min(v.target, std::min(r.w, r.h));
    }
    if (v.target == 1 << 20) v.target = 0;
  }
  return v;
}
