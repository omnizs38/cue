// (1.5, 12/12, Biel's PC) Shuffle with the list open: about 3 in 10 songs that ended on their own
// went to another song than the one the list marked "next"; N always played it.
//  * The list's "next" is decided once, where it is shown (find_next_episode), and N, the end of a
//    song and the phone play that one (queue_next_chosen), while it is still in the list.
//  * The deck sees every change of song: a song counts as music from the moment it is asked for
//    (its name), not only once the engine has looked at it. A change the deck does not see leaves
//    that song out of the round's "played", and it could be dealt again before the others.
//  * Two songs with the same name and another extension (audio.m4a, audio.ogg) are two entries of
//    their own: the list and the deck go by the entry, never by the name.
// And (12/12) the settings shown over the home are the saved ones from the start ("movimento
// suave" said "desligado" until a film opened, then "ligado").
#include "../src/core/queue.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

static std::string source(const char* path) {
  std::ifstream f(path);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}

static std::string body(const std::string& src, const std::string& head) {
  const size_t a = src.find(head);
  assert(a != std::string::npos);
  return src.substr(a, src.find("\n}\n", a) - a);
}

int main() {
  int n = 0;
  // ── the deck, told of every change: a round never repeats a song ──
  for (uint32_t seed : {1u, 5u, 9u, 77u, 2026u}) {
    MediaQueue q;
    q.append({"a.mp3", "b.mp3", "c.mp3", "d.mp3", "e.mp3", "f.mp3"});
    q.select(q.items()[0].id);
    ShuffleDeck d(seed);
    std::set<uint32_t> seen{q.current()};
    for (int i = 0; i < 5; ++i) {
      d.sync(q, true);
      const auto* next = d.next(q);
      assert(next && !seen.count(next->id));
      seen.insert(next->id);
      q.select(next->id);
    }
    assert(seen.size() == 6); ++n;
  }
  // ── a change the deck never saw: that song is dealt again in the same round ──
  {
    MediaQueue q;
    q.append({"a.mp3", "b.mp3", "c.mp3", "d.mp3"});
    q.select(q.items()[0].id);
    ShuffleDeck d(3);
    d.sync(q, true);
    const uint32_t b = d.next(q)->id;
    q.select(b);              // b opens while the deck is not asked (the engine has not looked yet)
    const auto* c = &q.items()[0];
    for (const auto& i : q.items()) if (i.id != b && i.id != q.items()[0].id) { c = &i; break; }
    q.select(c->id);          // and the next one comes before it was
    d.sync(q, true);
    const auto& deck = d.deck();
    assert(std::find(deck.begin(), deck.end(), b) != deck.end()); ++n;  // b would play again
  }
  // ── the same name, another extension: two entries, chosen by entry ──
  {
    MediaQueue q;
    q.append({"C:\\midia\\audio.m4a", "C:\\midia\\audio.ogg", "C:\\midia\\song.opus"});
    assert(!MediaQueue::same_path("C:\\midia\\audio.m4a", "C:\\midia\\audio.ogg"));
    assert(q.select_path("C:\\midia\\audio.ogg") && q.get(q.current())->path == "C:\\midia\\audio.ogg");
    assert(q.select_path("C:\\MIDIA\\AUDIO.M4A") && q.get(q.current())->path == "C:\\midia\\audio.m4a"); ++n;
  }
  // ── the app: one choice for the list's "next", N, the song's end and the phone ──
  {
    const std::string remote = source("src/win/app_remote.cpp"), app = source("src/win/app.cpp");
    const std::string find = body(remote, "void App::find_next_episode() {");
    const size_t pick = find.find("next_pick_=next?next->id:0;"), shown = find.find("play_.in.queue_next_id=next?(int64_t)next->id:0;");
    assert(pick != std::string::npos && shown != std::string::npos && pick < shown); ++n;
    const std::string chosen = body(remote, "const MediaQueue::Item* App::queue_next_chosen() const {");
    assert(chosen.find("queue_.get(next_pick_)") != std::string::npos && chosen.find("return queue_following();") != std::string::npos); ++n;
    assert(app.find("case PA::NextEpisode: if(queue_.active()) {if(auto* i=queue_next_chosen())queue_play(i->id);}") != std::string::npos); ++n;
    const std::string timer = app.substr(app.find("else if (w == T_NEXT) {"), 600);
    assert(timer.find("queue_next_chosen()") != std::string::npos && timer.find("queue_following()") == std::string::npos); ++n;
    const size_t next_cmd = remote.find("} else if (cmd.c == \"next\") {");
    assert(next_cmd != std::string::npos && remote.find("queue_next_chosen()", next_cmd) < remote.find("} else if (cmd.c == \"prev\") {", next_cmd)); ++n;
    assert(body(remote, "bool App::shuffle_on() const").find("(audio_only_ || play_.in.audio_only)") != std::string::npos); ++n;
  }
  // ── the settings over the home: the saved ones from the start ──
  {
    const std::string app = source("src/win/app.cpp");
    const size_t from = app.find("  store_.load(state_path_);"), to = app.find("  play_.set_double_click_time(", from);
    assert(from != std::string::npos && to != std::string::npos);
    const std::string start = app.substr(from, to - from);
    for (const char* line : {"play_.in.smooth_motion = store_.smooth_motion;", "play_.in.music_look = store_.music_look;",
                             "play_.in.music_mono = store_.music_mono;", "play_.in.cover_tilt = store_.cover_tilt;",
                             "play_.in.chapters_on = store_.chapters;"})
      assert(start.find(line) != std::string::npos);
    ++n;
  }
  std::printf("Next pick: one choice for the list's \"next\", N, the song's end and the phone; the deck sees every change; same names by entry; settings over the home from the start (%d checks) passed\n", n);
}
