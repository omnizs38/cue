// The QA before 1.5 (ANDAMENTO, section 53), item by item, as Biel decided them (9/12). Each part
// is the case the QA sweep found, drawn by Cue's own code at the screens and sizes it was found at
// (tools/scale_screens.h): it fails on the code before the fix.
//  1. the subtitle switch (S, the menu's, the phone's) is the person's choice: S follows the switch
//  2. the news in English: the first card's title whole
//  3. the queue in German and Japanese: "+ Dateien" and "+ Ordner" whole beside "leeren"
//  4. track names with dashes and dots in their titles ("English – Signs & Songs")
//  5. cue.log says which .exe started, and a second start says it handed over
//  6. a scale under 1 (a window of 1 x 1 pixel) never divides by zero
//  8. a film's 14 subtitles at "maior" on Full HD: the menu stays above the bar
//  9. Settings in full screen at "maior" on Full HD: clear of the back arrow
// 10. a version online picked again is the person's; the files loaded by hand belong to one film
// 12. 1.4.2's "alang" for every file: not read
// (7 is in shortcuts_test; 11, the letters, in i18n_test and glyph_latin_test)
#define private public
#define protected public
#include "../src/ui/play.h"
#include "../src/ui/news_view.h"
#include "../src/ui/queue_view.h"
#undef private
#undef protected
#include "../src/core/i18n.h"
#include "../src/core/log_where.h"
#include "../src/core/track_lang.h"
#include "../src/core/util.h"
#include "../src/core/ui_scale.h"
#include "../src/core/version.h"
#include "../tools/scale_screens.h"
#include "source_root.h"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {
void run(PlayView& p, double& t, double secs) {
  for (double e = 0; e < secs; e += 1 / 60.0) { p.activity(t); t += 1 / 60.0; p.tick(t, 1 / 60.0); p.take_actions(); }
}
std::string read(const std::filesystem::path& root, const char* rel) {
  std::ifstream f(root / rel, std::ios::binary);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}
Track sub(int64_t id, const char* lang, const char* title, bool forced = false, bool sdh = false) {
  Track t{id, "sub", lang, title, "subrip"};
  t.forced = forced; t.hearing_impaired = sdh;
  return t;
}
Screen screen(const char* name) {
  for (const Screen& s : survey_screens()) if (std::string(s.name).rfind(name, 0) == 0) return s;
  assert(false);
  return {};
}
WindowCase window(const Screen& sc, const char* name) {
  for (const WindowCase& w : survey_windows(sc)) if (std::string(w.name) == name) return w;
  assert(false);
  return {};
}
// a film in a window of that screen, at that size, as the sweep (and App) gives it its scale
void film(PlayView& p, const Screen& sc, const WindowCase& wc, int size) {
  const int choice = ui_size_choice(size);
  const double s = ui_scale(sc.dpi(), wc.cw, wc.ch, choice), ps = survey_play_scale(sc.dpi(), wc.cw, wc.ch, choice, s, sc.w);
  p.in.dur = 7384; p.in.time = 2869; p.in.volume = 70; p.in.fullscreen = wc.fullscreen; p.in.w = wc.cw; p.in.h = wc.ch;
  p.in.whole_px = true;
  p.set_base_scale(s);
  p.resize(wc.cw, wc.ch, ps);
}
}  // namespace

int main(int argc, char** argv) {
  const std::filesystem::path root = source_root(argc > 0 ? argv[0] : "");
  int n = 0;

  // ── 1. the S key turns on what the switch shows off (with "none" chosen it took two presses) ──
  {
    i18n::set_language(i18n::Lang::PtBR);
    PlayView p;
    p.in.dur = 1200; p.in.subs = {sub(1, "eng", ""), sub(2, "por", "")};
    p.in.sid = 0; p.in.sub_visible = true;  // ("none" chosen in the menu, or by the series)
    p.resize(1280, 720, 2);
    double t = 1; p.reset(t); p.take_actions();
    p.key("s", false, false, t);
    auto a = p.take_actions();
    assert(a.size() == 1 && a[0].a == PA::SubVisible && a[0].v == 1);
    p.in.sid = 2; p.in.sub_visible = true;
    p.key("s", false, false, t);
    a = p.take_actions();
    assert(a.size() == 1 && a[0].a == PA::SubVisible && a[0].v == 0);
    p.in.sid = 2; p.in.sub_visible = false;
    p.key("s", false, false, t);
    a = p.take_actions();
    assert(a.size() == 1 && a[0].v == 1);
    // App: the switch goes through switch_turn, the series' choice through series_sub, "none" the same
    // way from the menu's row and from the switch
    const std::string app = read(root, "src/win/app.cpp");
    assert(app.find("track_lang::switch_turn(") != std::string::npos);
    assert(app.find("track_lang::series_sub(") != std::string::npos);
    size_t none = 0;
    for (size_t at = 0; (at = app.find("store_.series_sub_none(", at)) != std::string::npos; ++at) ++none;
    assert(none == 2);
    n += 6;
  }

  // ── 2. the news: every card's title whole, in every language, on the home's windows ──
  {
    for (const char* scn : {"fhd-125", "4k-175", "fhd-100", "1366x768", "2560x1600-175"})
      for (int lang = 0; lang < i18n::kLangCount; ++lang)
        for (int size = 0; size < kUiSizes; ++size) {
          i18n::set_language((i18n::Lang)lang);
          const Screen sc = screen(scn);
          const WindowCase wc = window(sc, "home");
          NewsView v;
          v.version = CUE_NEWS_VERSION;
          v.set_size(wc.cw, wc.ch, ui_scale(sc.dpi(), wc.cw, wc.ch, ui_size_choice(size)));
          const str::Id titles[] = {str::news_online_title, str::news_even_title, str::news_next_title};
          assert(v.items_.size() == 3);
          for (int i = 0; i < 3; ++i) {
            const int room = v.items_[i].w - (int)std::lround(2 * 10 * v.s);
            if (text_w(tr(titles[i]), v.s) > room)
              std::fprintf(stderr, "FAIL news %s %s size %d: \"%s\" in %d px\n", i18n::tag((i18n::Lang)lang), scn, size, tr(titles[i]), room);
            assert(text_w(tr(titles[i]), v.s) <= room);
          }
        }
    n += 1;
  }

  // ── 3. the queue: "+ files" and "+ folder" whole beside the clear button's place ──
  {
    int queues = 0;
    for (const char* scn : {"fhd-125", "4k-175"})
      for (int lang = 0; lang < i18n::kLangCount; ++lang)
        for (int size = 0; size < kUiSizes; ++size)
          for (const char* wn : {"filme 16:9", "maximizada", "metade"}) {
            i18n::set_language((i18n::Lang)lang);
            const Screen sc = screen(scn);
            PlayView p;
            film(p, sc, window(sc, wn), size);
            p.in.queue_active = true;  // (empty: the clear button hidden, its place kept)
            double t = 1; p.reset(t); p.changed(t); run(p, t, 0.3);
            p.open_panel_for_preview(10, t); run(p, t, 0.6);
            if (p.panel_ != PlayView::Panel::Queue) continue;
            const QueueView& q = p.queue_view_;
            const double s = q.s_;
            for (int b : {-2, -3}) {  // (kAdd, kFolder in queue_view.cpp)
              const Rect box = q.button(b);
              const std::string label = tr(b == -2 ? str::queue_add_files_short : str::queue_add_folder_short);
              const std::string shown = fit_end(label, std::max(0, box.w - 22 * (int)s), s);
              if (shown != label)
                std::fprintf(stderr, "FAIL queue %s %s size %d %s: \"%s\" shown \"%s\"\n", i18n::tag((i18n::Lang)lang), scn, size, wn, label.c_str(), shown.c_str());
              assert(shown == label);
            }
            ++queues;
          }
    assert(queues > 100);
    n += 1;
  }

  // ── 4. track names with the dashes and dots release groups write ──
  {
    i18n::set_language(i18n::Lang::PtBR);
    struct L { const char* lang; const char* title; const char* want; };
    const L cases[] = {
        {"eng", "English \xe2\x80\x93 Signs & Songs", "English \xc2\xb7 for\xc3\xa7" "ada \xc2\xb7 Signs & Songs"},
        {"fre", "Fran\xc3\xa7" "ais \xe2\x80\x94 Forc\xc3\xa9s", "Fran\xc3\xa7" "ais \xc2\xb7 for\xc3\xa7" "ada"},
        {"pol", "Polski \xc2\xb7 napisy", "Polski \xc2\xb7 napisy"},
        {"eng", "- English -", "English"},
        {"spa", "Espa\xc3\xb1ol \xe2\x80\x93 Forzados", "Espa\xc3\xb1ol \xc2\xb7 for\xc3\xa7" "ada"},
        {"ger", "Deutsch \xe2\x80\x94 Erzwungen", "Deutsch \xc2\xb7 for\xc3\xa7" "ada"},
        {"eng", "English - SDH", "English \xc2\xb7 SDH"},
        {"eng", "English: Commentary", "English \xc2\xb7 Commentary"},
    };
    for (const L& c : cases) {
      std::vector<Track> v = {Track{1, "sub", c.lang, c.title, "subrip"}};
      track_lang::read(v, "C:\\f.mkv");
      const std::string got = track_labels(v)[0];
      if (got != c.want) std::fprintf(stderr, "FAIL label \"%s\": \"%s\", want \"%s\"\n", c.title, got.c_str(), c.want);
      assert(got == c.want);
      assert(got.find("\xe2\x80\x93") == std::string::npos && got.find("\xe2\x80\x94") == std::string::npos && got.find("\xc2\xb7 \xc2\xb7") == std::string::npos);
    }
    n += (int)(sizeof cases / sizeof cases[0]);
  }

  // ── 5. which Cue wrote the log: the .exe and its folder, never the path nor the person's name ──
  {
    using log_where::exe_where;
    assert(exe_where("C:\\Users\\gabcc\\OneDrive\\Documentos\\.tinypeep\\cue 1.5\\TESTAR\\Cue-1.5-teste-39.exe", "C:\\Users\\gabcc") == "Cue-1.5-teste-39.exe in TESTAR");
    assert(exe_where("C:\\Cue\\Cue.exe", "C:\\Users\\gabcc") == "Cue.exe in Cue");
    assert(exe_where("C:\\Users\\gabcc\\AppData\\Local\\Programs\\Cue\\Cue.exe", "C:\\Users\\gabcc") == "Cue.exe in Cue");
    assert(exe_where("C:\\Users\\gabcc\\Cue.exe", "C:\\Users\\gabcc") == "Cue.exe in the user's folder");
    assert(exe_where("D:\\Users\\gabcc\\Cue.exe", "C:\\Users\\gabcc\\") == "Cue.exe in the user's folder");  // (the account's name, on another disk)
    assert(exe_where("D:\\Cue.exe", "C:\\Users\\gabcc") == "Cue.exe in the drive's root");
    assert(exe_where("", "") == "Cue");
    for (const char* p : {"C:\\Users\\gabcc\\Downloads\\Cue.exe", "C:\\Users\\gabcc\\Cue.exe"})
      assert(exe_where(p, "C:\\Users\\gabcc").find("gabcc") == std::string::npos);
    const std::string app = read(root, "src/win/app.cpp"), main_ = read(root, "src/win/main.cpp");
    assert(app.find("log(std::string(\"start \") + CUE_VERSION + \" (\" + cue_exe_where() + \")\")") != std::string::npos);
    const size_t fw = main_.find("SingleInstance::Result::Forwarded) {");
    assert(fw != std::string::npos && main_.find("cue_log_line(", fw) < main_.find("return 0;", fw));
    n += 10;
  }

  // ── 6. a scale under 1 never divides by zero (the fuzzer's 1 x 1 window in the mini player) ──
  {
    assert(div_px(0.5) == 1 && div_px(0) == 1 && div_px(1) == 1 && div_px(2.5) == 2 && div_px(3) == 3);
    for (double s : {0.25, 0.5, 0.75}) {
      PlayView p;
      p.in.dur = 600; p.in.time = 30; p.in.mini_player = true;
      p.in.subs = {sub(1, "por", "")}; p.in.sid = 1;
      p.resize(1, 1, s);
      double t = 1; p.reset(t); p.changed(t); run(p, t, 0.3);
      for (int panel : {0, 3, 11, 14}) { p.open_panel_for_preview(panel, t); run(p, t, 0.2); p.prepare(t); p.close_panel(); }
      p.mouse_move(0, 0, t); run(p, t, 0.2); p.prepare(t);
    }
    // the 12 places: none divides by (int)s any more
    for (const char* f : {"src/ui/play.cpp", "src/ui/home.cpp"}) {
      const std::string src = read(root, f);
      assert(src.find("/ (int)s *") == std::string::npos && src.find("/ (int)s_ *") == std::string::npos);
    }
    n += 3;
  }

  // ── 8. a film's 14 subtitles at "maior", Full HD at 125%: the menu above the bar, scrolling ──
  {
    for (int lang = 0; lang < i18n::kLangCount; ++lang) {
      i18n::set_language((i18n::Lang)lang);
      const Screen sc = screen("fhd-125");
      PlayView p;
      film(p, sc, window(sc, "filme 16:9"), 3);
      p.in.subs = {sub(1, "por", "Brazilian"), sub(2, "por", "European"), sub(3, "spa", "Latin American"), sub(4, "spa", "Castilian"),
                   sub(5, "fre", "Canadian French"), sub(6, "fre", ""), sub(7, "eng", "English (SDH)", false, true), sub(8, "eng", "Forced", true),
                   sub(9, "chi", "Simplified"), sub(10, "chi", "Traditional"), sub(11, "ara", ""), sub(12, "kor", ""), sub(13, "ger", "Deutsch"), sub(14, "jpn", "")};
      track_lang::read(p.in.subs, "C:\\Filmes\\Um Filme (2025).mkv");
      p.in.sid = 1; p.in.kind = SubKind::Text; ++p.in.tracks_revision;
      double t = 1; p.reset(t); p.changed(t); run(p, t, 0.3);
      p.open_panel_for_preview(0, t); run(p, t, 0.7);
      assert(p.panel_ == PlayView::Panel::CC);
      const Rect r = p.panel_rect(), d = p.dock_rect();
      if (r.b() > d.y) std::fprintf(stderr, "FAIL cc %s: menu %d..%d, bar at %d\n", i18n::tag((i18n::Lang)lang), r.y, r.b(), d.y);
      assert(r.b() <= d.y);  // (it went down to the window's foot, over the bar and its own CC button)
    }
    n += 1;
  }

  // ── 9. Settings in full screen at "maior", Full HD at 125%: never over the back arrow ──
  {
    for (int lang = 0; lang < i18n::kLangCount; ++lang) {
      i18n::set_language((i18n::Lang)lang);
      const Screen sc = screen("fhd-125");
      PlayView p;
      film(p, sc, window(sc, "tela cheia"), 3);
      double t = 1; p.reset(t); p.changed(t); run(p, t, 0.3);
      p.open_panel_for_preview(11, t); run(p, t, 0.7);
      const Rect r = p.panel_rect(), b = p.back_rect(), d = p.dock_rect();
      const bool over = r.x < b.r() && b.x < r.r() && r.y < b.b() && b.y < r.b();
      if (over) std::fprintf(stderr, "FAIL settings %s: %d,%d %dx%d, the arrow %d,%d %dx%d\n", i18n::tag((i18n::Lang)lang), r.x, r.y, r.w, r.h, b.x, b.y, b.w, b.h);
      assert(!over && r.x >= 0 && r.r() <= sc.w && r.b() <= d.y);
    }
    n += 1;
  }

  // ── 10. App: an online version picked again is theirs; one film's hand-loaded files are its own ──
  {
    const std::string app = read(root, "src/win/app.cpp"), online = read(root, "src/win/app_online.cpp");
    const size_t hook = app.find("hand_sid_ = hand_aid_ = -1; hand_sub_file_ = false;");
    assert(hook != std::string::npos && app.find("hand_sub_files_.clear();", hook) - hook < 80);
    const size_t put = online.find("void App::online_put(");
    assert(put != std::string::npos && online.find("else if (theirs) note_hand_sub(t.id);", put) != std::string::npos);
    n += 2;
  }

  // ── 12. the audio of a file: its own choice; 1.4.2's "alang" for every file is gone ──
  {
    const std::string app = read(root, "src/win/app.cpp"), store = read(root, "src/core/store.cpp"), store_h = read(root, "src/core/store.h");
    assert(app.find("store_.alang") == std::string::npos && app.find("store_.slang") == std::string::npos);
    assert(store.find("pf[\"alang\"]") == std::string::npos && store.find("pf[\"slang\"]") == std::string::npos);
    assert(store_h.find("std::string slang, alang;") == std::string::npos);
    n += 3;
  }

  std::printf("qa_fixes_test: %d checks (the QA's items 1 to 6, 8, 9, 10 and 12, as Biel decided them)\n", n);
}
