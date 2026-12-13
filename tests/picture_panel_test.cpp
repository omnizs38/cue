// (1.5, 7/12) The picture's panel ("..." > "imagem"): the row in "..." (films only, "ajustada" once
// moved), a key's step that the handle glides to, a slider under the hand (between steps while
// held, a whole step when let go; the rest of the panel stepping aside only once it moves or is
// held a moment, the bar and its blur with it), the header's button held (the original) and its
// words under a still pointer, the footer's restore with its undo, and "usar como padrão".
#define private public
#include "../src/ui/play.h"
#undef private
#include "../src/core/i18n.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>

static int row_of(const PlayView& p, int id) {
  for (int i = 0; i < (int)p.rows_.size(); ++i) if (p.rows_[i].id == id) return i;
  return -1;
}

struct Pt { int x, y; };

struct Rig {
  PlayView p;
  double u = 1;
  double s;
  explicit Rig(double scale) : s(scale) {
    p.in.dur = 600; p.in.time = 100; p.in.volume = 70;
    p.set_base_scale(s);
    p.resize((int)(1280 * s), (int)(720 * s), s);
    p.reset(u);
    p.changed(u);
    run(0.3);
  }
  void run(double secs) {
    for (double t = 0; t < secs; t += 1 / 60.0) { u += 1 / 60.0; p.activity(u); p.tick(u, 1 / 60.0); }
  }
  std::vector<PlayAction> acts() { return p.take_actions(); }
  // the pointer's place on a slider's track for a level
  Pt at(int id, double v) {
    const Rect pr = p.panel_rect();
    const auto& r = p.rows_[(size_t)row_of(p, id)];
    const Rect& b = r.parts[0];
    const int bx = pr.x + b.x + 6 * (int)p.s_, bw = b.w - 12 * (int)p.s_;
    return {bx + (int)std::lround((v - r.minv) / (r.maxv - r.minv) * bw), pr.y + b.cy()};
  }
  Pt button() {
    const Rect pr = p.panel_rect();
    const Rect& b = p.rows_[0].parts[0];
    return {pr.x + b.cx(), pr.y + b.cy()};
  }
};

int main() {
  i18n::set_language(i18n::Lang::PtBR);
  int n = 0;
  for (double s : {1.0, 2.0, 3.0}) {
    // "...": the row for a film, "ajustada" once its picture is not the file's; none for a song
    {
      Rig r(s);
      r.p.open_panel_for_preview(3, r.u); r.run(0.5);
      int i = row_of(r.p, PlayView::R_PICTURE);
      assert(i >= 0 && r.p.rows_[(size_t)i].right.empty());
      r.p.in.picture = {2, 0, 0, 0}; r.p.build_rows(); r.p.layout_rows();
      i = row_of(r.p, PlayView::R_PICTURE);
      assert(r.p.rows_[(size_t)i].right == tr(str::picture_adjusted));
      r.p.in.audio_only = true; r.p.build_rows();
      assert(row_of(r.p, PlayView::R_PICTURE) < 0);
      n += 3;
    }
    Rig r(s);
    r.p.open_panel_for_preview(15, r.u);
    r.run(0.6);
    assert(r.p.panel_ == PlayView::Panel::Picture);
    for (int id : {PlayView::R_PIC_BRIGHT, PlayView::R_PIC_CONTRAST, PlayView::R_PIC_COLOR, PlayView::R_PIC_SHARP, PlayView::R_PIC_LINKS})
      assert(row_of(r.p, id) >= 0);
    assert(r.p.rows_[0].id == PlayView::R_BACK_MORE && !r.p.rows_[0].parts.empty());
    r.acts();

    // a key: one step at once in words and to the engine, the handle gliding there
    {
      const int i = row_of(r.p, PlayView::R_PIC_BRIGHT);
      r.p.panel_adjust(i, +1, r.u);
      auto a = r.acts();
      assert(a.size() == 1 && a[0].a == PA::Picture && a[0].id == 0 && a[0].v == 1);
      assert(r.p.in.picture.bright == 1 && r.p.rows_[(size_t)i].right == "+1");
      r.run(1 / 60.0);
      const double mid = r.p.rows_[(size_t)row_of(r.p, PlayView::R_PIC_BRIGHT)].value;
      assert(mid > 0 && mid < 1);  // (on its way)
      r.run(0.5);
      assert(r.p.rows_[(size_t)row_of(r.p, PlayView::R_PIC_BRIGHT)].value == 1);
      n += 3;
    }

    // a plain click on the track: the value there, no stepping aside
    {
      Pt q = r.at(PlayView::R_PIC_COLOR, 4);
      r.p.mouse_move(q.x, q.y, r.u); r.run(0.05);
      r.p.mouse_down(q.x, q.y, r.u); r.run(0.05);
      r.p.mouse_up(q.x, q.y, r.u);
      auto a = r.acts();
      assert(!a.empty() && a.back().a == PA::Picture && a.back().id == 2 && a.back().v == 4);
      assert(r.p.pic_solo_ == 0 && r.p.solo_.x == 0 && r.p.in.picture.color == 4);
      r.run(0.5);
      n += 2;
    }

    // dragged: between steps while held (and marked so), the rest of the panel and the bar
    // stepping aside, a whole step when let go, the whole panel back
    {
      Pt q = r.at(PlayView::R_PIC_CONTRAST, 0);
      r.p.mouse_move(q.x, q.y, r.u); r.run(0.05);
      r.p.mouse_down(q.x, q.y, r.u);
      r.acts();
      const int to = r.at(PlayView::R_PIC_CONTRAST, 3.4).x;
      for (int k = 1; k <= 10; ++k) { r.p.mouse_move(q.x + (to - q.x) * k / 10, q.y, r.u); r.run(1 / 60.0); }
      auto a = r.acts();
      bool live = false;
      for (auto& x : a) if (x.a == PA::Picture && (x.id & PlayView::kPictureLive)) { live = true; assert((x.id & 3) == 1); }
      assert(live && std::fabs(a.back().v - 3.4) < 0.2 && r.p.pic_solo_ == PlayView::R_PIC_CONTRAST);
      r.run(0.6);
      assert(r.p.solo_.x > 0.99 && r.p.blur_cloud().alpha < 0.01);
      // the layer: the held row's own panel and nothing else (above it, where the header was, clear)
      const Layer& PL = r.p.layers[PlayView::L_PANEL];
      const Rect f = r.p.pic_solo_frame();
      assert(PL.visible && f.h < r.p.ph_ / 2);
      assert((PL.c.px[(size_t)(r.p.rows_[0].r.cy()) * PL.c.w + PL.c.w / 2] >> 24) == 0);
      assert((PL.c.px[(size_t)(f.y + f.h / 2) * PL.c.w + PL.c.w / 2] >> 24) == 255);
      const Layer& D = r.p.layers[PlayView::L_DOCK];
      assert(!D.visible || D.la <= 5);
      r.p.mouse_up(to, q.y, r.u);
      a = r.acts();
      assert(!a.empty() && a.back().a == PA::Picture && a.back().id == 1 && a.back().v == 3);
      assert(r.p.in.picture.contrast == 3 && r.p.pic_solo_ == 0);
      r.run(0.6);
      assert(r.p.solo_.x == 0 && (PL.c.px[(size_t)(r.p.rows_[0].r.cy()) * PL.c.w + PL.c.w / 2] >> 24) == 255);
      n += 5;
    }

    // the header's button: its words under a still pointer, held the original (and its words gone)
    {
      Pt b = r.button();
      r.p.mouse_move(b.x, b.y, r.u);
      r.run(0.8);
      const Layer& TP = r.p.layers[PlayView::L_TIP];
      assert(TP.visible && r.p.tip_text_.rfind("picture|", 0) == 0);
      r.p.mouse_down(b.x, b.y, r.u);
      auto a = r.acts();
      assert(!a.empty() && a.back().a == PA::PictureCompare && a.back().v == 1 && r.p.in.picture_compare);
      r.run(0.4);
      assert(r.p.cmp_k_.x > 0.99 && !(TP.visible && r.p.tip_text_.rfind("picture|", 0) == 0));
      r.p.mouse_up(b.x, b.y, r.u);
      a = r.acts();
      assert(!a.empty() && a.back().a == PA::PictureCompare && a.back().v == 0 && !r.p.in.picture_compare);
      r.run(0.4);
      assert(r.p.cmp_k_.x == 0);
      // held, and Windows takes the press away (another window): it lets go as if released
      r.p.mouse_down(b.x, b.y, r.u);
      r.acts();
      r.p.cancel_queue_gesture();
      a = r.acts();
      assert(!a.empty() && a.back().a == PA::PictureCompare && a.back().v == 0 && !r.p.in.picture_compare);
      r.run(0.4);
      n += 5;
    }

    // the footer: restore (to the default, then to the file's own), undo right after, and the
    // default made of this picture
    {
      r.p.in.picture = {1, 3, 4, 0};
      r.p.in.picture_default = {};
      r.p.build_rows(); r.p.layout_rows();
      const int li = row_of(r.p, PlayView::R_PIC_LINKS);
      r.p.panel_click(li, 1, 0, r.u);
      auto a = r.acts();
      int seen = 0;
      for (auto& x : a) if (x.a == PA::Picture) { assert(x.v == 0); ++seen; }
      assert(seen == 4 && r.p.in.picture.plain());
      assert(r.p.rows_[(size_t)row_of(r.p, PlayView::R_PIC_LINKS)].segs[1] == tr(str::style_undo));
      r.p.panel_click(row_of(r.p, PlayView::R_PIC_LINKS), 1, 0, r.u);
      r.acts();
      assert((r.p.in.picture == PictureSteps{1, 3, 4, 0}));
      r.p.panel_click(row_of(r.p, PlayView::R_PIC_LINKS), 0, 0, r.u);
      a = r.acts();
      assert(!a.empty() && a.back().a == PA::PictureDefault && r.p.in.picture_default == r.p.in.picture);
      // with the default set, a restore goes to it first, then to the file's own
      r.p.in.picture = {5, 0, 0, 0}; r.p.build_rows(); r.p.layout_rows();
      r.p.panel_click(row_of(r.p, PlayView::R_PIC_LINKS), 1, 0, r.u);
      assert(r.p.in.picture == r.p.in.picture_default);
      r.p.pic_undo_ok_ = false;
      r.p.panel_click(row_of(r.p, PlayView::R_PIC_LINKS), 1, 0, r.u);
      assert(r.p.in.picture.plain());
      r.acts();
      r.run(0.6);
      n += 5;
    }
  }
  // no graphics card: the detail rests, saying why, and neither a click nor a key moves it
  {
    Rig r(2.0);
    r.p.in.picture_detail = false;
    r.p.open_panel_for_preview(15, r.u);
    r.run(0.6);
    const int i = row_of(r.p, PlayView::R_PIC_SHARP);
    assert(i >= 0 && !r.p.rows_[(size_t)i].enabled && r.p.rows_[(size_t)i].reason == tr(str::picture_detail_off));
    r.acts();
    r.p.panel_adjust(i, +1, r.u);
    Pt q = r.at(PlayView::R_PIC_SHARP, 6);
    r.p.mouse_move(q.x, q.y, r.u); r.p.mouse_down(q.x, q.y, r.u); r.p.mouse_up(q.x, q.y, r.u);
    assert(r.acts().empty() && r.p.in.picture.sharp == 0);
    n += 2;
  }
  std::printf("picture_panel_test: ok (%d)\n", n);
}
