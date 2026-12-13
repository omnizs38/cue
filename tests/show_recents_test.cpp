// "mostrar na tela inicial" and "apagar histórico" (1.4.2; Biel, 25/11). The switch only decides
// whether the home shows the list: Cue keeps everything of each file in any case (where it was
// left, its tracks, its subtitle timing), so hiding the list costs nothing. "apagar histórico"
// forgets every file; the subtitle timings stay, by the subtitle's print and without any name.
#include "../src/core/store.h"
#include "../src/core/sub_sync_cache.h"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>

static bool load_text(Store& st, const std::string& text) {
  const auto p = std::filesystem::temp_directory_path() / "cue-show-recents-text.json";
  { std::ofstream f(p, std::ios::binary | std::ios::trunc); f << text; }
  const bool ok = st.load(p);
  std::filesystem::remove(p);
  return ok;
}
static bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }
static TrackSync sync(const std::string& track, const std::string& print, double delay, SyncHow how = SyncHow::Auto) {
  TrackSync e; e.track = track; e.print = print; e.delay = delay; e.how = how; e.algo = subsync::kSyncAlgo; return e;
}

int main() {
  int n = 0;
  const int64_t day = 24 * 3600, t0 = 1'800'000'000;
  auto dir = std::filesystem::temp_directory_path() / "cue-show-recents";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  const auto path = dir / "state.json";

  Store st;
  assert(st.show_recents);
  RecentItem& a = st.touch("C:\\Filmes\\Twin Peaks S01E05.mkv", 2900, t0);
  a.syncs.push_back(sync("file:c:\\filmes\\twin peaks s01e05.srt", "s1000.aaaa", 2.5));
  a.sid = 3; a.sid_lang = "por";
  assert(st.set_position("C:\\Filmes\\Twin Peaks S01E05.mkv", 1200, 2900));
  st.touch("C:\\Filmes\\Mother Mary.mkv", 6000, t0 + 10);
  assert(!has(st.json(), "show_recents")); ++n;  // (on: nothing new written; a 1.4.1 sees what it always saw)
  const std::string listed = st.json();

  // ── hidden: everything is still kept, word for word, and still continued ──
  st.show_recents = false;
  {
    const std::string j = st.json();
    assert(has(j, "\"show_recents\": false"));
    const size_t m0 = listed.find("\"media\""), m1 = j.find("\"media\"");
    assert(j.substr(m1) == listed.substr(m0));
  }
  ++n;
  assert(st.resume_point("C:\\Filmes\\Twin Peaks S01E05.mkv") == 1200); ++n;
  // a file opened while hidden: kept like any other, and continued next time
  RecentItem& s1 = st.touch("D:\\Filmes\\novo.mkv", 5400, t0 + 30);
  s1.sid = 2;
  assert(st.set_position("D:\\Filmes\\novo.mkv", 2000, 5400));
  st.touch("D:\\Filmes\\outro.mp4", 600, t0 + 40);
  assert(st.recents.size() == 4 && st.resume_point("D:\\Filmes\\novo.mkv") == 2000 && st.find("D:\\Filmes\\novo.mkv")->sid == 2);
  ++n;
  // read back: hidden stays hidden, the list as it was
  assert(st.save(path));
  {
    Store b; assert(b.load(path));
    assert(!b.show_recents && b.recents.size() == 4 && b.resume_point("D:\\Filmes\\novo.mkv") == 2000);
    assert(b.json() == st.json());
  }
  ++n;
  // shown again: the list is there, with what was opened meanwhile
  st.show_recents = true;
  assert(!has(st.json(), "show_recents") && st.recents[0].path == "D:\\Filmes\\outro.mp4"); ++n;

  // ── 1.4.2's first test builds: "keep_recents": false read as hidden, the list as it is ──
  {
    Store old;
    assert(load_text(old, "{\"schema\": 7, \"prefs\": {\"keep_recents\": false}, \"media\": [{\"pos\": 300.00, \"dur\": 900.00, \"last\": 1800000000, \"path\": \"C:\\\\x.mkv\"}]}"));
    assert(!old.show_recents && old.recents.size() == 1 && old.resume_point("C:\\x.mkv") == 300);
    assert(!has(old.json(), "keep_recents") && has(old.json(), "\"show_recents\": false"));
    Store on;
    assert(load_text(on, "{\"schema\": 7, \"prefs\": {}, \"media\": []}"));
    assert(on.show_recents);
  }
  ++n;

  // ── "apagar histórico": every file forgotten, no name left anywhere; the timings stay ──
  {
    Store e = st;
    e.find("D:\\Filmes\\novo.mkv")->syncs.push_back(sync("id:4:eng", "f123456789", 0.4, SyncHow::Manual));
    e.find("D:\\Filmes\\novo.mkv")->syncs.push_back(sync("file:\\\\nas\\x\\rede.srt", "", 3.0));  // (no print: nothing to keep)
    e.clear_recents(t0 + 50);
    assert(e.recents.empty() && e.resume_point("D:\\Filmes\\novo.mkv") < 0);
    const std::string j = e.json();
    assert(!has(j, "Filmes") && !has(j, "filmes") && !has(j, "novo") && !has(j, "rede.srt") && !has(j, "Twin"));
    assert(has(j, "s1000.aaaa") && has(j, "f123456789"));
    assert(e.syncs_kept.size() == 2);
    // the same subtitle again, under any name: found by its print
    const TrackSync* f = e.sync_like("s1000.aaaa", "file:e:\\copiado\\legenda.srt", nullptr);
    assert(f && f->delay == 2.5);
    assert(e.sync_like("f123456789", "id:4:eng", nullptr) && !e.sync_like("f123456789", "id:5:eng", nullptr));
    assert(!e.sync_like("f123456789", "file:x", nullptr) && !e.sync_like("s1000.aaaa", "id:4:eng", nullptr));
  }
  ++n;

  // ── the kept timings stay few, the same subtitle once (the newer) ──
  {
    Store c;
    for (int i = 0; i < 100; ++i) {
      RecentItem& r = c.touch("f" + std::to_string(i) + ".mkv", 100, t0 + i);
      r.syncs.push_back(sync("file:x" + std::to_string(i), "s" + std::to_string(i) + ".p", 1));
      c.clear_recents(t0 + i);  // (erased again and again: the list itself holds 24 at most)
    }
    assert(c.syncs_kept.size() == Store::kKeptSyncs);
    RecentItem& r = c.touch("again.mkv", 100, t0 + 300);
    r.syncs.push_back(sync("file:y", "s99.p", 7));
    c.clear_recents(t0 + 301);
    int same = 0; for (auto& e : c.syncs_kept) same += e.print == "s99.p";
    assert(same == 1 && c.syncs_kept[0].delay == 7);
  }
  ++n;

  // ── the corrected copies of the kept timings live 14 days after they were last of use ──
  {
    Store c;
    TrackSync fresh = sync("file:", "s6.f", 1); fresh.copy = "C:\\Cue\\sub-sync-copy-2"; fresh.used = t0 + 10 * day;
    TrackSync old = sync("file:", "s7.o", 1); old.copy = "C:\\Cue\\sub-sync-copy-3"; old.used = t0 - 20 * day;
    TrackSync mine = sync("id:2:por", "f9", 1, SyncHow::Manual); mine.copy = "C:\\Cue\\sub-sync-copy-4"; mine.used = t0 - 20 * day;
    c.syncs_kept = {fresh, old, mine};
    auto keep = subsync::keep_copies(c, t0 + 11 * day);
    auto kept = [&](const std::string& p) { for (auto& k : keep) if (k == p) return true; return false; };
    assert(kept("C:\\Cue\\sub-sync-copy-2") && !kept("C:\\Cue\\sub-sync-copy-3") && !kept("C:\\Cue\\sub-sync-copy-4"));
    assert(c.syncs_kept[1].copy.empty() && c.syncs_kept[1].algo == -1);
    assert(c.syncs_kept[2].copy.empty() && c.syncs_kept[2].algo == subsync::kSyncAlgo);
  }
  ++n;

  // ── a state.json held at start (1.4.1's unblock): hiding it in that session is kept, and the
  //    files of the session too ──
  {
    Store base; base.touch("C:\\a.mkv", 100, t0); assert(base.save(path));
    Store held; assert(held.load(path));
    held.save_blocked = true; std::string baseline = held.json(), saved;
    held.show_recents = false;
    held.touch("C:\\sessao.mkv", 100, t0 + 6);
    assert(held.save_changes(path, baseline, saved));
    Store merged; assert(merged.load(path));
    assert(!merged.show_recents && merged.recents.size() == 2 && merged.find("C:\\sessao.mkv") && merged.find("C:\\a.mkv"));
  }
  ++n;

  std::filesystem::remove_all(dir);
  std::printf("show_recents_test: %d checks ok\n", n);
  return 0;
}
