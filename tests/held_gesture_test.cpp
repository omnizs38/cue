// (1.5, 12/12, Biel's PC) A button held on a control whose release never comes.
//  * A click on the timeline at 95% of a song: the song ends while the button is down, the engine's
//    window that would have the release goes, and the next song keeps the interface. The timeline
//    stayed held: every move of the mouse, anywhere in the window, seeked the next songs. The
//    gesture ends when the file is let go (drop_gesture), without a jump in the song that follows;
//    the same in a film and in the mini player.
//  * The button up with its release lost any other way (release_lost): let go where the pointer
//    was while held, one exact jump there, as a real release.
//  * The first click that did not take: the pointer came to rest on the back arrow on the very move
//    that brought it in (still away at that moment); it was not seen as hovered, the controls left
//    under the still hand, and the first click only brought them back. The arrow is looked at again
//    as it comes in (rehover, as the bar's buttons since 16/11): it stays, and the first click acts.
//    The bar's buttons, the same way (they already did).
//  * A right click on the picture with "sobre o Cue" open (Esc from "atalhos" goes back to it)
//    opens the picture's menu at once; on the menu, on the bar, or a second time over the picture's
//    own menu, it still only closes.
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

static int count(const std::vector<PlayAction>& as, PA what) {
  int n = 0;
  for (auto& a : as) n += a.a == what;
  return n;
}

static std::string source(const char* path) {
  std::ifstream f(path);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}

int main() {
  int n = 0;
  // ── the timeline held while the file goes (a song, a film, the mini player) ──
  for (int kind : {0, 1, 2}) {  // 0 a song, 1 a film, 2 the film's mini player
    PlayView p;
    p.in.audio_only = kind == 0;
    p.in.dur = 6; p.in.time = 1;
    p.in.mini_player = kind == 2;
    p.resize(kind == 2 ? 640 : 1280, kind == 2 ? 360 : 720, 2);
    double t = 1;
    p.reset(t);
    p.mouse_move(640, 300, t);
    run(p, t, 0.6);
    const Rect tl = hot_of(p, B::B_TIMELINE);
    assert(tl.w > 0);
    const int x95 = tl.x + tl.w * 95 / 100, y = tl.cy();
    p.mouse_move(x95, y, t);
    p.take_actions();
    p.mouse_down(x95, y, t);
    assert(p.scrubbing_);
    p.take_actions();
    // the song ends under the held button: the engine's window goes (its release with it)
    p.drop_gesture(t);
    assert(!p.scrubbing_ && !p.dragging());
    auto a = p.take_actions();
    assert(count(a, PA::SeekAbs) + count(a, PA::SeekAbsExact) + count(a, PA::SeekScrubExact) == 0); ++n;
    // the next song (a song keeps the interface: no reset); the mouse goes anywhere, the release
    // never came: nothing is seeked, no time label follows the hand
    p.in.time = 0; p.changed(t);
    for (int i = 0; i < 20; ++i) { p.mouse_move(x95 - i * 30, y + 200, t); run(p, t, 0.05); }
    p.mouse_move(tl.r() - 2, y + 40, t);
    run(p, t, 0.3);
    a = p.take_actions();
    assert(count(a, PA::SeekAbs) + count(a, PA::SeekAbsExact) + count(a, PA::SeekScrubExact) == 0 && !p.scrubbing_); ++n;
    // a click in the middle, as always: one jump on release
    p.mouse_move(tl.cx(), y, t); run(p, t, 0.2);
    p.take_actions();
    p.mouse_down(tl.cx(), y, t);
    p.mouse_up(tl.cx(), y, t);
    a = p.take_actions();
    assert(!p.scrubbing_ && count(a, PA::SeekAbsExact) >= 1); ++n;
    // the release lost any other way: let go where the hand last was, one exact jump there
    p.mouse_down(tl.cx(), y, t);
    p.mouse_move(tl.cx() + 40, y, t);
    p.take_actions();
    p.release_lost(t);
    a = p.take_actions();
    assert(!p.scrubbing_ && count(a, PA::SeekAbsExact) == 1); ++n;
  }
  // ── the volume held while the song goes: let go too ──
  {
    PlayView p;
    p.in.audio_only = true; p.in.dur = 6;
    p.resize(1280, 720, 2);
    double t = 1;
    p.reset(t);
    p.mouse_move(640, 300, t); run(p, t, 0.6);
    p.vol_drag_ = true;
    p.drop_gesture(t);
    assert(!p.vol_drag_ && !p.dragging()); ++n;
  }
  // ── the app: the gesture ends where the engine's window is let go; a lost release is noticed ──
  {
    const std::string app = source("src/win/app.cpp");
    const size_t r = app.find("void App::release_video_window() {");
    assert(r != std::string::npos && app.find("play_.drop_gesture(now());", r) < app.find("\n}\n", r)); ++n;
    const size_t m = app.find("void App::on_play_mouse(int x, int y) {");
    assert(m != std::string::npos && app.find("let_go_if_released();", m) < app.find("play_.mouse_move(x, y, now());", m)); ++n;
    const size_t l = app.find("void App::let_go_if_released() {");
    assert(l != std::string::npos && app.find("play_.release_lost(now());", l) < app.find("\n}\n", l)); ++n;
  }
  // ── the back arrow and the bar under a hand that came to rest as they came in ──
  for (bool music : {false, true}) {
    PlayView p;
    p.in.audio_only = music; p.in.dur = 600; p.in.time = 10;
    p.in.cover_scene = p.in.has_cover = music;  // (a song with its cover: its bar leaves like a film's)
    p.resize(1280, 720, 2);
    double t = 1;
    p.reset(t);
    run(p, t, 0.5);
    p.mouse_move(640, 360, t);
    run(p, t, 4);  // still: the controls leave
    assert(p.vis_.v < 0.01 && p.back_vis_.v < 0.2);
    // one move straight onto the arrow, then still
    const Rect ar = p.back_rect();
    p.mouse_move(ar.cx(), ar.cy(), t);
    run(p, t, 5);
    assert(p.back_hot_ && p.back_vis_.v > 0.9); ++n;  // it stays under the hand
    p.take_actions();
    p.mouse_down(ar.cx(), ar.cy(), t);
    p.mouse_up(ar.cx(), ar.cy(), t);
    assert(count(p.take_actions(), PA::CloseVideo) == 1); ++n;  // the first click goes home
  }
  {
    PlayView p;
    p.in.dur = 600; p.in.time = 10;
    p.resize(1280, 720, 2);
    double t = 1;
    p.reset(t);
    p.mouse_move(640, 300, t); run(p, t, 0.6);
    const Rect play = hot_of(p, B::B_PLAY);
    assert(play.w > 0);
    p.mouse_move(640, 200, t);
    run(p, t, 4);
    assert(p.vis_.v < 0.01);
    p.mouse_move(play.cx(), play.cy(), t);  // the move that brings the bar in lands on play
    run(p, t, 5);
    assert(p.hover_ == B::B_PLAY && p.vis_.v > 0.9); ++n;
    const bool was = p.in.paused;
    p.mouse_down(play.cx(), play.cy(), t);
    p.mouse_up(play.cx(), play.cy(), t);
    assert(p.in.paused != was); ++n;  // the first click plays or pauses
  }
  // ── a right click on the picture with "sobre o Cue" open ──
  {
    PlayView p;
    p.in.dur = 600;
    p.resize(1280, 720, 2);
    double t = 1;
    p.reset(t);
    p.mouse_move(640, 300, t); run(p, t, 0.5);
    p.open_panel(B::Panel::Keys, B::B_MORE, t); run(p, t, 0.4);
    p.key("esc", false, false, t); run(p, t, 0.4);
    assert(p.panel_ == B::Panel::About);  // (Esc: one step back, as in every menu)
    p.right_click(300, 300, t); run(p, t, 0.4);
    assert(p.panel_ == B::Panel::Context); ++n;  // the first right click opens the menu
    p.right_click(300, 300, t); run(p, t, 0.4);
    assert(p.panel_ == B::Panel::None); ++n;     // a second one over it only closes it
    p.open_panel(B::Panel::About, B::B_MORE, t); run(p, t, 0.4);
    const Rect pr = p.panel_rect();
    p.right_click(pr.cx(), pr.cy(), t); run(p, t, 0.4);
    assert(p.panel_ == B::Panel::None); ++n;     // on the menu itself: only closes
  }
  std::printf("Held gestures: the timeline let go when the song (or film, or mini player) goes, a lost release let go where the hand was, the back arrow and the bar stay under a resting hand, a right click over another menu opens the picture's (%d checks) passed\n", n);
}
