// (1.5, a request Biel passed on 5/12: "there is no shortcut for tiny seek steps") Ctrl+arrows step
// one second; , and . step one frame back or on, paused (as YouTube and mpv); a song has no frames.
// The shortcut sheet lists both.
#define private public
#include "../src/ui/play.h"
#undef private
#include "../src/core/i18n.h"
#include <cassert>
#include <cstdio>

static PlayView make(bool music) {
  PlayView p;
  p.in.dur = 5400; p.in.time = 100; p.in.audio_only = music;
  p.resize(1280, 720, 2);
  double t = 1; p.reset(t); p.take_actions();
  return p;
}

int main() {
  i18n::set_language(i18n::Lang::PtBR);
  int n = 0;
  double t = 1;
  {
    PlayView p = make(false);
    for (auto [k, shift, ctrl, v] : {std::tuple{"right", false, true, 1.0}, {"left", false, true, -1.0}, {"right", false, false, 5.0}, {"left", true, false, -30.0}}) {
      p.key(k, shift, ctrl, t);
      auto a = p.take_actions();
      assert(a.size() == 1 && a[0].a == PA::SeekRel && a[0].v == v); ++n;
    }
    assert(!p.in.paused); ++n;
    p.key(".", false, false, t);
    auto a = p.take_actions();
    assert(a.size() == 1 && a[0].a == PA::FrameStep && a[0].v == 1 && p.in.paused); ++n;
    p.key(",", false, false, t);
    a = p.take_actions();
    assert(a.size() == 1 && a[0].a == PA::FrameStep && a[0].v == -1 && p.in.paused); ++n;
  }
  {
    PlayView p = make(true);  // a song: no frames to step
    p.key(".", false, false, t);
    assert(p.take_actions().empty() && !p.in.paused); ++n;
    p.key("right", false, true, t);
    auto a = p.take_actions();
    assert(a.size() == 1 && a[0].a == PA::SeekRel && a[0].v == 1); ++n;
  }
  {
    PlayView p = make(false);
    p.open_panel(PlayView::Panel::Keys, PlayView::B_NONE, t);
    bool fine = false, frame = false;
    for (auto& r : p.rows_) { fine = fine || r.kh.label == i18n::tr(str::keys_seek_fine); frame = frame || r.kh.label == i18n::tr(str::keys_frame); }
    assert(fine && frame && i18n::tr(str::keys_seek_fine) == std::string("voltar / avançar 1 s") && i18n::tr(str::keys_frame) == std::string("quadro anterior / próximo")); ++n;
  }
  std::printf("Fine steps: Ctrl+arrows one second, , and . one frame (paused; not for songs), both in the shortcut sheet (%d checks) passed\n", n);
}
