// (1.5, 6/12; users: "seria ideal se o player carregasse sozinho o resto dos arquivos da pasta, já em
// ordem") An episode opened from a folder: the queue lists its whole season in order, the ones
// before it on top (to go back), the playing one in view; every row plays with a click or Enter;
// none can be dragged, removed or cleared (a list of the person's own is never touched); a long
// season scrolls. And the app's side, read in its code: the rows come from series_files (the same
// order as "a seguir"), only without a list of the person's own, and auto-play's failed episode is
// skipped like the queue's.
#define private public
#include "../src/ui/play.h"
#undef private
#include "../src/core/i18n.h"
#include "../src/core/remote_proto.h"
#include "source_root.h"

#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>

static std::vector<QueueEntry> season(int count, int playing) {
  std::vector<QueueEntry> rows;
  for (int e = 1; e <= count; ++e) {
    char b[64];
    std::snprintf(b, sizeof b, "Show.S01E%02d.1080p.WEB.mkv", e);
    rows.push_back({QueueEntry::kFolderFirst + 40 + (uint32_t)e, b, e == playing, false, true});
  }
  return rows;
}

int main(int, char** argv) {
  int n = 0;
  for (int count : {2, 8, 24}) {
    const int playing = count == 2 ? 1 : count / 2;
    PlayView p;
    p.in.dur = 1500;
    p.in.queue = season(count, playing);
    p.in.queue_revision = 9;
    p.resize(1280, 720, 2);
    double t = 1;
    p.reset(t);
    p.open_panel_for_preview(10, t);
    for (int i = 0; i < 40; ++i) { t += 1 / 60.0; p.tick(t, 1 / 60.0); }
    QueueView& q = p.queue_view_;
    assert(q.items_.size() == (size_t)count); ++n;
    // in order, the playing one among them, the switch shown, no list of the person's own
    for (int i = 0; i < count; ++i) assert(q.items_[(size_t)i].entry.id == QueueEntry::kFolderFirst + 41 + (uint32_t)i);
    assert(q.current_index() == playing - 1 && q.autoplay_shown() && !q.listed()); ++n;
    // the playing one in view (a long season scrolls to it)
    {
      const auto& it = q.items_[(size_t)(playing - 1)];
      assert(it.y.target + q.row_h() > q.scroll_.target - 1 && it.y.target < q.scroll_.target + q.viewport_.h + 1);
      ++n;
    }
    // every row plays: an episode before this one (going back) and one after it
    for (int k : {0, count - 1}) {
      q.focus_ = q.items_[(size_t)k].entry.id;
      q.control_ = 0;
      q.keyboard_ = true;
      auto e = q.key("enter", false, false);
      assert(e.action == QueueView::Action::Play && e.id == q.items_[(size_t)k].entry.id);
      // never removed, never moved
      assert(q.key("delete", false, false).action == QueueView::Action::None);
      assert(q.key("up", false, true).action == QueueView::Action::None && q.key("down", false, true).action == QueueView::Action::None);
    }
    ++n;
    // no "limpar fila"
    Rect clear = q.button(-4);
    assert(q.hit(clear.cx(), clear.cy()) != -4); ++n;
  }
  // folder ids never mistaken for the person's list's (theirs count up from 1)
  {
    assert(QueueEntry::folder_id(QueueEntry::kFolderFirst) && QueueEntry::folder_id(QueueEntry::kFolderNow - 1)); ++n;
    assert(!QueueEntry::folder_id(1) && !QueueEntry::folder_id(1000000000u) && !QueueEntry::folder_id(QueueEntry::kFolderNow)); ++n;
  }
  // the app's side, in its code
  {
    const auto root = source_root(argv[0]);
    auto read = [&](const char* p) {
      std::ifstream f(root / p, std::ios::binary);
      std::stringstream b;
      b << f.rdbuf();
      return b.str();
    };
    const std::string remote = read("src/win/app_remote.cpp"), app = read("src/win/app.cpp"), queue = read("src/win/app_queue.cpp");
    // the rows: series_files, the same list "a seguir" walks; only without the person's own list
    assert(remote.find("remote::series_files(mine, names, QueueEntry::kFolderCount)") != std::string::npos); ++n;
    {
      const size_t at = remote.find("void App::folder_queue_show() {");
      assert(at != std::string::npos && remote.find("if (queue_.active()) return;", at) < remote.find("play_.in.queue.clear();", at)); ++n;
    }
    // a click on a row plays that file; the person's list is never built from it
    assert(app.find("if (!queue_.active() && i >= 0 && !MediaQueue::same_path(folder_series_[(size_t)i], path_))") != std::string::npos); ++n;
    {
      const size_t at = remote.find("void App::folder_queue_show() {"), end = remote.find("\n}\n", at);
      const std::string body = remote.substr(at, end - at);
      assert(body.find("queue_.append") == std::string::npos && body.find("queue_add") == std::string::npos); ++n;
    }
    // auto-play's next episode that would not open: said and skipped, only with auto-play on
    assert(app.find("auto-play: the next episode could not be opened (engine error") != std::string::npos &&
           app.find("if (!after.empty() && store_.auto_next)") != std::string::npos); ++n;
    // the rows' pictures: the shell's (never brings a file down from the cloud)
    assert(queue.find("request_file_thumbnail(folder_series_[(size_t)i],false)") != std::string::npos); ++n;
  }
  std::printf("Folder queue: an episode brings its season in order, any row plays, none is dragged or cleared (%d checks) passed\n", n);
}
