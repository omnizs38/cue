// (1.5, 12/12, Biel) "Ligo o auto da página online e nada acontece; a legenda só é buscada e aplicada
// quando eu volto o episódio." The online page looks as it opens (to show the versions), which marked
// the film as looked: turning "auto" on there found nothing left to do. Turned on with a film open,
// "auto" now does at once what opening the film would have done, once:
//  * not looked yet: the look as the film opening does it;
//  * a look under way: its best is put on when it answers, not a second look;
//  * versions already found: the best is put on, not a second look;
//  * a subtitle already chosen (the service's, on or on its way; or the person's own, none
//    included), or a film that would not look on its own: nothing;
//  * turned off: nothing taken off; a look under way stops putting its best on.
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "../src/core/online_flow.h"

using online_flow::AutoNow;
using online_flow::AutoState;
using online_flow::auto_turned_on;

static std::string source(const char* path) {
  std::ifstream f(path);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}

static std::string body(const std::string& src, const char* head) {
  const size_t a = src.find(head);
  assert(a != std::string::npos);
  return src.substr(a, src.find("\n}\n", a) - a);
}

int main() {
  int n = 0;
  // the film opened, nothing looked yet (auto was off): the look as opening it
  { AutoState s; assert(auto_turned_on(s) == AutoNow::Look); ++n; }
  // Biel's case: the page looked as it opened and found versions, nothing on: the best goes on now
  { AutoState s; s.looked = true; s.found_any = true; s.should_look = true;
    assert(auto_turned_on(s) == AutoNow::PickBest); ++n; }
  // the page's look still under way: its answer puts the best on (no second look)
  { AutoState s; s.looked = true; s.searching = true; s.should_look = true;
    assert(auto_turned_on(s) == AutoNow::WhenFound); ++n; }
  // the look answered with nothing (or failed): nothing more is sent on its own
  { AutoState s; s.looked = true; s.should_look = true; assert(auto_turned_on(s) == AutoNow::Nothing); ++n; }
  // a version of the service already on, or on its way: nothing (not twice)
  for (bool searching : {false, true})
    for (bool found : {false, true}) {
      AutoState s; s.looked = true; s.searching = searching; s.found_any = found; s.should_look = true; s.online_on = true;
      assert(auto_turned_on(s) == AutoNow::Nothing); ++n;
    }
  // the person chose a subtitle (or none) by hand: never replaced
  for (bool looked : {false, true}) {
    AutoState s; s.looked = looked; s.found_any = true; s.should_look = true; s.hand_choice = true;
    assert(auto_turned_on(s) == AutoNow::Nothing); ++n;
  }
  // the film would not look on its own (a subtitle in the person's language, a clip, their sound)
  { AutoState s; s.looked = true; s.found_any = true; s.should_look = false; assert(auto_turned_on(s) == AutoNow::Nothing); ++n; }
  { AutoState s; s.looked = true; s.searching = true; s.should_look = false; assert(auto_turned_on(s) == AutoNow::Nothing); ++n; }

  // ── the app: the switch goes through it, on and off ──
  const std::string app = source("src/win/app.cpp");
  const std::string online = source("src/win/app_online.cpp");
  {
    const size_t c = app.find("case PA::OnlineAuto:");
    assert(c != std::string::npos);
    const std::string handler = app.substr(c, app.find("break;", c) - c);
    assert(handler.find("online_auto_changed(store_.online_auto);") != std::string::npos); ++n;
    assert(handler.find("!online_.looked") == std::string::npos); ++n;  // (the old test that stopped it)
  }
  {
    const std::string f = body(online, "void App::online_auto_changed(bool on) {");
    // off: a look under way stops putting its best on; nothing is taken off (no sub-remove, no sid)
    const size_t off = f.find("if (!on) {");
    assert(off != std::string::npos && f.find("online_.apply_best = false;", off) < f.find("return;", off)); ++n;
    assert(f.find("sub-remove") == std::string::npos && f.find("\"sid\"") == std::string::npos); ++n;
    // on: each answer of the decision does its one thing, and none of them looks twice
    assert(f.find("case online_flow::AutoNow::Look: online_consider();") != std::string::npos); ++n;
    assert(f.find("online_.apply_best = true;") != std::string::npos); ++n;
    assert(f.find("online_pick(0);") != std::string::npos && f.find("online_.auto_pick = true;") < f.find("online_pick(0);")); ++n;
    assert(f.find("online_search(") == std::string::npos); ++n;  // (only through online_consider)
    // the state it reads: what is on, the person's choice, the film's own rules
    assert(f.find("online_.fetching || online_.chosen >= 0") != std::string::npos); ++n;
    assert(f.find("hand_sub_file_ || hand_sid_ >= 0") != std::string::npos); ++n;
    assert(f.find("online_why() == sub_fetch::Why::Look") != std::string::npos); ++n;
  }
  {
    // the film opening still looks the same way (its rules in one place)
    const std::string f = body(online, "void App::online_consider() {");
    assert(f.find("online_why(&heard)") != std::string::npos && f.find("online_search(true);") != std::string::npos); ++n;
  }
  std::printf("Online auto turned on: at once as opening the film (looks, waits for the look under way, or puts the best found on), never twice, never over a chosen subtitle, off takes nothing off (%d checks) passed\n", n);
}
