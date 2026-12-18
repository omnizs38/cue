// Settings open over the home while the window is sized (1.4.2, Biel 26/11). On the home, in some
// heights, the panel took turns between rising from "configurações" and standing beside it, over
// the list (which stepped out and came back): it chose how close its rows are for the whole window,
// and only then where to stand. Now, with the list, it opens beside the home's column (the eyes and
// their two lines), its rows on the left and its picture on the right, over the list, which stays
// dimmed under it (Biel's drawing, 26/11); it is measured for the room it has there, and laid out
// mid-drag exactly as it will be on release. The rows narrow to the room first (the interface
// row's value shortens as on its page); if even they do not fit, the picture goes on top or the
// settings stand alone, in the home's own pixels (it never shrinks the sheet below that to keep
// the picture: 125% in a restored window used to step down to 1.5 px beside the home's 2 px).
// As the window shrinks (or grows):
//  - beside the column it stays, but in the smallest windows, where it rises from the line;
//  - the picture beside/on top turns off before the sheet would shrink; it never draws under
//    the home's pixel scale (PlayInput::home_floor_s);
//  - never over the line, nor over the eyes while beside them;
//  - the menu is never roomier in a smaller window (bigger pixels, the picture back, taller), and
//    none of these goes the other way, but where the interface or the eyes step down a size (the
//    home's own things get smaller and leave more room);
//  - mid-drag it is what it will be when the edge is let go (the same stage, pixels and place).
#define private public
#include "../src/ui/home.h"
#include "../src/ui/play.h"
#undef private
#include "../src/core/ui_scale.h"
#include <cassert>
#include <cstdio>

static bool overlap(const Rect& a, const Rect& b) { return a.x < b.r() && b.x < a.r() && a.y < b.b() && b.y < a.b(); }

struct State { int where; bool across; double px; bool pic; Rect r; int stage; double eyes; };

struct Rig {
  HomeView hv;
  PlayView p;
  double u = 1;
  unsigned dpi; int w; int choice;
  Rig(unsigned d, int cw, int ch, int c) : dpi(d), w(cw), choice(c) {
    const double s = ui_scale(dpi, w, ch, choice);
    hv.set_size(w, ch, s);
    hv.set_rows({{"Filme D", "", -1, "", true, HomeKind::Video, "C:\\v\\d.mkv"},
                 {"Filme C", "", -1, "", true, HomeKind::Video, "C:\\v\\c.mkv"},
                 {"Filme B", "", -1, "", true, HomeKind::Video, "C:\\v\\b.mkv"}});
    double t = 10; for (int i = 0; i < 20; ++i) { t += 1 / 60.0; hv.tick(t, 1 / 60.0); }
    p.in.dur = 0; p.in.settings_examples = true; p.in.home_floor_s = ui_base_scale(dpi, -1);
    p.set_base_scale(s); p.resize(w, ch, s); p.reset(u);
    p.open_settings_over_home(hv.settings_anchor(), u, hv.settings_beside(), hv.settings_column());
    for (int i = 0; i < 20; ++i) { u += 1 / 60.0; p.tick(u, 1 / 60.0); }
  }
  // as App::relayout: the home in the scale to come (mid-drag), the player held at `held`
  State size(int ww, int h, double held, bool drag) {
    const double live = ui_scale(dpi, ww, h, choice);
    p.in.sizing_s = p.in.sizing_base = drag ? live : 0;
    hv.set_size(ww, h, drag ? live : held);
    p.set_base_scale(held); p.resize(ww, h, held);
    p.move_over_home(hv.settings_anchor(), hv.settings_beside(), hv.settings_column());
    u += 1 / 60.0; p.tick(u, 1 / 60.0); p.take_actions();
    const Rect a = hv.settings_anchor(), col = hv.settings_column(), r = p.panel_rect();
    assert(p.over_home() && r.x >= 0 && r.y >= 0 && r.r() <= ww && r.b() <= h);
    assert(r.b() <= a.y || r.y >= a.b() || r.x >= a.r());  // never over the line
    const bool beside = r.x >= col.r();
    if (beside) assert(!overlap(r, hv.face.bounds()));    // (beside the column: the eyes in view)
    if (p.settings_side_) assert(p.panel_draw_s() >= p.in.home_floor_s - 1e-9);  // (across, never under the floor)
    return {beside ? 0 : 1, p.settings_side_, p.panel_draw_s(), p.settings_stage_ < 6, r, p.settings_stage_, hv.face.scale};
  }
};

// one sweep of the height (or the width) from a to b: the rules above
static void sweep(unsigned dpi, int W, int H, int choice, bool drag, bool by_width, int dir, int& steps) {
  const int full = by_width ? W : H;
  const int v0 = dir < 0 ? full : full / 5, v1 = dir < 0 ? full / 5 : full;
  Rig g(dpi, by_width ? v0 : W, by_width ? H : v0, choice);
  const double held = by_width ? ui_scale(dpi, v0, H, choice) : ui_scale(dpi, W, v0, choice);
  State last{};
  double last_live = 0;
  int moves = 0, turns = 0;
  for (int v = v0; dir < 0 ? v >= v1 : v <= v1; v += 3 * dir) {
    const int ww = by_width ? v : W, h = by_width ? H : v;
    const double live = ui_scale(dpi, ww, h, choice);
    const State st = g.size(ww, h, drag ? held : live, drag);
    if (last_live > 0) {
      // (a step the other way only where the interface or the eyes themselves step down a size)
      const bool home_stepped = live != last_live || st.eyes != last.eyes;
      if (st.where != last.where) {
        if (!home_stepped) ++moves;
        if (!home_stepped) assert(dir < 0 ? st.where == 1 : last.where == 1);  // (shrinking: away from beside; growing: back to it)
      }
      if (st.across != last.across) {
        if (!home_stepped) ++turns;
        if (!home_stepped) assert(dir < 0 ? !st.across : st.across);  // (shrinking: to the column; growing: back across)
      }
      if (live == last_live && st.eyes == last.eyes && st.where == last.where && st.across == last.across) {
        const bool roomier = dir < 0 ? (st.px > last.px + 1e-9 || (st.pic && !last.pic) || (st.px == last.px && st.pic == last.pic && st.r.h > last.r.h + 1))
                                     : (st.px < last.px - 1e-9 || (!st.pic && last.pic) || (st.px == last.px && st.pic == last.pic && st.r.h < last.r.h - 1));
        if (roomier) { std::fprintf(stderr, "dpi %u %dx%d choice %d drag %d %s dir %d: px %.1f->%.1f pic %d->%d ph %d->%d\n", dpi, ww, h, choice, drag, by_width ? "w" : "h", dir, last.px, st.px, last.pic, st.pic, last.r.h, st.r.h); assert(false); }
      }
    }
    last = st; last_live = live;
    ++steps;
  }
  // (each band of the home's own size: at most one move and one turn, the right way)
  (void)moves; (void)turns;
}

int main() {
  int sweeps = 0, steps = 0;
  const struct { unsigned dpi; int w, h; } screens[] = {{168, 3840, 2160}, {168, 2573, 1625}, {168, 2455, 1375}, {144, 1920, 1080}, {120, 1920, 1080}, {120, 1500, 1000}, {96, 1366, 768}};
  for (auto sc : screens)
    for (int choice : {-1, 2, 0, 3})
      for (int drag : {0, 1})
        for (int by_width : {0, 1})
          for (int dir : {-1, 1}) { sweep(sc.dpi, sc.w, sc.h, choice, drag, by_width, dir, steps); ++sweeps; }
  // mid-drag it is what it will be on release: the same stage, pixels and place
  int same = 0;
  for (auto sc : screens)
    for (int choice : {-1, 2, 0, 3}) {
      Rig g(sc.dpi, sc.w, sc.h, choice);
      const double held = ui_scale(sc.dpi, sc.w, sc.h, choice);
      for (int h = sc.h - 4; h >= sc.h / 4; h -= 17) {
        const State during = g.size(sc.w, h, held, true);
        Rig f(sc.dpi, sc.w, h, choice);
        const State after = f.size(sc.w, h, ui_scale(sc.dpi, sc.w, h, choice), false);
        assert(during.stage == after.stage && during.px == after.px && during.where == after.where);
        if (!(during.r.x == after.r.x && during.r.y == after.r.y && during.r.w == after.r.w && during.r.h == after.r.h)) {
          std::fprintf(stderr, "dpi %u %dx%d c %d: during %d,%d %dx%d after %d,%d %dx%d\n", sc.dpi, sc.w, h, choice, during.r.x, during.r.y, during.r.w, during.r.h, after.r.x, after.r.y, after.r.w, after.r.h);
          assert(false);
        }
        ++same;
      }
    }
  // in an ordinary window it opens beside the column in the home's own pixels, its middle on the
  // column's (its picture beside the rows where they fit at that size, else on top/alone)
  for (auto sc : screens) for (int choice : {-1, 2, 0, 3}) {
    const int h = sc.h * 9 / 10;
    const double live = ui_scale(sc.dpi, sc.w, h, choice);
    Rig g(sc.dpi, sc.w, h, choice);
    const State st = g.size(sc.w, h, live, false);
    assert(st.where == 0 && st.px == live);
    const Rect col = g.hv.settings_column();
    assert(std::abs((st.r.y + st.r.h / 2) - (col.y + col.h / 2)) <= 1 || st.r.y <= (int)(40 * g.p.s_) || st.r.b() >= h - (int)(10 * g.p.s_));
  }
  // a restored 1280 x 720 window at 125% and above: the sheet keeps the home's pixels beside the
  // column (at 125/150% with its picture beside; larger sizes may move the picture, never shrink it)
  for (unsigned dpi : {120u, 144u, 168u, 192u}) {
    const double live = ui_scale(dpi, 1280, 720, 2);
    Rig g(dpi, 1280, 720, 2);
    const State st = g.size(1280, 720, live, false);
    assert(st.px == live && st.where == 0);
    if (dpi <= 144) assert(st.across);
  }
  // the "i" glide (the picture coming in, the menu widening): the picture's pane beside the header
  // keeps its top edge the whole way (it was left out with the header's band and popped in at the
  // end, Biel's recording of 26/11)
  int glides = 0;
  for (auto sc : screens) for (int choice : {-1, 2, 0}) {
    const int h = sc.h * 9 / 10;
    Rig g(sc.dpi, sc.w, h, choice);
    g.size(sc.w, h, ui_scale(sc.dpi, sc.w, h, choice), false);
    if (!g.p.settings_side_) continue;
    g.p.panel_click(0, 0, 0, g.u);  // off
    for (int i = 0; i < 40; ++i) { g.u += 1 / 60.0; g.p.tick(g.u, 1 / 60.0); g.p.take_actions(); }
    g.p.panel_click(0, 0, 0, g.u);  // on again: the glide
    const Canvas& full = g.p.panel_base_;
    const auto& head = g.p.rows_[0];
    const double ps = g.p.panel_draw_s();
    const int pad = (int)std::lround(2 * ps), split = head.r.r();
    for (int f = 0; f < 12; ++f) {
      g.u += 1 / 60.0; g.p.tick(g.u, 1 / 60.0); g.p.take_actions();
      if (!g.p.morphing(g.u)) break;
      const Layer& L = g.p.layers[PlayView::L_PANEL];
      for (int y = pad; y < head.r.b(); ++y)
        for (int x = split + 1; x < std::min(L.c.w, full.w) - (int)std::lround(6 * ps); ++x)
          if (L.c.px[(size_t)y * L.c.w + x] != full.px[(size_t)y * full.w + x]) { std::fprintf(stderr, "glide: dpi %u %dx%d c %d frame %d at %d,%d\n", sc.dpi, sc.w, h, choice, f, x, y); assert(false); }
      ++glides;
    }
  }
  assert(glides > 0);
  std::printf("home_menu_sizing_test: Settings over the home opens beside the eyes and their lines, across, and as the window is sized keeps its place and turns into a column only one way, never roomier in a smaller window (but where the interface or the eyes step down), the same mid-drag as on release (%d sweeps, %d sizes, %d drag = release) passed\n", sweeps, steps, same);
}
