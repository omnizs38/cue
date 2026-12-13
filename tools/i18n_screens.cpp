// The interface's menus in the 8 languages on the screens people use most (1.5, Biel: "os 8 idiomas:
// texto cortado ou apertado"): tests/screen_sizes_test.cpp's sweep (every menu open in turn, every
// window, the four sizes, a film and a song), which checks Portuguese, run in each language on the
// notebooks and the Full HD screens. Prints, per language, the menus out of place and the words cut.
//   g++ -std=c++20 -O2 tools/i18n_screens.cpp <ui and core objects> -o build/i18n_screens
//   build/i18n_screens [report]
#include "../src/core/i18n.h"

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
  const bool report = argc > 1;
  const char* names[] = {"CC", "Style", "Audio", "?", "Speed", "About", "FileInfo", "Language", "Context", "AudioMix", "Queue", "Settings", "More", "Online", "Account"};
  int all_bad = 0, all_cut = 0;
  for (int li = 0; li < i18n::kLangCount; ++li) {
  i18n::set_language((i18n::Lang)li);
  int bad = 0, total = 0, cut = 0, docks = 0;
  std::map<std::string, int> by;
  for (const Screen& sc : survey_screens())
    if (std::string(sc.name).rfind("fhd", 0) == 0 || sc.w <= 1536)
    for (const WindowCase& wc : survey_windows(sc)) {
      if (wc.home) continue;
      for (int size = 0; size < kUiSizes; ++size) {
        const int choice = ui_size_choice(size);
        for (bool music : {false, true}) {
          const double s = ui_scale(sc.dpi(), wc.cw, wc.ch, choice);
          const double ps = music ? s : survey_play_scale(sc.dpi(), wc.cw, wc.ch, choice, s);
          // the bar alone first: whole inside the window
          {
            PlayView p; p.in.dur = 5400; p.in.time = 100; p.in.fullscreen = wc.fullscreen; p.in.audio_only = music;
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
            PlayView p; p.in.dur = 5400; p.in.time = 100; p.in.audio_only = music; p.in.fullscreen = wc.fullscreen;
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
  std::printf("%-8s %d menus, %d out of place, %d words cut", i18n::tag((i18n::Lang)li), total, bad, cut);
  for (auto& [k, v] : by) std::printf(" | %s: %d", k.c_str(), v);
  std::printf("\n");
  all_bad += bad; all_cut += cut; (void)docks;
  }
  return all_bad || all_cut ? 1 : 0;
}
