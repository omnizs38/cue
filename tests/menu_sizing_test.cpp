// An edge of the window held with Settings open (1.4.2, Biel 26/11). The interface's scale holds
// during the drag (applied when the edge is let go), and Settings was laid out in that held scale:
// in a window grown too small for it, it ran through its fitting stages down to smaller pixels,
// went beside, small, beside again, and jumped back on release. Two causes, both fixed:
//  - mid-drag, the menus are laid out in the scale the window will have when the edge is let go
//    (PlayInput::sizing_s), so they fit the window as it is at every step;
//  - Settings' fitting order went back and forth: the rows' air (kept while the window is above a
//    threshold) was never given up for the bar's room, so a window a little shorter (under the
//    threshold) found a roomier layout.
// Now, as a window shrinks, Settings only gets closer (smaller pixels, no picture; the picture back
// only in smaller pixels), never roomier, except where the interface itself steps down a size (its
// bar gets smaller: more room).
#define private public
#include "../src/ui/play.h"
#undef private
#include "../src/core/ui_scale.h"
#include <cassert>
#include <cstdio>

static void open_settings(PlayView& p, double& u, int cw, int ch, double s) {
  p.in.dur = 300; p.in.time = 10; p.in.settings_examples = true;
  p.set_base_scale(s); p.resize(cw, ch, s); p.reset(u);
  for (int i = 0; i < 12; ++i) { u += 1 / 60.0; p.tick(u, 1 / 60.0); p.take_actions(); }
  p.open_panel_for_preview(11, u);
  for (int i = 0; i < 20; ++i) { u += 1 / 60.0; p.tick(u, 1 / 60.0); p.take_actions(); }
}

int main() {
  int sweeps = 0, steps = 0;
  const struct { unsigned dpi; int w, h; } screens[] = {{96, 1286, 724}, {120, 1600, 900}, {144, 1920, 1080}, {168, 2252, 1267}, {168, 3600, 2000}, {96, 900, 900}};
  for (auto sc : screens)
    for (int choice : {-1, 0, 3}) {
      // 1. Settings opened in each window, from tall to short: never roomier in a shorter one
      //    (picture back, or bigger pixels) but where the interface steps down
      double last_px = 1e9, last_s = 0;
      bool last_pic = true;
      for (int h = sc.h; h >= sc.h / 4; h -= 5) {
        const double s = ui_scale(sc.dpi, sc.w, h, choice);
        PlayView p;
        double u = 1;
        open_settings(p, u, sc.w, h, s);
        const double px = p.panel_draw_s();
        const bool pic = p.settings_stage_ < 6;
        if (s == last_s) assert(px < last_px - 1e-9 || (px <= last_px + 1e-9 && (!pic || last_pic)));  // (the picture back only in smaller pixels)
        const Rect r = p.panel_rect();
        assert(r.x >= 0 && r.r() <= sc.w && r.y >= 0 && r.b() <= h);
        last_px = px; last_pic = pic; last_s = s;
        ++steps;
      }
      // and from wide to narrow
      last_px = 1e9; last_s = 0; last_pic = true;
      for (int w = sc.w; w >= sc.w / 4; w -= 7) {
        const double s = ui_scale(sc.dpi, w, sc.h, choice);
        PlayView p;
        double u = 1;
        open_settings(p, u, w, sc.h, s);
        const double px = p.panel_draw_s();
        const bool pic = p.settings_stage_ < 6;
        if (s == last_s) assert(px < last_px - 1e-9 || (px <= last_px + 1e-9 && (!pic || last_pic)));  // (the picture back only in smaller pixels)
        last_px = px; last_pic = pic; last_s = s;
        ++steps;
      }
      // 2. the top edge dragged down with Settings open, the scale held from the start: the menu
      //    stays, laid out in the scale to come, the same way, always inside the window
      const double s0 = ui_scale(sc.dpi, sc.w, sc.h, choice);
      PlayView p;
      double u = 1;
      open_settings(p, u, sc.w, sc.h, s0);
      last_px = 1e9; last_s = 0; last_pic = true;
      for (int h = sc.h - 6; h >= sc.h / 2; h -= 6) {  // (down to half: below, at the largest sizes, the held bar itself takes the room; see ANDAMENTO 43)
        const double live = ui_scale(sc.dpi, sc.w, h, choice);
        p.in.sizing_s = p.in.sizing_base = live;
        p.resize(sc.w, h, s0);
        u += 1 / 60.0; p.tick(u, 1 / 60.0); p.take_actions();
        assert(p.panel_open() && p.layers[PlayView::L_PANEL].visible);
        const double px = p.panel_draw_s();
        const bool pic = p.settings_stage_ < 6;
        assert(px <= live + 1e-9);  // never the held, bigger scale
        if (live == last_s) assert(px < last_px - 1e-9 || (px <= last_px + 1e-9 && (!pic || last_pic)));
        const Rect r = p.panel_rect();
        assert(r.x >= 0 && r.r() <= sc.w && r.y >= 0 && r.b() <= h);
        last_px = px; last_pic = pic; last_s = live;
        ++steps;
      }
      // let go: the window's scale is the one the menu was laid out in
      const int hf = sc.h / 2 + 3;
      const double sf = ui_scale(sc.dpi, sc.w, hf, choice);
      p.in.sizing_s = p.in.sizing_base = sf;
      p.resize(sc.w, hf, s0);
      const double during = p.panel_draw_s();
      p.in.sizing_s = p.in.sizing_base = 0;
      p.set_base_scale(sf);
      p.resize(sc.w, hf, sf);
      for (int i = 0; i < 20; ++i) { u += 1 / 60.0; p.tick(u, 1 / 60.0); p.take_actions(); }
      // on release, the same size; or a step bigger at the largest sizes, where the bar, held at
      // its old size during the drag, took some of the menu's room (never smaller)
      assert(p.panel_draw_s() >= during && p.panel_draw_s() <= sf);
      // (also wherever the held bar is far bigger than the one to come: the 3600x2000 screen at
      // 168 dpi, its bar held at 5.5 over 4.0, once Settings had one row more, 1.5's "volume
      // equilibrado", 30/11)
      if (choice != 3 && s0 - sf < 1.5) assert(p.panel_draw_s() == during);
      ++sweeps;
    }
  std::printf("Menu while sizing: Settings only gets closer as the window shrinks (but where the interface steps down), laid out mid-drag in the scale to come, no jump on release but at the largest size (%d sweeps, %d sizes) passed\n", sweeps, steps);
  return 0;
}
