// Whole art pixels (1.5, Biel 8/12: "a melhor UI/UX possível, qualidade Apple"). At 2.5 or 3.5 the
// pixel font's strokes alternate 2 and 3 px (or 3 and 4): letters uneven side by side. At the small
// and the standard interface sizes, from 2 up, every scale is a whole number of art px: the bar's
// in every window of every screen of the list, a phone video's, music's framings, the mini players,
// the smallest windows, the menus that step down to fit, music's larger words, the welcome and the
// news. A half step falls to the whole neighbour whose bar (about 41 art px) takes nearer 8% of the
// window's height, the share it has on Biel's 4K at 175%. "grande" and "maior" keep their half steps.
#include <cassert>
#include <cmath>
#include <cstdio>
#define private public
#include "../src/ui/play.h"
#include "../src/ui/onboarding.h"
#include "../src/ui/news_view.h"
#undef private
#include "../tools/scale_screens.h"

static bool whole(double v) { return v < 2 || std::fabs(v - std::round(v)) < 1e-9; }
static bool on_grid(double v) { return std::fabs(v * 2 - std::round(v * 2)) < 1e-9; }

int main() {
  int checked = 0, halves_large = 0;
  // 1. the interface's scale, a film's (a phone video's too), music's framings, the mini players
  for (const Screen& sc : survey_screens())
    for (const WindowCase& wc : survey_windows(sc))
      for (int i = 0; i < kUiSizes; ++i) {
        const int choice = ui_size_choice(i);
        const unsigned dpi = sc.dpi();
        const double s = ui_scale(dpi, wc.cw, wc.ch, choice), base = ui_base_scale(dpi, choice);
        const double ps = survey_play_scale(dpi, wc.cw, wc.ch, choice, s, sc.w);
        const double music[] = {music_compact_scale(s, wc.cw, wc.ch, choice, base), music_small_scale(dpi, wc.cw, wc.ch, choice, false),
                                music_small_scale(dpi, wc.cw, wc.ch, choice, true), music_wide_scale(dpi, wc.cw, wc.ch, choice)};
        for (double v : {s, base, ps}) assert(on_grid(v));
        for (double v : music) assert(on_grid(v));
        // (1.5, Biel 10/12) the mini players keep 1.4.2's half steps (2.5 at 150% and 175%)
        assert(on_grid(mini_scale(dpi, wc.cw, wc.ch, choice, false)) && on_grid(mini_scale(dpi, wc.cw, wc.ch, choice, true)));
        if (whole_size(choice)) {
          if (!whole(s) || !whole(base) || !whole(ps)) std::fprintf(stderr, "FAIL %s %s %s s=%.1f base=%.1f ps=%.1f\n", sc.name, wc.name, kSizeNames[i], s, base, ps);
          assert(whole(s) && whole(base) && whole(ps));
          for (double v : music) assert(whole(v));
          ++checked;
        } else if (!whole(s) || !whole(ps)) ++halves_large;
      }
  assert(checked > 100);
  assert(halves_large > 0);  // ("grande" and "maior" keep their half steps)
  // the mini players at 1.4.2's pixel (Biel 10/12: "eu gostava do jeito que estava na 1.4.2"): his
  // 4K at 175% and 150% at 2.5, 125% at 2, 100% at 1.5, 200% at 3, in their default windows
  for (auto [dpi, want] : {std::pair{96u, 1.5}, {120u, 2.0}, {144u, 2.5}, {168u, 2.5}, {192u, 3.0}}) {
    const double k = dpi / 96.0;
    assert(mini_scale(dpi, (int)std::lround(540 * k), (int)std::lround(540 * k * 9 / 16), kDefaultUiSize, false) == want);
    assert(mini_scale(dpi, mini_card_long(dpi, kDefaultUiSize), (int)std::lround(mini_card_long(dpi, kDefaultUiSize) / 1.9), kDefaultUiSize, true) == want);
    assert(std::lround(mini_card_long(dpi, kDefaultUiSize) / want) == kCardArtW);  // (one composition on every screen)
  }

  // 2. the rule: a half step's whole neighbours, the one whose bar is nearer 8% of the height, the
  // larger one only where there is room for it
  assert(art_settle(2.5, 1392, 99) == 3);   // 2560 x 1440 at 100%, maximized: 8.8% (2 was 5.9%)
  assert(art_settle(3.5, 2076, 99) == 4);   // Biel's 4K at 175%, beside another window: 7.9%
  assert(art_settle(2.5, 450, 99) == 2);    // the smallest window
  assert(art_settle(2.5, 1392, 2.9) == 2);  // no room for 3
  assert(art_settle(1.5, 900, 99) == 1.5 && art_settle(3, 900, 99) == 3);  // (under 2, and whole: as they are)
  // width leads: a 2.39:1 window has the controls of the 16:9 one of the same width
  for (int w : {1920, 2560, 3840}) assert(ui_scale(96, w, (int)(w / 2.39), kDefaultUiSize) == ui_scale(96, w, w * 9 / 16, kDefaultUiSize));
  // Biel's screens: his 4K at 175% (maximized 4, a film's window 3, beside another window 3 (9/12:
  // a raised bar's half step goes down; 4 was "gigante"), the smallest 2) and his notebook, Full HD
  // at 125% (2)
  assert(ui_scale(168, 3840, 2076, kDefaultUiSize) == 4 && ui_scale(168, 2573, 1447, kDefaultUiSize) == 3);
  assert(survey_play_scale(168, 1920, 2076, kDefaultUiSize, ui_scale(168, 1920, 2076, kDefaultUiSize), 3840) == 3 && ui_base_scale(168, kDefaultUiSize) == 2);
  assert(ui_scale(120, 1920, 1020, kDefaultUiSize) == 2 && ui_scale(120, 1286, 724, kDefaultUiSize) == 2);

  // 3. the menus that step down to fit, music's lists and its larger words: on the grid the bar is
  {
    PlayView p;
    p.in.whole_px = true;
    assert(p.px_floor(2.7) == 2 && p.px_round(4.5) == 4 && p.px_round(3.75) == 4 && p.px_round(5.25) == 5 && p.px_down(3) == 2 && p.px_down(4) == 3);
    assert(p.px_down(2) == 1.5 && p.px_floor(1.7) == 1.5);  // (under 2: half steps)
    p.in.whole_px = false;  // ("grande" and "maior": as before)
    assert(p.px_floor(2.7) == 2.5 && p.px_round(4.5) == 4.5 && p.px_down(3) == 2.5 && p.px_round(3.75) == 4);
  }
  int panels = 0;
  for (const Screen& sc : survey_screens())
    for (const WindowCase& wc : survey_windows(sc)) {
      if (wc.home) continue;
      for (int i : {0, 1}) {
        const int choice = ui_size_choice(i);
        const double s = ui_scale(sc.dpi(), wc.cw, wc.ch, choice), ps = survey_play_scale(sc.dpi(), wc.cw, wc.ch, choice, s, sc.w);
        for (int which : {0, 1, 11, 12}) {
          PlayView p; p.in.dur = 5400; p.in.time = 100; p.in.fullscreen = wc.fullscreen; p.in.whole_px = true;
          p.in.subs = {Track{1, "sub", "por", "", "subrip"}}; p.in.sid = 1; p.in.kind = SubKind::Text;
          p.set_base_scale(s); p.resize(wc.cw, wc.ch, ps); double t = 1; p.reset(t); p.changed(t);
          for (int k = 0; k < 20; ++k) { p.activity(t); t += 1 / 60.; p.tick(t, 1 / 60.); }
          p.open_panel_for_preview(which, t);
          for (int k = 0; k < 30; ++k) { p.activity(t); t += 1 / 60.; p.tick(t, 1 / 60.); p.take_actions(); }
          if (p.panel_ == PlayView::Panel::None) continue;
          if (!whole(p.panel_s()) || (p.panel_fit_ > 0 && !whole(p.panel_fit_)))
            std::fprintf(stderr, "FAIL menu %d %s %s %s panel_s=%.1f fit=%.1f\n", which, sc.name, wc.name, kSizeNames[i], p.panel_s(), p.panel_fit_);
          assert(whole(p.panel_s()) && (p.panel_fit_ <= 0 || whole(p.panel_fit_)));
          ++panels;
        }
      }
    }
  assert(panels > 200);
  // music's words in a song's window: the title (twice or one and a half the type), the artist (a
  // size up), the lists beside the cover
  for (double s : {2.0, 3.0, 4.0})
    for (int w : {900, 1400, 1920, 2560}) {
      PlayView p; p.in.whole_px = true; p.in.audio_only = true; p.in.cover_scene = p.in.has_cover = p.in.cover_art = true; p.in.dur = 200;
      p.in.music_title = "Census Designated"; p.in.music_artist = "Jane Remover"; p.in.music_scene = MusicScene::wide();
      p.set_base_scale(s); p.resize(w, w * 9 / 16, s); double t = 1; p.reset(t); p.changed(t);
      for (int k = 0; k < 20; ++k) { p.activity(t); t += 1 / 60.; p.tick(t, 1 / 60.); }
      assert(whole(p.beside_scale()) && whole(p.over_scale()) && whole(p.px_round(s * 1.5)) && whole(p.px_round(s * 1.25)));
    }

  // 4. the welcome and the news, in their own comfortable pixels
  for (int w : {800, 1280, 1715, 1920, 2573, 3840})
    for (double ui : {2.0, 3.0, 4.0}) {
      const int h = w * 9 / 16;
      OnboardingView ob; ob.set_size(w, h, ui);
      assert(whole(ob.s));
      for (int i = 0; i < 2; ++i) assert(whole(ob.ctrl_s_[i]) && whole(ob.eff_s_[i]));
      NewsView nv; nv.set_size(w, h, ui);
      assert(whole(nv.s));
    }
  std::printf("whole_pixel_test: %d scales and %d menus on whole art px at the small and standard sizes; %d half steps kept at the large ones\n",
              checked, panels, halves_large);
}
