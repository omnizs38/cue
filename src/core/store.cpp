#include "subtitle_geometry.h"
#include <chrono>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#endif
#include "store.h"
#include "remote_proto.h"
#include "file_io.h"
#include "secret_store.h"
#include "audio_mode.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

#include "json.h"
#include "i18n.h"

// (1.4.1) the former default subtitle style moves with the new one (36, letter spacing +1): 44 from
// 1.4 and before, 52 from 1.4.1's test builds (schema 6); a letter spacing other than 0 was chosen and
// stays, and so does any other size, and from schema 7 on every value is a choice
static void migrate_style(SubStyle& st, int schema) {
  const bool former = (schema < 6 && st.size == 44) || (schema == 6 && st.size == 52);
  if (!former) return;
  st.size = SubStyle{}.size;
  if (st.tracking == 0) st.tracking = SubStyle{}.tracking;
}

int SettingsStore::unseal_remote() {
  if (remote_unsealed) return 0;
  int dropped = 0;
  std::vector<std::string> tokens, sealed;
  remote_seal_cache.clear();
  for (const auto& b : remote_sealed) {
    std::string plain;
    if (secret::unseal(b, plain) && remote::valid_token(plain) &&
        std::find(tokens.begin(), tokens.end(), plain) == tokens.end()) {
      remote_seal_cache[plain] = b;
      tokens.push_back(std::move(plain));
      sealed.push_back(b);
    } else ++dropped;
  }
  remote_tokens = std::move(tokens);
  remote_sealed = std::move(sealed);
  remote_unsealed = true;
  return dropped;
}

void SettingsStore::seal_remote() {
  if (!remote_unsealed) return;
  // a credential that is still here keeps the sealed form it had (no new write for nothing)
  std::vector<std::string> sealed;
  std::map<std::string, std::string> cache;
  for (const auto& t : remote_tokens) {
    if (!remote::valid_token(t) || cache.count(t)) continue;  // a malformed one is never kept
    auto it = remote_seal_cache.find(t);
    std::string b = it != remote_seal_cache.end() ? it->second : secret::seal(t);
    if (b.empty()) continue;
    cache[t] = b;
    sealed.push_back(std::move(b));
  }
  remote_sealed = std::move(sealed);
  remote_seal_cache = std::move(cache);
  remote_needs_seal = false;
}

std::string normalize_path(const std::string& p) {
  std::string o = p;
#ifdef _WIN32
  for (auto& c : o) {
    if (c == '/') c = '\\';
    else c = (char)((c >= 'A' && c <= 'Z') ? c + 32 : c);
  }
#endif
  return o;
}

static SubStyle style_from(const JVal& j, const SubStyle& def) {
  SubStyle s = def;
  if (j.t != JVal::Obj) return s;
  s.font = std::clamp(j["font"].integer(def.font), 0, 2);
  s.size = std::clamp(j["size"].integer(def.size), 24, 80);
  s.text_op = std::clamp(j["text"].integer(def.text_op), 10, 100);
  s.bg_op = std::clamp(j["bg"].integer(def.bg_op), 0, 100);
  s.pos = std::clamp(j["pos"].num(def.pos), kSubPosMin, kSubPosPictureMax);
  s.ass_mode = std::clamp(j["ass"].integer(def.ass_mode), 0, 1);
  s.outline = std::clamp(j["outline"].integer(def.outline), 0, 6);
  s.line_gap = std::clamp(j["lgap"].integer(def.line_gap), kLineGapMin, kLineGapMax);
  s.tracking = std::clamp(j["track"].integer(def.tracking), -3, 10);
  return s;
}

static std::string style_json(const SubStyle& s) {
  char b[220];
  std::snprintf(b, sizeof b, "{\"font\":%d,\"size\":%d,\"text\":%d,\"bg\":%d,\"pos\":%.1f,\"ass\":%d,\"outline\":%d,\"lgap\":%d,\"track\":%d}",
                s.font, s.size, s.text_op, s.bg_op, s.pos, s.ass_mode, s.outline, s.line_gap, s.tracking);
  return b;
}

// one subtitle track's timing (RecentItem::syncs, SettingsStore::syncs_kept); false when unusable
static bool read_sync(const JVal& e, TrackSync& ts) {
  ts.track = e["t"].str();
  if (ts.track.empty() || ts.track.size() > 2048) return false;
  ts.delay = std::clamp(e["d"].num(0), -600.0, 600.0);
  ts.speed = std::clamp(e["s"].num(1), 0.5, 2.0);
  ts.how = (SyncHow)std::clamp(e["m"].integer(0), 0, 2);
  ts.copy = e["c"].str();
  if (ts.copy.size() > 2048) ts.copy.clear();
  ts.print = e["p"].str();
  if (ts.print.size() > 64) ts.print.clear();
  ts.algo = std::clamp(e["a"].integer(0), -1, 1000);
  ts.fails = std::clamp(e["f"].integer(0), 0, 1000);
  ts.failed_at = std::max<int64_t>(0, e["fa"].integer<int64_t>(0));
  ts.fail_ver = e["fv"].str();
  if (ts.fail_ver.size() > 32) ts.fail_ver.clear();
  ts.used = std::max<int64_t>(0, e["u"].integer<int64_t>(0));
  return true;
}

static std::string sync_json(const TrackSync& ts) {
  char b[160];
  const double d = std::isfinite(ts.delay) ? std::clamp(ts.delay, -600.0, 600.0) : 0.0;
  const double sp = std::isfinite(ts.speed) ? std::clamp(ts.speed, 0.5, 2.0) : 1.0;
  std::snprintf(b, sizeof b, "{\"d\": %.3f, \"s\": %.6f, \"m\": %d, \"t\": ", d, sp, (int)ts.how);
  std::string o = std::string(b) + json_quote(ts.track);
  if (!ts.copy.empty()) o += ", \"c\": " + json_quote(ts.copy);
  if (!ts.print.empty()) o += ", \"p\": " + json_quote(ts.print);
  if (ts.algo != 0) o += ", \"a\": " + std::to_string(ts.algo);
  if (ts.fails > 0) {
    o += ", \"f\": " + std::to_string(ts.fails) + ", \"fa\": " + std::to_string((long long)ts.failed_at);
    o += ", \"fv\": " + json_quote(ts.fail_ver);
  }
  if (ts.used > 0) o += ", \"u\": " + std::to_string((long long)ts.used);
  return o + "}";
}

// a file's timings into the ones kept without its name (see SettingsStore::syncs_kept)
static void fold_into(std::vector<TrackSync>& kept, const RecentItem& r, int64_t now) {
  for (auto it = r.syncs.rbegin(); it != r.syncs.rend(); ++it) {
    if (it->print.empty()) continue;  // (nothing to know it by again without the file's name)
    TrackSync k = *it;
    if (k.track.rfind("file:", 0) == 0) k.track = "file:";
    else if (k.track.rfind("id:", 0) != 0) continue;
    k.used = now;
    kept.erase(std::remove_if(kept.begin(), kept.end(), [&](const TrackSync& e) { return e.track == k.track && e.print == k.print; }), kept.end());
    kept.insert(kept.begin(), std::move(k));
  }
  if (kept.size() > SettingsStore::kKeptSyncs) kept.resize(SettingsStore::kKeptSyncs);
}

static void read_media(const JVal& r, RecentItem& it, const SubStyle& def) {
  it.path = r["path"].str();
  it.pos = std::clamp(r["pos"].num(0), 0.0, 1e9);
  it.dur = std::clamp(r["dur"].num(0), 0.0, 1e9);
  it.last = r["last"].integer<int64_t>(0);
  if (r["style"].t == JVal::Obj) { it.has_style = true; it.style = style_from(r["style"], def); }
  it.sid = r["sid"].integer<int64_t>(-1);
  it.aid = r["aid"].integer<int64_t>(-1);
  it.sid_lang = r["slang"].str();
  it.aid_lang = r["alang"].str();
  it.sid_file = r["sfile"].str();
  if (r["heard"].t == JVal::Obj)
    for (const auto& [k, v] : r["heard"].o) {
      if (it.heard.size() >= 32) break;
      if (v.t == JVal::Str && !k.empty() && v.str().size() <= 16) it.heard.emplace_back(k, v.str());
    }
  it.sub_visible = r["subvis"].boolean(true);
  it.sub_delay = std::clamp(r["delay"].num(0), -600.0, 600.0);
  it.ended = r["ended"].boolean(false);
  // (1.4.2) each subtitle track's own timing
  if (r["syncs"].t == JVal::Arr)
    for (const JVal& e : r["syncs"].a) {
      if (it.syncs.size() >= kTrackSyncs || e.t != JVal::Obj) break;
      TrackSync ts;
      if (!read_sync(e, ts) || it.sync_for(ts.track)) continue;
      it.syncs.push_back(std::move(ts));
    }
  it.artist = r["artist"].str();
  if (it.artist.size() > 200) it.artist.clear();
  it.chapters = std::clamp(r["chaps"].integer(0), 0, 10000);
  it.chapter = std::clamp(r["chap"].integer(-1), -1, std::max(-1, it.chapters - 1));
}

// Reads any schema this app has written. Anything missing keeps its default.
bool SettingsStore::parse(const std::string& text) {
  JVal j;
  if (!json_parse(text, j) || j.t != JVal::Obj) return false;
  int schema = j["schema"].integer(1);
  // v1 kept everything at the top level; v2 groups it. Both read through the same names.
  const JVal& pf = schema >= 2 ? j["prefs"] : j;
  const JVal& ss = schema >= 2 ? j["session"] : j;
  default_style = style_from(pf["style"], SubStyle{});
  migrate_style(default_style, schema);
  volume = std::clamp(pf["volume"].num(100), 0.0, kVolMax);
  muted = pf["muted"].boolean(false);
  ui_scale = std::clamp(pf["ui_scale"].integer(2), -1, 3);
  if (ui_scale == 1) ui_scale = 3;  // the old 1.5x "larger" (and 1.1's "huge") became the 1.25x larger
  if (schema < 4 && ui_scale == 0) ui_scale = -1; // migrate the former default once
  if (schema < 5 && ui_scale == -1) ui_scale = 2; // 1.0: médio became the default, small is a choice
  controls_free = pf["controls_free"].boolean(false);
  music_look = std::clamp(pf["music_look"].integer(0), 0, 2);
  music_mono = pf["music_mono"].boolean(false);
  cover_tilt = pf["cover_tilt"].boolean(true);
  // (on by default: each setting shows itself at work; saved under a new name, so the earlier
  // default of off, kept by the 1.3 test builds, does not carry over)
  settings_examples = pf["settings_hints"].boolean(true);
  home_covers = pf["home_covers"].boolean(true);
  home_folder = pf["home_folder"].str();
  home_folder_on = !home_folder.empty() && pf["home_folder_on"].boolean(false);
  mini_sub_size = std::clamp(pf["mini_sub_size"].integer(0), 0, 2);
  smooth_motion = pf["smooth_motion"].boolean(false);
  even_volume = pf["even_volume"].boolean(false);
  even_where = (int)even_where_named(pf["even_where"].str("smart"));  // (an unknown word: smart)
  auto_next = pf["auto_next"].boolean(true);
  online_auto = pf["online_auto"].boolean(false);
  online_asked = online_auto || pf["online_asked"].boolean(false);
  sub_sync_auto = pf["sub_sync"].str("auto") != "manual";
  sub_sync_streak = std::clamp(pf["sub_sync_streak"].integer(0), 0, 1000);
  sub_sync_last_fail = pf["sub_sync_last_fail"].str();
  if (sub_sync_last_fail.size() > 32) sub_sync_last_fail.clear();
  chapters = pf["chapters"].boolean(true);
  mini_pinned = pf["mini_pinned"].boolean(false);
  loop = pf["loop"].boolean(false);
  loop_all = pf["loop_all"].boolean(false) && !loop;
  shuffle = pf["shuffle"].boolean(false);
  ambient = pf["ambient"].boolean(true);
  // v3 made the light softer by default: older files start again from the new default
  ambient_strength = schema >= 3 ? std::clamp(pf["ambient_strength"].num(0.15), 0.05, 1.0) : 0.15;
  {
    const JVal& pic = pf["picture"];
    picture_default = PictureSteps{pic["bright"].integer<int>(0), pic["contrast"].integer<int>(0), pic["color"].integer<int>(0),
                                   pic["sharp"].integer<int>(0)}.clamped();
  }
  open_in_new_window = pf["open_in_new_window"].boolean(false);
  resume = pf["resume"].boolean(true);
  onboarded = pf["onboarded"].boolean(false);
  news_seen = pf["news_seen"].str();
  news_closed = pf["news_closed"].str();
  installed = pf["installed"].integer<int64_t>(0);
  survey = pf["survey"].str();
  language = i18n::normalize_pref(pf["language"].str(i18n::kAuto));  // missing or unknown: follow Windows
  const JVal& rm = pf["remote"];
  remote_on = rm["on"].boolean(false);
  remote_sound = rm["sound"].boolean(true);
  remote_folders.clear();
  remote_folders_set = rm["folders"].t == JVal::Arr;
  for (auto& f : rm["folders"].a)
    if (!f["path"].str().empty() && remote_folders.size() < 16) remote_folders.push_back({f["path"].str(), f["on"].boolean(true)});
  remote_tokens.clear();
  remote_sealed.clear();
  remote_unsealed = remote_needs_seal = false;
  if (rm["credentials"].t == JVal::Arr) {
    for (auto& t : rm["credentials"].a)
      if (!t.str().empty() && t.str().size() <= 4096 && remote_sealed.size() < remote::kMaxTokens) remote_sealed.push_back(t.str());
    remote_unsealed = remote_sealed.empty();
  } else {
    // before 1.4: the credentials in the clear. Kept (the phones stay paired), sealed at once
    for (auto& t : rm["tokens"].a)
      if (remote::valid_token(t.str()) && remote_tokens.size() < remote::kMaxTokens) remote_tokens.push_back(t.str());
    remote_unsealed = true;
    remote_needs_seal = !remote_tokens.empty();
  }
  const JVal& up = ss["update"];
  update_checked = up["checked"].integer<int64_t>(0);
  update_available = up["available"].str();
  update_skipped = up["skipped"].str();
  eggs_seen = ss["eggs"].integer(0);
  const JVal& d = ss["dock"];
  dock.anchor = (DockAnchor)std::clamp(d["anchor"].integer(0), 0, 4);
  dock.fx = std::clamp(d["fx"].num(0.5), 0.0, 1.0);
  dock.fy = std::clamp(d["fy"].num(1.0), 0.0, 1.0);
  const JVal& wn = ss["window"];
  win = WinPlace{};
  if (wn.t == JVal::Obj) {
    win.has = true;
    win.x = wn["x"].integer(0); win.y = wn["y"].integer(0);
    win.w = wn["w"].integer(0); win.h = wn["h"].integer(0);
    win.dpi = std::clamp(wn["dpi"].integer(96), 48, 960);
    win.max = wn["max"].boolean(false);
    if (win.w < 200 || win.h < 120 || win.w > 16384 || win.h > 16384 ||
        win.x < -1000000 || win.x > 1000000 || win.y < -1000000 || win.y > 1000000) win.has = false;
  }
  recents.clear();
  for (auto& r : (schema >= 2 ? j["media"] : j["recents"]).a) {
    RecentItem it;
    read_media(r, it, default_style);
    if (it.has_style) migrate_style(it.style, schema);
    if (it.path.empty()) continue;
    recents.push_back(it);
    if (recents.size() >= kMaxRecents) break;
  }
  // (1.4.2) the list hidden from the home ("show_recents": false). 1.4.2's first test builds wrote
  // "keep_recents": false for their own switch, the list then set aside under "media" as it was:
  // read as hidden, the list as it is
  show_recents = pf["show_recents"].boolean(pf["keep_recents"].boolean(true));
  syncs_kept.clear();
  for (const JVal& e : j["syncs_kept"].a) {
    if (syncs_kept.size() >= kKeptSyncs) break;
    TrackSync ts;
    if (e.t == JVal::Obj && read_sync(e, ts) && !ts.print.empty()) syncs_kept.push_back(std::move(ts));
  }
  series_langs.clear();
  for (const JVal& e : j["series"].a) {
    if (series_langs.size() >= kSeriesLangs) break;
    if (e.t != JVal::Obj || e["k"].str().empty() || e["k"].str().size() > 1024) continue;
    SeriesLang l;
    l.key = e["k"].str();
    l.has_sub = e["sub"].boolean(false);
    l.slang = e["s"].str();
    l.skind = std::clamp(e["sk"].integer<int>(0), 0, 2);
    l.alang = e["a"].str();
    l.used = e["u"].integer<int64_t>(0);
    if (l.slang.size() > 16 || l.alang.size() > 16) continue;
    series_langs.push_back(std::move(l));
  }
  load_status = schema < kSchema ? "migrated" : "ok";
  return true;
}

namespace {
// The named file is left in place; Windows drops the exclusive handle even on a crash.
// Load participates because recovery may rename state.json. Saves hold it from read to replace.
class StateLock {
 public:
  explicit StateLock(std::filesystem::path path) {
#ifdef _WIN32
    path += L".lock";
    for (int attempt = 0; attempt < 100; ++attempt) {
      handle_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
      if (handle_ != INVALID_HANDLE_VALUE || GetLastError() != ERROR_SHARING_VIOLATION) break;
      Sleep(25);
    }
#else
    (void)path;  // the app's multi-window mode is Win32 only
#endif
  }
  ~StateLock() {
#ifdef _WIN32
    if (handle_ != INVALID_HANDLE_VALUE) CloseHandle(handle_);
#endif
  }
  StateLock(const StateLock&) = delete;
  StateLock& operator=(const StateLock&) = delete;
  explicit operator bool() const {
#ifdef _WIN32
    return handle_ != INVALID_HANDLE_VALUE;
#else
    return true;
#endif
  }
 private:
#ifdef _WIN32
  HANDLE handle_ = INVALID_HANDLE_VALUE;
#endif
};

const JVal& state_prefs(const JVal& state) {
  return state["schema"].integer(1) >= 2 ? state["prefs"] : state;
}
}

bool SettingsStore::saved_open_in_new_window(const std::filesystem::path& path) {
  std::string text;
  JVal state;
  if (read_state_file(path, text) && json_parse(text, state) && state.t == JVal::Obj)
    return state_prefs(state)["open_in_new_window"].boolean(false);
  auto backup = path; backup += ".bak";
  return read_state_file(backup, text) && json_parse(text, state) && state.t == JVal::Obj &&
         state_prefs(state)["open_in_new_window"].boolean(false);
}

bool SettingsStore::load(const std::filesystem::path& path) {
  save_blocked = false;
  std::string text;
  std::filesystem::path bak = path;
  bak += ".bak";
  const StateLock lock(path);
  if (!lock) {
    if (!(read_state_file(path, text) && parse(text)) && !(read_state_file(bak, text) && parse(text)))
      *this = SettingsStore{};
    load_status = "unreadable";
    save_blocked = true;
    return false;
  }
  bool got = read_state_file(path, text);
  if (!got) {
    // A file too large to be one of ours is corrupt: recover from the backup as before. One that
    // exists and is small but cannot be read (a lock, a disconnected profile) is protected: what
    // the backup kept is shown, but nothing is ever written over the real file.
    auto unreadable = [&] {
      std::error_code ec;
      const bool exists = std::filesystem::exists(path, ec);
      if (!ec && !exists) return false;
      std::error_code size_ec;
      const uintmax_t size = exists ? std::filesystem::file_size(path, size_ec) : 0;
      return ec || size_ec || size <= kMaxStateBytes;
    };
    // (1.4.1) an antivirus or a sync client holds a file for a moment: ask again a few times first
    for (int tries = 0; !got && tries < 3 && unreadable(); ++tries) {
      std::this_thread::sleep_for(std::chrono::milliseconds(80));
      got = read_state_file(path, text);
    }
    if (!got && unreadable()) {
      // still held: the backup's settings (not the welcome and the defaults), and no saves
      if (!(read_state_file(bak, text) && parse(text))) *this = SettingsStore{};
      load_status = "unreadable";
      save_blocked = true;
      return false;
    }
  }
  std::error_code ec;
  if (!got && !std::filesystem::exists(path, ec)) {
    // no file yet (first run), or only the backup survived an interrupted write
    if (read_state_file(bak, text) && parse(text)) { load_status = "recovered"; return true; }
    load_status = "missing";
    return false;
  }
  if (got && parse(text)) return true;
  // Corrupt or oversized: set it aside (never delete what the person had), then try the backup.
  std::filesystem::path bad = path;
  bad += ".corrupt";
  // (a second corruption must not land on the file the first one kept: find a free name)
  for (int n = 1; std::filesystem::exists(bad, ec) && n < 100; ++n) {
    bad = path;
    bad += ".corrupt-" + std::to_string(n);
  }
  std::filesystem::rename(path, bad, ec);
  *this = SettingsStore{};
  if (read_state_file(bak, text) && parse(text)) { load_status = "recovered"; return true; }
  *this = SettingsStore{};
  load_status = "reset";
  return false;
}

std::string SettingsStore::json() const {
  char b[320];
  std::string o = "{\n  \"schema\": " + std::to_string(kSchema) + ",\n";
  // prefs
  o += "  \"prefs\": {\n    \"style\": " + style_json(default_style) + ",\n";
  std::snprintf(b, sizeof b,
                "    \"volume\": %.0f, \"muted\": %s, \"ui_scale\": %d, \"ambient\": %s, \"resume\": %s,\n",
                volume, muted ? "true" : "false", ui_scale, ambient ? "true" : "false", resume ? "true" : "false");
  o += b;
  o += std::string("    \"open_in_new_window\": ") + (open_in_new_window ? "true" : "false") + ",\n";
  std::snprintf(b, sizeof b, "    \"ambient_strength\": %.2f,\n", ambient_strength);
  o += b;
  if (!picture_default.plain()) {  // (written only when it is not the file's own picture)
    std::snprintf(b, sizeof b, "    \"picture\": {\"bright\": %d, \"contrast\": %d, \"color\": %d, \"sharp\": %d},\n",
                  picture_default.bright, picture_default.contrast, picture_default.color, picture_default.sharp);
    o += b;
  }
  o += std::string("    \"controls_free\": ") + (controls_free ? "true" : "false") + ",\n";
  o += "    \"music_look\": " + std::to_string(music_look) + ",\n";
  o += std::string("    \"music_mono\": ") + (music_mono ? "true" : "false") + ",\n";
  o += std::string("    \"cover_tilt\": ") + (cover_tilt ? "true" : "false") + ",\n";
  o += std::string("    \"settings_hints\": ") + (settings_examples ? "true" : "false") + ",\n";
  o += std::string("    \"home_covers\": ") + (home_covers ? "true" : "false") + ",\n";
  if (!show_recents) o += "    \"show_recents\": false,\n";  // (written only when off: a 1.4.1 reading it is not bothered)
  if (!home_folder.empty()) {
    o += "    \"home_folder\": " + json_quote(home_folder) + ",\n";
    o += std::string("    \"home_folder_on\": ") + (home_folder_on ? "true" : "false") + ",\n";
  }
  o += "    \"mini_sub_size\": " + std::to_string(mini_sub_size) + ",\n";
  o += std::string("    \"smooth_motion\": ") + (smooth_motion ? "true" : "false") + ",\n";
  if (even_volume) o += "    \"even_volume\": true,\n";  // (written only when on)
  if (even_where != 0) o += std::string("    \"even_where\": \"") + even_where_name(even_where_of(even_where)) + "\",\n";  // (only when not smart)
  if (!auto_next) o += "    \"auto_next\": false,\n";  // (written only when off)
  if (online_auto) o += "    \"online_auto\": true,\n";
  else if (online_asked) o += "    \"online_asked\": true,\n";
  o += std::string("    \"sub_sync\": ") + (sub_sync_auto ? "\"auto\"" : "\"manual\"") + ",\n";
  if (sub_sync_streak > 0) o += "    \"sub_sync_streak\": " + std::to_string(sub_sync_streak) + ",\n";
  if (!sub_sync_last_fail.empty()) o += "    \"sub_sync_last_fail\": " + json_quote(sub_sync_last_fail) + ",\n";
  o += std::string("    \"chapters\": ") + (chapters ? "true" : "false") + ",\n";
  o += std::string("    \"mini_pinned\": ") + (mini_pinned ? "true" : "false") + ",\n";
  o += std::string("    \"loop\": ") + (loop ? "true" : "false") + ",\n";
  o += std::string("    \"loop_all\": ") + (loop_all ? "true" : "false") + ",\n";
  o += std::string("    \"shuffle\": ") + (shuffle ? "true" : "false") + ",\n";
  o += std::string("    \"onboarded\": ") + (onboarded ? "true" : "false") + ",\n";
  o += "    \"news_seen\": " + json_quote(news_seen) + ", \"news_closed\": " + json_quote(news_closed) + ",\n";
  o += "    \"installed\": " + std::to_string((long long)installed) + ", \"survey\": " + json_quote(survey) + ",\n";
  o += "    \"language\": " + json_quote(i18n::normalize_pref(language)) + ",\n";
  o += std::string("    \"remote\": {\"on\": ") + (remote_on ? "true" : "false") + ", \"sound\": " + (remote_sound ? "true" : "false");
  if (remote_folders_set) {
    o += ", \"folders\": [";
    for (size_t i = 0; i < remote_folders.size(); ++i)
      o += (i ? ", " : "") + std::string("{\"path\": ") + json_quote(remote_folders[i].path) + ", \"on\": " + (remote_folders[i].on ? "true" : "false") + "}";
    o += "]";
  }
  // only the sealed form ever reaches the disk (a credential that could not be sealed is not
  // written: that phone pairs again next time)
  if (remote_needs_seal) {
    // (read from a state.json before 1.4 and not sealed yet: kept as it was until it is, so a
    // save in between never loses the paired phones)
    o += ", \"tokens\": [";
    for (size_t i = 0; i < remote_tokens.size(); ++i) o += (i ? ", " : "") + json_quote(remote_tokens[i]);
  } else {
    o += ", \"credentials\": [";
    for (size_t i = 0; i < remote_sealed.size(); ++i) o += (i ? ", " : "") + json_quote(remote_sealed[i]);
  }
  o += "]}\n  },\n";
  // session
  o += "  \"session\": {\n";
  std::snprintf(b, sizeof b, "    \"eggs\": %d,\n    \"dock\": {\"anchor\": %d, \"fx\": %.4f, \"fy\": %.4f}", eggs_seen,
                (int)dock.anchor, dock.fx, dock.fy);
  o += b;
  if (win.has) {
    std::snprintf(b, sizeof b, ",\n    \"window\": {\"x\": %d, \"y\": %d, \"w\": %d, \"h\": %d, \"dpi\": %d, \"max\": %s}",
                  win.x, win.y, win.w, win.h, win.dpi, win.max ? "true" : "false");
    o += b;
  }
  o += ",\n    \"update\": {\"checked\": " + std::to_string((long long)update_checked) +
       ", \"available\": " + json_quote(update_available) + ", \"skipped\": " + json_quote(update_skipped) + "}";
  o += "\n  },\n";
  // media
  const std::vector<RecentItem>& media = recents;
  o += "  \"media\": [";
  for (size_t i = 0; i < media.size(); ++i) {
    auto& r = media[i];
    // (not only the doors guard these: a non-finite number would be written as a bare nan/inf,
    // which the JSON reader rejects, taking every setting with it)
    const double pos = std::isfinite(r.pos) ? std::clamp(r.pos, 0.0, 1e9) : 0.0;
    const double dur = std::isfinite(r.dur) ? std::clamp(r.dur, 0.0, 1e9) : 0.0;
    std::snprintf(b, sizeof b, "{\"pos\": %.2f, \"dur\": %.2f, \"last\": %lld", pos, dur, (long long)r.last);
    o += (i ? ",\n    " : "\n    ") + std::string(b) + ", \"path\": " + json_quote(r.path);
    if (r.sid >= 0) o += ", \"sid\": " + std::to_string(r.sid) + ", \"slang\": " + json_quote(r.sid_lang);
    if (r.sid > 0 && !r.sid_file.empty()) o += ", \"sfile\": " + json_quote(r.sid_file);
    if (r.aid >= 0 || r.aid == -2) o += ", \"aid\": " + std::to_string(r.aid) + ", \"alang\": " + json_quote(r.aid_lang);
    if (!r.heard.empty()) {
      o += ", \"heard\": {";
      for (size_t k = 0; k < r.heard.size(); ++k) o += (k ? ", " : "") + json_quote(r.heard[k].first) + ": " + json_quote(r.heard[k].second);
      o += "}";
    }
    if (!r.sub_visible) o += ", \"subvis\": false";
    if (r.ended) o += ", \"ended\": true";
    if (std::fabs(r.sub_delay) > 0.001) { std::snprintf(b, sizeof b, ", \"delay\": %.3f", r.sub_delay); o += b; }
    if (!r.syncs.empty()) {
      o += ", \"syncs\": [";
      for (size_t k = 0; k < r.syncs.size() && k < kTrackSyncs; ++k) o += (k ? ", " : "") + sync_json(r.syncs[k]);
      o += "]";
    }
    if (!r.artist.empty()) o += ", \"artist\": " + json_quote(r.artist);
    if (r.chapters > 0) o += ", \"chaps\": " + std::to_string(r.chapters) + ", \"chap\": " + std::to_string(r.chapter);
    if (r.has_style) o += ", \"style\": " + style_json(r.style);
    o += "}";
  }
  o += media.empty() ? "]" : "\n  ]";
  // the timings kept without a file's name
  const std::vector<TrackSync>& kept = syncs_kept;
  if (!kept.empty()) {
    o += ",\n  \"syncs_kept\": [";
    for (size_t k = 0; k < kept.size(); ++k) o += (k ? ",\n    " : "\n    ") + sync_json(kept[k]);
    o += "\n  ]";
  }
  // (1.5) the series' languages chosen by hand
  if (!series_langs.empty()) {
    o += ",\n  \"series\": [";
    for (size_t k = 0; k < series_langs.size() && k < kSeriesLangs; ++k) {
      const SeriesLang& l = series_langs[k];
      o += (k ? ",\n    " : "\n    ") + std::string("{\"k\": ") + json_quote(l.key) + ", \"sub\": " + (l.has_sub ? "true" : "false") +
           ", \"s\": " + json_quote(l.slang) + ", \"sk\": " + std::to_string(l.skind) + ", \"a\": " + json_quote(l.alang) +
           ", \"u\": " + std::to_string((long long)l.used) + "}";
    }
    o += "\n  ]";
  }
  o += "\n}\n";
  return o;
}

// ── Merge changes from a window over the latest readable state ────
namespace {
bool same_json(const JVal& x, const JVal& y) {
  if (x.t != y.t) return false;
  switch (x.t) {
    case JVal::Null: return true;
    case JVal::Bool: return x.b == y.b;
    case JVal::Num: return x.n == y.n;
    case JVal::Str: return x.s == y.s;
    case JVal::Arr:
      if (x.a.size() != y.a.size()) return false;
      for (size_t i = 0; i < x.a.size(); ++i) if (!same_json(x.a[i], y.a[i])) return false;
      return true;
    case JVal::Obj:
      if (x.o.size() != y.o.size()) return false;
      for (auto& [k, v] : x.o) { auto it = y.o.find(k); if (it == y.o.end() || !same_json(v, it->second)) return false; }
      return true;
  }
  return false;
}
void dump_json(const JVal& v, std::string& o) {
  char b[40];
  switch (v.t) {
    case JVal::Null: o += "null"; break;
    case JVal::Bool: o += v.b ? "true" : "false"; break;
    case JVal::Num: std::snprintf(b, sizeof b, "%.17g", std::isfinite(v.n) ? v.n : 0.0); o += b; break;
    case JVal::Str: o += json_quote(v.s); break;
    case JVal::Arr:
      o += '[';
      for (size_t i = 0; i < v.a.size(); ++i) { if (i) o += ", "; dump_json(v.a[i], o); }
      o += ']';
      break;
    case JVal::Obj: {
      o += '{';
      bool first = true;
      for (auto& [k, x] : v.o) { if (!first) o += ", "; first = false; o += json_quote(k) + ": "; dump_json(x, o); }
      o += '}';
      break;
    }
  }
}
// What this window changed since its last save, over the file as it is now.
JVal merge_json(const JVal& base, const JVal& mine, const JVal& file) {
  if (same_json(mine, base)) return file;
  if (mine.t == JVal::Obj && base.t == JVal::Obj && file.t == JVal::Obj) {
    JVal out = file;
    for (auto& [k, v] : mine.o) out.o[k] = merge_json(base[k], v, file[k]);
    for (auto& [k, v] : base.o) if (!mine.o.count(k)) out.o.erase(k);
    return out;
  }
  return mine;
}

JVal merge_window_state(JVal base, JVal mine, JVal file) {
  // Use the existing settings merge, but handle media separately: the same path may be opened
  // in both windows, and the list must not resurrect unchanged entries another window removed.
  JVal before = std::move(base.o.at("media")), changes = std::move(mine.o.at("media")), current = std::move(file.o.at("media"));
  base.o.erase("media"); mine.o.erase("media"); file.o.erase("media");
  JVal out = merge_json(base, mine, file);
  if (same_json(changes, before)) out.o["media"] = std::move(current);
  else if (same_json(current, before) || changes.a.empty()) out.o["media"] = std::move(changes);
  else {
    auto index = [](const JVal& list) {
      std::map<std::string, const JVal*> by_path;
      for (const auto& e : list.a) by_path[normalize_path(e["path"].str())] = &e;
      return by_path;
    };
    const auto old = index(before), disk = index(current), local = index(changes);
    JVal media; media.t = JVal::Arr;
    for (const JVal& e : changes.a) {
      const std::string key = normalize_path(e["path"].str());
      const auto bi = old.find(key), fi = disk.find(key);
      if (bi == old.end()) media.a.push_back(e);
      else if (fi != disk.end()) media.a.push_back(merge_json(*bi->second, e, *fi->second));
      // A stale playhead does not undo Clear History; opening the file again does.
      else if (!same_json(e["last"], (*bi->second)["last"])) media.a.push_back(e);
    }
    for (const JVal& e : current.a) {
      const std::string key = normalize_path(e["path"].str());
      if (!old.count(key) && !local.count(key)) media.a.push_back(e);
    }
    std::stable_sort(media.a.begin(), media.a.end(), [](const JVal& x, const JVal& y) {
      return x["last"].integer<int64_t>(0) > y["last"].integer<int64_t>(0);
    });
    out.o["media"] = std::move(media);  // parse caps the merged list at kMaxRecents
  }
  return out;
}

bool write_state(const std::filesystem::path& path, const std::string& contents);
}  // namespace

bool SettingsStore::save_changes(const std::filesystem::path& path, const std::string& base,
                                 std::string& next_base) const {
  const StateLock lock(path);
  if (!lock) return false;
  std::string text;
  std::string snapshot = json();
  const bool got = read_state_file(path, text);
  if (!got) {
    std::error_code ec;
    if (std::filesystem::exists(path, ec) || ec || save_blocked) return false;
    // Recovery may have put the corrupt main file aside. Start with the recovered backup.
    auto backup = path; backup += ".bak";
    read_state_file(backup, text);
  }
  if (text != base) {
    // Normalize missing keys and older schemas before comparing against the window's baseline.
    Store disk;
    if (!disk.parse(text)) {
      if (got) return false;  // changed outside Cue and now invalid; leave it alone
      disk = Store{};
    }
    const std::string disk_json = disk.json();
    if (disk_json != base) {
      JVal b, m, f;
      if (!json_parse(base, b) || !json_parse(snapshot, m) || !json_parse(disk_json, f)) return false;
      std::string merged;
      dump_json(merge_window_state(std::move(b), std::move(m), std::move(f)), merged);
      Store next;
      if (!next.parse(merged) || !write_state(path, next.json())) return false;
      next_base = std::move(snapshot);
      return true;
    }
  }
  if (!write_state(path, snapshot)) return false;
  next_base = std::move(snapshot);
  return true;
}

bool SettingsStore::save(const std::filesystem::path& path) const {
  return !save_blocked && write_state(path, json());
}

namespace {
bool write_state(const std::filesystem::path& path, const std::string& o) {
  std::filesystem::path tmp = path, bak = path;
  tmp += ".tmp";
  bak += ".bak";
  // Unchanged state needs no main-file write. Seed/refresh a missing or old
  // recovery copy once, then leave both files untouched on repeated saves.
  if (file_contents_equal(path,o)) {
    if (!file_contents_equal(bak,o)) {
#ifdef _WIN32
      // Windows' own copy: MinGW's std::filesystem::copy_file takes any two files on one drive
      // for the same file (no inode numbers on Windows) and refuses with "file exists", so the
      // backup was never refreshed and every unchanged save reported a failure (found by
      // tools/wine-tests.sh)
      return CopyFileW(path.c_str(), bak.c_str(), FALSE) != 0;
#else
      std::error_code backup_error;
      std::filesystem::copy_file(path,bak,std::filesystem::copy_options::overwrite_existing,backup_error);
      return !backup_error;
#endif
    }
    return true;
  }
  // safe write: a temporary file, the previous version kept as .bak, then an atomic swap
  // (a failed save leaves no stale .tmp behind: thanks to omnizs38, #17)
  auto abandon_tmp = [&]() {
    std::error_code cleanup_ec;
    std::filesystem::remove(tmp, cleanup_ec);
    return false;
  };
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f) return abandon_tmp();
    f << o;
    f.flush();
    if (!f) return abandon_tmp();
    f.close();
    if (!f) return abandon_tmp();
  }
  std::error_code ec;
#ifdef _WIN32
  // Windows: one call swaps the new file in and keeps the previous one as the backup (a rename,
  // not a copy: one write less every time). Something reading the file for a moment (an
  // antivirus checking the file just written, the search indexer) can refuse it: tries for about
  // two seconds (this runs on a worker), then gives up (the next save writes it again).
  for (int attempt = 0; attempt < 12; ++attempt) {
    BOOL ok = std::filesystem::exists(path, ec)
                  ? ReplaceFileW(path.c_str(), tmp.c_str(), bak.c_str(), REPLACEFILE_IGNORE_MERGE_ERRORS | REPLACEFILE_IGNORE_ACL_ERRORS, nullptr, nullptr)
                  : MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
    if (ok) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(30 + 30 * std::min(attempt, 5)));
  }
  return abandon_tmp();
#else
  const bool had_path = std::filesystem::exists(path, ec);
  if (ec) return abandon_tmp();
  if (had_path) {
    // the previous good version becomes the backup (remove first: overwrite is unreliable on some
    // runtimes); without a backup the good file is never replaced
    std::error_code remove_ec, copy_ec;
    std::filesystem::remove(bak, remove_ec);
    std::filesystem::copy_file(path, bak, copy_ec);
    if (copy_ec) return abandon_tmp();
  }
  // atomic replace on the same volume; something reading the file for a moment can refuse it: a
  // few short tries, then give up
  for (int attempt = 0; attempt < 6; ++attempt) {
    ec.clear();
    std::filesystem::rename(tmp, path, ec);
    if (!ec) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(15 + 15 * attempt));
  }
  return abandon_tmp();
#endif
}
}  // namespace

RecentItem* SettingsStore::find(const std::string& p) {
  std::string n = normalize_path(p);
  for (auto& r : recents)
    if (normalize_path(r.path) == n) return &r;
  return nullptr;
}

void SettingsStore::fold_syncs(const RecentItem& r, int64_t now) { fold_into(syncs_kept, r, now); }

void SettingsStore::clear_recents(int64_t now) {
  for (auto it = recents.rbegin(); it != recents.rend(); ++it) fold_syncs(*it, now);
  recents.clear();
  series_langs.clear();  // (the series' names are the files' names: forgotten with them)
}

// ── (1.5, 9/12) a series' languages ──
std::string SettingsStore::series_key(const std::string& media_path) {
  const std::string p = normalize_path(media_path);
  const size_t slash = p.find_last_of("/\\");
  const std::string folder = slash == std::string::npos ? std::string() : p.substr(0, slash);
  const std::string name = slash == std::string::npos ? p : p.substr(slash + 1);
  int season = 0, episode = 0;
  if (!remote::episode_of(name, season, episode)) return {};
  std::string title = remote::series_title(name);
  for (char& c : title) c = (char)std::tolower((unsigned char)c);
  if (title.empty()) return {};
  return folder + "|" + title;
}
const SettingsStore::SeriesLang* SettingsStore::series_for(const std::string& media_path) const {
  const std::string key = series_key(media_path);
  if (key.empty()) return nullptr;
  for (const SeriesLang& l : series_langs) if (l.key == key) return &l;
  return nullptr;
}
SettingsStore::SeriesLang* SettingsStore::series_touch(const std::string& media_path, int64_t now) {
  const std::string key = series_key(media_path);
  if (key.empty()) return nullptr;
  for (size_t i = 0; i < series_langs.size(); ++i)
    if (series_langs[i].key == key) {
      SeriesLang l = series_langs[i];
      series_langs.erase(series_langs.begin() + (long)i);
      l.used = now;
      series_langs.insert(series_langs.begin(), l);
      return &series_langs.front();
    }
  SeriesLang l;
  l.key = key;
  l.used = now;
  series_langs.insert(series_langs.begin(), l);
  if (series_langs.size() > kSeriesLangs) series_langs.resize(kSeriesLangs);
  return &series_langs.front();
}
bool SettingsStore::series_sub_none(const std::string& media_path, int64_t now) {
  SeriesLang* l = series_touch(media_path, now);
  if (!l) return false;
  l->has_sub = true;
  l->slang.clear();
  l->skind = 0;
  return true;
}

const TrackSync* SettingsStore::sync_like(const std::string& print, const std::string& key, const RecentItem* except) const {
  if (print.empty() || key.empty()) return nullptr;
  const bool own = key.rfind("id:", 0) == 0;
  auto same = [&](const TrackSync& e) { return e.print == print && (own ? e.track == key : e.track.rfind("file:", 0) == 0); };
  for (const RecentItem& q : recents) {
    if (&q == except) continue;
    for (const TrackSync& e : q.syncs) if (same(e)) return &e;
  }
  for (const TrackSync& e : syncs_kept) if (same(e)) return &e;
  return nullptr;
}

RecentItem& SettingsStore::touch(const std::string& p, double dur, int64_t now) {
  std::string n = normalize_path(p);
  auto it = std::find_if(recents.begin(), recents.end(), [&](const RecentItem& r) { return normalize_path(r.path) == n; });
  RecentItem item;
  if (it != recents.end()) { item = *it; recents.erase(it); }
  item.path = p;
  if (dur > 0 && std::isfinite(dur)) item.dur = std::min(dur, 1e9);  // (a broken length never reaches the file)
  item.last = now;
  recents.insert(recents.begin(), item);
  if (recents.size() > kMaxRecents) recents.resize(kMaxRecents);
  return recents.front();
}

bool SettingsStore::set_position(const std::string& p, double pos, double dur) {
  if (!std::isfinite(pos)) return false;  // a broken engine sample must not reach state.json
  RecentItem* r = find(p);
  if (!r) return false;
  const bool ended_before = r->ended;
  if (pos >= 10) r->ended = false;  // (watched again: not "watched to its end" any more)
  double next_duration = dur > 0 && std::isfinite(dur) ? std::min(dur, 1e9) : r->dur;
  if (r->pos == pos && r->dur == next_duration && r->ended == ended_before) return false;
  r->dur = next_duration;
  r->pos = pos;
  return true;
}

double SettingsStore::resume_point(const std::string& p) const {
  std::string n = normalize_path(p);
  for (auto& r : recents) {
    if (normalize_path(r.path) != n) continue;
    if (r.pos < 10) return -1;
    if (r.dur > 0 && r.dur < kShortClip) return -1;
    if (r.dur > 0 && (r.pos > r.dur - 30 || r.pos > r.dur * 0.97)) return -1;
    return r.pos;
  }
  return -1;
}

SubStyle SettingsStore::style_for(const std::string& p) const {
  std::string n = normalize_path(p);
  for (auto& r : recents)
    if (normalize_path(r.path) == n && r.has_style) return r.style;
  return default_style;
}

void SettingsStore::set_style_for(const std::string& p, const SubStyle& st) {
  RecentItem* r = find(p);
  if (!r) return;
  r->has_style = true;
  r->style = st;
}
