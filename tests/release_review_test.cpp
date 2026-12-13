// (1.5, 8/12) The review before 1.5's release (ANDAMENTO 43): every screen drawn at the author's 4K
// at 175% and Full HD at 125%, in its windows, in the 8 languages. What it found, held here:
//  * the shortcut sheet ("?", which brings the bar up) fits above the bar and under the window's
//    buttons (it covered the bar's top in five languages on a notebook, more in a half window), and
//    no bar button's name is drawn over it; in a song it lists only a song's keys
//  * the queue's title stays whole: the auto-play switch takes its short name where its full one
//    would push the title off ("a…" in Spanish, "à su…" in French)
//  * a notice wide enough to reach the window's buttons or the back arrow goes under them
//  * the up-next notice is sized in the window's own pixel (1.5, 3.5: it took the whole part only)
//  * in full screen, a right click by the back arrow opens the menu under it
//  * the account's message ends where the hairlines between the rows end
//  * a notice with a name longer than the window (no spaces to wrap at) stays inside it: its middle
//    gives way (it ran past both edges of a vertical video's window on 1280 x 800 and 1366 x 768)
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#include "../src/core/i18n.h"
#include "../src/core/strings.h"
#include "../src/core/ui_scale.h"
#define private public
#include "../src/ui/play.h"
#include "../src/ui/queue_view.h"
#undef private
#include "../tools/scale_screens.h"

static bool ov(const Rect& a, const Rect& b) { return a.w > 0 && b.w > 0 && a.x < b.r() && b.x < a.r() && a.y < b.b() && b.y < a.b(); }
static void run(PlayView& p, double& t, double secs) { for (double e = 0; e < secs; e += 1 / 60.0) { p.activity(t); t += 1 / 60.0; p.tick(t, 1 / 60.0); p.take_actions(); } }
static Rect lr(const PlayView& p, int i) { const Layer& L = p.layers[i]; return L.visible ? Rect{L.x, L.y, L.c.w, L.c.h} : Rect{}; }
// the drawn part of a layer (its plate, not the transparent canvas around it)
static Rect ink(const PlayView& p, int i) {
  const Layer& L = p.layers[i];
  if (!L.visible || L.c.w <= 0) return {};
  int x0 = L.c.w, y0 = L.c.h, x1 = -1, y1 = -1;
  for (int y = 0; y < L.c.h; ++y)
    for (int x = 0; x < L.c.w; ++x)
      if ((L.c.px[(size_t)y * L.c.w + x] >> 24) > 8) { x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y); }
  return x1 < 0 ? Rect{} : Rect{L.x + x0, L.y + y0, x1 - x0 + 1, y1 - y0 + 1};
}

static void film(PlayView& p, int w, int h, double s, double ps, bool fullscreen = false) {
  p.in.dur = 5400; p.in.time = 1869; p.in.volume = 70; p.in.fullscreen = fullscreen; p.in.w = w; p.in.h = h;
  p.in.subs = {Track{1, "sub", "por", "", "subrip"}, Track{2, "sub", "eng", "English (SDH)", "subrip"}}; p.in.sid = 1; p.in.kind = SubKind::Text;
  p.in.audios = {Track{1, "audio", "eng", "", "aac"}, Track{2, "audio", "por", "", "aac"}}; p.in.aid = 1;
  p.set_base_scale(s); p.resize(w, h, ps);
}

int main() {
  int checks = 0;
  const Screen screens[] = {{"4k-175", 3840, 2160, 175}, {"fhd-125", 1920, 1080, 125}, {"fhd-100", 1920, 1080, 100}, {"1366x768-100", 1366, 768, 100},
                            {"1280x800-100", 1280, 800, 100}};
  for (int li = 0; li < i18n::kLangCount; ++li) {
    i18n::set_language((i18n::Lang)li);
    for (const Screen& sc : screens)
      for (const WindowCase& wc : survey_windows(sc)) {
        if (wc.home) continue;
        const double s = ui_scale(sc.dpi(), wc.cw, wc.ch, kDefaultUiSize), ps = survey_play_scale(sc.dpi(), wc.cw, wc.ch, kDefaultUiSize, s, sc.w);
        // ── the shortcut sheet: above the bar (where the window has the room), under the buttons ──
        for (bool song : {false, true}) {
          PlayView p; film(p, wc.cw, wc.ch, s, ps, wc.fullscreen);
          p.in.audio_only = song;
          double t = 1; p.reset(t); p.changed(t); run(p, t, 0.3);
          const Rect d = p.dock_rect();
          p.set_hover_for_preview(d.x + d.w / 2, d.y + d.h / 2, t);  // (the pointer on play: its name would show)
          run(p, t, 0.6);
          p.key("?", false, false, t); run(p, t, 0.8);
          assert(p.panel_ == PlayView::Panel::Keys);
          const Rect k = lr(p, PlayView::L_PANEL);
          // the minimal window has no room above the bar for the whole sheet at any size: there only
          // the rest of the rules hold
          const bool room = std::string(wc.name) != "minima";
          if (room && ov(k, p.dock_rect())) {
            std::printf("%s %s %s: the sheet %d,%d %dx%d over the bar %d,%d %dx%d\n", i18n::tag((i18n::Lang)li), sc.name, wc.name, k.x, k.y, k.w, k.h, p.dock_rect().x, p.dock_rect().y, p.dock_rect().w, p.dock_rect().h);
            assert(false);
          }
          if (!wc.fullscreen) assert(!ov(k, p.chrome_rect()));
          assert(!ov(k, p.back_rect()) || !room);
          assert(!ov(ink(p, PlayView::L_TIP), k));  // (no bar button's name over the sheet)
          bool frame = false, subs = false;
          for (auto& r : p.rows_)
            if (r.k == PlayView::RK::Keys) {
              frame = frame || r.kh.label == tr(str::keys_frame) || r.kh.label == tr(str::keys_seek_percent) || r.kh.label == tr(str::keys_skip);
              subs = subs || r.kh.label == tr(str::keys_subtitles) || r.kh.label == tr(str::keys_sub_sync);
            }
          assert(song ? !frame && !subs : frame && subs);
          checks += 3;
        }
        // ── the queue's title: whole, in every language (the switch's word gives way) ──
        {
          PlayView p; film(p, wc.cw, wc.ch, s, ps, wc.fullscreen);
          double t = 1; p.reset(t); p.changed(t); run(p, t, 0.3);
          p.open_panel_for_preview(10, t); run(p, t, 0.6);
          const QueueView& q = p.queue_view_;
          const Rect a = q.button(-7);  // (kAuto, queue_view.cpp)
          if (a.w > 0) {
            const int room = a.x - (int)std::lround(44 * q.s_);
            const std::string title = tr(str::queue_title);
            if (text_w(title, q.s_) > room) {
              std::printf("%s %s %s: the queue's title (%d) has %d\n", i18n::tag((i18n::Lang)li), sc.name, wc.name, text_w(title, q.s_), room);
              assert(false);
            }
            ++checks;
          }
        }
        // ── a long notice: under the window's buttons and the back arrow ──
        for (int kind = 0; kind < 3; ++kind) {
          PlayView p; film(p, wc.cw, wc.ch, s, ps, wc.fullscreen);
          double t = 1; p.reset(t); p.changed(t); run(p, t, 0.3);
          if (kind == 0) p.toast(i18n::format(str::queue_skipped, {{"name", "Twin.Peaks.S01E06.Cooper's.Dream.1080p.BluRay.x264-ROVERS"}}), nullptr, t);
          else if (kind == 1) { p.set_next_details("Twin Peaks S01E06 · Cooper's Dream"); p.next_notice(tr(str::player_up_next_manual), t, true); }
          else p.toast_action(i18n::format(str::toast_sub_synced, {{"delay", "+1,4 s"}}), tr(str::toast_undo), t);
          run(p, t, 0.5);
          const Rect n = ink(p, PlayView::L_TOAST);
          assert(n.w > 0);
          // (a name without spaces, longer than the window: inside it, its middle given way)
          assert(n.x >= 0 && n.r() <= wc.cw);
          if (!wc.fullscreen) assert(!ov(n, p.chrome_rect().grow((int)std::lround(p.s_))));
          assert(!ov(n, p.back_rect().grow((int)std::lround(p.s_))));
          if (kind == 1) {
            // the up-next notice: 270 art px in the window's own pixel, when the window has them;
            // its x in the middle of its box
            const double sp = p.s_;
            const int want = std::min(wc.cw - (int)(2 * 14 * sp), (int)std::lround(270 * sp));
            assert(p.toast_base_.w == want);
            const Rect b = p.toast_btn_rect_;
            assert(b.w == (int)std::lround(17 * sp) && b.r() == want - (int)std::lround(4 * sp));
          }
          checks += 2;
        }
      }
  }
  // ── full screen: a right click by the back arrow opens the menu under it ──
  for (const Screen& sc : screens) {
    i18n::set_language(i18n::Lang::PtBR);
    const double s = ui_scale(sc.dpi(), sc.w, sc.h, kDefaultUiSize);
    for (int at : {4, 12, 30, 60}) {
      PlayView p; film(p, sc.w, sc.h, s, s, true);
      double t = 1; p.reset(t); p.changed(t); run(p, t, 0.3);
      const int x = (int)std::lround(at * s / 2), y = x;
      p.set_hover_for_preview(x, y, t); run(p, t, 0.3);
      p.right_click(x, y, t); run(p, t, 0.6);
      assert(p.panel_ == PlayView::Panel::Context);
      assert(!ov(lr(p, PlayView::L_PANEL), p.back_rect()));
      ++checks;
    }
  }
  // ── the account's message: its lines end where the rows' right-hand words end ──
  for (int li = 0; li < i18n::kLangCount; ++li) {
    i18n::set_language((i18n::Lang)li);
    PlayView p; film(p, 1286, 724, 2, 2);
    double t = 1; p.reset(t); p.changed(t); run(p, t, 0.3);
    p.open_panel_for_preview(13, t); run(p, t, 0.4);
    p.open_account(t); run(p, t, 0.4);
    p.login_name_ = "gabriel@tinypeep.dev";
    p.in.account_state = PlayInput::AccountState::Email;
    p.build_rows(); p.layout_rows(); p.panel_dirty_ = true; run(p, t, 0.3);
    const int W = (int)std::lround(p.pw_ / p.panel_draw_s());
    for (auto& r : p.rows_)
      if (r.id == PlayView::R_LOGIN_MSG) {
        assert(!r.segs.empty());
        for (auto& line : r.segs) assert(2 + 23 + text_w(line, 1) <= W - 2 - 4);  // (where the hairlines end)
        ++checks;
      }
  }
  std::printf("release_review_test: the shortcut sheet above the bar and only a song's keys in a song, the queue's title whole, notices under the window's buttons, up next in the window's pixel, full screen's right click under the back arrow, the account's message inside its margin, 8 languages (%d checks) passed\n", checks);
  return 0;
}
