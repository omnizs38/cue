// The subtitle's sync in the player (Cue 1.4.2, "sincronia"; study ESTUDO-SINCRONIA.md, look B):
//  * the CC panel's switch "sincronia automática" (per film's subtitle; on by default); off, the
//    delay's row by hand (z/x, as always). On: a subtitle file that comes in
//    (beside the film, dragged or chosen) for a film whose track has no delay of its own is heard
//    against the film on its own, once; turning the word to auto, or the `a` key, does it now
//  * while it listens the line says so ("ouvindo o filme…", a thin line running out); Esc on the
//    line stops it; closing the menu does not
//  * sure: the delay (and the frame rates' speed) is set and the notice says so, with "desfazer"
//    (undone, the track is the person's: "manual"); asked with `a` and already right: "a legenda
//    já está certa";
//    not sure: nothing changes, the line says "sem certeza" and offers "acertar pela próxima fala"
//    (the engine's sub-step); with the `a` key the notice also says "não deu para ter certeza"
//  * the first answer comes from kParts stretches of the film (a few seconds); the whole film is
//    heard only afterwards, in the background, where it may (sub_sync_plan.h: allowance), also
//    when the stretches found it right: with the whole film heard, each line is put on its voice
//    (the fine pass, sub_fine.h), and a copy with the lines moved takes the track's place
//  * z/x (or the phone, or the next line) after the automatic is the person's: that track is
//    manual from then on and the automatic leaves it alone
//  * each track keeps its own timing in state.json (RecentItem::syncs); a track without one has the
//    file's delay from before 1.4.2, as it opened then
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>

#include "../core/i18n.h"
#include "../core/sub_sync_cache.h"
#include "../core/version.h"
#include "../core/util.h"
#include "app.h"

namespace {
constexpr double kSyncDelay = 1.5;   // s after a subtitle came in before it is heard (the film opens first)
constexpr double kSyncDrops = 4;     // frames the film may lose while the automatic listens (sync_watch_drops)
constexpr double kSyncMoved = 0.15;  // the whole film disagreeing with the stretches by more: set again
bool same(double a, double b) { return std::fabs(a - b) < 0.0005; }
}  // namespace

const Track* App::sync_sub() const {
  const int64_t sid = play_.in.sid;
  if (sid <= 0) return nullptr;
  for (const Track& t : play_.in.subs) if (t.id == sid) return &t;
  return nullptr;
}

std::string App::sync_key(int64_t sid) const {
  for (const Track& t : play_.in.subs) {
    if (t.id != sid) continue;
    if (t.external) return t.external_file.empty() ? std::string() : "file:" + normalize_path(t.external_file);
    return "id:" + std::to_string(t.id) + ":" + t.lang;
  }
  return {};
}

TrackSync* App::sync_entry(const std::string& track, bool create) {
  if (track.empty() || !loaded_) return nullptr;
  RecentItem* r = store_.find(path_);
  if (!r) return nullptr;
  if (TrackSync* e = r->sync_for(track)) return e;
  if (!create) return nullptr;
  TrackSync e;
  e.track = track;
  e.delay = r->sub_delay;
  r->syncs.insert(r->syncs.begin(), e);
  if (r->syncs.size() > kTrackSyncs) r->syncs.resize(kTrackSyncs);
  return &r->syncs.front();
}

// A corrected copy of the sync (cuts, or the lines put on their voices: Cue's folder, never beside
// the film) is the same subtitle, re-timed: in the menu it takes its track's name and place, and the
// track it stands for is not listed twice; it does not count as a subtitle that came in (no "CC ✓").
// Nothing new on the screen (1.4.2 section 21: the fine pass is part of the automatic sync)
void App::sync_dress_copies(std::vector<Track>& subs, int& external) {
  if (!loaded_) return;
  const RecentItem* r = store_.find(path_);
  if (!r) return;
  const std::string folder = normalize_path(narrow(data_dir_.wstring()));
  for (size_t i = 0; i < subs.size(); ++i) {
    Track& c = subs[i];
    if (!c.external || c.external_file.empty()) continue;
    const std::string file = normalize_path(c.external_file);
    const std::string name = narrow(std::filesystem::path(widen(c.external_file)).filename().wstring());
    if (name.rfind("sub-sync-copy-", 0) != 0 || file.rfind(folder, 0) != 0) continue;
    --external;
    // the track it stands for: the one whose timing keeps this copy
    std::string key;
    for (const TrackSync& e : r->syncs) if (!e.copy.empty() && normalize_path(e.copy) == file) key = e.track;
    for (size_t k = 0; k < subs.size() && !key.empty(); ++k) {
      const Track& o = subs[k];
      if (k == i) continue;
      const std::string ok = o.external ? (o.external_file.empty() ? std::string() : "file:" + normalize_path(o.external_file))
                                        : "id:" + std::to_string(o.id) + ":" + o.lang;
      if (ok != key) continue;
      c.lang = o.lang;
      c.title = o.title;
      c.name = o.name;
      c.forced = o.forced;
      c.is_default = o.is_default;
      c.hearing_impaired = o.hearing_impaired;
      c.lang_seen = o.lang_seen;      // (1.5, 9/12: its language as Cue read it, and the track it stands
      c.lang_doubt = o.lang_doubt;    // for: a choice made on the copy is kept as one of the original)
      c.stands_for = key;
      Track moved = c;
      subs.erase(subs.begin() + (long)i);
      const size_t at = k < i ? k : k - 1;
      subs[at] = moved;  // (in the original's place, which goes; still loaded, it comes back with an undo)
      i = std::min(i, at);
      break;
    }
  }
}

// What the line says for the track on now: "manual" when the person keeps it (the option, or a
// delay of their own), else "auto" (and listening, set just now or not sure)
void App::sync_view() {
  auto& in = play_.in;
  // (1.4.2, 26/11: on a PC too weak for it, device_tier.h, the switch starts off; turned on, it works)
  int mode = store_.sub_sync_auto && device_.sub_sync() ? 1 : 0;
  if (const RecentItem* r = store_.find(path_); r && !sync_track_.empty()) {
    const TrackSync* e = nullptr;
    for (const TrackSync& t : r->syncs) if (t.track == sync_track_) e = &t;
    if (e) mode = e->how == SyncHow::Manual ? 0 : 1;  // (this subtitle's own: the switch is per film)
    else if (std::fabs(r->sub_delay) > 0.001) mode = 0;
  }
  const int phase = sync_running_ && !sync_run_.whole && sync_run_.track == sync_track_ ? 1 : mode == 1 ? sync_phase_ : 0;
  if (mode == in.sub_sync_mode && phase == in.sub_sync_phase) return;
  if (phase == 1 && in.sub_sync_phase != 1) in.sub_sync_since = now();
  in.sub_sync_mode = mode;
  in.sub_sync_phase = phase;
  play_.changed(now());
  ensure_anim();
}

// The delay and speed set by Cue itself (a track's own, the automatic's, an undo): its echo from
// the engine is not the person's choice
void App::sync_set(double delay, double speed) {
  if (!same(delay, play_.in.sub_delay)) {
    sync_expect_ = delay;
    play_.in.sub_delay = delay;
    mpv_.set_double_async("sub-delay", delay);
  }
  if (!same(speed, sync_speed_)) {
    sync_speed_ = speed;
    mpv_.set_double_async("sub-speed", speed);
  }
}

// Another track (or another film, or none): its own timing, then the automatic if it is due
void App::sync_track_changed() {
  const std::string key = loaded_ && mode_ == Mode::Play && !audio_only_ ? sync_key(play_.in.sid) : std::string();
  const bool text_now = play_.in.kind == SubKind::Text || play_.in.kind == SubKind::Ass;
  if (key == sync_track_) {
    // (1.4.2, 25/11) the track's kind comes from the engine a moment after the track: a film opened
    // while another one played (a double click in Explorer, the next episode) had its track first,
    // its kind not known yet, and the automatic never looked at it. Now it looks once it is text.
    if (!key.empty() && text_now && !sync_text_) { sync_text_ = true; sync_schedule(); }
    return;
  }
  sync_track_ = key;
  sync_text_ = text_now;
  sync_phase_ = 0;
  KillTimer(hwnd_, T_SUB_SYNC);
  // heard for another track: of no use now (asked or not)
  if (sync_running_ && (sync_run_.track != key || sync_run_.path != path_)) sync_cancel();
  if (key.empty()) { sync_view(); return; }
  RecentItem* r = store_.find(path_);
  TrackSync* e = r ? r->sync_for(key) : nullptr;
  const std::string print = sync_print(key);
  // the same film moved or renamed (or the same subtitle file beside it): what was found for it
  // before comes along, nothing is heard again
  // (1.4.2: also from the timings kept without a name, after "apagar histórico")
  if (!e && r && !print.empty())
    if (const TrackSync* qe = store_.sync_like(print, key, r)) {
      TrackSync c = *qe;
      c.track = key;
      c.used = 0;
      r->syncs.insert(r->syncs.begin(), c);
      if (r->syncs.size() > kTrackSyncs) r->syncs.resize(kTrackSyncs);
      e = &r->syncs.front();
      trace("sub sync: the same subtitle as before (another film's, or kept), kept");
    }
  // (1.5, 8/12) a copy named the old way (a session's number) may hold another film's lines by now:
  // not used; this film is heard again and gets a copy of its own (subsync::copy_trusted)
  if (e && !e->copy.empty() && !subsync::copy_trusted(e->copy)) {
    trace("sub sync: a corrected copy under an old name, not used (heard again)");
    e->copy.clear();
    e->algo = -1;
  }
  // a corrected copy (cuts, the fine pass) takes the track's place, when it is still there
  if (e && !e->copy.empty() && e->how == SyncHow::Auto) {
    std::error_code ec;
    if (std::filesystem::exists(std::filesystem::path(widen(e->copy)), ec)) {
      bool loaded = false;
      for (const Track& t : play_.in.subs) if (t.external && normalize_path(t.external_file) == normalize_path(e->copy)) loaded = true;
      if (!loaded) { mpv_.cmd({"sub-add", e->copy, "select"}); sync_view(); return; }
    } else {
      e->copy.clear();  // (gone, by the rotation or by hand: the track with its delay, looked at again)
      e->algo = -1;
    }
  }
  // what was looked at changed (another subtitle under the same name, another film, a better
  // analysis): what was found for it goes, the automatic looks again
  if (e && subsync::stale(*e, print)) {
    trace("sub sync: the subtitle (or the analysis) changed since it was looked at");
    for (size_t i = 0; i < r->syncs.size(); ++i)
      if (&r->syncs[i] == e) { r->syncs.erase(r->syncs.begin() + (long)i); break; }
    e = nullptr;
  }
  sync_set(e ? e->delay : r ? r->sub_delay : 0.0, e ? e->speed : 1.0);
  sync_view();
  sync_schedule();
}

// On its own: a subtitle as text (a file beside the film, or one of the film's own: 24/11, Biel
// has met films whose own text track was late), for a film whose track has no delay of its own
void App::sync_schedule() {
  const Track* t = sync_sub();
  const bool text = play_.in.kind == SubKind::Text || play_.in.kind == SubKind::Ass;
  if (store_.sub_sync_auto && device_.sub_sync() && t && (t->external || t->src_id >= 0) && text && !sync_running_ && sync_due(sync_track_) &&
      !sync_tried_.count(path_ + "\n" + sync_track_))
    SetTimer(hwnd_, T_SUB_SYNC, (UINT)(kSyncDelay * 1000), nullptr);
}

// What a track is now: a subtitle file's own words (read when it is on this PC's disk or a drive
// of its own, small: a few milliseconds), or for one of the film's tracks the film's size. "" when
// it cannot be told cheaply (the network): then the name alone stands, as before.
std::string App::sync_print(const std::string& track) const {
  if (track.empty() || !loaded_) return {};
  std::error_code ec;
  if (track.rfind("id:", 0) == 0) {
    if (film_place(path_) == subsync::Place::Network) return {};
    const auto n = std::filesystem::file_size(std::filesystem::path(widen(path_)), ec);
    return ec ? std::string() : subsync::film_print(n);
  }
  for (const Track& t : play_.in.subs) {
    if (!t.external || t.external_file.empty() || "file:" + normalize_path(t.external_file) != track) continue;
    const subsync::Place place = film_place(t.external_file);
    if (place == subsync::Place::Network || place == subsync::Place::CloudOnly) return {};
    const std::filesystem::path p(widen(t.external_file));
    const auto n = std::filesystem::file_size(p, ec);
    if (ec || n > (4u << 20)) return {};
    std::ifstream f(p, std::ios::binary);
    std::string bytes((size_t)n, '\0');
    if (!f.read(bytes.data(), (std::streamsize)n)) return {};
    return subsync::text_print(bytes);
  }
  return {};
}

// Whether the automatic may look at a track on its own: never looked at (and no delay by hand from
// before 1.4.2), or its helper broke and the next try is due (sub_sync_cache.h); not while it rests
// (this run of Cue only: the next one has the automatic back)
bool App::sync_due(const std::string& track) {
  if (track.empty()) return false;
  if (store_.sub_sync_resting) return false;
  RecentItem* r = store_.find(path_);
  if (!r) return false;
  const TrackSync* e = r->sync_for(track);
  if (!e) return std::fabs(r->sub_delay) <= 0.001;
  if (e->how == SyncHow::Manual || e->fails <= 0) return false;
  return subsync::retry_due(*e, (int64_t)std::time(nullptr), CUE_VERSION);
}

// The corrected copies' rotation, once at start: a film watched to its end, or not opened for two
// weeks, gives its copies back (it is looked at again if it opens); the folder stays small
void App::sync_tidy() {
  // (and the timings kept without a name, after "apagar histórico")
  auto copies = [&] {
    size_t n = 0;
    for (const RecentItem& r : store_.recents) for (const TrackSync& e : r.syncs) n += !e.copy.empty();
    for (const TrackSync& e : store_.syncs_kept) n += !e.copy.empty();
    return n;
  };
  const size_t before = copies();
  std::vector<std::string> keep = subsync::keep_copies(store_, (int64_t)std::time(nullptr));
  const size_t after = copies();
  if (after != before) save_state();
  sub_syncer_.tidy(std::move(keep));
}

// The subtitle menu opened with the automatic on: a text track (one of the film's own too) that was
// never checked, nor heard this session, nor given a delay by hand, is checked now, while the menu
// shows the switch at work (24/11: an automatic that is never seen working looks broken)
void App::sync_look() {
  if (sync_running_ || sync_track_.empty() || play_.in.sub_sync_mode != 1) return;
  const Track* t = sync_sub();
  const bool text = play_.in.kind == SubKind::Text || play_.in.kind == SubKind::Ass;
  if (!t || !text || sync_tried_.count(path_ + "\n" + sync_track_)) return;
  if (!sync_due(sync_track_)) return;
  sync_start(false, false, false);
}

void App::sync_start(bool asked, bool whole, bool by_key) {
  KillTimer(hwnd_, T_SUB_SYNC);
  const Track* t = sync_sub();
  const bool text = play_.in.kind == SubKind::Text || play_.in.kind == SubKind::Ass;
  if (!loaded_ || audio_only_ || !t || sync_track_.empty()) return;
  if (!text) {  // pictures (PGS): no lines to line up
    if (by_key) play_.toast(tr(str::toast_sync_unsure), nullptr, now());
    return;
  }
  if (sync_running_) sync_cancel();
  SubSyncer::Job job;
  job.film = path_;
  job.sub = t->external ? t->external_file : t->src_id >= 0 ? "track:#" + std::to_string(t->src_id) : std::string();
  if (job.sub.empty()) { if (by_key) play_.toast(tr(str::toast_sync_unsure), nullptr, now()); return; }
  job.whole = whole;
  job.asked = asked;
  job.film_seconds = play_.in.dur;
  job.id = ++sync_seq_;
  sync_run_ = {job.id, path_, sync_track_, asked, whole, by_key, false, sync_print(sync_track_), now()};
  sync_running_ = true;
  if (!asked) sync_tried_.insert(path_ + "\n" + sync_track_);
  sync_drops0_ = -1;  // (counted from the next poll: sync_watch_drops)
  trace(std::string("sub sync: ") + (whole ? "whole film" : "stretches") + (asked ? ", asked" : ""));
  sub_syncer_.request(job);
  sync_view();
}

// (1.4.2, 26/11, Biel: "não queria dropped frames") While the automatic listens on its own, the
// film's dropped and late frames are watched (the poll, a few times a second): a few more than
// when it started, and it stops and rests until Cue opens again. Asked for (the `a` key, the
// switch turned on) it goes on: the person chose it.
void App::sync_watch_drops() {
  if (!sync_running_ || sync_run_.asked || audio_only_ || !loaded_ || !mpv_ok_) return;
  const double d = lost_frames();  // (observed: App::on_property)
  if (sync_drops0_ < 0) { sync_drops0_ = d; return; }
  if (d - sync_drops0_ < kSyncDrops) return;
  log("sub sync: stopped, the film lost " + std::to_string((int)(d - sync_drops0_)) + " frames while it listened; resting until Cue opens again");
  sync_cancel();
  store_.sub_sync_resting = true;
}

void App::sync_cancel() {
  if (!sync_running_) return;
  sub_syncer_.cancel();
  sync_running_ = false;
  if (!sync_run_.whole) play_.sync_signal_end(now());  // (1.5: the bar's sign, quietly)
  sync_view();
}

// The person's own delay (z/x, the phone, the next line): that track is theirs from now on
void App::sync_delay_changed(double v) {
  if (!std::isnan(sync_expect_) && same(v, sync_expect_)) { sync_expect_ = NAN; return; }
  if (!loaded_ || sync_track_.empty()) return;
  RecentItem* r = store_.find(path_);
  TrackSync* e = r ? r->sync_for(sync_track_) : nullptr;
  if (same(v, e ? e->delay : r ? r->sub_delay : 0.0)) return;  // (nothing new: an echo of a track's own)
  e = sync_entry(sync_track_, true);
  if (!e) return;
  e->delay = v;
  e->how = SyncHow::Manual;
  if (sync_running_ && sync_run_.track == sync_track_) { sync_run_.touched = true; sync_cancel(); }
  sync_phase_ = 0;
  sync_undo_.ok = false;
  save_state();
  sync_view();
}

// The line's word: to auto (this film's subtitle heard now), or to manual (left alone from now on)
// The switch "sincronia automática", for this film's subtitle only (24/11, Biel: off for one film
// must not leave every film after it by hand): on, lined up now; off, the delay as it is, by hand
void App::sync_mode(bool automatic) {
  if (automatic) {
    // the track's own delay stays until the answer; the automatic keeps it from now on
    if (TrackSync* e = sync_entry(sync_track_, true)) { e->delay = play_.in.sub_delay; e->how = SyncHow::Checked; }
    sync_start(true, false, false);
  } else {
    sync_cancel();
    sync_phase_ = 0;
    if (TrackSync* e = sync_entry(sync_track_, true)) { e->delay = play_.in.sub_delay; e->how = SyncHow::Manual; }
  }
  save_state();
  sync_view();
}

void App::sync_undo() {
  if (!sync_undo_.ok || sync_undo_.path != path_) return;
  sync_undo_.ok = false;
  if (sync_running_) sync_cancel();
  RecentItem* r = store_.find(path_);
  if (!r) return;
  // a corrected copy took the track's place: the track again, the copy's track gone
  if (!sync_undo_.copy.empty()) {
    if (sync_undo_.sid > 0) mpv_.set_async("sid", std::to_string(sync_undo_.sid));
    for (const Track& t : play_.in.subs)
      if (t.external && normalize_path(t.external_file) == normalize_path(sync_undo_.copy)) mpv_.cmd({"sub-remove", std::to_string(t.id)});
  }
  TrackSync* e = sync_entry(sync_undo_.track, true);
  if (!e) return;
  if (sync_undo_.had) *e = sync_undo_.before;
  else { e->delay = sync_undo_.before.delay; e->speed = sync_undo_.before.speed; e->copy.clear(); }
  // undone: the person keeps this track from now on, the line says "manual" (Biel, 24/11); the
  // automatic leaves it alone, the word or the `a` key still line it up when asked
  e->how = SyncHow::Manual;
  if (sync_undo_.track == sync_track_) sync_set(e->delay, e->speed);
  sync_phase_ = 0;
  save_state();
  sync_view();
}

// (1.5, 8/12) A notice about the subtitle, in words with the CC sign ("legenda ligada", "legenda
// acertada"), when it can help and not bother: never with a menu open (the menu shows it), never
// two within kSubNoticeGap (a subtitle that comes in and is set right a moment later says the first)
void App::sub_notice(const char* words) {
  const double t = now();
  if (play_.panel_open() || t - sub_notice_at_ < kSubNoticeGap) return;
  sub_notice_at_ = t;
  play_.toast(words, "cc", t);
}

void App::sync_answer(SubSyncer::Answer* a) {
  std::unique_ptr<SubSyncer::Answer> own(a);
  if (!sync_running_ || a->id != sync_run_.id) return;  // (an older one, or cancelled)
  sync_running_ = false;
  const SyncRun run = sync_run_;
  // (1.5, Biel 3/12) the sign on the bar's CC button (2 s or more of listening) ends here: its light
  // just stops (8/12: no "CC ✓"; a subtitle it moved a lot says so below, in words)
  if (!run.whole) play_.sync_signal_end(now());
  if (run.touched || run.path != path_ || run.track != sync_track_ || !loaded_) { sync_view(); return; }
  const subsync::Outcome& o = a->outcome;
  // (always in cue.log, not only with --log: what it heard and how sure it was, to tell later why a
  // film was left alone; no file names)
  // (1.5, Biel 3/12) and how long it listened, from the start to the answer: "in 3.4 s"
  {
    char b[300];
    const double took = std::max(0.0, now() - run.t0);
    if (!a->ran)  // (24/11: and why, so a "nothing happened" can be told apart: the film's place, the battery...)
      std::snprintf(b, sizeof b, "sub sync: did not run%s%s: %s%s, in %.1f s", run.whole ? " (whole film)" : "", run.asked ? ", asked" : "", a->why,
                    a->failed && a->code ? (" (code " + std::to_string(a->code) + ")").c_str() : "", took);
    else
      std::snprintf(b, sizeof b, "sub sync: %s%s, %s, delay %.2f s, speed %.4f, runner-up %.2f, %zu parts, %.0f s heard%s, in %.1f s",
                    subsync::verdict_name(o.verdict), run.whole ? " (whole film)" : "",
                    o.by_track ? "by a track" : "by the sound", o.fit.delay, o.fit.ratio, (double)o.fit.runner_up, o.parts,
                    o.heard_seconds, o.has_cuts() ? ", cuts" : "", took);
    log(b);
  }
  RecentItem* r = store_.find(path_);
  if (!r) { sync_view(); return; }
  // the helper broke (crashed, stalled, too long): this track is tried again later and later, and
  // the safety catch counts the film (sub_sync_cache.h); "not sure" is an answer, not a failure
  if (!a->ran && a->failed) {
    const bool had = r->sync_for(run.track) != nullptr;
    if (TrackSync* e = sync_entry(run.track, true)) {
      if (!had) e->how = SyncHow::Checked;  // (nothing set: the automatic's, not the person's)
      ++e->fails;
      e->failed_at = (int64_t)std::time(nullptr);
      e->fail_ver = CUE_VERSION;
    }
    if (subsync::note_failure(store_.sub_sync_streak, store_.sub_sync_last_fail, subsync::text_print(normalize_path(path_)))) {
      if (!store_.sub_sync_resting)
        log("sub sync: resting until Cue opens again (its analysis broke on " + std::to_string(store_.sub_sync_streak) + " films in a row)");
      store_.sub_sync_resting = true;
    }
    save_state();
  } else if (a->ran && (store_.sub_sync_streak > 0 || store_.sub_sync_resting)) {
    // (1.4.2) it worked (the `a` key while resting, or another film): the PC is fine, so the rest
    // ends here too (it would anyway the next time Cue opens)
    if (store_.sub_sync_resting) log("sub sync: the analysis worked again; no longer resting");
    subsync::note_success(store_.sub_sync_streak, store_.sub_sync_last_fail);
    store_.sub_sync_resting = false;
    save_state();
  }
  // (once the answer is in: what was looked at, and with what, so it is not looked at again)
  struct Settle {
    App* app;
    bool ran;
    std::string track, print;
    ~Settle() {
      if (!ran) return;
      RecentItem* rr = app->store_.find(app->path_);
      TrackSync* e = rr ? rr->sync_for(track) : nullptr;
      if (!e || e->how == SyncHow::Manual) return;
      if (e->print == print && e->algo == subsync::kSyncAlgo && e->fails == 0) return;
      e->print = print;
      e->algo = subsync::kSyncAlgo;
      e->fails = 0;
      e->failed_at = 0;
      e->fail_ver.clear();
      app->save_state();
    }
  } settle{this, a->ran, run.track, run.print};
  auto whole_next = [&] {
    // the whole film, in the background (only where it may: the helper's side says no otherwise)
    if (!run.whole) sync_start(false, true, false);
  };
  // on its own and not allowed here (a film on the network, a weak PC...): nothing to say
  if (!a->ran && !run.asked) { sync_view(); return; }
  if (!a->ran || o.verdict == subsync::Verdict::Unsure || o.verdict == subsync::Verdict::Failed) {
    // (the whole film not heard here, or not sure after the stretches set it: their answer stands)
    if (run.whole && (!a->ran || sync_phase_ == 2)) { sync_view(); return; }
    sync_phase_ = 3;
    if (run.whole) {  // the whole film not sure either: not again by itself for this track
      if (TrackSync* e = sync_entry(run.track, true); e && e->how != SyncHow::Auto) { e->delay = play_.in.sub_delay; e->how = SyncHow::Checked; }
      save_state();
      // (1.5, B2) a version found online and put on by Cue: the next one may fit this film
      if (a->ran && o.verdict == subsync::Verdict::Unsure) online_unsure(run.track);
    } else if (run.by_key) {
      play_.toast(tr(str::toast_sync_unsure), nullptr, now());  // (the `a` key: an answer; the switch and on its own: nothing)
    }
    sync_view();
    if (a->ran) whole_next();
    return;
  }
  // sure: where the subtitle belongs (Right: where it is without any delay)
  const bool right = o.verdict == subsync::Verdict::Right;
  const double delay = right ? 0.0 : o.fit.delay;
  const double speed = right ? 1.0 : o.fit.ratio;
  // (a corrected copy: cuts, or the fine pass, which may have moved lines of a subtitle already right)
  const std::string copy = narrow(a->copy);
  const bool moved = !same(speed, sync_speed_) || std::fabs(delay - play_.in.sub_delay) > (run.whole ? kSyncMoved : 0.0005) || !copy.empty();
  TrackSync* e = sync_entry(run.track, false);
  if (!moved) {
    // already right (or the whole film agrees with the stretches): nothing changes, nothing shows
    if (!e) e = sync_entry(run.track, true);
    if (e && e->how != SyncHow::Auto) { e->delay = play_.in.sub_delay; e->how = SyncHow::Checked; }
    if (sync_phase_ != 2) sync_phase_ = 0;
    if (run.by_key) play_.toast(tr(str::toast_sub_right), "check", now(), true);  // (the `a` key: "a legenda já está certa")
    save_state();
    sync_view();
    // right as a whole: the whole film still follows in the background, where it may, for the fine
    // pass (a subtitle can be right on average with every line a little off: 1.4.2 section 21)
    whole_next();
    return;
  }
  // set: what it was kept for undo (the first automatic answer's "before", while it stands)
  if (!(sync_undo_.ok && sync_undo_.path == path_ && sync_undo_.track == run.track)) {
    sync_undo_ = {};
    sync_undo_.ok = true;
    sync_undo_.path = path_;
    sync_undo_.track = run.track;
    sync_undo_.had = e != nullptr;
    if (e) sync_undo_.before = *e;
    else { sync_undo_.before.track = run.track; sync_undo_.before.delay = play_.in.sub_delay; sync_undo_.before.speed = sync_speed_; }
    sync_undo_.sid = play_.in.sid;
  }
  if (!e) e = sync_entry(run.track, true);
  if (!e) return;
  // (1.5, 8/12) how far the lines move, at most, over the film: a delay, and a speed across it
  const double shift = std::max(std::fabs(delay - play_.in.sub_delay), std::fabs(speed - sync_speed_) * std::max(0.0, play_.in.dur) / 2);
  e->delay = delay;
  e->speed = speed;
  e->how = SyncHow::Auto;
  sync_phase_ = 2;
  if (!copy.empty()) {
    // cuts: a corrected copy (in Cue's folder, never beside the film) takes the track's place,
    // already timed; its own entry says so
    e->copy = copy;
    sync_undo_.copy = copy;
    const std::string ck = "file:" + normalize_path(copy);
    if (TrackSync* c = sync_entry(ck, true)) { c->delay = 0; c->speed = 1; c->how = SyncHow::Auto; c->copy.clear(); }
    mpv_.cmd({"sub-add", copy, "select"});
    sync_set(0, 1);
  } else {
    sync_set(delay, speed);
  }
  save_state();
  // the notice (with "desfazer") only for the `a` key, pressed with nothing else on the screen to
  // answer it: on its own, or from the menu's switch (seen at work there), the subtitle is simply
  // right (Biel, 24/11: "não precisa de um alerta 'legenda ajustada'")
  if (run.by_key) play_.toast_action(i18n::format(str::toast_sub_synced, {{"delay", fmt_delay(delay)}}), tr(str::toast_undo), now());
  // (1.5, 8/12, Biel: "gosto dos avisos de legenda, mas não quero que fique enchendo o saco") on its
  // own, only a subtitle that was clearly off (a second or more: the person may have seen it wrong,
  // and sees the lines jump) says it was set right, once a film; a small correction, or "already
  // right", is silent (24/11: "não precisa de um alerta 'legenda ajustada'")
  else if (shift >= kSubFixedSaid && sub_fixed_film_ != path_) {
    sub_fixed_film_ = path_;
    sub_notice(tr(str::toast_sub_fixed));
  }
  sync_view();
  ensure_anim();
  if (copy.empty()) whole_next();
}
