// (1.5, GitHub #25: "an option to turn off auto next") a film's next episode starts by itself, or
// waits for the person: "auto-play", a switch in the queue's header (Biel, 1/12: with what comes
// next, not among Settings' switches), for films only (music always goes on), kept. A film from a
// folder shows there with the folder's next episode: two rows to read and play, never to drag,
// remove or clear.
#define private public
#include "../src/ui/play.h"
#undef private
#include "../src/core/store.h"
#include "../src/core/i18n.h"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

static bool load_text(Store& st, const std::string& text) {
  const auto p = std::filesystem::temp_directory_path() / "cue-auto-next.json";
  { std::ofstream f(p, std::ios::binary); f << text; }
  const bool ok = st.load(p);
  std::filesystem::remove(p);
  return ok;
}

int main() {
  int n = 0;
  assert(PlayView{}.in.auto_next && Store{}.auto_next); ++n;  // on by default, as before
  for (bool music : {false, true}) for (bool on : {true, false}) {
    PlayView p; p.in.dur = 1500; p.in.audio_only = music; p.in.auto_next = on;
    if (music) { p.in.cover_scene = true; p.in.cover_art = true; p.in.has_cover = true; }
    const uint32_t now_id = QueueEntry::kFolderFirst, next_id = QueueEntry::kFolderFirst + 1;  // (the folder's rows: 6/12)
    p.in.queue = {{now_id, "Show.S01E05.mkv", true, music, true}, {next_id, "Show.S01E06.mkv", false, music, true}};
    p.in.queue_revision = 7;
    p.resize(1280, 720, 2); double t = 1; p.reset(t);
    // Settings no longer holds it
    p.open_panel_for_preview(11, t);
    for (auto& r : p.rows_) assert(r.label != tr(str::more_auto_next));
    ++n;
    p.close_panel();
    p.open_panel_for_preview(10, t);
    for (int i = 0; i < 30; ++i) { t += 1 / 60.0; p.tick(t, 1 / 60.0); }
    QueueView& q = p.queue_view_;
    assert(q.autoplay_shown() == !music); ++n;
    Rect sw = q.button(-7);
    if (music) { assert(sw.w == 0); ++n; continue; }
    assert(sw.w > 0 && sw.r() <= q.button(-5).x); ++n;  // left of close
    p.take_actions();
    q.down(sw.cx(), sw.cy());
    auto e = q.up(sw.cx(), sw.cy());
    assert(e.action == QueueView::Action::AutoPlay); ++n;
    p.queue_event(e, t);
    auto a = p.take_actions();
    assert(a.size() == 1 && a[0].a == PA::AutoNext && a[0].v == (on ? 0 : 1) && p.in.auto_next == !on); ++n;
    // the folder's rows: no clear, no remove, no drag; a click plays
    assert(!q.listed()); ++n;
    Rect clear = q.button(-4);
    assert(q.hit(clear.cx(), clear.cy()) != -4); ++n;
    assert(q.key("tab", false, false).action == QueueView::Action::None);
    for (int i = 0; i < 8; ++i) { q.key("tab", false, false); assert(q.control_ != -4); }
    ++n;
    q.focus_ = next_id; q.control_ = 0; q.keyboard_ = true;
    assert(q.key("delete", false, false).action == QueueView::Action::None); ++n;
    assert(q.key("down", false, true).action == QueueView::Action::None); ++n;
    q.focus_ = next_id;
    auto pe = q.key("enter", false, false);
    assert(pe.action == QueueView::Action::Play && pe.id == next_id); ++n;
  }
  {
    Store st;
    assert(st.json().find("auto_next") == std::string::npos); ++n;  // (written only when off)
    st.auto_next = false;
    Store b; assert(load_text(b, st.json()) && !b.auto_next); ++n;
    Store c; assert(load_text(c, Store{}.json()) && c.auto_next); ++n;
  }
  std::printf("Auto-play: the queue's switch for films (never music's), off Settings, the folder's next episode shown and only played, kept only when off (%d checks) passed\n", n);
}
