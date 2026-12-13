// (1.5) Subtitles found online (the author, 30/11: "procurar a legenda sozinho no idioma do usuário,
// caso não tenha no arquivo e o arquivo não esteja no idioma do usuário; achar a melhor e aplicar"):
//  * a film whose tracks are known and that has no subtitle in Cue's language, heard in another
//    one (sub_fetch::should_look): the first time, a notice asks ("legenda em português?" with
//    "buscar"); its yes turns "automático" on, and from then on such a film looks on its own, puts
//    the best on, and the CC notice says so
//  * the subtitle menu's "online" (its own page): "automático", the versions found (each by where
//    the film came from and how it looks, "fonte + etiqueta"), "buscar de novo"
//  * a version is fetched once a film (the service counts each download); written beside the film
//    under Cue's name, or in Cue's own folder when that folder will not take it
//  * nothing is sent but the file's hash, its name's title/year/episode and the language; nothing
//    is kept but the subtitle the person asked for (or the automatic, once said yes)
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>

#include "../core/i18n.h"
#include "../core/online_flow.h"
#include "../core/sub_fetch.h"
#include "../core/sub_store.h"
#include "../core/strings.h"
#include "app.h"
#include "sub_account_win.h"

namespace fs = std::filesystem;

static std::string online_lang() { return i18n::tag(i18n::language()); }

bool App::online_can() const {
  return sub_online::available() && mpv_ok_ && !audio_only_ && !path_.empty() && path_.find("://") == std::string::npos &&
         !sub_fetch::api_language(online_lang()).empty();
}

void App::online_film_opened() {
  const uint64_t gen = online_.gen + 1;  // (a look still under way answers a film that is gone)
  online_ = Online{};
  online_.gen = gen;
  online_.film = path_;
  sub_online::want(gen);  // (1.5, 6/12: what the last film still had on its way is not sent any more)
  KillTimer(hwnd_, T_ONLINE);
  // (the menu's state only: nothing drawn again while the film opens)
  auto& in = play_.in;
  in.online_state = PlayInput::OnlineState::Idle;
  in.online.clear();
  in.online_available = online_can();
  in.online_auto = store_.online_auto;
  account_load();
}

// (1.5, Biel 30/11: films felt slower to open) nothing is looked for while a film opens: the file's
// hash reads its start and its end, which the engine is reading too, and the network starts its
// own work. The look waits until the film plays (kOnlineWait after it opened)
static constexpr double kOnlineWait = 3.0;

// the sound heard (as auto_subs reads it: the one chosen as the film opened, or the engine's), in the
// language Cue read in it (1.5, 9/12: its title too); whether this film looks on its own
sub_fetch::Why App::online_why(std::string* heard_out) const {
  const int64_t aid = audio_open_ > 0 ? audio_open_ : play_.in.aid;
  std::string heard;
  for (const Track& t : play_.in.audios)
    if (t.id == aid || (aid <= 0 && t.selected)) { heard = t.lang_seen.empty() ? t.lang : t.lang_seen; break; }
  if (heard_out) *heard_out = heard;
  // (a sound that names no language, as most files', is taken as another one: Biel, 30/11)
  const std::string name = narrow(fs::path(widen(path_)).filename().wstring());
  // (never a clip: under kMinMinutes; Biel, 30/11)
  return sub_fetch::should_look_auto(play_.in.subs, play_.in.audios, heard, online_lang(), name, play_.in.dur);
}

void App::online_consider() {
  if (!online_can() || online_.looked || online_.film != path_) return;
  if (const double wait = loaded_at_ + kOnlineWait - now(); !loaded_ || wait > 0.05) {
    SetTimer(hwnd_, T_ONLINE, (UINT)std::lround(std::max(0.1, loaded_ ? wait : kOnlineWait) * 1000), nullptr);
    return;
  }
  std::string heard;
  const sub_fetch::Why why = online_why(&heard);
  if (why != sub_fetch::Why::Look) {
    trace("subtitles online: not looking on its own (reason " + std::to_string((int)why) + ")");
    return;
  }
  if (store_.online_auto) {
    trace("subtitles online: none in " + online_lang() + ", sound in " + (heard.empty() ? "?" : heard) + ": looking");
    online_search(true);
  } else if (!store_.online_asked) {
    store_.online_asked = true;  // (asked once; the menu's row is there afterwards)
    save_state();
    play_.online_ask(now());
    ensure_anim();
  }
}

// (1.5, 12/12) "auto" turned on (the page's switch, the notice's "buscar", the phone) or off, with a
// film open: on, what opening the film would have done, at once (online_flow::auto_turned_on); off,
// nothing put on is taken off, and a look under way stops putting its best on
void App::online_auto_changed(bool on) {
  if (!on) {
    if (online_.film == path_ && play_.in.online_state == PlayInput::OnlineState::Searching) online_.apply_best = false;
    return;
  }
  if (!online_can() || online_.film != path_) return;
  online_flow::AutoState s;
  s.looked = online_.looked;
  s.searching = play_.in.online_state == PlayInput::OnlineState::Searching;
  s.found_any = !online_.list.empty();
  s.online_on = online_.fetching || online_.chosen >= 0;
  s.hand_choice = hand_sub_file_ || hand_sid_ >= 0;
  s.should_look = online_.looked && loaded_ && online_why() == sub_fetch::Why::Look;
  switch (online_flow::auto_turned_on(s)) {
    case online_flow::AutoNow::Look: online_consider(); break;
    case online_flow::AutoNow::WhenFound:
      trace("subtitles online: auto turned on during the look; its best goes on when it answers");
      online_.apply_best = true;
      break;
    case online_flow::AutoNow::PickBest:
      trace("subtitles online: auto turned on; the best of the versions found goes on");
      online_.auto_pick = true;
      online_pick(0);
      break;
    case online_flow::AutoNow::Nothing: break;
  }
}

void App::online_search(bool apply_best) {
  if (!online_can()) return;
  ++online_.gen;
  sub_online::want(online_.gen);
  online_.film = path_;
  online_.looked = true;
  online_.apply_best = apply_best;
  online_.fetching = false;
  online_.list.clear();
  online_.chosen = -1;
  play_.in.online_state = PlayInput::OnlineState::Searching;
  online_view();
  online_.asked_at = now();
  sub_online::search_async(hwnd_, WM_APP_ONLINE, online_.gen, widen(path_), online_lang());
}

// the sync's corrected copy of a file found online (it takes the file's place once heard), if any
static std::string synced_copy(Store& store, const std::string& film, const std::string& file) {
  const RecentItem* r = store.find(film);
  if (!r) return {};
  const std::string key = "file:" + normalize_path(file);
  for (const TrackSync& e : r->syncs)
    if (e.track == key && !e.copy.empty()) return normalize_path(e.copy);
  return {};
}

// put a written subtitle on: its track when the engine has it already (the sync's corrected copy
// of it first, as the CC menu does), otherwise added
void App::online_put(const std::wstring& file) {
  const std::string f = narrow(file);
  // (1.5, 9/12) a version the person picked is their choice for the film; one Cue put on is not
  const bool theirs = !online_.by_cue;
  if (theirs) hand_sub_files_.push_back(normalize_path(f));
  // (1.5, QA) the version already on, picked again: theirs now (no engine answer comes to say so,
  // and Cue could later switch it after reading the other tracks' words)
  auto take = [&](const Track& t) {
    if (!t.selected) select_subtitle(t.id);
    else if (theirs) note_hand_sub(t.id);
  };
  if (const std::string copy = synced_copy(store_, path_, f); !copy.empty())
    for (const Track& t : play_.in.subs)
      if (t.external && normalize_path(t.external_file) == copy) { take(t); return; }
  for (const Track& t : play_.in.subs)
    if (t.external && normalize_path(t.external_file) == normalize_path(f)) { take(t); return; }
  mpv_.cmd({"sub-add", f, "select"});  // ("CC ✓" comes from the track list, as for a file dragged in)
}

// (1.5, B2; the proposal of 2/12, the author's "do what is best") The sync heard the whole film and
// is still not sure of the version Cue put on by itself: the next version of the list, fetched and
// put on, and heard again (once a film; sub_fetch::second_choice says when not). Not sure of that
// one either: back to the first (already here, nothing fetched), and nothing more. A version the
// person chose is never switched. Nothing is said: "CC ✓" shows the version on, as always
void App::online_unsure(const std::string& track) {
  if (!online_.by_cue || online_.fetching || online_.film != path_ || online_.chosen < 0 || online_.chosen >= (int)online_.list.size())
    return;
  const auto it = online_.got.find(online_.list[online_.chosen].file_id);
  if (it == online_.got.end() || track != "file:" + normalize_path(narrow(it->second))) return;  // (another track on now)
  if (online_.second < 0) {
    const int next = sub_fetch::second_choice(online_.list, online_.chosen, online_.remaining, false);
    if (next < 0) return;
    online_.first = online_.chosen;
    online_.second = next;
    trace("subtitles online: the sync is not sure of version " + std::to_string(online_.first + 1) + "; trying version " +
          std::to_string(next + 1));
    online_.auto_pick = true;
    online_pick((size_t)next);
  } else if (online_.chosen == online_.second && online_.first >= 0 && !online_.back) {
    online_.back = true;
    trace("subtitles online: not sure of version " + std::to_string(online_.second + 1) + " either; back to version " +
          std::to_string(online_.first + 1));
    online_.auto_pick = true;
    online_pick((size_t)online_.first);
  }
}

void App::online_pick(size_t index) {
  if (index >= online_.list.size() || online_.fetching) return;
  online_.by_cue = online_.auto_pick;  // (the person's pick: theirs from here on, never switched by Cue)
  const int64_t id = online_.list[index].file_id;
  if (auto it = online_.got.find(id); it != online_.got.end()) {
    std::error_code ec;
    if (fs::exists(fs::path(it->second), ec)) {
      online_.chosen = (int)index;
      online_.auto_pick = false;
      online_put(it->second);
      online_view();
      return;
    }
    online_.got.erase(it);  // (taken away meanwhile: fetched again)
  }
  online_.fetching = true;
  online_.chosen = (int)index;
  online_view();
  online_.fetch_at = now();
  // (1.5, 8/12) kept in Cue's own folder, never beside the film (sub_store.h)
  sub_online::fetch_async(hwnd_, WM_APP_ONLINE, online_.gen, index, id, widen(path_), online_lang(),
                          (data_dir_ / widen(substore::kFolder) / widen(substore::name_key(path_))).wstring(), account_.session);
}

// (1.5) " in 840 ms": how long the look or the download took, the network's time and the service's
std::string App::since_text(double at) const {
  if (at < 0) return {};
  return " in " + std::to_string((long long)std::llround((now() - at) * 1000)) + " ms";
}

void App::online_answer(WPARAM kind, LPARAM p) {
  using OS = PlayInput::OnlineState;
  auto state_of = [](sub_online::Status s, bool any) {
    switch (s) {
      case sub_online::Status::Ok: return any ? OS::Found : OS::None;
      case sub_online::Status::Offline: return OS::Offline;
      case sub_online::Status::Busy: return OS::Busy;
      case sub_online::Status::Limit: return OS::Limit;
      default: return OS::None;
    }
  };
  if (kind == 2) { account_answer(p); return; }
  if (kind == 0) {
    std::unique_ptr<sub_online::Found> f((sub_online::Found*)p);
    if (!f || f->gen != online_.gen || online_.film != path_) return;  // (another film, or a newer look)
    online_.list = std::move(f->list);
    play_.in.online_state = state_of(f->status, !online_.list.empty());
    // (1.5, 6/12) a failure always in cue.log, where it happened and the codes; the rest with --log
    if (f->status != sub_online::Status::Ok)
      log("subtitles online: search failed, " + (f->failure.empty() ? std::string(online_flow::status_name(f->status)) : f->failure) +
          since_text(online_.asked_at));
    else
      trace("subtitles online: " + std::to_string(online_.list.size()) + " found" + since_text(online_.asked_at));
    const bool best = online_.apply_best && !online_.list.empty();
    online_.apply_best = false;
    online_view();
    if (best) {
      online_.auto_pick = true;
      online_pick(0);
    }
    return;
  }
  std::unique_ptr<sub_online::Got> g((sub_online::Got*)p);
  if (!g || g->gen != online_.gen || online_.film != path_) return;
  online_.fetching = false;
  const bool by_cue = online_.auto_pick;
  online_.auto_pick = false;
  if (g->status == sub_online::Status::Ok && !g->path.empty() && g->index < online_.list.size()) {
    online_.got[online_.list[g->index].file_id] = g->path;
    online_.by_cue = by_cue;
    online_.remaining = g->remaining;
    trace("subtitles online: version " + std::to_string(g->index + 1) + " written (" + std::to_string(g->remaining) + " left today)" + since_text(online_.fetch_at));
    if (by_cue) sub_auto_at_ = now();  // (Cue's choice, not the person's: as auto_subs)
    online_put(g->path);
  } else {
    online_.chosen = -1;
    log("subtitles online: version " + std::to_string(g->index + 1) + " not fetched, " +
        (g->failure.empty() ? std::string(online_flow::status_name(g->status)) : g->failure) + since_text(online_.fetch_at));
    // (1.5) the person's session no longer taken (401): forgotten, and they are asked to sign in again
    if (g->account_refused) {
      trace("subtitles online: the account's session was refused; signed out");
      sub_account_win::forget();
      sub_account::wipe(account_.session.token);
      account_.session = {};
      account_.pending = (int)g->index;
      account_view();
      play_.limit_notice(true, now());
      online_view();
      return;
    }
    // (1.5, B2) Cue's second try not fetched: the first version stays on, nothing said (the person
    // did not ask for it); the day's limit is still known for the online page
    if (by_cue && (int)g->index == online_.second && online_.first >= 0) {
      if (g->status == sub_online::Status::Limit && !account_.session.valid()) { account_.limit = true; account_view(); }
      online_.chosen = online_.first;
      online_.back = true;
      online_view();
      return;
    }
    // the day's downloads without an account used: the notice offers the person's own (the service's
    // terms, 1/12); with an account, it is that account's limit and only said
    if (g->status == sub_online::Status::Limit && !account_.session.valid()) {
      account_.limit = true;
      account_.pending = (int)g->index;
      account_view();
      play_.limit_notice(false, now());
      online_view();
      return;
    }
    // said where the person can see it: the notice (the menu's list stays as it was)
    if (g->status == sub_online::Status::Limit) play_.toast(tr(str::online_limit), "globe", now());
    else if (g->status == sub_online::Status::Offline) play_.toast(tr(str::online_offline), "globe", now());
    else if (g->status == sub_online::Status::Busy) play_.toast(tr(str::online_busy), "globe", now());
    else if (!by_cue) play_.toast(tr(str::online_none), "globe", now());
  }
  online_view();
}

void App::online_view() {
  auto& in = play_.in;
  in.online_available = online_can();
  in.online_auto = store_.online_auto;
  in.online.clear();
  const auto shown = sub_fetch::shown(online_.list);
  // the one on: the version being fetched, or the one whose file is the subtitle playing
  std::string playing;
  for (const Track& t : in.subs)
    if (t.selected && t.external) playing = normalize_path(t.external_file);
  for (size_t i = 0; i < shown.size(); ++i) {
    PlayInput::OnlineVersion v;
    v.label = shown[i].label;
    v.number = shown[i].number;
    v.tag = (int)shown[i].tag;
    v.hearing = shown[i].hearing;
    if (online_.fetching) v.chosen = (int)i == online_.chosen;
    else if (auto it = online_.got.find(online_.list[i].file_id); it != online_.got.end()) {
      // (the file itself, or the sync's corrected copy standing for it)
      const std::string f = narrow(it->second);
      v.chosen = !playing.empty() && (normalize_path(f) == playing || synced_copy(store_, path_, f) == playing);
    }
    in.online.push_back(std::move(v));
  }
  play_.changed(now());
  ensure_anim();
}

// ── (1.5) the person's own OpenSubtitles account (sub_account.h, docs/SECURITY.md "1.5") ──

void App::account_load() {
  if (account_.loaded || !sub_online::available()) return;
  account_.loaded = true;
  if (auto s = sub_account_win::load()) account_.session = std::move(*s);
  account_view();
}

void App::account_view() {
  auto& in = play_.in;
  in.account_name = account_.session.valid() ? (account_.session.user.empty() ? std::string("OpenSubtitles") : account_.session.user) : std::string();
  in.online_limit = account_.limit && !account_.session.valid();
  using AS = PlayInput::AccountState;
  const int64_t wait = account_.gate.wait_ms((int64_t)GetTickCount64());
  if (account_.working) in.account_state = AS::Working;
  else if (wait > 0) {
    in.account_state = AS::Wait;
    in.account_wait_s = (int)((wait + 999) / 1000);
  } else if (in.account_state == AS::Wait || in.account_state == AS::Working) in.account_state = AS::Idle;
  play_.changed(now());
  ensure_anim();
}

void App::account_login() {
  std::string name, password;
  play_.take_login(name, password);  // (the page's copy is empty from here on)
  if (name.empty() || password.empty() || account_.working || !sub_online::available()) {
    sub_account::wipe(password);
    account_view();
    return;
  }
  // after refusals in a row, the next try waits (sub_account::Gate): nothing is sent meanwhile
  if (!account_.gate.may_try((int64_t)GetTickCount64())) {
    sub_account::wipe(password);
    account_view();
    SetTimer(hwnd_, T_ACCOUNT, 1000, nullptr);
    return;
  }
  account_.working = true;
  ++account_.gen;
  account_.tried_email = name.find('@') != std::string::npos;
  account_.asked_at = now();
  account_view();
  sub_online::login_async(hwnd_, WM_APP_ONLINE, account_.gen, name, password);  // (takes the password; ours is empty)
  sub_account::wipe(password);
}

void App::account_answer(LPARAM p) {
  std::unique_ptr<sub_online::LoggedIn> l((sub_online::LoggedIn*)p);
  if (!l) return;
  if (l->gen != account_.gen) { sub_account::wipe(l->session.token); return; }  // (an older try)
  using L = sub_account::Login;
  // (only what happened and the service's code, never a name, a password or a token; always in
  // cue.log since 5/12: "o login não tá funcionando" could not be read without --log)
  log("subtitles online: account login " +
      std::string(l->result == L::Ok ? "ok" : l->result == L::Refused ? (account_.tried_email ? "refused (an e-mail as the name)" : "refused")
                  : l->result == L::Busy ? "busy" : l->result == L::Offline ? "no answer" : "failed") +
      (l->http ? " (http " + std::to_string(l->http) + ")" : l->error ? " (network " + std::to_string(l->error) + ")" : std::string()) +
      since_text(account_.asked_at));
  // (Biel, 5/12: "a animação do entrando está bugada") a quick answer waits until "entrando…" has
  // been on the page kShown seconds; then it is told as before
  const double shown = now() - account_.asked_at;
  if (account_.asked_at >= 0 && shown < Account::kShown && !account_.held) {
    account_.held = std::move(l);
    SetTimer(hwnd_, T_ACCOUNT_SHOW, (UINT)std::lround((Account::kShown - shown) * 1000) + 1, nullptr);
    return;
  }
  account_told(std::move(l));
}

void App::account_told(std::unique_ptr<sub_online::LoggedIn> l) {
  account_.working = false;
  account_.gate.note(l->result, (int64_t)GetTickCount64());
  using AS = PlayInput::AccountState;
  using L = sub_account::Login;
  if (l->result == L::Ok && l->session.valid()) {
    account_.session = std::move(l->session);
    sub_account_win::save(account_.session);
    account_.limit = false;
    play_.in.account_state = AS::Idle;
    account_view();
    // (Biel, 5/12) said: who is signed in, as the page goes back to the versions
    play_.toast(i18n::format(str::account_welcome, {{"name", play_.in.account_name}}), "user", now());
    // back to the versions, and the one the limit stopped fetched with the account
    if (play_.panel_open() && play_.panel_is_account()) play_.back_to_online(now());
    const int pending = account_.pending;
    account_.pending = -1;
    if (pending >= 0 && online_.film == path_ && (size_t)pending < online_.list.size()) online_pick((size_t)pending);
    return;
  }
  sub_account::wipe(l->session.token);
  // (refused with an e-mail as the name: OpenSubtitles' login takes only the username, so the page
  // says that, instead of "nome ou senha não conferem")
  play_.in.account_state = l->result == L::Refused ? (account_.tried_email ? AS::Email : AS::Refused)
                           : l->result == L::Busy  ? AS::Busy
                                                   : AS::Offline;
  account_view();  // (Wait, when the refusals in a row ask for it)
  if (play_.in.account_state == AS::Wait) SetTimer(hwnd_, T_ACCOUNT, 1000, nullptr);
}

void App::account_tick() {
  account_view();
  if (play_.in.account_state != PlayInput::AccountState::Wait) {
    KillTimer(hwnd_, T_ACCOUNT);
    play_.in.account_state = PlayInput::AccountState::Idle;
    play_.changed(now());
    ensure_anim();
  }
}

void App::account_logout() {
  // forgotten here first; the service is told after, and nothing waits for it
  sub_account_win::forget();
  sub_online::logout_async(account_.session);
  sub_account::wipe(account_.session.token);
  account_.session = {};
  account_view();
  trace("subtitles online: account signed out");
}

// (Biel, 5/12: "mostrar que a maiúscula tá ligada") Caps Lock as Windows has it now, read at every
// key, a click and the window coming forward; only the account page shows it
void App::caps_refresh() {
  const bool on = (GetKeyState(VK_CAPITAL) & 1) != 0;
  if (on == play_.in.caps_lock) return;
  play_.set_caps_lock(on, now());  // (the page's rows rebuilt now: "caps lock ligado" shows at the key, 5/12)
  ensure_anim();
}

void App::account_paste() {
  std::string text = sub_account_win::clipboard_line(hwnd_);
  play_.type_text(text, now());
  sub_account::wipe(text);
  ensure_anim();
}
