// (1.5, 13/12, Biel's PC) Music's list: a row lit when the pointer left the window straight from it
// stayed lit, and Delete then removed a song nobody pointed at. Keys act on the row the person sees:
// the keyboard's focus once shown, else the row under the pointer, else the first press only shows
// where the keyboard is. And Ctrl+O, "+ arquivos" and a drop leave out what is surely not media.
#include <algorithm>
#include <deque>
#include <string>
#include <unordered_set>
#include <vector>
#define private public
#include "../src/ui/queue_view.h"
#undef private
#include "../src/core/util.h"
#include <cassert>
#include <cstdio>

static void settle(QueueView& q) { for (int n = 0; n < 120; ++n) q.tick(1. / 120); }
static int row_y(const QueueView& q, int i) { return q.viewport_.y + i * q.row_h() + q.row_h() / 2 - (int)q.scroll_.x; }

int main() {
  int checks = 0;
  std::vector<QueueEntry> songs;
  const char* names[] = {"audio.m4a", "audio.ogg", "song.opus", "song-vorbis.ogg", "song-flac.oga"};
  for (uint32_t i = 0; i < 5; ++i) songs.push_back({i + 1, names[i], i == 0, true});
  {
    QueueView q; q.set_bare(true); q.sync(songs, 1); q.layout(400, 900, 2); q.opened(); settle(q);
    // the pointer on the third row: it lights
    q.move(60, row_y(q, 2)); settle(q);
    assert(q.items_[2].hover > 0.9); ++checks;
    // out of the window, straight from the row: nothing stays lit
    q.leave(); settle(q);
    assert(q.items_[2].hover == 0); ++checks;
    // Delete now: nothing goes (the first press shows the keyboard's place instead)
    assert(q.key("delete", false, false).action == QueueView::Action::None); ++checks;
    assert(q.keyboard_); ++checks;
    // once shown, Delete takes that row, the one the person sees
    auto e = q.key("delete", false, false);
    assert(e.action == QueueView::Action::Remove && e.id == q.focus_); ++checks;
  }
  {
    QueueView q; q.set_bare(true); q.sync(songs, 1); q.layout(400, 900, 2); q.opened(); settle(q);
    // a row clicked earlier (the hidden focus) and another under the pointer: Delete takes the one lit
    q.down(60, row_y(q, 1)); q.up(60, row_y(q, 1));
    assert(q.focus_ == 2); ++checks;
    q.move(60, row_y(q, 3)); settle(q);
    auto e = q.key("delete", false, false);
    assert(e.action == QueueView::Action::Remove && e.id == 4); ++checks;
    // Enter on a row under the pointer plays that row
    e = q.key("enter", false, false);
    assert(e.action == QueueView::Action::Play && e.id == 4); ++checks;
  }
  {
    // a held row keeps its pointer: leaving does not drop a drag
    QueueView q; q.set_bare(true); q.sync(songs, 1); q.layout(400, 900, 2); q.opened(); settle(q);
    q.down(20, row_y(q, 1)); q.move(20, row_y(q, 3));
    assert(q.dragging()); ++checks;
    q.leave();
    assert(q.mx_ >= 0 && q.dragging()); ++checks;
    q.cancel();
  }
  // what Ctrl+O and a drop leave out, by the name alone
  for (const char* no : {"O-QUE-TESTAR.md", "C:\\x\\rodar-testes-windows.bat", "Cue-1.5-teste-42.exe", "notes.TXT", "a.pdf",
                         "cover.jpg", "pack.zip", "run.ps1", "link.lnk"}) {
    assert(surely_not_media_path(no)); ++checks;
  }
  for (const char* yes : {"film.mp4", "song.opus", "song-flac.oga", "film-theora.ogg", "multitrack.mkv", "clip.m2v",
                          "stream.m3u8", "noextension", "odd.weird", "C:\\a.b\\film"}) {
    assert(!surely_not_media_path(yes)); ++checks;
  }
  std::printf("list_leave_delete_test: %d checks ok\n", checks);
  return 0;
}
