// The subtitle sync's sign with its menu closed (1.5, Biel 3/12, his option 1): after 2 s of
// listening the bar's CC button carries the menu's light (its pixels change from frame to frame);
// an answer just stops it (8/12: no "CC ✓" any more); nothing before 2 s, nothing with the
// subtitles' menu open (the menu shows the work itself), in the mini player or for a song. And the
// app ends it with every answer and every stop, and cue.log says how long the listening took. (8/12,
// Biel: "não quero que fique enchendo o saco") The subtitle's notices are words, the app's
// (App::sub_notice): "legenda ligada" when one comes in, "legenda acertada" only when the automatic
// moved it a second or more, once a film; never with a menu open, never two within 30 s.
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#define private public
#include "../src/ui/play.h"
#undef private

static std::string read(const char* p) { std::ifstream f(p); std::stringstream s; s << f.rdbuf(); return s.str(); }

static void run(PlayView& p, double& t, double secs, bool active) {
  for (int i = 0; i < (int)(secs * 60); ++i) {
    if (active) p.activity(t);
    t += 1 / 60.0;
    p.tick(t, 1 / 60.0);
    p.take_actions();
  }
}

static void film(PlayView& p, double& t) {
  p.in.dur = 5400; p.in.time = 100;
  p.in.subs = {Track{1, "sub", "por", "", "subrip"}}; p.in.sid = 1; p.in.kind = SubKind::Text;
  p.set_base_scale(2); p.resize(1286, 724, 2); p.reset(t); p.changed(t);
  run(p, t, 0.3, true);
}

int main() {
  int checks = 0;
  {  // nothing before 2 s; then the button's light, moving; an answer: the light stops, no notice
    PlayView p; double t = 1; film(p, t);
    p.in.sub_sync_phase = 1; p.in.sub_sync_since = t; p.changed(t);
    run(p, t, 1.5, true);
    assert(!p.sync_signal_on(t) && !p.sync_signal_shown_); ++checks;
    run(p, t, 0.8, true);
    assert(p.sync_signal_on(t) && p.sync_signal_shown_); ++checks;
    const Layer& D = p.layers[PlayView::L_DOCK];
    assert(D.visible);
    const std::vector<uint32_t> a = D.c.px;
    run(p, t, 0.4, true);
    assert(D.c.px != a); ++checks;  // (the light moved through the button)
    p.toast_text_.clear();
    p.sync_signal_end(t);
    assert(p.toast_text_.empty() && !p.sync_signal_shown_); ++checks;
  }
  {  // with the bar away (watching): the same, quietly
    PlayView p; double t = 1; film(p, t);
    p.in.sub_sync_phase = 1; p.in.sub_sync_since = t; p.changed(t);
    run(p, t, 4.0, false);
    assert(p.sync_signal_shown_);
    p.toast_text_.clear();
    p.sync_signal_end(t);
    assert(p.toast_text_.empty() && !p.sync_signal_shown_); ++checks;
  }
  {  // not sure: the light stops, no notice
    PlayView p; double t = 1; film(p, t);
    p.in.sub_sync_phase = 1; p.in.sub_sync_since = t; p.changed(t);
    run(p, t, 2.5, true);
    p.toast_text_.clear();
    p.sync_signal_end(t);
    assert(p.toast_text_.empty() && !p.sync_signal_shown_); ++checks;
  }
  {  // an answer before 2 s: nothing showed, nothing says it is done (the subtitle just is right)
    PlayView p; double t = 1; film(p, t);
    p.in.sub_sync_phase = 1; p.in.sub_sync_since = t; p.changed(t);
    run(p, t, 1.0, true);
    p.toast_text_.clear();
    p.sync_signal_end(t);
    assert(p.toast_text_.empty()); ++checks;
  }
  {  // the subtitles' menu open: no sign (the menu's own light); opened while the sign showed, it ends quietly
    PlayView p; double t = 1; film(p, t);
    p.in.sub_sync_phase = 1; p.in.sub_sync_since = t; p.changed(t);
    run(p, t, 2.5, true);
    assert(p.sync_signal_shown_);
    p.open_panel_for_preview(0, t);
    run(p, t, 0.3, true);
    assert(!p.sync_signal_on(t) && !p.sync_signal_shown_); ++checks;
    p.toast_text_.clear();
    p.sync_signal_end(t);
    assert(p.toast_text_.empty()); ++checks;
  }
  {  // the mini player and a song: never
    for (int which : {0, 1}) {
      PlayView p; double t = 1;
      if (which == 0) p.in.mini_player = true; else p.in.audio_only = true;
      film(p, t);
      p.in.sub_sync_phase = 1; p.in.sub_sync_since = t; p.changed(t);
      run(p, t, 3.0, true);
      assert(!p.sync_signal_on(t)); ++checks;
    }
  }
  {  // a new file: the sign of the last one is forgotten
    PlayView p; double t = 1; film(p, t);
    p.in.sub_sync_phase = 1; p.in.sub_sync_since = t; p.changed(t);
    run(p, t, 2.5, true);
    p.in.sub_sync_phase = 0; p.reset(t);
    assert(!p.sync_signal_shown_); ++checks;
  }
  {  // the app: every answer and every stop end the sign, and cue.log says how long it listened
    const std::string a = read("src/win/app_sync.cpp");
    const size_t answer = a.find("void App::sync_answer"), cancel = a.find("void App::sync_cancel");
    assert(answer != std::string::npos && cancel != std::string::npos);
    assert(a.find("play_.sync_signal_end(", answer) < a.find("const subsync::Outcome& o", answer)); ++checks;
    assert(a.find("play_.sync_signal_end(now())", cancel) < a.find("void App::", cancel + 10)); ++checks;
    assert(a.find("heard%s, in %.1f s\"") != std::string::npos && a.find("%s, in %.1f s\", run.whole") != std::string::npos); ++checks;
    assert(a.find("now()};") != std::string::npos || a.find("sync_print(sync_track_), now()}") != std::string::npos); ++checks;
    // (8/12) the notices in words: through App::sub_notice (no menu open, 30 s apart), "legenda
    // ligada" when one comes in, "legenda acertada" for a shift of a second or more, once a film
    const std::string app = read("src/win/app.cpp"), h = read("src/win/app.h");
    assert(app.find("toast(\"CC\", \"check\"") == std::string::npos && a.find("toast(\"CC\", \"check\"") == std::string::npos); ++checks;
    assert(app.find("ext > ext_subs_ && now() - loaded_at_ > 1.5) sub_notice(tr(str::toast_sub_on))") != std::string::npos); ++checks;
    const size_t sn = a.find("void App::sub_notice(const char* words)");
    assert(sn != std::string::npos && a.find("play_.panel_open() || t - sub_notice_at_ < kSubNoticeGap) return;", sn) < a.find("\n}", sn)); ++checks;
    assert(a.find("play_.toast(words, \"cc\", t);", sn) < a.find("\n}", sn)); ++checks;
    assert(a.find("else if (shift >= kSubFixedSaid && sub_fixed_film_ != path_)") != std::string::npos &&
           a.find("sub_notice(tr(str::toast_sub_fixed));") != std::string::npos); ++checks;
    assert(h.find("kSubNoticeGap = 30;") != std::string::npos && h.find("kSubFixedSaid = 1.0;") != std::string::npos); ++checks;
  }
  std::printf("sync_sign_test: %d checks passed (the bar's CC button after 2 s, its light just stops, the notices in words, the time in cue.log)\n", checks);
}
