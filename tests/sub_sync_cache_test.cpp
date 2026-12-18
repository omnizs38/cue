// Subtitle sync (1.4.2): the automatic's housekeeping (sub_sync_cache.h). Prints of what was looked
// at, a result redone only when that changes, a broken helper tried again later and later, the
// safety catch after three films, the copies' rotation (watched to the end, two weeks, the folder's
// limit), the helper watched by its progress, and these entries kept in state.json.
#include <cctype>
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#define private public  // (the store's parse, as the other state tests read it)
#include "../src/core/store.h"
#undef private
#include "../src/core/sub_sync_cache.h"


using namespace subsync;

int main() {
  // ── prints: the same words, the same print; one byte apart, another ──
  {
    const std::string a = "1\r\n00:00:01,000 --> 00:00:02,000\r\nHello\r\n";
    std::string b = a;
    b[b.size() - 3] = 'O';
    assert(text_print(a) == text_print(std::string(a)) && text_print(a) != text_print(b));
    assert(text_print(a).size() < 40 && text_print("").rfind("s0.", 0) == 0);
    assert(film_print(123) == "f123" && film_print(123) != film_print(124));
  }

  // ── stale: another subtitle under the same name, or an older analysis; never the person's ──
  {
    TrackSync e;
    e.how = SyncHow::Auto;
    e.print = "s10.aa";
    e.algo = kSyncAlgo;
    assert(!stale(e, "s10.aa") && stale(e, "s10.bb"));
    assert(!stale(e, ""));                        // (unknown now, the network: the name stands)
    TrackSync old = e;
    old.print.clear();
    old.algo = 0;                                 // (kept before this: taken as now)
    assert(!stale(old, "s10.bb"));
    old.algo = -1;                                // (its copy went: look again)
    assert(stale(old, ""));
    TrackSync mine = e;
    mine.how = SyncHow::Manual;
    mine.algo = -1;
    assert(!stale(mine, "s99.zz"));               // (the person's delay is never redone on its own)
  }

  // ── a broken helper: next opening, then a day, then a week; a new Cue starts over ──
  {
    const int64_t t = 1800000000;
    TrackSync e;
    e.how = SyncHow::Checked;
    assert(retry_due(e, t, "1.4.2"));
    e.fails = 1; e.failed_at = t; e.fail_ver = "1.4.2";
    assert(retry_due(e, t + 1, "1.4.2"));
    e.fails = 2;
    assert(!retry_due(e, t + 23 * 3600, "1.4.2") && retry_due(e, t + 24 * 3600, "1.4.2"));
    e.fails = 3;
    assert(!retry_due(e, t + 6 * 24 * 3600, "1.4.2") && retry_due(e, t + 7 * 24 * 3600, "1.4.2"));
    e.fails = 40;
    assert(!retry_due(e, t + 6 * 24 * 3600, "1.4.2") && retry_due(e, t + 1, "1.4.3"));
  }

  // ── the safety catch: three different films in a row; the same film again is not more; a success resets ──
  {
    int streak = 0;
    std::string last;
    assert(!note_failure(streak, last, "a") && !note_failure(streak, last, "a") && streak == 1);
    assert(!note_failure(streak, last, "b"));
    note_success(streak, last);
    assert(streak == 0 && last.empty());
    assert(!note_failure(streak, last, "a") && !note_failure(streak, last, "b") && note_failure(streak, last, "c"));
  }

  // ── (1.4.2, the Biel's call) the rest lasts for this run of Cue only: the next one has the
  //    automatic back; the count is kept, so a PC still broken rests again at its first failure ──
  {
    Store run1;
    for (const char* film : {"a", "b", "c"})
      if (note_failure(run1.sub_sync_streak, run1.sub_sync_last_fail, film)) run1.sub_sync_resting = true;
    assert(run1.sub_sync_resting && run1.sub_sync_streak == 3);
    const std::string saved = run1.json();
    assert(saved.find("resting") == std::string::npos && saved.find("sub_sync_paused") == std::string::npos);
    Store run2;  // Cue opens again
    assert(run2.parse(saved));
    assert(!run2.sub_sync_resting && run2.sub_sync_streak == 3 && run2.sub_sync_last_fail == "c");
    // still broken: the next film rests it again at once (and the same film counts as well)
    { Store again = run2; assert(note_failure(again.sub_sync_streak, again.sub_sync_last_fail, "d")); }
    { Store same = run2; assert(note_failure(same.sub_sync_streak, same.sub_sync_last_fail, "c")); }
    // fixed: one analysis that works and the count starts over
    note_success(run2.sub_sync_streak, run2.sub_sync_last_fail);
    assert(!note_failure(run2.sub_sync_streak, run2.sub_sync_last_fail, "d"));
    // a state.json from the 1.4.2 test builds, rested "until the next version": not resting now
    Store old;
    assert(old.parse("{\"schema\": 2, \"prefs\": {\"sub_sync_streak\": 3, \"sub_sync_last_fail\": \"c\", \"sub_sync_paused\": \"1.4.2\"}}"));
    assert(!old.sub_sync_resting && old.sub_sync_streak == 3);
    assert(old.json().find("sub_sync_paused") == std::string::npos);
  }

  // ── the copies' rotation ──
  {
    const int64_t now = 1800000000;
    std::vector<RecentItem> recents(4);
    recents[0].last = now - 3600;              // opened an hour ago: kept
    recents[0].syncs.push_back({"file:a.srt", -1, 1, SyncHow::Auto, "C:\\cue\\sub-sync-copy-1.srt"});
    recents[1].last = now - 3600;              // watched to its end: goes
    recents[1].ended = true;
    recents[1].syncs.push_back({"id:3:eng", 0, 1, SyncHow::Auto, "C:\\cue\\sub-sync-copy-2.ass"});
    recents[2].last = now - 15 * 24 * 3600;    // not opened for 15 days: goes
    recents[2].syncs.push_back({"file:c.srt", 0.5, 1, SyncHow::Auto, "C:\\cue\\sub-sync-copy-3.srt"});
    recents[2].syncs.back().algo = kSyncAlgo;
    recents[3].last = now - 13 * 24 * 3600;    // 13 days: kept
    recents[3].syncs.push_back({"file:d.srt", 0, 1, SyncHow::Auto, "C:\\cue\\sub-sync-copy-4.srt"});
    const auto keep = keep_copies(recents, now);
    assert(keep.size() == 2 && keep[0] == "C:\\cue\\sub-sync-copy-1.srt" && keep[1] == "C:\\cue\\sub-sync-copy-4.srt");
    assert(recents[1].syncs[0].copy.empty() && recents[1].syncs[0].algo == -1);
    assert(recents[2].syncs[0].copy.empty() && recents[2].syncs[0].algo == -1 && recents[2].syncs[0].delay == 0.5);
    assert(stale(recents[2].syncs[0], ""));  // (opened again: looked at again)
    // the folder: unknown copies go (a film that left the recent list), kept ones stay up to the limit
    std::vector<FoundCopy> found = {{"C:\\cue\\sub-sync-copy-1.srt", 1000, now - 10},
                                    {"C:\\cue\\sub-sync-copy-2.ass", 1000, now - 20},
                                    {"C:\\cue\\sub-sync-copy-9.srt", 1000, now - 30},
                                    {"C:\\cue\\sub-sync-copy-4.srt", 1000, now - 40}};
    auto del = copies_to_delete(found, keep);
    assert(del.size() == 2 && del[0] == "C:\\cue\\sub-sync-copy-2.ass" && del[1] == "C:\\cue\\sub-sync-copy-9.srt");
    // past the limit, the oldest kept one goes too
    found = {{"C:\\cue\\sub-sync-copy-1.srt", kCopyBytes - 10, now - 10}, {"C:\\cue\\sub-sync-copy-4.srt", 100, now - 40}};
    del = copies_to_delete(found, keep);
    assert(del.size() == 1 && del[0] == "C:\\cue\\sub-sync-copy-4.srt");
  }

  // ── the helper watched by its progress ──
  {
    Watch w;
    assert(!watch_ends(w, 0.001, 100, true));
    assert(!watch_ends(w, kStall - 1, 100, true));               // (still within the time without progress)
    assert(!watch_ends(w, kStall + 5, 200, true));               // (it moved)
    assert(!watch_ends(w, 2 * kStall + 4, 200, true));
    assert(watch_ends(w, 2 * kStall + 6, 200, true));            // (stalled)
    // a slow disk: progress every minute for 50 minutes, never ended
    Watch slow;
    bool ended = false;
    for (int m = 0; m <= 50 && !ended; ++m) ended = watch_ends(slow, 0.001 + m * 60, (uint64_t)m * 1000, true);
    assert(!ended);
    // a loop that keeps moving: ended at the longest
    Watch loop;
    ended = false;
    double at = 0;
    for (int k = 0; k < 10000 && !ended; ++k) { at = 0.001 + k * 30; ended = watch_ends(loop, at, (uint64_t)k, true); }
    assert(ended && at > kLongest && at < kLongest + 31);
    Watch quick;
    ended = false;
    for (int k = 0; k < 1000 && !ended; ++k) { at = 0.001 + k * 10; ended = watch_ends(quick, at, (uint64_t)k, false); }
    assert(ended && at > kLongestStretches && at < kLongestStretches + 11);
  }

  // ── kept in state.json: prints, analysis, failures, "watched to its end", the safety catch ──
  {
    Store s;
    s.sub_sync_streak = 2;
    s.sub_sync_last_fail = "s12.ab";
    s.sub_sync_resting = true;
    RecentItem r;
    r.path = "C:\\f\\a.mkv";
    r.ended = true;
    TrackSync e{"file:c:/f/a.srt", -1.5, 1, SyncHow::Checked, ""};
    e.print = "s100.0123456789abcdef";
    e.algo = kSyncAlgo;
    e.fails = 2;
    e.failed_at = 1800000000;
    e.fail_ver = "1.4.2";
    r.syncs.push_back(e);
    TrackSync g{"id:3:eng", 0, 1, SyncHow::Auto, ""};
    g.algo = -1;
    r.syncs.push_back(g);
    s.recents.push_back(r);
    Store t;
    assert(t.parse(s.json()));
    assert(t.sub_sync_streak == 2 && t.sub_sync_last_fail == "s12.ab" && !t.sub_sync_resting);
    const RecentItem& q = t.recents[0];
    assert(q.ended && q.syncs.size() == 2);
    assert(q.syncs[0].print == e.print && q.syncs[0].algo == kSyncAlgo && q.syncs[0].fails == 2 &&
           q.syncs[0].failed_at == 1800000000 && q.syncs[0].fail_ver == "1.4.2");
    assert(q.syncs[1].algo == -1 && q.syncs[1].fails == 0 && q.syncs[1].print.empty());
    // nothing written for what is not there (a state.json as small as before)
    Store u;
    RecentItem plain;
    plain.path = "C:\\f\\b.mkv";
    plain.syncs.push_back({"file:c:/f/b.srt", 0, 1, SyncHow::Manual, ""});
    u.recents.push_back(plain);
    const std::string text = u.json();
    assert(text.find("\"ended\"") == std::string::npos && text.find("\"fa\"") == std::string::npos &&
           text.find("sub_sync_streak") == std::string::npos && text.find("\"p\"") == std::string::npos);
    // watched again: not "ended" any more
    Store v;
    assert(v.parse(s.json()));
    v.set_position("C:\\f\\a.mkv", 60, 100);
    assert(!v.recents[0].ended);
  }
  // ── the app's side (src/win, read as text): the rest is in memory, and a film opened while
  //    another one played is looked at once its track is known as text (25/11: its kind came a
  //    moment after the track, and the automatic never looked at the second film of a session) ──
  {
    std::ifstream f("src/win/app_sync.cpp");
    std::stringstream b;
    b << f.rdbuf();
    const std::string src = b.str();
    assert(!src.empty());
    assert(src.find("sub_sync_paused") == std::string::npos);
    const size_t due = src.find("bool App::sync_due(");
    assert(due != std::string::npos && src.find("if (store_.sub_sync_resting) return false;", due) < src.find("\n}", due));
    const size_t changed = src.find("void App::sync_track_changed()");
    const size_t same = src.find("if (key == sync_track_) {", changed);
    assert(changed != std::string::npos && same != std::string::npos);
    const size_t same_end = src.find("    return;\n  }", same);
    const size_t again = src.find("sync_schedule();", same);
    assert(same_end != std::string::npos && again < same_end && src.find("text_now && !sync_text_", same) < same_end);
  }
  {  // (1.5, 8/12) a copy's name is never one used before; one named the old way is not trusted
    const std::string a = copy_stem(133700000000000000ull, 4242, 2), b = copy_stem(133700000000000001ull, 4242, 2),
                      c = copy_stem(133700000000000000ull, 4243, 2), d = copy_stem(133700000000000000ull, 4242, 3);
    assert(a.size() == 30 && a.rfind("sub-sync-copy-", 0) == 0);
    for (size_t i = 14; i < a.size(); ++i) assert(std::isxdigit((unsigned char)a[i]) && !std::isupper((unsigned char)a[i]));
    assert(a != b && a != c && a != d && b != c && b != d && c != d);
    assert(a == copy_stem(133700000000000000ull, 4242, 2));
    // the old way: a session's number (from 1 at each start): Undertone opened with Camp Miasma's lines
    for (const char* s : {"C:\\Users\\x\\AppData\\Roaming\\tinypeep\\Cue\\sub-sync-copy-2.srt", "C:\\cue\\sub-sync-copy-12.ass",
                          "sub-sync-copy-1", "C:\\cue\\sub-sync-copy-0123456789ABCDEF.srt", "C:\\cue\\sub-sync-copy-0123456789abcde.srt",
                          "C:\\cue\\sub-sync-copy-0123456789abcdefg.srt", "C:\\cue\\film.pt-BR.srt", ""})
      assert(!copy_trusted(s));
    assert(copy_trusted("C:\\Users\\x\\AppData\\Roaming\\tinypeep\\Cue\\" + a + ".srt") && copy_trusted("/tmp/" + a + ".ass") && copy_trusted(a));
    // and the app: the helper names its copy so, the old way is gone, an untrusted copy is heard again
    std::ifstream w("src/win/sub_sync.cpp", std::ios::binary), s2("src/win/app_sync.cpp", std::ios::binary);
    std::stringstream ws, as; ws << w.rdbuf(); as << s2.rdbuf();
    assert(ws.str().find("subsync::copy_stem(moment, GetCurrentProcessId(), job.id)") != std::string::npos &&
           ws.str().find("L\"\\\\sub-sync-copy-\" + std::to_wstring(job.id)") == std::string::npos);
    const size_t guard = as.str().find("!subsync::copy_trusted(e->copy)"), use = as.str().find("mpv_.cmd({\"sub-add\", e->copy, \"select\"})");
    assert(guard != std::string::npos && use != std::string::npos && guard < use);
  }
  // ── (1.5, 8/12) what a helper ended in the middle leaves: deleted at start, never while one works ──
  {
    // the names: the helper's samples and its half-written answer, nothing else (not its answer,
    // which the app reads and deletes itself; never a corrected copy; no folder, no other file)
    const std::vector<std::string> left = scratch_leftovers();
    assert(left.size() == 3);
    assert(left[0] == "sub-sync.tmp.a.pcm" && left[1] == "sub-sync.tmp.b.pcm" && left[2] == "sub-sync.tmp.part");
    for (const std::string& n : left) {
      assert(n.rfind(std::string(kScratch) + ".", 0) == 0 && n != kScratch);
      assert(n.rfind("sub-sync-copy-", 0) != 0 && !copy_trusted(n));
      assert(n.find_first_of("\\/:") == std::string::npos);
    }
    for (const char* n : {"sub-sync-4242-133700000000000000.tmp.a.pcm", "sub-sync-4242-133700000000000000.tmp.b.pcm",
                          "sub-sync-4242-133700000000000000.tmp.part"})
      assert(scratch_leftover_name(n));
    for (const char* n : {"sub-sync-4242-133700000000000000.tmp", "sub-sync-4242-1337.tmp", "sub-sync-.tmp.part",
                          "sub-sync-4242-.tmp.part", "sub-sync-4242-1337.tmp.txt", "sub-sync-copy-0123456789abcdef.srt",
                          "sub-sync.tmp.a.pcm", "state.json", ""})
      assert(!scratch_leftover_name(n));
    // a corrected copy's rotation never takes them, nor they a copy
    std::vector<FoundCopy> found = {{"C:\\d\\sub-sync-copy-0123456789abcdef.srt", 10, 1}};
    assert(copies_to_delete(found, {"C:\\d\\sub-sync-copy-0123456789abcdef.srt"}).empty());

    std::ifstream w("src/win/sub_sync.cpp", std::ios::binary), h("src/win/sub_sync_scratch.h", std::ios::binary);
    std::stringstream ws, hs; ws << w.rdbuf(); hs << h.rdbuf();
    const std::string c = ws.str(), lock = hs.str();
    // the helper's files are the same names: its samples from kScratchSamples, the app's answer from kScratch
    assert(c.find("scratch_ + widen(subsync::kScratchSamples[i ? 1 : 0])") != std::string::npos);
    assert(c.find("L\".a.pcm\"") == std::string::npos && c.find("L\".b.pcm\"") == std::string::npos);
    assert(c.find("folder_ + L\"\\\\sub-sync\" + process_file_suffix() + L\".tmp\"") != std::string::npos);
    // the helper holds the lock before its first scratch file and to its end (declared before the
    // engine: let go after the engine deleted its samples and after the answer is written)
    const size_t held = c.find("subsync_scratch::Lock scratch;"), took = c.find("!scratch.take(subsync_scratch::kHelperWait)) return 4;");
    const size_t engine = c.find("EngineSound engine(film, out_w);"), answer = c.find("if (!write_file(out_w, text)) return 5;");
    assert(held != std::string::npos && took != std::string::npos && engine != std::string::npos && answer != std::string::npos);
    assert(held < took && took < engine && engine < answer);
    assert(c.find("EngineSound engine(") == engine);  // (no engine before it)
    // the tidy at start: on its own thread at the lowest priority, after the copies, through the lock
    const size_t tidy = c.find("void SubSyncer::tidy("), bg = c.find("THREAD_MODE_BACKGROUND_BEGIN", tidy);
    const size_t copies = c.find("copies_to_delete(found, keep)", tidy), clear = c.find("subsync_scratch::clear_leftovers(folder);", tidy);
    assert(tidy != std::string::npos && bg < copies && copies < clear && clear < c.find("void SubSyncer::run()"));
    assert(c.find("clear_leftovers") == c.rfind("clear_leftovers"));  // (nowhere else: once, at start)
    // the lock: never waits in the tidy (a helper at work keeps its files), deletes only those names
    const size_t fn = lock.find("inline int clear_leftovers(");
    assert(fn != std::string::npos && lock.find("if (!lock.take(0)) return 0;", fn) != std::string::npos);
    assert(lock.find("subsync::scratch_leftovers()", fn) != std::string::npos &&
           lock.find("subsync::scratch_leftover_name(name)", fn) != std::string::npos);
    assert(lock.find("DeleteFileW", fn) != std::string::npos && lock.find("DeleteFileW") > fn);
    assert(lock.find("RemoveDirectory") == std::string::npos && lock.find("remove_all") == std::string::npos);
    assert(lock.find("WAIT_ABANDONED") != std::string::npos && lock.find("L\"Local\\\\") != std::string::npos);
    assert(subsync::kStall * 1000 > 60 * 1000 && lock.find("kHelperWait = 60 * 1000") != std::string::npos);
  }
  std::puts("sub_sync_cache_test: ok");
  return 0;
}
