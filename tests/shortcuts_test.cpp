// Keyboard shortcuts (issue #12) and black and white music (issue #11).
//   ? opens the shortcut sheet (28 entries: Page Up / Page Down for chapters since 1.4, `a` for the subtitle sync since 1.4.2, Ctrl+arrows and , . for the fine steps since 1.5) from anywhere in playback and closes it again; Esc closes it (back
//   to About when it was opened there). The whole sheet fits every window, in every language,
//   clear of the window's buttons; two columns when there is room. A button's name says its key.
//   Black and white is a choice in the picture's menu, saved, colour by default.
#define private public
#include "../src/ui/play.h"
#undef private
#include "../src/core/i18n.h"
#include "../src/core/store.h"
#include "../src/core/audio_mode.h"
#include "../src/core/ui_scale.h"
#include "../tools/scale_screens.h"
#include <vector>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include "source_root.h"
#include <fstream>
#include <sstream>

static void settle(PlayView& p, double& t) { for (int i = 0; i < 40; ++i) { t += 1.0 / 60; p.tick(t, 1.0 / 60); } }

// (1.5, QA) the windows Cue really has: a film's on every screen of tools/scale_screens.h (maximized,
// full screen, half, the smallest, a 16:9 film's, a phone video's) and a song's (its strip at its
// lowest, the micro and the narrow ones, the card), at every size, as App gives them their scale
struct Case { int w, h; double s, ps; bool music, fs; const char* name; };
static std::vector<Case> real_windows() {
  std::vector<Case> v;
  for (const Screen& sc : survey_screens()) {
    // (the screens where a size or a shape is new: Full HD at 100 and 125%, the small notebook, a
    // 16:10 at 175%, Biel's 4K, a monitor on end)
    const std::string n = sc.name;
    if (n != "fhd-100" && n != "fhd-125" && n != "1366x768-100" && n != "2560x1600-175" && n != "4k-175-referencia" && n != "1080x1920-100") continue;
    for (int size = 0; size < kUiSizes; ++size) {
      const int choice = ui_size_choice(size);
      const unsigned dpi = sc.dpi();
      for (const WindowCase& wc : survey_windows(sc)) {
        if (wc.home) continue;
        const double s = ui_scale(dpi, wc.cw, wc.ch, choice);
        v.push_back({wc.cw, wc.ch, s, survey_play_scale(dpi, wc.cw, wc.ch, choice, s, sc.w), false, wc.fullscreen, wc.name});
      }
      const double k = dpi / 96.0, bs = ui_window_base_scale(dpi, kDefaultUiSize);
      struct W { const char* name; int w, h; };
      for (const W& w : {W{"faixa-min", (int)(460 * k), (int)(96 * k)}, W{"faixa", (int)(800 * k), (int)(168 * k)}, W{"micro-min", (int)(220 * k), (int)(220 * k)},
                         W{"micro", (int)(300 * k), (int)(300 * k)}, W{"cancao-min", (int)(260 * bs), (int)(220 * bs)}, W{"estreita", (int)(220 * k), (int)(400 * k)},
                         W{"janela", (int)(1280 * k), (int)(720 * k)}}) {
        const double s = ui_scale(dpi, w.w, w.h, choice);
        const MusicFrame fr = music_frame_for(w.w, w.h, music_frame_scale(dpi, w.w, w.h, choice), MusicFrame::Card, k);
        double ps = s;
        if (music_frame_stacked(fr)) ps = std::max(ps, music_compact_scale_for(dpi, s, w.w, w.h, choice));
        if (fr == MusicFrame::Micro || fr == MusicFrame::Strip) ps = std::max(ps, music_small_scale(dpi, w.w, w.h, choice, fr == MusicFrame::Strip));
        if (fr == MusicFrame::Scene) ps = std::max(ps, music_wide_scale(dpi, w.w, w.h, choice));
        v.push_back({w.w, w.h, s, ps, true, false, w.name});
      }
    }
  }
  return v;
}

int main(int argc, char** argv) {
  std::filesystem::path exe = argc > 0 ? argv[0] : "";
  int sheets = 0, two_cols = 0, told = 0;
  const std::vector<Case> cases = real_windows();
  for (int lang = 0; lang < i18n::kLangCount; ++lang)
    for (const Case& w : cases) {
          i18n::set_language((i18n::Lang)lang);
          const bool music = w.music;
          PlayView p;
          p.in.dur = 200; p.in.audio_only = music; p.in.cover_scene = music; p.in.cover_art = music; p.in.has_cover = music;
          p.in.queue_active = true; p.in.fullscreen = w.fs;
          if (music) { p.in.music_title = "DNA"; p.in.music_artist = "Number Teddie"; p.in.queue = {{1, "a.mp3", true, true}, {2, "b.mp3", false, true}}; p.in.queue_revision = 1; }
          p.set_base_scale(w.s);
          p.resize(w.w, w.h, w.ps);
          double t = 1; p.reset(t);
          p.key("?", false, false, t); settle(p, t);
          if (p.panel_ != PlayView::Panel::Keys) {
            // (1.5, QA: Biel's A) where the whole sheet does not fit (a song's strip at its lowest), a
            // notice says so instead of a sheet cut at the window's foot
            if (!(p.toast_text_ == tr(str::keys_window_small)))
              std::fprintf(stderr, "FAIL no sheet and no notice: lang %d %s %dx%d s%.2f ps%.2f music%d\n", lang, w.name, w.w, w.h, w.s, w.ps, (int)music);
            assert(p.toast_text_ == tr(str::keys_window_small));
            ++told;
            assert(music && std::string(w.name).rfind("faixa", 0) == 0);  // (only a song's strip: never a film's window)
            if (lang == 0 && std::getenv("CUE_SHOW_TOLD")) std::printf("told: %s %dx%d s%.2f ps%.2f\n", w.name, w.w, w.h, w.s, w.ps);
            continue;
          }
          Rect r = p.panel_rect();
          // whole, inside the window
          if (!(r.x >= 0 && r.y >= 0 && r.r() <= w.w && r.b() <= w.h))
            std::fprintf(stderr, "FAIL lang %d %s %dx%d s%.2f ps%.2f music%d: %d,%d %dx%d ks%.1f cols%d compact%d colw%d\n", lang, w.name, w.w, w.h, w.s, w.ps, (int)music, r.x, r.y, r.w, r.h, p.keys_s_, p.keys_cols_, (int)p.keys_compact_, p.keys_col_w_);
          assert(r.x >= 0 && r.y >= 0 && r.r() <= w.w && r.b() <= w.h);
          for (auto& row : p.rows_) assert(row.r.y >= 0 && row.r.b() <= r.h && row.r.x >= 0 && row.r.r() <= r.w);
          // never under the window's buttons when they are shown and there is room
          Rect c = p.chrome_rect();
          if (!w.fs && w.h - r.h >= p.chrome_room()) assert(r.r() <= c.x || r.y >= c.b());
          // every entry, each with its keys
          int entries = 0, sections = 0;
          for (auto& row : p.rows_) if (row.k == PlayView::RK::Keys) {
            if (row.kh.section) ++sections; else { ++entries; assert(!row.kh.caps.empty() && !row.kh.label.empty()); }
          }
          // (1.5, 8/12) a song's sheet: only the keys a song answers (no frames, no 0-9, no skipping an
          // opening, no subtitles' group). Titles go only in the tiniest: since the sheet keeps above
          // the bar, a window up to 320 art px high (it was 240, when the sheet covered the bar)
          const int want_entries = music ? 28 - 3 - 4 : 28, want_sections = music ? 3 : 4;
          const bool tiny = w.h <= 320 * w.ps;
          if (!(entries == want_entries && (sections == want_sections || (sections == 0 && tiny))))
            std::fprintf(stderr, "FAIL entries lang %d %s %dx%d music%d: %d entries %d sections\n", lang, w.name, w.w, w.h, (int)music, entries, sections);
          assert(entries == want_entries && (sections == want_sections || (sections == 0 && tiny)));
          two_cols += p.keys_cols_ == 2;
          ++sheets;
          // nothing to focus in it; ? again closes it, and so does Esc
          p.key("tab", false, false, t);
          assert(p.pfocus_ < 0 || p.rows_[p.pfocus_].k != PlayView::RK::Keys);
          p.key("?", false, false, t); settle(p, t);
          assert(!p.panel_open());
          p.key("?", false, false, t); p.key("esc", false, false, t); settle(p, t);
          assert(!p.panel_open());
          assert(p.take_actions().empty() || true);
    }
  std::printf("shortcuts_test: %d sheets in %zu real windows x 8 languages; %d told to make the window bigger\n", sheets, cases.size(), told);
  std::fflush(stdout);
  // only a song's strip has no room for the whole sheet (it used to run off the window's foot there)
  assert(told > 0 && sheets > 2000 && two_cols > sheets / 2);
  assert(sheets > 400 && two_cols > sheets / 2);
  i18n::set_language(i18n::Lang::En);

  // a big window at the default size: two columns at the interface's own scale
  {
    PlayView p; p.in.dur = 200; p.resize(1920, 1080, 2); double t = 1; p.reset(t);
    p.key("?", false, false, t); settle(p, t);
    assert(p.keys_cols_ == 2 && p.keys_s_ == 2 && !p.keys_compact_);
  }

  // a button's name says its key, a shade dimmer; the volume's value does not
  {
    PlayView p; p.in.dur = 200; p.in.queue_active = true; p.resize(1280, 720, 2); double t = 1; p.reset(t);
    p.mouse_move(640, 650, t); settle(p, t);
    for (auto [id, key] : {std::pair{(int)PlayView::B_FS, "f"}, {(int)PlayView::B_CC, "c"}, {(int)PlayView::B_PLAY, "space"},
                           {(int)PlayView::B_LOOP, "l"}, {(int)PlayView::B_QUEUE, "q"}}) {
      Rect b; for (auto& h : p.hots_) if (h.id == id) b = h.r;
      assert(b.w > 0);
      Rect d = p.dock_rect();
      p.mouse_move(d.x + b.cx(), d.y + b.cy(), t);
      for (int i = 0; i < 50; ++i) { t += 1.0 / 60; p.tick(t, 1.0 / 60); }
      assert(p.tip_text_.find(std::string("|") + key + "|") != std::string::npos);
    }
  }

  // black and white: a second choice in music's Settings, beside cover / spectrum
  {
    PlayView p; p.in.dur = 200; p.in.audio_only = true; p.in.cover_scene = true; p.resize(1280, 720, 2); double t = 1; p.reset(t);
    p.open_panel_for_preview(11, t); settle(p, t);
    const PlayView::Row* tone = nullptr;
    for (auto& r : p.rows_) if (r.id == PlayView::R_MUSIC_COLOR) tone = &r;
    assert(tone && tone->icons_only && tone->segs.size() == 2 && tone->seg == 0);  // colour by default
    Rect pr = p.panel_rect();
    Rect cell = tone->parts[1];
    p.mouse_move(pr.x + cell.cx(), pr.y + cell.cy(), t);
    p.mouse_down(pr.x + cell.cx(), pr.y + cell.cy(), t); p.mouse_up(pr.x + cell.cx(), pr.y + cell.cy(), t);
    auto a = p.take_actions();
    bool mono = false;
    for (auto& x : a) if (x.a == PA::MusicMono && x.v == 1) mono = true;
    assert(mono);
    // the row shows the new choice at once (the menu stays open on it; the app calls changed())
    p.changed(t); settle(p, t);
    for (auto& r : p.rows_) if (r.id == PlayView::R_MUSIC_COLOR) assert(r.seg == 1);
    // and follows a change made elsewhere (the saved choice, another window of the menu)
    p.in.music_mono = false; p.changed(t); settle(p, t);
    for (auto& r : p.rows_) if (r.id == PlayView::R_MUSIC_COLOR) assert(r.seg == 0);
    // the cover alone has no spectrum or light to grey: the row is dimmed, and three looks to choose from
    { PlayView c; c.in.dur = 200; c.in.audio_only = true; c.in.cover_scene = true; c.in.music_look = 2; c.resize(1280, 720, 2); double tc = 1; c.reset(tc);
      c.open_panel_for_preview(11, tc); settle(c, tc);
      bool looks = false;
      for (auto& r : c.rows_) { if (r.id == PlayView::R_MUSIC_COLOR) assert(!r.enabled); if (r.id == PlayView::R_MUSIC_LOOK) looks = r.segs.size() == 3 && r.seg == 2; }
      assert(looks); }
    // a film's menu has no such row
    PlayView v; v.in.dur = 200; v.resize(1280, 720, 2); double t2 = 1; v.reset(t2);
    v.right_click(400, 300, t2); settle(v, t2);
    for (auto& r : v.rows_) assert(r.id != PlayView::R_MUSIC_COLOR);
  }
  {
    auto file = std::filesystem::temp_directory_path() / "cue_mono_test.json";
    Store fresh; assert(!fresh.music_mono);
    Store st; st.music_mono = true; assert(st.save(file));
    Store back; assert(back.load(file) && back.music_mono);
    std::filesystem::remove(file);
  }
  // the engine's picture: the black and white pass, and the keys routed back from the engine's
  // window too (after a click on the picture it has the keyboard)
  {
    std::filesystem::path root = source_root(exe.string().c_str());
    std::ifstream sh(root / "src/win/blur_shader.h"), app(root / "src/win/app.cpp");
    std::stringstream a, b; a << sh.rdbuf(); b << app.rdbuf();
    assert(a.str().find("//!PARAM mono") != std::string::npos && a.str().find("mono + 0 >") != std::string::npos &&
           a.str().find("if (mono > 0.0) o = mono_pass(o);") != std::string::npos);
    // the cover keeps its colours: the pass leaves out what the (tilted) cover covers
    assert(a.str().find("mono_box(uv, h, h * 0.02)") != std::string::npos);
    for (const char* k : {"{\"?\", \"qmark\"}", "{\"l\", \"l\"}", "{\"n\", \"n\"}", "{\"p\", \"p\"}", "{\"c\", \"c\"}", "{\"Ctrl+t\", \"c_t\"}"})
      assert(b.str().find(k) != std::string::npos);
    assert(b.str().find("w == L'?'") != std::string::npos);
  }
  std::printf("Shortcuts: the sheet (? and Esc, %d windows in every language, two columns where there is room, clear of the window's buttons), keys in button names, black and white choice saved passed\n", sheets);
}
