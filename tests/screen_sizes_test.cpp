// The interface on the screens people use (1.5, Biel: "tamanho e escala", the notebooks first): every
// screen of tools/scale_screens.h (Full HD at 100, 125 and 150%, the notebooks from 1280 x 800 to
// 2880 x 1800, the big monitors), in each of its windows (maximized, full screen, snapped to half,
// the smallest, a film's, a phone video's) and at the four interface sizes, a film and a song, with
// every menu open in turn. Each menu whole inside the window, clear of the window's buttons, the
// back arrow and the bar; no menu's words cut; the bar whole inside the window. And the default
// size on the screens that matter most lands where it was approved (see the end).
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#define private public
#include "../src/ui/play.h"
#undef private
#include "../tools/scale_screens.h"

static bool ov(const Rect& a, const Rect& b) { return a.w > 0 && b.w > 0 && a.x < b.r() && b.x < a.r() && a.y < b.b() && b.y < a.b(); }

int main(int argc, char** argv) {
  const bool report = argc > 1;  // (with any argument: list every case, do not stop at the first)
  const char* names[] = {"CC", "Style", "Audio", "?", "Speed", "About", "FileInfo", "Language", "Context", "AudioMix", "Queue", "Settings", "More", "Online", "Account"};
  int bad = 0, total = 0, cut = 0, docks = 0;
  std::map<std::string, int> by;
  for (const Screen& sc : survey_screens())
    for (const WindowCase& wc : survey_windows(sc)) {
      if (wc.home) continue;
      for (int size = 0; size < kUiSizes; ++size) {
        const int choice = ui_size_choice(size);
        for (bool music : {false, true}) {
          const double s = ui_scale(sc.dpi(), wc.cw, wc.ch, choice);
          const double ps = music ? s : survey_play_scale(sc.dpi(), wc.cw, wc.ch, choice, s, sc.w);
          // the bar alone first: whole inside the window
          {
            PlayView p; p.in.dur = 5400; p.in.time = 100; p.in.fullscreen = wc.fullscreen; p.in.audio_only = music; p.in.whole_px = whole_size(choice);
            p.set_base_scale(s); p.resize(wc.cw, wc.ch, ps); double t = 1; p.reset(t); p.changed(t);
            for (int i = 0; i < 30; ++i) { p.activity(t); t += 1 / 60.; p.tick(t, 1 / 60.); p.take_actions(); }
            const Rect d = p.dock_rect();
            ++docks;
            if (d.x < 0 || d.y < 0 || d.r() > wc.cw || d.b() > wc.ch) {
              ++bad; by["bar out"]++;
              if (report || bad <= 10) std::printf("bar out: %s %s %s s=%.1f ps=%.1f dock %d,%d %dx%d\n", sc.name, wc.name, kSizeNames[size], s, ps, d.x, d.y, d.w, d.h);
            }
          }
          for (int which : {0, 1, 2, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14}) {
            if (music && (which == 0 || which == 1 || which == 13 || which == 14)) continue;
            PlayView p; p.in.dur = 5400; p.in.time = 100; p.in.audio_only = music; p.in.fullscreen = wc.fullscreen; p.in.whole_px = whole_size(choice);
            p.in.cover_scene = music; p.in.has_cover = music; p.in.cover_art = music;
            if (music) { p.in.music_title = "Census Designated"; p.in.music_artist = "Jane Remover"; p.in.music_scene = MusicScene::wide(); }
            else {
              p.in.subs = {Track{1, "sub", "por", "", "subrip"}, Track{2, "sub", "eng", "English (SDH)", "subrip"}}; p.in.sid = 1; p.in.kind = SubKind::Text;
              p.in.sub_text = {"porque é tudo só encenação."}; p.in.sub_lines = 1;
              p.in.online_available = true; p.in.online_auto = true; p.in.online_state = PlayInput::OnlineState::Found;
              p.in.online = {{"WEB · 1080p", 1, 1, true, true}, {"Blu-ray · 1080p", 2, 2, false, false}, {"WEB · 720p · FLUX", 3, 0, false, false}};
            }
            p.in.audios = {Track{1, "audio", "por", "", ""}, Track{2, "audio", "eng", "Commentary", ""}}; p.in.aid = 1;
            p.in.queue_active = true; for (uint32_t i = 1; i <= 6; ++i) p.in.queue.push_back({i, "item " + std::to_string(i), i == 1, music});
            p.in.smooth_available = true;
            p.set_base_scale(s); p.resize(wc.cw, wc.ch, ps); double t = 1; p.reset(t);
            if (music) p.in.music_view = music_view(p.in.music_scene, music_frame_for(wc.cw, wc.ch, s), wc.cw, wc.ch, wc.ch * 8 / 10);
            p.changed(t);
            for (int i = 0; i < 30; ++i) { p.activity(t); t += 1 / 60.; p.tick(t, 1 / 60.); }
            p.open_panel_for_preview(which, t);
            for (int i = 0; i < 40; ++i) { p.activity(t); t += 1 / 60.; p.tick(t, 1 / 60.); p.take_actions(); }
            if (p.panel_ == PlayView::Panel::None) continue;
            const Layer& L = p.layers[PlayView::L_PANEL];
            if (!L.visible) continue;
            ++total;
            const Rect r{L.x, L.y, L.c.w, L.c.h};
            std::string what;
            if (r.x < 0 || r.y < 0 || r.r() > wc.cw || r.b() > wc.ch) what += " out";
            // (full screen has no window buttons nor back arrow; the right-click menu opens at the pointer)
            if (!wc.fullscreen && which != 8 && ov(r, p.chrome_rect())) what += " chrome";
            if (!wc.fullscreen && which != 8 && ov(r, p.back_rect())) what += " back";
            const bool scene_list = p.panel_ == PlayView::Panel::Queue && p.scene_list();
            // (the smallest window, 180 art px high: the subtitles' style and the list, taller than the
            // room above the bar, cover its right end; a click outside closes them. Kept, Biel 3/12:
            // to fit they would go down to 1 px, words 7 px high)
            const bool tall_in_smallest = !std::strcmp(wc.name, "minima") && (which == 1 || which == 10);
            if (!scene_list && !tall_in_smallest && ov(r, p.dock_rect())) what += " dock";
            // the menu's words: a label cut with "…" where it had room in a wider window is a cut word
            for (const auto& row : p.rows_) {
              if (row.label.empty() || row.display_label.empty() || row.display_label == row.label) continue;
              if (row.display_label.find("…") == std::string::npos) continue;
              if (row.label.size() > 40) continue;  // (a file's or a version's long name: shortened on purpose)
              ++cut;
              by[std::string("cut ") + names[which]]++;
              if (report) std::printf("cut: %s %s %s %s \"%s\" -> \"%s\"\n", sc.name, wc.name, kSizeNames[size], names[which], row.label.c_str(), row.display_label.c_str());
            }
            if (!what.empty()) {
              ++bad; by[std::string(music ? "music " : "film ") + names[which] + what]++;
              if (report || bad <= 20)
                std::printf("%s %s %s %s %s s=%.1f ps=%.1f panel %d,%d %dx%d:%s\n", sc.name, wc.name, kSizeNames[size], music ? "music" : "film",
                            names[which], s, ps, r.x, r.y, r.w, r.h, what.c_str());
            }
          }
        }
      }
    }
  for (auto& [k, v] : by) std::printf("  %s: %d\n", k.c_str(), v);
  std::printf("screen_sizes_test: %d menus and %d bars on %zu screens, %d out of place, %d words cut\n", total, docks, survey_screens().size(), bad, cut);
  if (report) return 0;
  assert(bad == 0 && cut == 0 && total > 5000);

  // (1.5, Biel 3/12) the default size where it was approved, on the screens of the list: whole art px
  // on Full HD at 100, 125 and 150% in every window but the smallest and the phone video's; the
  // notebooks' phone video never 1 px; Biel's 4K at 175% as it was (his reference)
  int locked = 0;
  for (const Screen& sc : survey_screens())
    for (const WindowCase& wc : survey_windows(sc)) {
      const Survey v = survey(sc, wc, kDefaultUiSize);
      const std::string w = wc.name, n = sc.name;
      if (n.rfind("fhd-", 0) == 0 && w != "minima" && w != "celular 9:16") { assert(v.ps == 2); ++locked; }
      if ((n == "1366x768-100" || n == "1280x800-100") && w == "celular 9:16") { assert(v.ps == 1.5); ++locked; }
      if (w == "celular 9:16") assert(v.ps >= 1.5);  // (no phone video's bar at 1 px on any screen of the list)
      if (n == "4k-175-referencia") {
        // (1.5, Biel 8/12: whole art px from 2 up; beside another window 3.5 -> 4, as maximized; the
        // smallest window 2.5 -> 2)
        // (9/12: beside another window 3, Biel: 4 "ficou gigante")
        const double want = w == "filme 16:9" || w == "home" || w == "celular 9:16" || w == "metade" ? 3 : w == "maximizada" || w == "tela cheia" ? 4 : 2;
        assert(v.ps == want);
        ++locked;
      }
      // the bar's share of the window's height never more than now: a quarter in the smallest window,
      // 17.5% in a film's own window (1280 x 800 at 100%, 17%: Biel's "B" on a small notebook), an
      // eighth maximized, in full screen or beside another window (his 4K: 8.5 and 7.9%)
      if (!wc.home && 100.0 * v.dock_h / wc.ch > (w == "minima" ? 25 : w == "filme 16:9" ? 17.5 : 12.5))
        std::fprintf(stderr, "FAIL share %s %s: bar %d px of %d (%.1f%%)\n", sc.name, wc.name, v.dock_h, wc.ch, 100.0 * v.dock_h / wc.ch);
      if (!wc.home) assert(100.0 * v.dock_h / wc.ch <= (w == "minima" ? 25 : w == "filme 16:9" ? 17.5 : 12.5));
    }
  assert(locked >= 24);
  std::printf("screen_sizes_test: the approved sizes on %d windows passed\n", locked);
}
