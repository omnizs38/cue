// (1.5, 12/12, Biel's PC, the video "bug-linha-do-tempo-depois-de-pular") Music's list open beside
// the cover, shuffle on: "previous" (or next, N, a row of the list) and then the timeline. The
// timeline took no clicks and its dot followed the mouse with no button down: 02:14, 02:39, 03:15,
// 03:01, 01:30, 01:52 in a few seconds, only moving the mouse. The same in the mini player.
//
// The cause was not the song changing: with the list open, a press on the timeline began a scrub
// (the list stays open under the bar's buttons, 15/11), but the release went to the list and
// returned before the scrub was let go. Every later move seeked, every later click began it again.
// The 95% case of 12/12 (seção 56) ended the gesture when the file went (drop_gesture), so it
// passed; release_lost let go through the same release and stopped at the same place.
//
// Checked here, for a song (window and mini player) and for a film's queue (whose list is the
// popover): with the list open, a click on the timeline seeks once and lets go; the mouse that
// moves afterwards seeks nothing; a drag still seeks as it goes and stops on release; the volume
// bar the same; a lost release lets go too; and all of it again after the song changes by
// previous, next, N and a click on a row of the list.
#define private public
#include "../src/ui/play.h"
#undef private
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

using B = PlayView;

static void run(PlayView& p, double& t, double secs) {
  for (double end = t + secs; t < end; t += 1 / 60.0) p.tick(t, 1 / 60.0);
}

static Rect hot_of(const PlayView& p, int id) {
  for (auto& h : p.hots_) if (h.id == id) { Rect d = p.dock_rect(); return {d.x + h.r.x, d.y + h.r.y, h.r.w, h.r.h}; }
  return {};
}

static int seeks(const std::vector<PlayAction>& as) {
  int n = 0;
  for (auto& a : as) n += a.a == PA::SeekAbs || a.a == PA::SeekAbsExact || a.a == PA::SeekScrubExact;
  return n;
}

static int count(const std::vector<PlayAction>& as, PA what) {
  int n = 0;
  for (auto& a : as) n += a.a == what;
  return n;
}

// the song that comes: what the app does when a song follows another (no reset: the interface stays)
static void next_song(PlayView& p, double& t, int cur) {
  p.drop_gesture(t);  // (release_video_window)
  for (size_t i = 0; i < p.in.queue.size(); ++i) p.in.queue[i].current = (int)i == cur;
  ++p.in.queue_revision;
  p.in.time = 0; p.in.dur = 250;
  p.changed(t);
  run(p, t, 0.3);
}

int main() {
  int n = 0;
  for (int kind : {0, 1, 2}) {  // 0 a song's window, 1 the song's mini player, 2 a film's queue
    PlayView p;
    const bool music = kind != 2;
    p.in.audio_only = music;
    p.in.cover_scene = p.in.has_cover = music;
    p.in.mini_player = kind == 1;
    p.in.dur = 320; p.in.time = 120;
    for (uint32_t i = 0; i < 6; ++i)
      p.in.queue.push_back({i + 1, std::string(1, (char)('a' + i)) + (music ? ".mp3" : ".mp4"), i == 2, false});
    p.in.queue_active = true; p.in.has_next = p.in.has_prev = true; p.in.queue_revision = 1;
    p.in.shuffle = true;
    const int W = kind == 1 ? 760 : 1280, H = kind == 1 ? 430 : 720;
    p.resize(W, H, 2);
    double t = 1;
    p.reset(t); p.changed(t);
    p.mouse_move(W / 2, H - 60, t);
    run(p, t, 0.6);
    p.open_panel(B::Panel::Queue, B::B_QUEUE, t);
    run(p, t, 0.6);
    assert(p.panel_ == B::Panel::Queue);

    // the song changes four ways with the list open, then the timeline; and once before any change
    for (int step = 0; step < 5; ++step) {
      if (step == 1 || step == 2) {  // previous, next: the bar's buttons, clicked
        const Rect b = hot_of(p, step == 1 ? B::B_PREV : B::B_NEXT);
        assert(b.w > 0);
        p.mouse_move(b.cx(), b.cy(), t); run(p, t, 0.1);
        p.mouse_down(b.cx(), b.cy(), t);
        p.mouse_up(b.cx(), b.cy(), t);
        auto a = p.take_actions();
        assert(count(a, step == 1 ? PA::PreviousInQueue : PA::NextEpisode) == 1);
        assert(!music || p.panel_ == B::Panel::Queue);  // music's list stays (a film's closes, as always)
        next_song(p, t, step == 1 ? 1 : 2);
        if (p.panel_ != B::Panel::Queue) { p.open_panel(B::Panel::Queue, B::B_QUEUE, t); run(p, t, 0.5); }
      } else if (step == 3) {  // N
        p.key("n", false, false, t);
        p.take_actions();
        next_song(p, t, 3);
      } else if (step == 4) {  // a row of the list, clicked
        const Rect r = p.panel_rect();
        int row = -1;
        for (int y = r.y + 4; y < r.b() - 4 && row < 0; y += 2) {
          p.mouse_move(r.cx(), y, t);
          if (p.queue_view_.hit(r.cx() - r.x, y - r.y) >= 0) row = y;
        }
        if (row >= 0) {
          p.mouse_down(r.cx(), row, t);
          p.mouse_up(r.cx(), row, t);
          p.take_actions();
        }
        next_song(p, t, 4);
        if (p.panel_ != B::Panel::Queue) { p.open_panel(B::Panel::Queue, B::B_QUEUE, t); run(p, t, 0.5); }
      }
      assert(p.panel_ == B::Panel::Queue && !p.dragging());
      const Rect tl = hot_of(p, B::B_TIMELINE);
      assert(tl.w > 0);
      const int y = tl.cy();
      // one click on the timeline: one jump, and the timeline lets go
      p.mouse_move(tl.x + tl.w / 3, y, t); run(p, t, 0.1);
      p.take_actions();
      p.mouse_down(tl.x + tl.w / 3, y, t);
      p.mouse_up(tl.x + tl.w / 3, y, t);
      auto a = p.take_actions();
      // (a film's list is a popover: the click outside it only closes it, as always; music's stays)
      assert(music ? seeks(a) >= 1 && p.panel_ == B::Panel::Queue : seeks(a) == 0 && p.panel_ == B::Panel::None);
      assert(!p.scrubbing_ && !p.dragging()); ++n;
      auto reopen = [&] {
        if (p.panel_ == B::Panel::Queue) return;
        p.open_panel(B::Panel::Queue, B::B_QUEUE, t);
        run(p, t, 0.5);
      };
      // the hand moves along the bar and above it, no button: nothing is seeked, no dot follows
      for (int i = 0; i < 30; ++i) { p.mouse_move(tl.x + 10 + i * (tl.w - 20) / 30, y + (i % 3 - 1) * 4, t); run(p, t, 0.02); }
      a = p.take_actions();
      assert(seeks(a) == 0 && !p.scrubbing_); ++n;
      // a drag still drags: seeks as it goes, stops on release
      reopen();
      p.mouse_move(tl.x + tl.w / 4, y, t);
      p.take_actions();
      p.mouse_down(tl.x + tl.w / 4, y, t);
      for (int i = 1; i <= 10; ++i) { p.mouse_move(tl.x + tl.w / 4 + i * tl.w / 40, y, t); run(p, t, 0.03); }
      p.mouse_up(tl.x + tl.w / 4 + tl.w / 4, y, t);
      a = p.take_actions();
      assert((music ? seeks(a) >= 1 : true) && !p.scrubbing_ && !p.dragging());
      for (int i = 0; i < 10; ++i) { p.mouse_move(tl.x + i * tl.w / 10, y, t); run(p, t, 0.02); }
      assert(seeks(p.take_actions()) == 0); ++n;
      // a lost release (the button found up on a move): let go, one jump, then nothing follows
      reopen();
      p.mouse_down(tl.x + tl.w / 2, y, t);
      p.mouse_move(tl.x + tl.w / 2 + 30, y, t);
      p.take_actions();
      p.release_lost(t);
      assert(!p.scrubbing_ && !p.dragging());
      for (int i = 0; i < 10; ++i) { p.mouse_move(tl.x + i * tl.w / 10, y, t); run(p, t, 0.02); }
      p.take_actions();
      p.mouse_move(tl.x + 5, y, t);
      assert(seeks(p.take_actions()) == 0); ++n;
      // the volume bar, with the list open: lets go too
      reopen();
      const Rect vb = hot_of(p, B::B_VOLBAR);
      if (vb.w > 0) {
        p.mouse_move(vb.cx(), vb.cy(), t);
        p.mouse_down(vb.cx(), vb.cy(), t);
        p.mouse_up(vb.cx(), vb.cy(), t);
        assert(!p.vol_drag_ && !p.dragging()); ++n;
      }
      if (music) assert(p.panel_ == B::Panel::Queue);  // and music's list never closed
      reopen();
    }
  }
  // ── the app: the frame that moves a held control looks at the button first ──
  // (the frame's own look at the pointer while dragging took the move before the window's
  // WM_MOUSEMOVE, which then saw no change and never asked whether the button was still down)
  {
    std::ifstream f("src/win/app.cpp");
    std::stringstream ss; ss << f.rdbuf();
    const std::string app = ss.str();
    const size_t d = app.find("if (play_.dragging() && !play_.win_dragging()) {\n      POINT p = cursor_client();");
    assert(d != std::string::npos);
    assert(app.find("let_go_if_released();", d) < app.find("play_.mouse_move(p.x, p.y, t);", d)); ++n;
  }
  std::printf("List and timeline: with the list open (window, mini player, a film's queue) a click on the timeline seeks once and lets go, before and after previous, next, N and a row, a drag stops on release, a lost release lets go (%d checks) passed\n", n);
}
