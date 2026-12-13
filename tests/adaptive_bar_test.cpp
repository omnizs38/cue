// The control bar by priority: one row of controls and the timeline at every width. As the
// window narrows the bar first shortens the volume line, then hands its least needed buttons to
// "..." (speed, repeat, up next, audio, subtitles), folds the volume into its icon, and with a
// playlist lets the 15-second steps go; below that it becomes the mini player. Play stays
// centred and "..." at the right end; nothing overlaps; nothing becomes unreachable; a window
// held at a threshold never flickers between two folds.
#define private public
#include "../src/ui/play.h"
#undef private
#include "../src/core/audio_mode.h"
#include "../src/core/ui_scale.h"
#include <cassert>
#include <cstdio>

using B = PlayView;

static Rect hot(const PlayView& p, int id) {
  for (auto& h : p.hots_) if (h.id == id) return h.r;
  return {};
}

int main() {
  // Wider portrait recordings must stay compact even if a small UI size or a
  // large screen gives them enough art pixels for the regular desktop dock.
  for(unsigned dpi:{96u,144u,192u}) for(int choice:{-1,2,0,3})
    for(bool free:{false,true})
      for(auto size:{std::pair{1114,1740},std::pair{981,1744},std::pair{540,960},
                     std::pair{1080,1728},std::pair{1200,1800},std::pair{1440,1920}}){
        auto [width,height]=size;int w=width*dpi/96,h=height*dpi/96;
        double scale=portrait_scale(ui_scale(dpi,w,h,choice),w,h,choice);
        PlayView p;p.in.dur=360;p.in.controls_free=free;p.resize(w,h,scale);
        double t=1;p.reset(t);
        for(int i=0;i<40;++i){t+=1./60;p.activity(t);p.tick(t,1./60);}
        assert(!p.mini_ && p.vol_folded_ && !p.in_bar(B::B_VOLBAR));
        for(int id:{B::B_QUEUE,B::B_LOOP,B::B_CC,B::B_MINI})
          assert(!p.in_bar(id) && p.overflowed(id));
        for(int id:{B::B_PLAY,B::B_VOL,B::B_MORE,B::B_TIMELINE}) assert(p.in_bar(id));
        assert(p.dw_<=231*scale && p.dw_<=w);
      }
  // Windows Snap: a tall desktop window still has room for a full-width free bar.
  // Check both sides of square and the widths in the reported screenshots at each DPI/size.
  for (unsigned dpi : {96u,144u,192u}) for(int choice : {-1,2,0,3}) {
    for(int width : {1000,1024,1080,1105,1120,1200}) {
      int w=width*dpi/96, h=1105*dpi/96;
      double base=ui_scale(dpi,w,h,choice), scale=portrait_scale(base,w,h,choice);
      PlayView p; p.in.dur=300;p.in.controls_free=true;
      p.resize(w,h,scale);double t=1;p.reset(t);
      for(int i=0;i<40;++i){t+=1./60;p.activity(t);p.tick(t,1./60);}
      // (1.5, 3/12: the standard size no longer 1.5 at 100%, so "maior" steps up to 3 in a window of
      // 1000 px, narrower than its full bar, 400 art px: there repeat goes to "..." like any narrow
      // window's; every other size and window keeps the whole bar)
      const bool narrower = w < kRegularDockRoom * scale;
      assert(!p.mini_ && !p.vol_folded_ && (p.in_bar(B::B_LOOP) || (narrower && choice == 3 && p.overflowed(B::B_LOOP))) && p.in_bar(B::B_CC));
      assert(!narrower || choice == 3);
      assert(p.dw_>=std::min(w*.80,800*scale) && p.dw_<=w);
      for(auto& a:p.hots_)for(auto& b:p.hots_)
        if(&a!=&b && a.r.h==(int)(16*scale) && b.r.h==(int)(16*scale))
          assert(a.r.r()<=b.r.x || b.r.r()<=a.r.x || a.r.b()<=b.r.y || b.r.b()<=a.r.y);
    }
  }
  int layouts = 0;
  for (bool music : {false, true})
    for (bool queue : {false, true})
      for (bool free_style : {false, true})
        for (double scale : {1., 1.5, 2., 3.})
          for (int art_w = 150; art_w <= 900; art_w += 6) {
            PlayView p;
            p.in.dur = 300; p.in.audio_only = music; p.in.controls_free = free_style;
            p.in.audios = {{1, "audio"}, {2, "audio"}};
            if (!music) { Track sub{1, "sub", "eng", "", "subrip"}; p.in.subs = {sub}; }
            p.in.queue_active = queue; p.in.has_next = queue;
            if (queue) p.in.queue = {{1, "a", true, false}, {2, "b", false, false}};
            p.resize((int)(art_w * scale), (int)(500 * scale), scale);
            double t = 1; p.reset(t);
            for (int i = 0; i < 40; ++i) { t += 1.0 / 60; p.tick(t, 1.0 / 60); }
            ++layouts;
            if (p.mini_) {
              // the mini player: two rows along the bottom edge (the volume, the playback and
              // "..."; under them the timeline)
              assert(hot(p, B::B_PLAY).w > 0 && hot(p, B::B_MORE).w > 0 && hot(p, B::B_TIMELINE).w > 0);
              assert(p.dh_ == (int)(40 * scale) && p.overflowed(B::B_FS) && hot(p, B::B_VOL).w > 0);
              assert(hot(p, B::B_TIMELINE).y > hot(p, B::B_PLAY).y);
              continue;
            }
            assert(p.dh_ == (int)((music ? 38 : 41) * scale));  // two rows: the controls and the timeline (the film's further apart, 16/11)
            const int dw = p.dw_;
            assert(dw <= (int)std::lround(art_w * scale));
            // play on the centre, "..." at the right end, full screen always on the bar
            Rect play = hot(p, B::B_PLAY), more = hot(p, B::B_MORE);
            assert(std::abs(play.cx() - dw / 2) <= (int)scale + 1);
            assert(more.w > 0 && more.r() <= dw && dw - more.r() <= (int)(6 * scale));
            assert(hot(p, B::B_FS).w > 0 && hot(p, B::B_VOL).w > 0 && hot(p, B::B_TIMELINE).w > 0);
            // no two controls of the row overlap
            for (auto& a : p.hots_)
              for (auto& b : p.hots_) {
                if (&a == &b || a.r.h != (int)(16 * scale) || b.r.h != (int)(16 * scale)) continue;
                assert(a.r.r() <= b.r.x || b.r.r() <= a.r.x || a.r.b() <= b.r.y || b.r.b() <= a.r.y);
              }
            // every optional control is on the bar or in "..."
            for (int id : {B::B_SPEED, B::B_LOOP, B::B_QUEUE, B::B_AUDIO})
              assert(p.in_bar(id) != p.overflowed(id));
            if (!music) assert(p.in_bar(B::B_CC) != p.overflowed(B::B_CC));
            // the order of priority: speed leaves before repeat, repeat before up next, up next
            // before audio, audio before subtitles
            if (p.in_bar(B::B_LOOP)) assert(p.in_bar(B::B_QUEUE));
            if (p.in_bar(B::B_QUEUE)) assert(p.in_bar(B::B_AUDIO));
            if (!music && p.in_bar(B::B_AUDIO)) assert(p.in_bar(B::B_CC));
            const bool portrait = !music && compact_video_dock(scale, p.w_, p.h_);
            if (p.in_bar(B::B_SPEED) && !portrait) assert(p.in_bar(B::B_VOLBAR));
            if (portrait) assert(p.vol_folded_ && !p.in_bar(B::B_VOLBAR) && !p.in_bar(B::B_CC) && !p.in_bar(B::B_QUEUE) && !p.in_bar(B::B_LOOP) && !p.in_bar(B::B_MINI));
            // the steps go only with a playlist, and only after everything else
            if (p.fold_steps_) assert(!music && queue && p.vol_folded_ && !p.in_bar(B::B_CC) && hot(p, B::B_PREV).w > 0 && hot(p, B::B_NEXT).w > 0);
            // what "..." holds: its first row is those very buttons, and the menu fits the window
            if (p.overflow_ & ~(1u << B::B_FS)) {
              p.activate(B::B_MORE, t);
              for (int i = 0; i < 30; ++i) { t += 1.0 / 60; p.tick(t, 1.0 / 60); }
              assert(p.panel_ == B::Panel::More && p.rows_.front().k == B::RK::Tools);
              for (int id : p.tool_ids_) assert(p.overflowed(id));
              Rect r = p.panel_rect();
              if (!(r.x >= 0 && r.r() <= p.w_ && r.y >= 0)) { std::printf("menu out: music%d q%d free%d s%.1f w%d: %d,%d %dx%d win %dx%d collapsed%d\n", music, queue, free_style, scale, art_w, r.x, r.y, r.w, r.h, p.w_, p.h_, p.more_collapsed_); assert(false); }
            }
          }
  // the folded volume: its icon opens the volume above it (no mute), the slider sets it, and
  // the wheel shows the level in the middle
  {
    PlayView p; p.in.dur = 100; p.in.volume = 60;
    p.resize(200 * 2, 400 * 2, 2); double t = 1; p.reset(t);
    assert(p.vol_folded_ && !p.in_bar(B::B_VOLBAR));
    p.activate(B::B_VOL, t);
    assert(p.panel_ == B::Panel::Volume && p.take_actions().empty());
    int row = -1; for (int i = 0; i < (int)p.rows_.size(); ++i) if (p.rows_[i].id == B::R_VOLUME) row = i;
    assert(row >= 0);
    p.panel_adjust(row, 1, t);
    auto a = p.take_actions(); assert(!a.empty() && a[0].a == PA::Volume && a[0].v == 65);
    p.activate(B::B_VOL, t); assert(p.panel_ == B::Panel::None);  // the icon closes it again
    p.wheel(1, t); assert(p.flash_kind_ == 3 && p.flash_vol_ == 70);  // (16/11: the volume's meter, not a text box)
    // widened: the line comes back and the icon mutes as before
    p.resize(900 * 2, 500 * 2, 2); assert(!p.vol_folded_ && p.in_bar(B::B_VOLBAR));
    p.take_actions(); p.activate(B::B_VOL, t); a = p.take_actions(); assert(a.size() == 1 && a[0].a == PA::ToggleMute);
  }
  // a window held right at a threshold does not flicker: narrowing folds at once, widening
  // unfolds only with room to spare
  {
    PlayView p; p.in.dur = 100; p.resize(400, 240, 1); double t = 1; p.reset(t);
    const int start = p.dock_step_;
    int w = 400;
    while (p.dock_step_ == start && w > 200) { w -= 1; p.resize(w, 240, 1); }
    const int folded = p.dock_step_;
    assert(folded > start);
    p.resize(w + 1, 240, 1); assert(p.dock_step_ == folded);  // one pixel back: still folded
    p.resize(w + 20, 240, 1); assert(p.dock_step_ < folded);   // clearly past it: unfolds
  }
  // a menu whose button leaves the bar re-anchors on "..."
  {
    PlayView p; p.in.dur = 100; p.resize(900, 600, 1); double t = 1; p.reset(t);
    p.activate(B::B_LOOP, t); p.take_actions();
    p.activate(B::B_QUEUE, t); assert(p.queue_open() && p.panel_btn_ == B::B_QUEUE);
    p.resize(250, 600, 1); assert(!p.in_bar(B::B_QUEUE) && p.panel_btn_ == B::B_MORE);
  }
  // a film's bar has the mini player's button too; a narrow window hands it to "..." first
  {
    PlayView p; p.in.dur = 100; p.resize(1600, 900, 2); double t = 1; p.reset(t);
    assert(p.in_bar(B::B_MINI));
    p.take_actions(); p.activate(B::B_MINI, t);
    bool asked = false; for (auto& a : p.take_actions()) asked |= a.a == PA::MiniPlayer && a.v == 1;
    assert(asked);
    int w = 1200;
    while (w > 200 && p.in_bar(B::B_MINI)) { w -= 10; p.resize(w, 240, 1); }
    assert(!p.in_bar(B::B_MINI) && p.in_bar(B::B_LOOP) && p.in_bar(B::B_CC));  // (the first to go)
    p.activate(B::B_MORE, t);
    bool there = false; for (int id : p.tool_ids_) there |= id == B::B_MINI;
    assert(there);
  }
  // the mini player asked for: the bar is the mini player's at any size; its menu has a "back
  // to full size" row (as the arrow in its corner) and no full screen (the full player's)
  {
    PlayView p; p.in.dur = 100; p.in.mini_player = true; p.resize(1280, 720, 2); double t = 1; p.reset(t);
    assert(p.mini_);
    p.activate(B::B_MORE, t);
    bool back = false, fs = false;
    for (auto& r : p.rows_) back |= r.id == B::R_MINI;
    for (int id : p.tool_ids_) fs |= id == B::B_FS;
    assert(back && !fs);
    {  // "back to full size" by name
      int row = -1; for (int i = 0; i < (int)p.rows_.size(); ++i) if (p.rows_[i].id == B::R_MINI) row = i;
      p.take_actions(); p.panel_click(row, -1, 0, t);
      bool asked = false; for (auto& a : p.take_actions()) asked |= a.a == PA::MiniPlayer && a.v == 0;
      assert(asked);
      p.activate(B::B_MORE, t);
    }
    p.key("esc", false, false, t);
    // its bar: play, the volume (a column above it), the timeline, "..."; back to full size is the
    // arrow in its top-left corner (where the full player's "home" arrow is)
    for (int id : {B::B_PLAY, B::B_VOL, B::B_MORE, B::B_TIMELINE}) assert(hot(p, id).w > 0);
    assert(hot(p, B::B_EXPAND).w == 0);
    p.take_actions(); p.activate(B::B_VOL, t); assert(p.panel_ == B::Panel::Volume); p.key("esc", false, false, t);
    p.take_actions();
    for (int i = 0; i < 30; ++i) { t += 1 / 60.0; p.activity(t); p.tick(t, 1 / 60.0); }
    { Rect br = p.back_rect(); p.mouse_move(br.cx(), br.cy(), t); p.mouse_down(br.cx(), br.cy(), t); p.mouse_up(br.cx(), br.cy(), t); }
    { auto a = p.take_actions(); bool back = false; for (auto& x : a) back |= x.a == PA::MiniPlayer && x.v == 0; assert(back); }
    // the bar's empty places move the mini window like the picture does (a click there does nothing)
    {
      Rect d = p.dock_rect(); int gx = -1, gy = -1;
      for (int y = (int)d.y; y < d.y + d.h && gx < 0; y += 2) for (int x = (int)d.x; x < d.x + d.w; x += 2) if (p.hit_dock(x, y) == B::B_DOCKBG) { gx = x; gy = y; break; }
      assert(gx >= 0);
      p.take_actions(); t += 1; p.mouse_move(gx, gy, t); p.mouse_down(gx, gy, t); p.mouse_up(gx, gy, t);
      for (auto& x : p.take_actions()) assert(x.a != PA::WinDragBegin && x.a != PA::TogglePause);
      t += 1; p.mouse_down(gx, gy, t); p.mouse_move(gx + 30, gy + 10, t);
      bool drag = false; for (auto& x : p.take_actions()) drag |= x.a == PA::WinDragBegin; assert(drag);
      p.mouse_up(gx + 30, gy + 10, t); p.take_actions();
    }
    p.in.mini_player = false; p.resize(1280, 720, 2); assert(!p.mini_ && p.dh_ == 41 * 2);  // (the film's bar)
  }
  // music in a reduced window (framed on the cover, words under it): previous, play, next, the
  // timeline, the volume's icon and "..."; everything else (full screen too) in "..."
  for (MusicFrame m : {MusicFrame::Tall, MusicFrame::Cover, MusicFrame::Scene, MusicFrame::Centre}) {
    PlayView p; p.in.dur = 200; p.in.audio_only = true; p.in.cover_scene = true;
    p.in.queue_active = true; p.in.queue = {{1, "a", true, false}, {2, "b", false, false}};
    p.in.music_scene = MusicScene::wide();
    p.in.music_view = music_view(p.in.music_scene, m, 1300, 900, 800);
    p.resize(1300, 900, 2); double t = 1; p.reset(t);
    if (m == MusicFrame::Scene) {
      // (wide and low since the rascunho of 14/11: the timeline between its times, the playback
      // under it, in the column beside the cover; no volume, no "...", no full screen button)
      assert(p.music_card_mode() == 4 && !p.in_bar(B::B_FS) && !p.in_bar(B::B_VOL) && !p.in_bar(B::B_MORE));
      assert(hot(p, B::B_TIMELINE).y < hot(p, B::B_PLAY).y && p.in_bar(B::B_PREV) && p.in_bar(B::B_NEXT));
      continue;
    }
    if (m == MusicFrame::Centre) {
      // the roomy compositions with the bar's background: the film's bar (the buttons over the
      // timeline), centred low, with the list's count beside its icon; as wide as the cover with
      // its wings, tip to tip (29/11: at the film's width it stood at its least and crowded)
      const MusicScene& S = p.in.music_scene;
      const double wings = (S.side + 2.0 * (S.wing_gap + S.wing_w)) * p.in.music_view.f;
      assert(!p.music_compact_ && !p.music_full_ && p.in_bar(B::B_FS) && p.dh_ == 38 * 2 && std::abs(p.dw_ - wings) <= 2 * 2);
      assert(hot(p, B::B_TIMELINE).y > hot(p, B::B_PLAY).y && p.layout_badge_ == 1);
      assert(hot(p, B::B_QUEUE).r() <= hot(p, B::B_LOOP).x);
      // a long list ("99+"): the slot grows with it, nothing overlaps, at any width the bar keeps
      for (int W : {1300, 900, 700, 560}) {
        p.in.queue.clear();
        for (uint32_t k = 1; k <= 120; ++k) p.in.queue.push_back({k, "song", k == 1, true});
        p.resize(W, 900, 2); p.changed(t);
        assert(p.layout_badge_ == 3 || !p.in_bar(B::B_QUEUE));
        std::vector<Rect> rs;
        for (int id : {B::B_QUEUE, B::B_LOOP, B::B_FS, B::B_MORE, B::B_NEXT})
          if (p.in_bar(id)) rs.push_back(hot(p, id));
        for (size_t i = 0; i < rs.size(); ++i)
          for (size_t j = i + 1; j < rs.size(); ++j) assert(rs[i].r() <= rs[j].x || rs[j].r() <= rs[i].x);
      }
      p.in.queue = {{1, "a", true, false}, {2, "b", false, false}};
      p.resize(1300, 900, 2); p.changed(t);
      // without it: the bar along the window's foot, nearly edge to edge, the timeline over the
      // buttons
      p.in.controls_free = true; p.changed(t);
      for (int i = 0; i < 40; ++i) { t += 1.0 / 60; p.tick(t, 1.0 / 60); }
      assert(!p.music_compact_ && p.music_full_ && p.in_bar(B::B_FS) && p.dh_ == 48 * 2);
      assert(p.dw_ >= 1300 - 2 * (int)std::lround(std::max(14.0, 650 * 0.05) * 2) - 2);
      assert(hot(p, B::B_TIMELINE).y < hot(p, B::B_PLAY).y && p.layout_badge_ == 1);
      // the count's tag never meets its neighbour: the list's slot ends before repeat's begins
      assert(hot(p, B::B_QUEUE).r() <= hot(p, B::B_LOOP).x);
      continue;
    }
    assert(p.music_compact_);
    if (p.music_card_mode() == 1) {  // (the Compacto since 14/11: the timeline on the cover's foot, the playback under it)
      for (int id : {B::B_PREV, B::B_PLAY, B::B_NEXT, B::B_TIMELINE}) assert(p.in_bar(id));
      for (int id : {B::B_VOL, B::B_MORE, B::B_FS, B::B_LOOP, B::B_QUEUE, B::B_SPEED}) assert(!p.in_bar(id));
      continue;
    }
    for (int id : {B::B_PREV, B::B_PLAY, B::B_NEXT, B::B_VOL, B::B_MORE, B::B_TIMELINE}) assert(p.in_bar(id));
    for (int id : {B::B_FS, B::B_LOOP, B::B_QUEUE, B::B_SPEED}) assert(!p.in_bar(id) && p.overflowed(id));
    // (tall since the rascunho of 14/11: the timeline along the window's foot between its two
    // times; under it the volume at the left end, the playback in the middle, "..." at the right)
    assert(p.music_card_mode() == 5 && p.vol_folded_ && p.dw_ >= 1300 - 2 * 22 * 2 - 2);
    assert(hot(p, B::B_TIMELINE).y < hot(p, B::B_PLAY).y);
    assert(hot(p, B::B_VOL).r() < hot(p, B::B_PREV).x && hot(p, B::B_NEXT).r() < hot(p, B::B_MORE).x);
  }
  // buttons glide to a new fold and fade where they leave, only while the bar re-folds
  {
    PlayView p; p.in.dur = 100; p.resize(900, 600, 1); double t = 1; p.reset(t);
    p.activity(t); for (int i = 0; i < 30; ++i) { t += 1.0 / 60; p.tick(t, 1.0 / 60); }
    assert(p.slot_alpha(B::B_LOOP) == 1);
    p.resize(300, 600, 1);
    assert(!p.in_bar(B::B_LOOP) && p.slot_alpha(B::B_LOOP) > 0);  // still fading where it was
    for (int i = 0; i < 40; ++i) { t += 1.0 / 60; p.activity(t); p.tick(t, 1.0 / 60); }
    assert(p.slot_alpha(B::B_LOOP) == 0 && !p.step_slots(1.0 / 60));  // settled: nothing left moving
  }
  // vertical video (portrait): compact bar with volume icon + speed on the left, playback in the
  // middle, fullscreen + "..." on the right; volume opens upward like the mini player; everything
  // that left the bar lives in "..." without widening the menu; resizing narrower/wider adapts cleanly
  {
    PlayView p;
    p.in.dur = 20; p.in.volume = 80;
    p.in.open_shortcut = "ctrl+o"; p.in.remote_available = true;
    p.in.audios = {{1, "por"}, {2, "eng"}};
    Track sub{1, "sub", "por", "", "subrip"}; p.in.subs = {sub};
    p.set_base_scale(2.5);
    p.resize(973, 1727, 3.0);
    double t = 1; p.reset(t);
    assert(!p.mini_ && p.vol_folded_ && !p.in_bar(B::B_VOLBAR));
    assert(p.in_bar(B::B_VOL) && p.in_bar(B::B_SPEED) && p.in_bar(B::B_REW) && p.in_bar(B::B_PLAY) && p.in_bar(B::B_FWD));
    assert(p.in_bar(B::B_FS) && p.in_bar(B::B_MORE));
    for (int id : {B::B_QUEUE, B::B_LOOP, B::B_CC, B::B_AUDIO, B::B_MINI}) {
      assert(!p.in_bar(id) && p.overflowed(id));
    }
    // clicking volume opens the vertical slider above the icon
    p.activate(B::B_VOL, t);
    assert(p.panel_ == B::Panel::Volume);
    Rect vr = p.panel_rect(), dr = p.dock_rect();
    assert(vr.b() <= dr.y);
    p.activate(B::B_VOL, t);
    assert(p.panel_ == B::Panel::None);
    // opening "..." includes all 5 overflowed items in RK::Tools while keeping the menu compact
    p.activate(B::B_MORE, t);
    assert(p.panel_ == B::Panel::More && !p.rows_.empty() && p.rows_.front().k == B::RK::Tools);
    assert(p.tool_ids_.size() == 5);
    assert(p.pw_ <= (int)std::lround(130 * p.panel_s()));
    p.activate(B::B_MORE, t);
    // narrowing the portrait window folds speed into "..." before entering mini player
    p.resize(194 * 3, 1727, 3.0);
    assert(!p.mini_ && !p.in_bar(B::B_SPEED) && p.overflowed(B::B_SPEED));
    // widening to landscape brings back the volume line and right-side buttons
    p.resize(1920, 1080, 2.0);
    assert(!p.vol_folded_ && p.in_bar(B::B_VOLBAR) && p.in_bar(B::B_CC) && p.in_bar(B::B_AUDIO) && p.in_bar(B::B_QUEUE) && p.in_bar(B::B_LOOP) && p.in_bar(B::B_MINI));
  }
  std::printf("Adaptive bar: %d layouts (video/music, playlist, both styles, four scales) with play centred, \"...\" at the end, no overlaps, priority order, everything reachable, folded volume, no flicker at thresholds, menus re-anchored, the mini player and settled motion passed\n", layouts);
}
