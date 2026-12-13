// App: the phone remote. The server (remote_server) and the pairing scene (remote_scene) are
// independent pieces; this is where they meet the player. Every command from a phone goes
// through the same actions as the dock, so the PC shows the same feedback ("+15", the pause
// icon, "subtitles on") as if the person had clicked.
#include <memory>
#include "../core/detached_thread.h"
#include "../core/track_lang.h"
#include <mutex>
#include <thread>
#include "app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

#include "../core/i18n.h"
#include "../core/json.h"
#include "../core/remote_proto.h"
#include "../core/util.h"

namespace {
constexpr Rgb kCueGlow{160, 80, 143};  // the purple of Cue's icon, when the film has no light yet
std::string hex_color(Rgb c) {
  char b[8];
  std::snprintf(b, sizeof b, "#%02x%02x%02x", c.r, c.g, c.b);
  return b;
}
}  // namespace

bool App::remote_start() {
  if (remote_.running()) return true;
  // (19j, 17/11: on the Biel's PC this held the window 35-250 ms, 1.5 s after Cue opened, in the middle
  // of a film's or a song's opening. With --log, each step of 5 ms or more says how long it took)
  double step_t = now();
  auto step = [&](const char* what) {
    const double t = now();
    if (t - step_t >= 0.005) trace(std::string("remote start: ") + what + " took " + std::to_string((int)std::lround((t - step_t) * 1000)) + "ms");
    step_t = t;
  };
  remote_default_folders();
  step("the shared folders");
  std::string err;
  if (!remote_.start(hwnd_, WM_APP_REMOTE, exe_dir() + L"\\fonts\\CueOmni.ttf", &err)) {
    log("remote: " + err);
    return false;
  }
  step("the server (network, port, font)");
  trace("remote on port " + std::to_string(remote_.port()));
  // the phones' credentials come out of their seal only now, never while Cue opens
  if (!store_.remote_unsealed) {
    if (const int dropped = store_.unseal_remote()) {
      log("remote: " + std::to_string(dropped) + " remembered phone(s) could not be read back and will pair again");
      store_.seal_remote();
      save_state();
    }
  }
  if (store_.remote_needs_seal) { store_.seal_remote(); save_state(); }  // from before 1.4: sealed now
  step("the phones' credentials");
  remote_.set_tokens(store_.remote_tokens);
  remote_queue_revision_=~uint64_t(0);
  remote_boot();
  step("the page's words");
  remote_roots();
  step("the folders' list");
  remote_progress();
  remote_publish();
  step("the state for the phones");
  SetTimer(hwnd_, T_REMOTE, 500, nullptr);
  return true;
}

void App::remote_stop(bool tell_phones) {
  ++remote_path_epoch_; ++remote_open_epoch_;
  for (auto& job : remote_path_jobs_) job->cancelled = true;
  if (remote_path_worker_) remote_path_worker_->clear_pending();
  remote_path_jobs_.clear(); KillTimer(hwnd_, T_REMOTE_PATH);
  remote_verified_path_.clear();
  if (folder_scan_ && folder_scan_->remote) folder_scan_->cancelled = true;
  remote_.stop(tell_phones);
  if (tell_phones) { store_.forget_remote(); remote_.set_tokens({}); save_state(); }
  remote_devices_.clear();
  if (scene_.visible()) scene_.view.phones.clear();
  if (!remote_timer_) KillTimer(hwnd_, T_REMOTE);
  log("remote off");
}

// The page's words, in Cue's language (remote::page_word says which).
void App::remote_boot() {
  std::string o = "window.CUE={\"lang\":" + json_quote(i18n::tag(i18n::language())) + ",\"strings\":{";
  bool first = true;
  for (int i = 0; i < str::kCount; ++i) {
    std::string key = i18n::key_name((str::Id)i);
    if (!remote::page_word(key)) continue;
    o += (first ? "" : ",") + json_quote(key) + ":" + json_quote(tr((str::Id)i));
    first = false;
  }
  o += "}};";
  // never let a text close the page's <script>
  for (size_t k = o.find("</"); k != std::string::npos; k = o.find("</", k + 3)) o.replace(k, 2, "<\\/");
  remote_.set_boot(o);
}

void App::remote_default_folders() {
  if (store_.remote_folders_set) return;
  auto d = default_media_folders();  // Videos, Music, Downloads, Desktop
  store_.remote_folders.clear();
  for (size_t i = 0; i < d.size(); ++i)
    if (!d[i].empty()) store_.remote_folders.push_back({d[i], i < 3});  // the desktop waits to be chosen
  store_.remote_folders_set = true;
  save_state();
}

void App::remote_roots() {
  remote_verified_path_.clear();
  ++remote_path_epoch_;
  for (auto& job : remote_path_jobs_) job->cancelled = true;
  if (remote_path_worker_) remote_path_worker_->clear_pending();
  std::vector<RemoteServer::Root> roots;
  for (auto& f : store_.remote_folders)
    if (f.on)
      roots.push_back({remote_folder_name(f.path), f.path});
  remote_.set_roots(std::move(roots));remote_queue_revision_=~uint64_t(0);
}

// (19l, 17/11, varredura) A shared folder's name as Explorer shows it ("Vídeos"), asked of the shell on a
// worker and kept. Asked on the window's thread it took 32-39 ms at every start on the Biel's PC (the
// remote's whole start-up), and the shell reads the disk: a sleeping one or a share, seconds. Until it
// comes, the folder's own name; when it comes, the phones get the shell's (only if it differs).
static std::string folder_own_name(const std::string& path) {
  size_t k = path.find_last_of("\\/", path.size() > 1 ? path.size() - 2 : 0);
  std::string out = k == std::string::npos ? path : path.substr(k + 1);
  while (!out.empty() && (out.back() == '\\' || out.back() == '/')) out.pop_back();
  return out.empty() ? path : out;
}

std::string App::remote_folder_name(const std::string& path) {
  if (auto it = folder_names_.find(path); it != folder_names_.end()) return it->second;
  if (folder_names_asked_.insert(path).second) {
    try {
      start_detached([this, path, hwnd = hwnd_] {
        const HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        std::string name;
        try { name = folder_display_name(path); } catch (...) {}
        if (SUCCEEDED(co)) CoUninitialize();
        auto* f = new std::function<void()>([this, path, name] {
          if (name.empty()) return;
          folder_names_[path] = name;
          if (name != folder_own_name(path) && remote_.running()) {
            std::vector<RemoteServer::Root> roots;
            for (auto& r : store_.remote_folders) if (r.on) roots.push_back({remote_folder_name(r.path), r.path});
            remote_.set_roots(std::move(roots));
          }
        });
        if (!PostMessageW(hwnd, WM_APP_FILE_KINDS, 0, (LPARAM)f)) delete f;
      });
    } catch (...) {}
  }
  return folder_own_name(path);
}

std::vector<RemoteChip> App::remote_chips() const {
  std::vector<RemoteChip> chips;
  for (auto& f : store_.remote_folders) chips.push_back({const_cast<App*>(this)->remote_folder_name(f.path), f.on});
  return chips;
}

void App::remote_progress() {
  std::vector<std::pair<std::string, RemoteServer::Progress>> items;
  for (auto& r : store_.recents) {
    RemoteServer::Progress p;
    p.dur = r.dur;
    double rp = store_.resume_point(r.path);
    p.pos = rp > 0 ? rp : 0;
    p.seen = rp <= 0 && r.pos <= 0 && r.dur > 0;  // finished: Cue starts it over next time
    items.push_back({r.path, p});
  }
  remote_.set_progress(std::move(items));
}

void App::remote_publish() {
  if (!remote_.running()) return;
  remote::State st; st.media = remote_media_epoch_;
  const PlayInput& in = play_.in;
  st.playing_view = mode_ == Mode::Play && loaded_;
  st.queue_revision=queue_.revision();st.queue_active=queue_.active();
  st.queue_busy=!!folder_scan_;st.queue_notice=queue_notice_;st.queue_notice_id=queue_notice_id_;st.queue_result=queue_result_;
  if(remote_queue_revision_!=queue_.revision()) {
    std::vector<RemoteServer::QueueFile> queue_files;
    std::string json="{\"items\":[";
    bool first=true;
    for(const auto& item:queue_.items()) {
      std::string name=file_name(item.path);
      if(name.size()>240) {size_t end=240;while(end>0&&((unsigned char)name[end]&0xc0)==0x80)--end;name.resize(end);name+="…";}
      // a song's cover is shown wherever it lives (see /queue-thumb); a film's frame only
      // from a shared folder
      bool preview=audio_path(item.path);
      if(remote::is_video_name(item.path))for(const auto& root:store_.remote_folders)
        if(root.on&&remote::path_within(root.path,item.path))preview=true;
      queue_files.push_back({item.id,item.path});
      json+=(first?"":",")+std::string("{\"id\":")+std::to_string(item.id)+",\"name\":"+json_quote(name)+",\"current\":"+(item.id==queue_.current()?"true":"false")+",\"audio\":"+(audio_path(item.path)?"true":"false")+",\"preview\":"+(preview?"true":"false")+"}";
      first=false;
    }
    json+="]}";remote_.set_queue(json,std::move(queue_files));remote_queue_revision_=queue_.revision();++remote_queue_epoch_;
  }
  st.queue_revision=remote_queue_epoch_;
  st.lang = i18n::tag(i18n::language());
  st.volume = in.volume;
  st.muted = in.muted;
  if (st.playing_view) {
    st.file = file_name(path_);
    if (audio_only_) { st.title = play_.in.music_title; st.artist = play_.in.music_artist; }
    else {
      // (1.5, 8/12) the phone said the file's name as it is ("Severance.S02E03.Who.Is.Alive.2160p...")
      // where the home and Windows' card say it cleaned: the same words now (read once a file)
      static std::string named_path, named;
      if (named_path != path_) {
        std::string t, sub;
        remote::card_words(st.file, t, sub);
        named = sub.empty() ? t : t + " \xc2\xb7 " + sub;
        named_path = path_;
      }
      st.name = named;
    }
    st.pos = in.time;
    st.dur = in.dur;
    st.speed = in.speed;
    st.paused = in.paused || eof_;
    st.ended = eof_;
    st.audio_only = audio_only_;
    if (audio_only_ && play_.in.has_cover) {
      // the cover is the phone's face: a number that changes with the song tells it to fetch
      uint32_t h = 2166136261u;
      for (unsigned char ch : path_) h = (h ^ ch) * 16777619u;
      st.cover = h ? h : 1;
    }
    st.has_subs = !in.subs.empty();
    st.subs_on = in.sid != 0 && in.sub_visible;
    st.sub_delay = in.sub_delay;
    // the automatic sync, as the PC's subtitle menu has it: only for a text subtitle that is on
    if (st.subs_on && !audio_only_ && (in.kind == SubKind::Text || in.kind == SubKind::Ass)) {
      st.sub_sync = in.sub_sync_mode;
      st.sub_sync_phase = in.sub_sync_phase;
      st.sub_sync_undo = sync_undo_.ok && sync_undo_.path == path_;
    }
    st.sub_size = in.style.size;
    st.sub_pos = std::min(in.style.pos, kSubPosMax);  // (1.4.1) dragged under the picture: the slider's foot
    st.sub_pos_default = in.default_style.pos;
    st.sub_pos_min = kSubPosMin;
    st.sub_pos_max = kSubPosMax;
    st.audio_tracks = (int)in.audios.size();
    for (size_t i = 0; i < in.audios.size(); ++i) if (in.audios[i].id == in.aid) st.audio_index = (int)i;
    if (amix_) { st.audio_index = -1; st.audio_mix = (int)in.amix_ids.size(); }  // several at once
    st.next_auto = next_auto_ && !next_cancelled_ && !store_.loop && remote_timer_ != -1;
    st.next = next_ep_.empty() ? "" : file_name(next_ep_);
    st.next_id = queue_.active() ? (long long)play_.in.queue_next_id : -1;  // (the phone's list marks the same "next" as the PC's)
    // the one "prev" opens: the PC's own previous (P), shuffle included
    if (queue_.active()) if (const auto* p = shuffle_previous()) st.prev = file_name(p->path);
    st.skip = play_.offered_skip(&st.skip_to);  // "skip intro": the phone shows it too
    // the chapters (empty when the PC has them off): at most 250, names cut at 80 bytes
    if (in.chapters_on && in.chapters.size() >= 2) {
      const size_t n = std::min<size_t>(in.chapters.size(), 250);
      st.chapters.reserve(n);
      for (size_t i = 0; i < n; ++i) {
        std::string name = in.chapters[i].title;
        if (name.size() > 80) {
          size_t end = 80;
          while (end > 0 && ((unsigned char)name[end] & 0xc0) == 0x80) --end;
          name.resize(end);
          name += "…";
        }
        st.chapters.emplace_back(in.chapters[i].t, std::move(name));
      }
    }
  }
  // (1.5, 7/12) the switches the phone's menu has, and the window filling the screen
  st.even_volume = store_.even_volume;
  st.auto_next = store_.auto_next;
  st.fullscreen = fullscreen_;
  // (1.5, 7/12) the subtitles found online, as the PC's page has them (the person forgot one: the
  // phone looks too)
  if (st.playing_view && !audio_only_ && in.online_available) {
    using OS = PlayInput::OnlineState;
    st.online_available = true;
    st.online_auto = in.online_auto;
    st.online_state = in.online_state == OS::Searching ? 1 : in.online_state == OS::Found ? 2 : in.online_state == OS::None ? 3
                    : in.online_state == OS::Offline ? 4 : in.online_state == OS::Busy ? 5 : in.online_state == OS::Limit ? 6 : 0;
    // (the day's limit with versions still listed: the PC's page says it above "entrar com sua conta")
    if (st.online_state != 1 && in.online_limit && in.account_name.empty() && !in.online.empty()) st.online_state = 6;
    for (size_t i = 0; i < in.online.size() && i < remote::kMaxOnlineRows; ++i)
      st.online.push_back({play_.online_label(i), play_.online_word(i), in.online[i].chosen});
  }
  st.timer = remote_timer_;
  st.timer_left = remote_timer_ > 0 ? std::max(0.0, remote_timer_end_ - now()) : 0;
  st.color = hex_color(st.playing_view && audio_only_ && light_found_ ? light_accent_
                       : in.accent_k > 0.2 && st.playing_view && !audio_only_ ? in.accent : kCueGlow);
  remote_.set_cover(st.cover ? path_ : std::string());
  remote_.set_state(remote::state_json(st));
}

void App::remote_tick() {
  double t = now();
  if (remote_timer_ > 0 && t >= remote_timer_end_) {
    // the sleep timer: the film pauses, quietly
    remote_timer_ = 0;
    if (mode_ == Mode::Play && loaded_ && !play_.in.paused && !eof_) {
      play_.remote_toggle_pause(t);
      run_actions();
      ensure_anim();
    }
    say(tr(str::remote_goodnight));
  }
  if (remote_.running()) {
    if (remote_.clients() > 0) {  // with no phone there, nothing to tell (a phone that comes in is told at once)
      if (++remote_ticks_ % 10 == 0) remote_progress();  // saved positions, every few seconds
      remote_publish();
    }
  } else if (!remote_timer_) {
    KillTimer(hwnd_, T_REMOTE);
  }
}

void App::remote_events() {
  for (auto& e : remote_.take_events()) {
    if (e.kind == RemoteServer::Event::Command) { remote_command(e.cmd); continue; }
    if (e.kind == RemoteServer::Event::Paired) {
      store_.remote_tokens.push_back(e.token);
      while (store_.remote_tokens.size() > remote::kMaxTokens) store_.remote_tokens.erase(store_.remote_tokens.begin());
      store_.seal_remote();  // only the new phone's credential is sealed; the others keep theirs
      remote_.set_tokens(store_.remote_tokens);
      save_state();
    }
    if (e.kind == RemoteServer::Event::Disconnected) {
      std::string device = e.device.empty() ? std::string(tr(str::remote_phone)) : e.device;
      auto it = std::find(remote_devices_.begin(), remote_devices_.end(), device);
      if (it != remote_devices_.end()) remote_devices_.erase(it);
      if (scene_.visible()) scene_.view.phones = remote_devices_;
      continue;
    }
    if (e.kind == RemoteServer::Event::Paired || e.kind == RemoteServer::Event::Connected) {
      std::string device = e.device.empty() ? std::string(tr(str::remote_phone)) : e.device;
      remote_devices_.push_back(device);
      if (scene_.visible()) scene_.view.phones = remote_devices_;
      double t = now();
      if (scene_.visible()) scene_.connected(device, t);
      else if (e.kind == RemoteServer::Event::Paired || t - remote_toast_at_ > 300) {
        // phones reconnect whenever their screen wakes: the PC says so once in a while, not each time
        say(i18n::format(str::remote_connected, {{"device", device}}));
      }
      remote_toast_at_ = t;
      remote_progress();
      remote_publish();
    }
  }
}

// One bounded lane resolves remote paths. Jobs own their data; an unplugged drive
// cannot retain App or block playback/remote shutdown. Completion runs on the UI.
void App::remote_validate(remote::Command cmd) {
  auto job = std::make_shared<RemotePathJob>();
  job->source = path_; job->epoch = remote_path_epoch_;
  if (cmd.c == "queue-add" || cmd.c == "queue-folder") job->add_epoch = remote_add_epoch_ + 1;
  if (cmd.c == "queue-play") {
    const auto* item = queue_.get((uint32_t)cmd.v); if (!item) return;
    cmd.path = item->path; job->from_pc = true;
  } else if (cmd.c == "next") {
    if (queue_.active()) {
      const auto* item = queue_next_chosen(); if (!item) return;
      cmd.c = "queue-play"; cmd.v = item->id; cmd.path = item->path;
    } else cmd.path = next_ep_;
    job->from_pc = true;
  } else if (cmd.c == "prev") {
    // the PC decides which file came before (as P does): the phone's copy of the list can be a
    // song behind, and asking for the playing file again would pause it
    if (!queue_.active()) return;
    const auto* item = shuffle_previous(); if (!item || item->id == queue_.current()) return;
    cmd.c = "queue-play"; cmd.v = item->id; cmd.path = item->path;
    job->from_pc = true;
  }
  if (cmd.path.empty()) return;
  if (cmd.c == "open" || cmd.c == "next" || cmd.c == "queue-play") {
    for (auto& old : remote_path_jobs_) if (old->open_epoch) old->cancelled = true;
    job->open_epoch = ++remote_open_epoch_;
  }
  remote_path_jobs_.erase(std::remove_if(remote_path_jobs_.begin(), remote_path_jobs_.end(),
      [](const auto& old) { return old->cancelled.load(); }), remote_path_jobs_.end());
  if (remote_path_jobs_.size() >= 128) { queue_notice(tr(str::queue_limit), 3); return; }
  job->cmd = std::move(cmd);
  auto roots = store_.remote_folders;
  try {
    if (!remote_path_worker_) remote_path_worker_ = std::make_unique<AsyncWorker>(128);
    bool accepted = remote_path_worker_->submit({[job, roots = std::move(roots)] {
      if (job->cancelled) { job->done.store(true, std::memory_order_release); return; }
      SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
      try {
        const auto& c = job->cmd;
        bool directory = c.c == "queue-folder";
        if (job->from_pc) {
          // still a playable file that exists: never a folder or anything the PC did not queue
          DWORD attr = remote::is_playable_name(c.path) ? GetFileAttributesW(widen(c.path).c_str()) : INVALID_FILE_ATTRIBUTES;
          job->allowed = attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
        } else if (directory || remote::is_playable_name(c.path)) {
          for (const auto& root : roots) if (root.on && remote_path_allowed(root.path, c.path)) {
            DWORD attr = GetFileAttributesW(widen(c.path).c_str());
            job->allowed = attr != INVALID_FILE_ATTRIBUTES && (directory == !!(attr & FILE_ATTRIBUTE_DIRECTORY));
            break;
          }
        }
      } catch (...) { job->allowed = false; }
      job->done.store(true, std::memory_order_release);
    }, [job] { job->done.store(true, std::memory_order_release); }, [job] { return job->cancelled.load(); }});
    if (!accepted) { queue_notice(tr(str::queue_limit), 3); return; }
    remote_path_jobs_.push_back(job);
    SetTimer(hwnd_, T_REMOTE_PATH, 30, nullptr);
  } catch (...) { queue_notice(tr(str::notice_open_failed), 3); }
}

void App::remote_paths_ready() {
  while (!remote_path_jobs_.empty()) {
    auto job = remote_path_jobs_.front();
    if (!job->done.load(std::memory_order_acquire)) break;
    remote_path_jobs_.pop_front();
    if (!remote_.running() || job->cancelled || job->epoch != remote_path_epoch_ ||
        (job->add_epoch && job->add_epoch != remote_add_epoch_ + 1) ||
        (job->open_epoch && job->open_epoch != remote_open_epoch_)) continue;
    if (job->cmd.c == "next" && job->source != path_) continue;
    if (!job->allowed) { queue_notice(tr(str::notice_open_failed), 3); continue; }
    job->cmd.path_validated = true;
    remote_command(job->cmd);
  }
  if (remote_path_jobs_.empty()) KillTimer(hwnd_, T_REMOTE_PATH);
}

void App::remote_command(const remote::Command& c) {
  double t = now();
  PlayInput& in = play_.in;
  const std::string& k = c.c;
  if ((!c.credential.empty() && std::find(store_.remote_tokens.begin(), store_.remote_tokens.end(), c.credential) == store_.remote_tokens.end()) ||
      (c.has_media && c.media != remote_media_epoch_)) { remote_publish(); return; }
  if (!c.path_validated && (k == "open" || k == "next" || k == "prev" || k == "queue-play" || k == "queue-add" || k == "queue-folder")) {
    remote_validate(c); return;
  }
  if(k=="queue-add") {if(c.path_validated) {size_t added=queue_add({c.path});queue_notice(tr(added?str::queue_added:str::queue_limit),added?1:3);}else queue_notice(tr(str::notice_open_failed),3);return;}
  if(k=="queue-folder") {if(c.path_validated)queue_folder(c.path,false,true);else queue_notice(tr(str::notice_open_failed),3);return;}
  if(k=="queue-clear") {queue_clear();return;}
  if(k=="queue-play"||k=="queue-remove"||k=="queue-up"||k=="queue-down"||k=="queue-move") {
    auto id=(uint32_t)c.v;
    if(k=="queue-play") {auto* i=queue_.get(id);if(i&&c.path_validated&&i->path==c.path) {if(id==queue_.current()&&loaded_) {play_.remote_toggle_pause(t);run_actions();}else {remote_verified_path_=c.path;queue_play(id);}}else queue_notice(tr(str::notice_open_failed),3);}
    else {bool changed=k=="queue-remove"?queue_.remove(id):k=="queue-move"?queue_.move_to(id,c.to):queue_.move(id,k=="queue-up"?-1:1);if(changed)queue_refresh();}
    return;
  }
  if (k == "open") {
    if (c.path_validated) { ++open_choice_; open(c.path); }
    return;
  }
  if (k == "timer") {
    int m = (int)std::lround(c.v);
    if (m != -1 && (m < 0 || m > 600)) m = 0;
    remote_timer_ = m;
    remote_timer_end_ = m > 0 ? t + m * 60.0 : 0;
    if (m) SetTimer(hwnd_, T_REMOTE, 500, nullptr);
    remote_publish();
    return;
  }
  bool playing = mode_ == Mode::Play && loaded_;
  if (k == "peek") {  // the wheel is turning: a glance at where it will land, for the phone only
    if (playing && !audio_only_ && std::isfinite(c.v)) remote_peek(c.v);
    return;
  }
  if (!playing) { remote_publish(); return; }
  if (k == "toggle") {
    scene_paused_ = false;  // the phone decides now
    play_.remote_toggle_pause(t);
  } else if (k == "skip") {
    double v = std::clamp(c.v, -600.0, 600.0);
    play_.remote_act(PA::SeekRel, v);
    if ((int)std::lround(v) != 0) play_.flash_seek((int)std::lround(v), t);  // (29/11, Biel: the keyboard's own sign at the edge, not the old "+10" in the middle)
  } else if (k == "seek" && c.has_v) {
    double v = std::clamp(c.v, 0.0, std::max(0.0, in.dur - 0.5));
    play_.remote_act(PA::SeekAbsExact, v);
    play_.flash(fmt_time(v), t);
  } else if (k == "vol" && c.has_v) {
    double v = std::clamp(std::round(c.v), 0.0, kVolMax);
    play_.remote_act(PA::Volume, v);
    play_.flash_volume(v, t);  // (the keyboard's meter at the right edge, 29/11)
  } else if (k == "what") {
    // "what did they say?": ten seconds back, with subtitles until we are past that line again
    play_.remote_act(PA::SeekRel, -10);
    play_.flash_seek(-10, t);
    bool showing = in.sid != 0 && in.sub_visible;
    if (!in.subs.empty() && !showing && what_until_ < 0) {
      what_until_ = in.time;
      what_sid_ = in.sid;
      what_vis_ = in.sub_visible;
      if (in.sid == 0) mpv_.set_async("sid", std::to_string(track_lang::choose_on(in.subs, my_languages())));  // (the person's language: 9/12)
      mpv_.set_flag_async("sub-visibility", true);
    }
    if (in.paused || eof_) play_.remote_toggle_pause(t);
  } else if (k == "sub") {
    end_what(false);
    play_.remote_act(PA::SubVisible, c.v > 0 ? 1 : 0);
  } else if (k == "subdelay" && c.has_v) {
    double v = std::clamp(std::round(c.v * 10) / 10, -30.0, 30.0);
    if (std::fabs(v - in.sub_delay) > 0.001) play_.remote_act(PA::SubDelay, v - in.sub_delay);
  } else if (k == "subsync" && c.has_v) {
    // the phone's switch: the same as the PC's (on: it listens now; off: the delay by hand)
    if ((c.v > 0.5 ? 1 : 0) != in.sub_sync_mode) play_.remote_act(PA::SubSyncMode, c.v > 0.5 ? 1 : 0);
  } else if (k == "subsyncundo") {
    play_.remote_act(PA::SubSyncUndo);
  } else if (k == "subsize" && c.has_v) {
    in.style.size = std::clamp((int)std::lround(c.v), 28, 72);
    play_.remote_act(PA::Style);
    play_.changed(t);
  } else if (k == "subpos" && c.has_v) {
    in.style.pos = std::clamp(c.v, kSubPosMin, kSubPosMax);
    play_.remote_act(PA::Style);
    play_.changed(t);
  } else if (k == "audio" && c.has_v) {
    int i = (int)c.v;
    if (i == -1 && in.audios.size() >= 2) play_.remote_act(PA::AudioMix, 1, 0);  // all of them
    else if (i >= 0 && i < (int)in.audios.size()) play_.remote_act(PA::SelectAudio, 0, in.audios[i].id);
  } else if (k == "next") {
    if (c.path_validated && c.path == next_ep_) open(c.path);
    return;
  } else if (k == "skip-part") {
    play_.remote_skip();  // (nothing when no part is offered any more)
  } else if (k == "fs") {
    // (1.5, 7/12) the window fills the screen, or leaves it (as F; never the mini player's)
    if ((c.v > 0.5) != fullscreen_) play_.remote_act(PA::Fullscreen);
  } else if (k == "even") {
    if ((c.v > 0.5) != store_.even_volume) play_.remote_act(PA::EvenVolume, c.v > 0.5 ? 1 : 0);
  } else if (k == "autoplay") {
    if ((c.v > 0.5) != store_.auto_next) play_.remote_act(PA::AutoNext, c.v > 0.5 ? 1 : 0);
  } else if (k == "online-auto") {
    if (in.online_available && (c.v > 0.5) != store_.online_auto) play_.remote_act(PA::OnlineAuto, c.v > 0.5 ? 1 : 0);
  } else if (k == "online-pick") {
    // the version the phone showed at that place, still there and not on already (as the PC's row)
    const size_t i = (size_t)c.v;
    if (in.online_available && i < in.online.size() && !in.online[i].chosen &&
        remote::cut_text(play_.online_label(i), 80) == c.label) play_.remote_act(PA::OnlinePick, (double)i);
  } else if (k == "online-search") {
    if (in.online_available && in.online_state != PlayInput::OnlineState::Searching) play_.remote_act(PA::OnlineSearch);
  } else {
    return;
  }
  run_actions();
  ensure_anim();
  remote_publish();
}

void App::end_what(bool restore) {
  if (what_until_ < 0) return;
  what_until_ = -1;
  if (!restore || !mpv_ok_) return;
  // give the subtitles back exactly as they were (none, or hidden), without saving it as a choice
  what_restored_at_ = now();
  mpv_.set_flag_async("sub-visibility", what_vis_);
  if (what_sid_ == 0) mpv_.set_async("sid", "no");
}

// The queue's next item; with "repeat the list" the last one leads back to the first.
// Shuffle (music): see ShuffleDeck (core/queue.h). It never runs out: when every song has played,
// a new round is dealt, repeat or not (shuffle is "keep the music going, in any order"; a round
// that ended left next with nothing to do)
// (1.5, 12/12) a song is music from the moment it is asked for (by its name), not only once the
// engine has looked at it: the deck sees every change of song (one that opens, one that will not
// open and is skipped), so a song left in the middle of its opening is never dealt again in the round
// and the one after it is the deck's, not the list's row below
bool App::shuffle_on() const { return store_.shuffle && (audio_only_ || play_.in.audio_only) && queue_.active() && queue_.items().size() > 1; }
void App::shuffle_reset() { shuffle_.reset(); }
const MediaQueue::Item* App::shuffle_previous() const {
  if (!shuffle_on()) return queue_.previous();
  shuffle_.sync(queue_, true);
  return shuffle_.previous(queue_);
}

// (1.5, 12/12, Biel's PC: with shuffle on, about 3 in 10 songs that ended on their own went to
// another song than the list's "next"; N always played it) The list's "next" is decided once, when it
// is shown; N, the end of the song and the phone play that one, while it is still in the list
const MediaQueue::Item* App::queue_next_chosen() const {
  if (next_pick_ && next_pick_ != queue_.current())
    if (const auto* i = queue_.get(next_pick_)) return i;
  return queue_following();
}

const MediaQueue::Item* App::queue_following() const {
  if (shuffle_on()) {
    shuffle_.sync(queue_, true);
    return shuffle_.next(queue_);
  }
  const auto* next = queue_.next();
  if (!next && store_.loop_all && queue_.items().size() > 1 && queue_.current()) next = &queue_.items().front();
  return next;
}

// Which file plays after this one: the next episode, by its number, else by name.
void App::find_next_episode() {
  next_ep_.clear();
  folder_series_.clear();
  next_auto_ = false; play_.in.has_next = false;
  if (queue_.active()) {
    const auto* next=queue_following();
    next_pick_=next?next->id:0;
    if (next) { next_ep_=next->path; next_auto_=audio_only_||store_.auto_next; }  // (a film waits when the person said so)
    play_.set_next_details(file_name(next_ep_));
    next_thumb_job_.reset(); next_thumb_requested_=false;
    play_.in.has_next=!next_ep_.empty();
    play_.in.queue_next_id=next?(int64_t)next->id:0;  // (the list marks this one "next", shuffle's pick included)
    play_.in.has_prev=shuffle_previous()!=nullptr;
    play_.in.next_title=audio_only_&&next_auto_&&!store_.loop?file_stem(next_ep_):"";  // repeating this one: nothing follows
    return;
  }
  next_pick_ = 0;
  play_.in.has_prev = false;
  play_.in.queue_next_id = -1;
  play_.in.next_title.clear();
  folder_queue_show();  // (nothing yet: an earlier film's pair leaves the queue)
  if (path_.empty() || path_.find("://") != std::string::npos) return;
  std::filesystem::path p(widen(path_));
  std::filesystem::path dir = p.parent_path();
  std::vector<std::string> names;
  if (!folder_names(dir.wstring(), names)) return;  // still being read: comes back here when it is
  // Without a list of the person's own, a film is followed only by the next episode of its
  // series (never another film or a song that happens to sit next to it in the folder), and a
  // song only by the folder's next song (its album: see music_album_queue).
  const std::string mine = narrow(p.filename().wstring());
  std::string next;
  if (audio_only_) {
    std::vector<std::string> songs;
    for (auto& n : names) if (remote::is_audio_name(n)) songs.push_back(n);
    next = remote::next_file(mine, songs);
  } else {
    next = remote::next_in_series(mine, names);
    // (1.5, 6/12) the whole series, in the same order, for the queue's rows (this one by its own path)
    for (auto& n : remote::series_files(mine, names, QueueEntry::kFolderCount))
      folder_series_.push_back(MediaQueue::same_path(n, mine) ? path_ : narrow((dir / widen(n)).wstring()));
    if (folder_series_.size() < 2) folder_series_.clear();
  }
  next_auto_ = !audio_only_ && !next.empty() && store_.auto_next;  // (1.5, GitHub #25)
  if (!next.empty()) next_ep_ = narrow((dir / widen(next)).wstring());
  play_.set_next_details(file_name(next_ep_));
  next_thumb_job_.reset(); next_thumb_requested_ = false;
  play_.in.has_next = !next_ep_.empty();
  folder_queue_show();
}

// (1.5, Biel 1/12: "o autoplay na playlist") A film from a folder, with no list of the person's
// own: the queue shows it with the folder's episodes, so its "auto-play" switch has something to
// speak of. None is in the list: they cannot be dragged, removed or cleared, and a click on one
// plays it. (6/12, users: "carregasse sozinho o resto dos arquivos da pasta, já em ordem") the
// whole series of the folder, in order, the ones before this one first (to go back); before, only
// this one and the next
void App::folder_queue_show() {
  if (queue_.active()) return;
  std::vector<std::string> rows = audio_only_ || path_.empty() ? std::vector<std::string>{} : folder_series_;
  if (rows.empty() && !audio_only_ && !path_.empty() && !next_ep_.empty()) rows = {path_, next_ep_};  // (as before)
  folder_series_ = rows;  // (what a click on a row plays: QueuePlay)
  std::string shown;
  for (auto& r : rows) shown += r + '\n';
  const bool had = !play_.in.queue.empty();
  if (rows.empty() && !had) { folder_shown_.clear(); return; }
  if (shown == folder_shown_ && had == !rows.empty()) return;  // (the same rows: nothing to redo)
  folder_shown_ = shown;
  play_.in.queue.clear();
  folder_row_ids_.clear();
  for (size_t i = 0; i < rows.size() && i < QueueEntry::kFolderCount; ++i) {
    folder_row_ids_.push_back(folder_id_of(rows[i]));
    play_.in.queue.push_back({folder_row_ids_.back(), file_name(rows[i]), MediaQueue::same_path(rows[i], path_), false, true});
  }
  play_.in.queue_revision = (uint64_t(1) << 63) | ++folder_queue_rev_;
  play_.changed(now());
}

// a folder row's id: the same for a file while Cue is open (its picture stays its own)
uint32_t App::folder_id_of(const std::string& path) {
  std::string key = path;
  for (auto& c : key) c = c == '/' ? '\\' : (char)std::tolower((unsigned char)c);
  if (auto it = folder_ids_.find(key); it != folder_ids_.end()) return it->second;
  if (folder_next_id_ >= QueueEntry::kFolderNow || folder_ids_.size() > 20000) {  // (a very long session: start again)
    folder_ids_.clear();
    folder_next_id_ = QueueEntry::kFolderFirst;
  }
  return folder_ids_[key] = folder_next_id_++;
}
int App::folder_index_of(uint32_t id) const {
  for (size_t i = 0; i < folder_row_ids_.size() && i < folder_series_.size(); ++i)
    if (folder_row_ids_[i] == id) return (int)i;
  return -1;
}

// Capture the destination before idle notifications can clear discovery state.
bool App::queue_next_episode() {
  bool allowed = !next_cancelled_ && !store_.loop && remote_timer_ != -1 &&
      next_auto_ && mode_ == Mode::Play;
  if (next_advance_.pending()) return allowed;
  if (!next_advance_.arm(next_ep_, allowed)) return false;
  SetTimer(hwnd_, T_NEXT, next_auto_ ? 1 : 2500, nullptr);
  return true;
}

// The phone's timeline preview: the same frames as the PC's hover, from the same helper.
bool App::remote_preview_pending() const {
  return remote_peek_want_ >= 0 && remote_.running() && remote_.clients() > 0 &&
      mode_ == Mode::Play && loaded_ && first_frame_ && !audio_only_;
}

void App::remote_peek(double t) {
  if (play_.in.dur <= 0) return;
  remote_peek_want_ = std::clamp(t, 0.0, play_.in.dur);
  remote_peek_sent_ = INT_MIN;  // a new gesture may request the same cached frame again
  thumb_request(remote_peek_want_, false);
  remote_peek_send();
}

void App::remote_peek_send() {
  if (remote_peek_want_ < 0 || thumb_cache_.empty()) return;
  int k = thumb_key(remote_peek_want_);
  auto it = thumb_cache_.find(k);
  if (it == thumb_cache_.end()) return;
  thumb_cache_.touch(it->first);
  if (it->first != remote_peek_sent_) {
    remote_peek_sent_ = it->first;
    remote_.set_peek(it->second.sample_time, it->second.px, it->second.w, it->second.h);
  }
  if (it->first == k) remote_peek_want_ = -1;
}

void App::lan_refresh() {
  {
    std::lock_guard<std::mutex> lock(lan_->mu);
    if (lan_->busy) return;
    lan_->busy = true;
  }
  auto state = lan_;
  HWND hwnd = hwnd_;
  // (1.5, stability) a worker Windows will not make, or a failure in it, never ends Cue: the
  // address is asked for again next time
  auto worker = [state, hwnd]() noexcept {
    std::string ip;
    try { ip = lan_address(); } catch (...) {}
    {
      std::lock_guard<std::mutex> lock(state->mu);
      state->ip = std::move(ip);
      state->known = true;
      state->busy = false;
    }
    PostMessageW(hwnd, WM_APP_LAN, 0, 0);
  };
  try {
    start_detached(std::move(worker));
  } catch (...) {
    std::lock_guard<std::mutex> lock(state->mu);
    state->busy = false;
  }
}

// the address for the scene: the last one the worker found (a fresh look is asked at once); the
// very first time, there is none yet, and it is asked here and now as before
std::string App::lan_now() {
  std::string ip;
  bool known = false;
  {
    std::lock_guard<std::mutex> lock(lan_->mu);
    known = lan_->known;
    ip = lan_->ip;
  }
  if (known) { lan_refresh(); return ip; }
  ip = lan_address();
  { std::lock_guard<std::mutex> lock(lan_->mu); lan_->ip = ip; lan_->known = true; }
  return ip;
}

void App::open_remote_scene() {
  if (separate_window_ || scene_.visible()) return;
  bool on = remote_start();
  if (store_.remote_on != on) { store_.remote_on = on; save_state(); }
  remote_default_folders();
  remote_roots();
  RemoteView& v = scene_.view;
  v.chips = remote_chips();
  v.phones = remote_devices_;
  v.sound = store_.remote_sound;
  // the film's light, or a song's cover colour
  v.glow = mode_ == Mode::Play && loaded_ && audio_only_ && light_found_ ? light_accent_
         : play_.in.accent_k > 0.2 && mode_ == Mode::Play && loaded_ && !audio_only_ ? play_.in.accent : kCueGlow;
  v.problem.clear();
  v.address.clear();
  v.code.clear();
  remote_pair_deadline_ = 0;
  std::string ip = on ? lan_now() : "";
  if (!on) {
    v.problem = tr(str::remote_failed);
    v.set_link("");
  } else if (ip.empty()) {
    v.problem = tr(str::remote_no_network);
    v.set_link("");
  } else {
    remote_code_ = new_pairing_code();
    remote_pair_deadline_ = now() + remote::kPairLifetime;
    if (remote_code_.empty()) { v.problem = tr(str::remote_failed); v.set_link(""); }
    remote_.set_pairing(!remote_code_.empty(), remote_code_);
    v.address = ip + ":" + std::to_string(remote_.port());
    v.code = remote_code_;
    if (!remote_code_.empty()) v.set_link("http://" + v.address + "/#c=" + remote_code_);
  }
  // the film waits behind the scene, in black and white, and shows through a little more
  bool film = mode_ == Mode::Play && loaded_ && !audio_only_;
  v.veil = film ? 0.8 : 0.95;
  scene_paused_ = false;
  if (mode_ == Mode::Play && loaded_ && !play_.in.paused && !eof_) { request_pause(true); scene_paused_ = true; }
  gray_target_ = film ? 1 : 0;
  gray_last_ = -1;
  scene_.set_corner(overlay_corner());
  scene_.show(hwnd_, s_, now());
  log("remote pairing open");
}

// The colour drains out as the scene opens and comes back as it leaves (the engine's own
// saturation control: the paused picture is redrawn, nothing is decoded again).
void App::scene_gray(double t) {
  double dt = gray_last_ < 0 ? 0 : std::clamp(t - gray_last_, 0.0, 0.1);
  gray_last_ = t;
  double step = reduce_motion() ? 1.0 : dt / 0.35;
  gray_ = gray_ < gray_target_ ? std::min(gray_target_, gray_ + step) : std::max(gray_target_, gray_ - step);
  double k = gray_ < 0.5 ? 2 * gray_ * gray_ : 1 - 2 * (1 - gray_) * (1 - gray_);
  // (1.5: given with the film's picture, whose own colour it drains with the rest)
  gray_k_ = k;
  send_picture();
}

void App::remote_scene_action(RemoteAction a) {
  double t = now();
  switch (a.a) {
    case RemoteAct::Close: scene_.close(t); break;
    case RemoteAct::ToggleFolder:
      if (a.index >= 0 && a.index < (int)store_.remote_folders.size()) {
        store_.remote_folders[a.index].on = !store_.remote_folders[a.index].on;
        save_state();
        remote_roots();
        scene_.view.chips = remote_chips();
        scene_.view.set_size(scene_.view.w, scene_.view.h, scene_.view.s);
      }
      break;
    case RemoteAct::AddFolder: {
      std::string dir = pick_folder_dialog(hwnd_);
      if (!dir.empty()) {
        bool known = false;
        for (auto& f : store_.remote_folders)
          if (remote::path_within(f.path, dir) && remote::path_within(dir, f.path)) { f.on = true; known = true; }
        if (!known && store_.remote_folders.size() < 8) store_.remote_folders.push_back({dir, true});
        save_state();
        remote_roots();
        scene_.view.chips = remote_chips();
        scene_.view.set_size(scene_.view.w, scene_.view.h, scene_.view.s);
      }
      break;
    }
    case RemoteAct::Sound:
      store_.remote_sound = !store_.remote_sound;
      save_state();
      scene_.set_sound(store_.remote_sound);
      break;
    case RemoteAct::TurnOff:
      remote_stop(true);
      store_.remote_on = false;
      save_state();
      scene_.close(t);
      break;
    case RemoteAct::None: break;
  }
}
