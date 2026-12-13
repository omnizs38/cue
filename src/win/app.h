#pragma once
#include <memory>
#include <mutex>
#include <windows.h>

#include <array>
#include <atomic>
#include <climits>
#include <cmath>
#include <filesystem>
#include <functional>
#include <unordered_map>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../core/clock_watch.h"
#include "../core/store.h"
#include "../core/glide_clock.h"
#include "../core/light_flow.h"
#include "../core/playback_warmup.h"
#include "../core/file_info_ask.h"
#include "../core/preview_session.h"
#include "../core/preview_dispatch.h"
#include "../core/preview_timeline.h"
#include "../core/overlay_buffers.h"
#include "../core/frame_cache.h"
#include "../core/colour_pace.h"
#include "../core/poll_pace.h"
#include "../core/episode_advance.h"
#include "../core/home_folder.h"
#include "../core/queue.h"
#include "../core/media_geometry.h"
#include "../core/device_tier.h"
#include "../core/volume_glide.h"
#include "../ui/home.h"
#include "../ui/onboarding.h"
#include "../ui/play.h"
#include "../ui/atmosphere.h"
#include "ambient.h"
#include "flight_ghost.h"
#include "../core/async_sample.h"
#include "../core/async_worker.h"
#include "../core/seek_dispatch.h"
#include "../core/seek_fade.h"
#include "../core/seek_clock.h"
#include "../core/usage_line.h"
#include "../core/strings.h"
#include "cover_turn_window.h"
#include "mpv.h"
#include "thumbhost.h"
#include "platform.h"
#include "vsync.h"
#include "updater.h"
#include "remote_server.h"
#include "recent_thumbs.h"
#include "file_thumbnail.h"
#include "cover_image.h"
#include "single_instance.h"
#include "media_controls.h"
#include "sound_parts.h"
#include "sub_sync.h"
#include "sub_online.h"
#include "../ui/music_light.h"
#include "remote_scene.h"
#include "taskbar_buttons.h"
#include "overlay.h"
#include "../ui/news_view.h"

// cue.log: opened (and cleared when older than 5 days) at start; buffered lines reach the disk
// together. crashing: from the crash handler (never waits on the lock).
void cue_log_open(const std::filesystem::path& dir);
void cue_log_flush(bool crashing = false);
// (1.5, QA) which .exe this is, for the log: "Cue.exe in Cue, github edition" (no path, no name)
std::string cue_exe_where();
// a line written at once by a Cue that is not the one running (a second start)
void cue_log_line(const std::string& msg);

// a song, by its name; an .ogg only when its first pages hold no film (see app.cpp). Never reads
// the disk on the caller's thread: until a worker has looked (waiting wait_ms at most), the name
bool audio_path(const std::string& path, int wait_ms = 0);

class App {
 public:
  void set_instance(SingleInstance* s, bool separate) { instance_ = s; separate_window_ = separate; }
  bool init(HINSTANCE inst, const std::vector<std::string>& args, int show);
  int run();

  static void engine_waited(const char* what, const char* name, double ms);  // (19h: Mpv's synchronous calls, timed)
 private:
  enum class Mode { Home, Play };
  enum : UINT { WM_APP_MPV = WM_APP + 1, WM_APP_ENGINE = WM_APP + 2, WM_APP_RECENTS = WM_APP + 3, WM_APP_THUMB = WM_APP + 4, WM_APP_MOUSE = WM_APP + 5, WM_APP_OPEN_FILES = WM_APP + 6, WM_APP_LEFT_DOWN = WM_APP + 7, WM_APP_LEFT_UP = WM_APP + 8, WM_APP_RIGHT_UP = WM_APP + 9, WM_APP_VSYNC = WM_APP + 10, WM_APP_UPDATE = WM_APP + 11, WM_APP_REMOTE = WM_APP + 12, WM_APP_QUEUE_CANCEL = WM_APP + 13, WM_APP_WHEEL = WM_APP + 14, WM_APP_MEDIA_BUTTON = WM_APP + 15, WM_APP_HOME_THUMB = WM_APP + 16, WM_APP_SOUND_PARTS = WM_APP + 17, WM_APP_DISK_CHECK = WM_APP + 18, WM_APP_LAN = WM_APP + 19, WM_APP_OGG_KIND = WM_APP + 20, WM_APP_FILE_KINDS = WM_APP + 21, WM_APP_SUB_SYNC = WM_APP + 22, WM_APP_HOME_FOLDER = WM_APP + 23, WM_APP_ONLINE = WM_APP + 24 };
  enum : UINT_PTR { T_ANIM = 1, T_POLL = 2, T_WAKE = 3, T_SAVE = 4, T_THUMB = 5, T_PERSIST = 6, T_GEOM = 7, T_PREVIEW = 8, T_FINE = 9, T_MAINTENANCE = 10, T_REMOTE = 11, T_REMOTE_START = 12, T_NEXT = 13, T_NEWS = 14, T_FOLDER = 15, T_QUEUE = 16, T_VOLUME = 17, T_REMOTE_PATH = 18, T_SEEK_FADE = 19, T_HOME_SHOT = 20, T_HELPER_REST = 21, T_LIST_HOLD = 22, T_PRELOAD = 23, T_SKIP_DIP = 24, T_SHAPE_WAIT = 25, T_SHELL_BATCH = 26, T_AUDIO_DEVICE = 27, T_MEMORY_BACK = 28, T_SUB_SYNC = 29, T_HOME_FOLDER = 30, T_WARM = 31, T_CLOSE_GAIN = 32, T_ONLINE = 33, T_ACCOUNT = 34, T_USAGE = 35, T_DPI = 36, T_ACCOUNT_SHOW = 37 };

  HINSTANCE inst_ = nullptr;
  HWND hwnd_ = nullptr, video_ = nullptr;
  Mpv mpv_;
  bool mpv_ok_ = false;
  std::atomic<bool> mpv_wake_pending_{false};
  void wake_mpv();
  std::string engine_err_;
  Store store_;
  std::filesystem::path state_path_, data_dir_;
  std::string saved_base_, saving_base_;  // the last saved snapshot and the in-flight worker's result
  bool separate_window_ = false;
  HomeView home_;
  OnboardingView ob_;      // first run: shown in the home's place until finished
  bool onboarding_ = false;
  void on_onboarding(ObAction a);
  PlayView play_;
  Canvas home_canvas_;      // what is on screen (WM_PAINT copies from it)
  Canvas home_back_;        // the next frame is drawn here, then compared and swapped
  void present_home(double t);
  Mode mode_ = Mode::Home;
  double s_ = 2;
  UINT dpi_ = 96;
  int cw_ = 0, ch_ = 0;
  bool fullscreen_ = false;
  bool fullscreen_transition_ = false;
  int fullscreen_stage_ = 0, osd_w_ = 0, osd_h_ = 0;
  double fullscreen_changed_at_ = 0;
  void perform_fullscreen_switch();
  bool step_fullscreen_transition(double t);
  uint64_t pause_request_ = 0;
  bool pause_pending_ = false, pause_target_ = false;
  void request_pause(bool paused);
  DWORD corner_preference_ = DWORD(-1);
  WINDOWPLACEMENT wp_{sizeof(WINDOWPLACEMENT)};
  LONG_PTR saved_style_ = 0;
  DropTarget* drop_ = nullptr;

  // playback session
  std::string path_;
  bool loaded_ = false;
  double loaded_at_ = 0;
  double resume_toast_ = -1;
  std::vector<std::string> pending_subs_;
  std::string pending_open_;
  std::vector<std::string> launch_files_;
  int ext_subs_ = 0;
  // an audio file asked for by "load audio track": it joins the film's tracks (unselected), and
  // once the engine lists it, it is chosen the way a track picked in the menu is
  std::string pending_audio_file_, pending_audio_film_;
  std::vector<int64_t> pending_audio_known_;
  double last_time_ = 0;
  SeekDispatch seek_dispatch_;
  // (1.5, measured for the person who asked: app_measure.cpp) each jump of this file, asked to picture up
  SeekClock seek_clock_;
  void seek_asked(SeekClock::Kind k);
  void say_seeks();
  str::Id open_failure_words(int engine_error) const;  // (1.5: why a file did not open, open_failure.h)
  static bool network_path(const std::string& path);  // (1.5: a \\server path or a mapped network drive)
  // (1.5) the exact frames while the timeline is dragged slowly: one at a time, the next sent once
  // the engine has shown the last (an exact jump sent over another restarts its decoding, and a
  // slow hand would then see nothing until it stops)
  bool scrub_exact_busy_ = false;
  double scrub_exact_at_ = 0, scrub_exact_next_ = -1;
  void scrub_exact(double t);
  // After a seek the engine can still report the old time for a while (music rebuilds its picture
  // around the cover first): the bar keeps showing where it was sent until the engine agrees.
  double seek_hold_ = -1, seek_hold_until_ = 0;
  int open_failures_ = 0;
  bool taskbar_seen_play_ = false;  // queued files in a row that would not open (skipping stops after three)
  void hold_seek(double target);
  POINT last_cursor_{-1, -1};
  bool anim_on_ = false;
  double last_tick_ = 0, home_paint_at_ = -1;
  FrameCadence animation_cadence_;
  VsyncPacer pacer_;              // display-locked ticks (SetTimer only as a fallback)
  // the mini player: a small window in a corner of the screen, above everything; the window's
  // place, size and pin before it are given back when it ends (and saved instead of the mini's)
  // the picture's helpers: super resolution (decided when a film opens) and smoothing
  double video_fps_ = 0;
  std::string smooth_logged_;  // the last smoothing line written to cue.log
  bool smooth_on_ = false;     // smoothing is on for this film (it needs display-resample timing)
  bool sync_decided_ = false;  // this film's timing has been chosen (decide_window)
  std::string sync_sent_;      // the film's timing as last sent (file-local, reset per file)
  void send_sync();
  // (1.5, a report from a 165 Hz notebook) a screen whose timing the engine reads wrong: the film
  // ran ahead of its sound when timed by the display. Watched while it plays (core/clock_watch.h);
  // once seen, that screen (its name and rate) times every film by the sound until Cue closes
  ClockWatch clock_watch_;
  std::set<std::string> untrusted_clocks_;
  int desync_warns_ = 0;
  // (1.5) the gap between the sound and the picture, asked for twice a second while the display
  // times the film (ClockWatch::gap); the moment the last position came, to bring it to the answer's
  bool av_asked_ = false;
  double av_asked_at_ = -1, time_at_ = -1;
  bool display_timed_steady() const;  // the engine's "desynchronisation" warnings for this file, timed by the display
  std::string display_key() const;  // this window's screen: its device name and refresh rate
  bool display_clock_trusted() const { return !untrusted_clocks_.count(display_key()); }
  void display_clock_untrusted(const std::string& why);
  bool vsr_on_ = false;
  void apply_smooth();
  void apply_framedrop();          // (1.5, 7/12: film_framedrop, device_tier.h)
  std::string framedrop_sent_ = "vo";  // what the engine was told (its own default until then)
  // (1.5) "volume equilibrado": the film's filter (even_volume_af) as the setting says, under the jumps' fade
  void apply_even_volume();
  bool even_wanted() const;  // on, and the video is long enough (never a clip)
  bool even_af_ = false;  // the playing film has the filter
  void flush_in_place();
  bool mini_player_ = false;
  bool mini_was_pinned_ = false;
  bool wing_sent_ = false;
  double words_w_seen_ = -2;    // the words' width the wide composition was last centred on      // the card's wings-out pass was asked for
  bool resizing_ = false;       // an edge is held (a move alone keeps the light around the window)
  bool mini_drag_ = false;      // the mini window is being moved by the person (size held)
  SIZE mini_drag_size_{};
  POINT mini_grab_{};
  double mini_drops_ = 0;
  int engine_warns_ = 0;        // engine warnings written to cue.log for this file       // late or dropped frames when the mini player began (cue.log)
  RECT mini_keep_place(double ar) const;
  SIZE mini_client(bool smallest) const;
  void mini_settle();
  // the flight into the mini player and back, in three steps: 0 the picture breaks into pixels
  // where it is (and, out of the mini player, flies toward its old place), 1 out of sight while
  // the window takes its new size, 2 back in sight, landing (into the corner) as it comes sharp
  // ghost: the flight is a live picture of the window (FlightGhost) that shrinks or grows from
  // where the window was to where it lands, the window already there out of sight; from, to: the
  // picture's rects on screen. Without a ghost, the plain flight (out of sight while it changes
  // size, then a spring into the corner)
  struct MiniFx {
    bool on = false, entering = false, ghost = false; int stage = 0; double t0 = 0, rise = 0.14, dur = 0.45, hold = 0.08; RECT to{}, from{}, gto{};
    RECT here{};       // (a song on its way in) where the full player was: the still layer's place at the start
    double cell0 = 0;  // its pixels' size on screen then (the live picture's pixels start from it)
    bool still_tried = false;   // the engine asked for its picture of the window (a frame or two before the switch)
    bool still_back = false;    // and it answered (with a picture or not)
    double still_asked = 0;     // when
    uint64_t still_id = 0;      // the request's reply id
  } mini_fx_;
  bool music_cover_on_screen(const MusicView& v, double& x, double& y, double& side) const;
  FlightGhost ghost_;
  StillLayer still_;  // (a song on its way into the mini player) the full player as it was, gathering into the card
  uint64_t still_seq_ = 0;
  StageCover stage_cover_;  // black over the screen while full screen changes the window's size
  GrowCover grow_cover_;    // black over the window while it grows with a black picture (see grow_cover_wanted)
  double grow_cover_ready_at_ = -1;  // the glide landed and what is under the cover caught up
  bool corners_round_ = false;       // Windows rounds this window's corners (11; not 10, not maximized)
  RECT client_screen() const;  // the client area on screen
  bool cloaked_ = false;
  void set_cloak(bool on);
  SeekFade seek_fade_;
  void seek_soft(std::vector<std::string> cmd);
  bool step_seek_fade(double t);
  void cancel_seek_fade(bool restore = true);  // restore: the gain back to 1 (false: the caller takes it from where it is)
  void step_hidden_playback(double t);
  bool start_mini_fx(bool entering);
  void end_mini_fx(bool apply = true);  // apply: a switch still pending happens now (else it is dropped)
  void mini_switch(bool entering);  // the mini player on or off, the window at its new size  // false: no pixels (Windows' animations off, another effect running)
  bool step_mini_fx(double t);
  void mini_still(const mpv_event* e);  // (the still layer's picture, from the engine)
  WINDOWPLACEMENT mini_restore_{sizeof(WINDOWPLACEMENT)};
  void enter_mini();
  void exit_mini(bool animate);
  RECT mini_rect(double ar, int corner) const;
  RECT mini_place(int cw, int ch, int corner) const;  // corner: 0 top-left, 1 top-right, 2 bottom-left, 3 bottom-right
  int mini_corner() const;                      // the screen corner the mini window is nearest
  double mini_aspect() const;
  void set_pin(bool on);
  bool was_iconic_ = false;  // the last WM_SIZE minimized the window
  // back from the taskbar, the light comes in once Windows has brought the window home (17/11)
  static constexpr double kLightAfterRestore = 0.25;
  double light_wait_until_ = 0;
  double click_activated_t_ = 0;  // when a mouse click last activated the window (0: not by a click)
  double play_interval_ = 1.0 / 60;  // overlay uploads: a divisor of the refresh rate, at most ~90 Hz
  void refresh_display_rate();
  void arm_animation_timer();
  LARGE_INTEGER qpf_{}, qp0_{};

  // One upload in flight per layer. mpv copies the pixels when it executes overlay-add, which
  // can be a while after we queue it: the buffer it points at must stay untouched until its
  // reply arrives. Never reused, resized or freed before that.
  // Two buffers: the one the engine shows (it may keep reading it) and the one being sent.
  using Ov = OverlayBuffers;
  bool overlays_pending() const;
  void update_blur_cloud();
  std::string cloud_options_;
  FrameCadence cloud_cadence_;
  bool cloud_inflight_ = false;
  bool cloud_pending_ = false;
  std::array<Ov, PlayView::L_COUNT> ov_;

  static LRESULT CALLBACK wndproc(HWND, UINT, WPARAM, LPARAM);
  static LRESULT CALLBACK videoproc(HWND, UINT, WPARAM, LPARAM);
  LRESULT handle(UINT, WPARAM, LPARAM);

  double now() const;
  // The engine loads on its own thread after the shell's first paint (to avoid
  // loader-lock stalls during window creation). The UI thread touches mpv_ only after
  // WM_APP_ENGINE arrives (mpv_ok_), so nothing is shared while the worker writes.
  struct EngineCfg {
    int64_t wid = 0;
    double volume = 100;
    bool muted = false, log = false;
  } engine_cfg_;
  // what this PC can comfortably do (core/device_tier.h): read on the engine thread before the
  // engine's options (engine_device_, the engine thread's until WM_APP_ENGINE, like engine_cfg_),
  // then copied for the UI thread in on_engine_ready
  DeviceTier engine_device_, device_;
  // the shader warm-up (shader_warm.h, app_warm.cpp): asked once a session, at the home
  void sync_watch_drops();  // app_sync.cpp
  double sync_drops0_ = -1, drops_ = 0, delayed_ = 0, dec_drops_ = 0;
  // the film's frames lost so far: dropped by the picture's side, shown late, skipped by the decoder
  // (all three said by the engine as they change: App::on_property)
  double lost_frames() const { return drops_ + delayed_ + dec_drops_; }
  void warm_shaders_check();
  void warm_shaders_stop(const char* why);
  void warm_watch_drops();
  double warm_drops0_ = -1;
  std::vector<double> warm_drop_at_;  // the seconds in which a film lost frames beside it
  bool warm_retry_ = false;
  bool warm_held_ = false;
  void warm_hold(bool hold);
  bool warm_should_hold() const;
  HANDLE warm_proc_ = nullptr, warm_job_ = nullptr;
  double warm_t0_ = 0;
  int warm_looks_ = 0;
  bool warm_asked_ = false;
  HANDLE engine_thread_ = nullptr, engine_go_ = nullptr;
  bool engine_log_ = false, engine_failed_ = false;  // --log: routine steps too (see trace)
  bool maintenance_started_ = false;
  double open_started_ = 0;
  static DWORD WINAPI engine_main(void* self);
  bool start_engine();  // worker: load, create, set options, initialize
  void on_engine_ready(bool ok);
  void install_user_fonts();
  void start_maintenance();
  void write_input_conf(const std::wstring& path);
  void drain_mpv();
  void on_property(uint64_t id, const mpv_event_property* p);
  void on_client_message(const mpv_event_client_message* m);
  void on_file_loaded();
  void refresh_file_info();
  void ask_file_info();            // (1.5, 7/12: file_info_ask.h)
  file_info_ask::Round info_round_;
  void configure_audio_mode();
  bool audio_only_ = false, waveform_active_ = false, waveform_fallback_ = false;
  // music with a cover: the engine's cover track, whether the cover look is on screen, whether
  // it failed once for this file (then the spectrum alone), and whether the shader still has it
  int64_t cover_vid_ = 0;
  MusicScene music_scene_;  // the cover look's composition for this song (wide or tall)
  void music_album_queue();
  void music_fit_window();
  const MediaQueue::Item* queue_following() const;
  const MediaQueue::Item* queue_next_chosen() const;
  // shuffle (music): the deck of songs still to come this round, and the way back
  bool shuffle_on() const;
  void shuffle_reset();
  const MediaQueue::Item* shuffle_previous() const;
  mutable ShuffleDeck shuffle_;
  bool hidden_ = false;   // covered by another app's full-screen window (or on another desktop)
  int hidden_poll_ = 0;
  double peek_until_ = 0;  // a taskbar preview button was pressed: the peek shows Cue until then
  static constexpr double kPeekHold = 4;
  bool covered() const;
  void set_hidden(bool h);
  bool hidden_now() const { return hidden_ || IsIconic(hwnd_); }
  void sync_time_watch();
  std::string remote_folder_name(const std::string& path);  // (19l) the shell's name, from a worker, kept
  std::unordered_map<std::string, std::string> folder_names_;
  std::set<std::string> folder_names_asked_;
  bool time_watched_ = true, time_asked_ = false;  // (19f: the engine's clock followed, or asked for while hidden)
  double time_asked_at_ = -1;
  bool shape_wait_ = false;   // opened with Cue closed: out of sight until the film's shape is known
  void end_shape_wait();
  void update_music_idle();  // a film under a full-screen window: frames timed by the sound
  void update_music_rest();  // a song nobody can see: drawn the plainest way
  void send_music_scale(bool cover, bool sync);
  bool poll_slow_ = false;    // minimized: the poll at 4 Hz
  // the poll's pace (core/poll_pace.h): 30 a second while anything can change on screen, slower
  // when nothing can; any input, animation or engine event brings it back at once
  UINT poll_ms_ = 0;
  POINT poll_cursor_{INT_MIN, INT_MIN};
  double pointer_moved_at_ = 0;
  bool atmo_moving_ = false;
  std::vector<uint32_t> home_reach_old_;  // the eyes' corner before it is drawn again (what changed goes to Windows)
  uint64_t home_key_ = 0;  // the home's last whole frame (HomeView::eyes_only_key): later frames may redraw only the eyes  // the room's light or the accent still gliding to new colours
  void set_poll(UINT ms);
  void poll_fast();
  bool under_active_window() const;  // the home entirely covered by the window in front
  UINT play_pace(bool hidden) const;
  void fit_fullscreen();  // full screen fits its monitor again (resolution, scale, monitors changed)
  bool film_idle_ = false;    // a film under a full-screen window: video-sync=audio
  bool music_rest_ = false;   // a song minimized or covered: drawn the plainest way (1.4.1)
  bool music_scale_cover_ = false;  // the song's scaling was chosen for its cover (send_music_scale)
  // a song opened again (a new look): its sound fades out and back in through the engine's own
  // gain (volume-gain, dB), never the person's volume, so the reopen is a breath, not a cut
  double switch_gain_ = 1;
  void set_switch_gain(double g);
  void reopen_music();
  void reopen_song();           // the same song opened again at the same moment (behind pixels)
  bool cover_graph_live() const { return audio_only_ && waveform_active_ && cover_art_ && cover_vid_ > 0; }
  MusicFrame music_frame_ = MusicFrame::Scene;
  MusicView view_from_;
  double view_t0_ = -1;           // a glide between two framings, when it began
  MpvFraming framing_sent_{1e9, 0, 0};
  MusicView music_view_target() const;
  bool step_music_view(double t);          // a new look or composition for the playing song
  void frame_for_new_size(bool now);       // WM_SIZE: a song's framing for the new size, before the engine's window takes it
  bool music_reopening_ = false;  // the load in progress is that same song, opened again
  bool music_intro_ = false;
  bool last_was_music_ = false;   // the file before this one was a song (a song that follows keeps the UI)      // the next playback start reveals a new song through the pixels
  TaskbarButtons taskbar_;
  UINT taskbar_created_ = RegisterWindowMessageW(L"TaskbarButtonCreated");
  void taskbar_sync();
  void taskbar_command(UINT id);
  // cover_scene_: the music scene is on (either look: the words, the list, the framing);
  // cover_art_: it shows a cover (the file's, or Cue's tile), which the shader lifts and tilts
  bool cover_scene_ = false, cover_art_ = false, cover_fallback_ = false, cov_sent_ = false;
  int music_look_on_ = 0;  // the look the playing song was built with
  int64_t visual_cover() const { return cover_art_ ? cover_vid_ : 0; }
  void set_music_look(int look);
  void on_end_file(const mpv_event_end_file* e);

  void open(std::string path, std::vector<std::string> subs = {});
  // which of these paths are folders, without the window's thread touching the disk (see app.cpp)
  bool ask_attributes(const std::vector<std::wstring>& paths, std::vector<DWORD>& attrs,
                      std::function<void(const std::vector<DWORD>&)> late, DWORD wait_ms = 150);
  static bool attribute_askers_busy();  // four or more still waiting on a disk
  void kept_subs_for(const std::string& path);  // (1.5, 8/12) the subtitles Cue downloaded for it (sub_store.h)
  bool folder_kinds(const std::vector<std::string>& files, std::vector<char>& dirs, std::function<void(const std::vector<char>&)> then);
  // Explorer's hand-overs waiting: which are folders (asked once each), and an answer on its way
  std::unordered_map<std::wstring, char> launch_kinds_;
  bool pending_from_args_ = false;  // pending_open_ is what Cue was started with (a folder or a file, not yet known)
  bool launch_asking_ = false, launch_started_ = true;  // (started: this choice's first file was dealt with)
  uint64_t launch_ask_choice_ = 0;
  uint64_t open_choice_ = 0;  // the person's choices of what to open (a late answer for an older one is let go)
  void handle_files(const std::vector<std::string>& files, bool shell = false);  // shell: opened from Explorer ("open with", a double click): played now, never only listed
  void open_kinds(const std::vector<std::string>& files, const std::vector<char>& dirs, bool shell);
  MediaQueue queue_;
  void queue_refresh();
  void queue_clear();
  void queue_notice(const std::string& text,int result=0);
  std::string queue_notice_;
  uint64_t queue_notice_id_=0;
  int queue_result_=0;
  void queue_thumbnail_tick();
  std::shared_ptr<FileThumbnailJob> queue_thumb_job_;
  uint32_t queue_thumb_id_=0;
  bool queue_thumb_timer_=false;
  size_t queue_add(const std::vector<std::string>& paths, bool replace = false, bool only_new = false);
  std::string remote_verified_path_;
  void queue_play(uint32_t id);  // (in the card, through the cover's turn: flip_)
  struct FolderScan {
    std::atomic<bool> cancelled{false}, done{false};
    std::string path;
    bool replace=false, remote=false, limited=false, failed=false;
    uint64_t remote_epoch=0;
    std::vector<std::string> files;
  };
  std::shared_ptr<FolderScan> folder_scan_;
  struct FolderDrop { std::string path; bool replace = false; };
  std::deque<FolderDrop> folder_drops_;  // dropped folders waiting for the one scan slot
  static DWORD WINAPI scan_folder(void*);
  void queue_folder(const std::string& path, bool replace, bool remote = false);
  void start_folder_drop();
  void finish_folder();
  void go_home();
  void home_restore_place();
  void glide_home();
  bool grow_cover_wanted() const;
  void grow_cover_follow(const RECT& window);
  void step_grow_cover(double t);
  bool home_glide_pending_ = false;  // back home: the glide waits for the engine's window to go (try_hide_video)
  VideoShape last_shape_{};  // the last file's measure from the engine (see video_geometry_reply)
  int black_w_ = -1, black_h_ = -1;  // the size the black canvas was last painted at, while the home waits to enter
  void refresh_recents(bool check = true);
  void set_show_recents(bool on);
  // "apagar histórico" (1.4.2): undone from its own line while the ··· menu stays open
  void erase_history();
  void undo_erase();
  void erase_commit(bool closing = false);
  bool erase_pending_ = false;
  std::vector<RecentItem> erase_before_;
  std::vector<TrackSync> erase_syncs_before_;
  // (1.4.2, "mostrar uma pasta": app_home_folder.cpp) the folder on the home, read on a worker
  // (never while drawing): when it is chosen or turned on, when the home comes back, when Cue is
  // brought forward (at most every 5 s), when a drive comes or goes; gone, looked for every 15 s
  // while the home is in view. Nothing watches it in between
  home_folder::Scan home_dir_scan_;
  bool home_dir_read_ = false;   // an answer for the folder chosen now
  bool home_dir_slow_ = false;   // the first answer is taking a while: "lendo a pasta…"
  bool home_dir_busy_ = false, home_dir_again_ = false;
  unsigned home_dir_gen_ = 0;
  double home_dir_asked_ = -100;
  std::set<std::string> home_folder_fresh_;  // (normalized) the folder's files shown that Cue never opened
  // (1.4.2) with the recents hidden from the home, a folder chosen takes the column by itself
  bool home_folder_shown() const { return (store_.home_folder_on || !store_.show_recents) && !store_.home_folder.empty(); }
  void read_home_folder(bool force);
  void on_home_folder(struct HomeFolderJob* job);
  void on_home_folder_timer();
  void choose_home_folder();
  void set_home_folder_on(bool on);
  void forget_home_folder();
  void resolve_props();
  // timeline previews
  ThumbClient thumbs_;  // previews + film colour, decoded in a background helper process
  // (1.4.1) Windows' own "memory is low" signal: the helper goes while it lasts (its engine and
  // decoder's frames), and comes back 30 s after it ends; the light keeps its last colours
  HANDLE low_memory_ = nullptr;
  bool helper_memory_rest_ = false;
  double memory_checked_t_ = -10, memory_low_t_ = -100;
  int weak_pc_test_ = 0;           // (1.5, 7/12) --weak-pc-test 1, --weak-pc-test-before 2 (the framedrop as before)
  bool memory_low_test_ = false;  // --low-memory-test: the signal on for 20 s, 10 s in (checks)
  void check_memory();
  std::string thumb_path_;
  PreviewSession preview_;
  PreviewDispatch preview_dispatch_;
  uint64_t thumb_want_epoch_ = 0, thumb_shown_epoch_ = 0;
  int thumb_metrics_key_ = INT_MIN;
  double thumb_request_at_ = 0;
  double thumb_dispatched_at_ = 0;
  double thumb_interaction_at_ = -1;
  double thumb_want_ = -1, thumb_seek_t_ = -1;
  int thumb_shown_ = INT_MIN;
  int thumb_seek_key_ = 0;
  using ThumbImg = FrameCache::Image;
  FrameCache thumb_cache_;  // on-demand timeline frames, bounded by bytes and count
  double thumb_step() const;
  int thumb_key(double t) const;
  bool first_frame_ = false, reveal_pending_ = false, swallow_next_ = false;
  void reveal_play();
  void try_start_iris();
  void thumb_request(double t, bool local = true);  // t < 0: open for background colours
  bool thumb_show(int key, uint64_t epoch, bool cache_hit = true);
  void thumb_next();
  void thumb_store(std::vector<uint32_t>&& px, int w, int h, double sample_time);
  void on_thumb(ThumbMsg* m);
  void thumb_stop();
  unsigned recents_gen_ = 0;
  std::set<std::wstring> missing_;
  std::vector<std::string> shown_paths_;
  // the home list's pictures (see recent_thumbs.h): a film's frame is taken where it is left
  // (paused, closed, another file, and with the 5-minute save), in memory, written on a worker
  RecentThumbs recent_thumbs_;
  void on_home_thumb(RecentThumbResult* r);
  void film_left();  // a film was closed or replaced: its picture is taken again on the home
  std::vector<RecentThumbs::Want> home_pictures_;  // the shown entries' pictures still to read
  std::set<std::string> list_waits_for_;  // at the start: the shown entries whose pictures the list waits for
  bool engine_after_list_ = false;         // at the start: the engine loads once the list is in
  void release_engine();
  void want_home_pictures();  // asked only with the home on screen and no file on its way
  // The pictures Cue makes itself (a film's frame where it was left, a cover only the engine can
  // read): the timeline's own helper (already running after a film: no second process, nothing
  // to start), small frames at a keyframe, below normal priority, one file at a time, only on the
  // home, and given back to the player as soon as a file opens. Nothing is ever taken from the
  // engine that plays. The film just left goes first and at once; the others wait a moment.
  static constexpr uint32_t kHomeShotSessions = 0x80000000u;  // (never one of the player's)
  static constexpr double kListHold = 0.2;    // s the list may wait at the start for the pictures on disk
  static constexpr UINT kHelperRest = 60000;  // ms the preview helper may idle on the home before it goes
  struct HomeShot { std::string path; bool audio = false; bool now = false; };
  std::deque<HomeShot> home_shot_queue_;
  std::set<std::string> home_shot_tried_;  // normalized paths tried this session (a picture or none)
  HomeShot home_shot_now_;
  uint32_t home_shot_session_ = 0, home_shot_id_ = 0;
  bool home_shot_retried_ = false;  // no picture where it was asked: its start is tried once
  // (1.4.2) a picture that showed nothing (black): a few other places are tried (home_shot_retry_time)
  int home_shot_dark_tries_ = 0;
  double home_shot_first_ = 0, home_shot_dur_ = 0;
  bool home_shot_busy_ = false;
  // the home's "configurações": the player's Settings panel drawn over the home (see draw_home_settings)
  bool home_settings_ = false;
  void open_home_settings();
  void draw_home_settings(Canvas& c);
  bool home_settings_input() const { return home_settings_ && play_.over_home(); }
  bool home_shot_checking_ = false;  // a worker is asking the disk whether home_shot_now_ is there
  unsigned home_shot_check_seq_ = 0;
  std::unique_ptr<AsyncWorker> disk_checks_;
  void on_home_shot_check(unsigned seq, bool reachable);
  void begin_home_shot();
  bool home_started_helper_ = false;  // the helper was started for the home (it goes when done)
  double home_shot_asked_at_ = 0;
  double home_shown_at_ = -100;  // when the home last came in (the helper waits a moment after it)
  double home_shot_held_from_ = 0;  // when a waiting picture started to wait for the pointer to leave an entry
  void want_home_shot(const std::string& path, bool audio, bool now = false);
  void next_home_shot();
  void on_home_shot(ThumbMsg* m);
  void stop_home_shots();
  bool has_background_box_ = false;
  void save_state();   // debounced: sliders and drags do not write on every step
  void save_now(bool synchronous = false);
  HANDLE save_thread_ = nullptr;
  bool tracks_applied_ = false;
  void apply_media_tracks();
  void save_frame(bool with_subs);
  std::wstring last_frame_;  // the frame saved last, for the toast's folder button
  // frames being saved (18c): the engine writes each to a file in the temporary folder at once (the
  // frame on screen), a worker puts it in Pictures\Cue (a disk that may take seconds: OneDrive,
  // an external or network folder); the toast comes when it is there
  struct FrameShot { uint64_t request = 0; std::wstring temp, pictures, name; };
  std::deque<FrameShot> frame_shots_;
  uint64_t frame_shot_request_ = 1ull << 45;
  bool frame_written(uint64_t request, bool ok);
  void place_frame_shot(FrameShot shot);
  void finish_frame_shots();  // (closing: the frames still on their way, a moment for them)
  bool eof_ = false;         // paused on the last frame (play starts over)
  void set_ui_scale(int v);
  void apply_language(bool relayout);
  std::string sub_languages() const;
  void auto_subs();
  double sub_auto_at_ = -10;  // when Cue chose a film's subtitle itself (its echo is not a choice by hand)  // resolve and apply the interface language
  // ── (1.5, 9/12) the languages a film opens with (track_lang.h) ──
  // Biel: "o Cue está colocando minhas legendas em espanhol". A track the engine reported as on
  // more than a second after the opening counted as the person's choice, and its language as the
  // one for every film after: the sync's corrected copy, the subtitle taken again after a sound
  // change, the S key's first track, Cue's own return to an online version. Now only what the
  // person does is a choice (a row in the menu, the phone, a file loaded or dragged in, a version
  // picked online): it is noted when it is asked for (hand_*), and kept when the engine says it is on
  std::vector<std::string> my_languages() const;  // Cue's language, then Windows' region
  void read_track_langs();                        // every track's language (track_lang::read), the words read before included
  int64_t remembered_sub(const RecentItem* r);    // -1 nothing remembered, 0 none, >0 the track; -2 remembered and not here
  int64_t audio_open_ = 0;                        // the sound chosen as the film opened (its language decides the subtitle)
  int64_t hand_sid_ = -1, hand_aid_ = -1;         // a track asked for by the person (the engine's yes makes it theirs)
  std::vector<std::string> hand_sub_files_;       // subtitle files the person loaded (normalized), waiting to show up as tracks
  bool hand_sub_file_ = false;                    // a subtitle chosen by hand in this opening: Cue no longer switches it
  void note_hand_sub(int64_t sid);
  void note_hand_audio(int64_t aid);
  void remember_sub(const Track& t);
  void remember_audio(const Track& t);
  // the words of the tracks that say no language, or say two (text_lang.h): read away from the
  // window's thread once the picture is up, never more than once a track an opening
  void lang_check();
  std::vector<std::string> lang_checked_;
  uint64_t lang_job_ = 0;
  void lang_heard(uint64_t job, const std::string& film, const std::vector<std::pair<std::string, std::string>>& found);
  void set_language_pref(int lang);    // -1 automatic (follow Windows), else i18n::Lang
  // updates from GitHub Releases: checked every 3 days in the background, or when asked
  enum class Upd { Idle, Checking, Available, Downloading, Launching };
  Upd upd_ = Upd::Idle;
  ReleaseInfo upd_rel_;           // empty url: only the version is known (from a previous run)
  bool update_auto_attempted_=false, update_check_pending_=false;
  bool upd_manual_ = false, upd_install_after_check_ = false;
  int upd_pct_ = -1;
  void check_updates(bool manual);
  void start_update();
  void on_update(UpdateMsg* m);
  void show_update_state();
  void update_page();  // (1.5) an unsigned release: its page in the browser
  void say(const std::string& text);
  // (1.4.1) a manual update check's answer: in its own row while Settings is open over the home
  void update_reply(const std::string& text, bool ok = false);
  double upd_reply_until_ = -1;  // a short message wherever the person is (home or player)
  // the film's atmosphere: sampled from the preview engine (never the playback one)
  Ambient ambient_;
  ColorSmoother accent_sm_;
  LightFlow light_flow_;                        // the halo's zones: followed at their pace, a new shot on a spring (27/11)
  double light_every_ = 1.5;                    // film seconds until the next colour sample (LightFlow)
  FrameColors light_pending_{};                  // colours asked ahead, waiting for the film to get there
  double light_pending_t_ = -1;
  bool light_pending_on_ = false;
  double sub_dim_ = 1;
  // a song's opening waits (a moment, never the window) for its cover's read: the engine holds
  // the file at its preload hook while the window goes on drawing (see preload_step)
  uint64_t preload_hook_ = 0;
  bool preload_waiting_ = false;
  ULONGLONG preload_until_ = 0, preload_from_ = 0;
  void preload_step(bool give_up);
  // the first seconds of a song's opening, timed message by message (cue.log; see watch_song_open)
  double song_watch_until_ = -1, song_slowest_ = 0;
  int song_slowest_at_ = 0;
  std::string song_slowest_what_;
  void watch_song_open(UINT m, WPARAM w, double t0);
  void set_home_covers(bool on);  // the subtitle's colours under a panel (PlayView::wanted_subtitle_dim)
  Rgb accent_target_{255, 255, 255};
  double accent_k_target_ = 0;
  double accent_want_ = -1, accent_req_t_ = -10;
  ColourPace colour_pace_;  // the colours' interval follows what a sample costs this film (core/colour_pace.h)
  double accent_media_t_ = -1;
  bool thumb_for_accent_ = false;
  // music's light show: the engine's loudness for each audio frame (an astats filter on the
  // song's own filter chain), the cover's colours, and the motion they make
  MusicLight music_light_;
  AsyncSample light_sample_;
  std::shared_ptr<CoverJob> light_cover_job_;
  double bg_ready_t_ = -1;  // when the cover's colours arrived (the room's light fades in from then)
  bool bg_sent_ = false;
  std::shared_ptr<CoverJob> cover_job_;
  // The playing file's folder, listed on a worker (a network share or a sleeping disk can take
  // seconds): up next and a song's album wait for it, the window never does.
  struct FolderList { std::wstring dir; std::vector<std::wstring> names; std::atomic<bool> done{false}; };
  std::shared_ptr<FolderList> folder_list_;
  std::unique_ptr<AsyncWorker> folder_reader_;
  std::wstring deferred_folder_;
  bool folder_wait_ = false;  // up next / the album asked before the folder was read
  void list_folder(const std::wstring& dir);
  bool folder_names(const std::wstring& dir, std::vector<std::string>& out);
  double mono_k_ = 0;         // music in black and white: 0 colour .. 1 grey, eased
  bool mono_sent_ = false;
  bool step_mono(double dt);
  void set_music_mono(bool on);  // the song's cover inside black bars (from open)
  bool light_meter_ = false;     // the song has the meter (set when it was opened)
  bool light_found_ = false;     // the song has a cover (its accent lights the spectrum-only look)
  Rgb light_accent_{196, 198, 214};
  double light_k_ = 0;           // the show's fade
  Rgb light_pal_[8]{{150, 152, 168}, {150, 152, 168}, {150, 152, 168}, {150, 152, 168},
                    {150, 152, 168}, {150, 152, 168}, {150, 152, 168}, {150, 152, 168}};  // the cover's colours round it
  double light_kick_[4]{};       // the corners' light, kicked in turn by the beats
  int light_rings_ = 0;
  bool lit_sent_ = false;
  // song to song: the room's light keeps the last colours and crosses to the new cover's when
  // they are read (it used to go black and fade in again from nothing)
  bool room_kept_ = false;
  Rgb light_pal_from_[8]{}, light_pal_to_[8]{};
  double pal_t0_ = -1;
  // A song opening after a song: from the request until the engine has read the new file, the
  // picture on screen is still the last song's. Its shader passes (the wings' mask, the room's
  // light, the cover) and its framing stay as they were sent, instead of falling back for that
  // moment to the bare scene: the spectrum's wings, a black room, the picture unframed.
  bool music_gap_ = false;
  double music_gap_t_ = 0;
  std::string music_opts_;          // the music passes' part of the shader options, as last sent
  void begin_music_gap();
  void end_music_gap();
  void frame_plain();               // no framing in the engine (a film, or a song with no picture)
  // the last song's masked wings stay masked until the next song's own picture is up (its first
  // frames come a moment after the engine has read it)
  bool wing_hold_ = false;
  double wing_hold_t_ = 0;
  // A song's change in the card: the cover turns away edge-on as the old song breathes out, the
  // next one opens while it is turned, then turns in from the other side as it starts playing.
  struct CardFlip { int stage = 0; double t0 = 0, from = 0; uint32_t id = 0; } flip_;
  double flip_ry_ = 0;               // the turn (radians), added to the cover's tilt
  bool card_flip_ok() const;
  bool card_drawn() const;
  bool survey_wanted() const;  // the survey's card on the home (see answer_survey)
  void answer_survey(bool yes);   // the card shows a cover Cue draws (the spectrum-alone look)
  bool sync_card_art();
  bool step_card_flip(double t);
  // The turn drawn by Cue itself (cover_turn_window.h): stages 1 away, 2 at the edge and turning
  // in, 3 flat and waiting for the engine's picture, 4 the engine's cover back, 5 fading out.
  // Falls back to the engine's own turn (flip_ry_ alone) when the window cannot be made.
  bool list_side_seen_ = false;      // Centre: the list was open beside the cover at the last frame
  double centre_below_seen_ = -1;    // Centre: the words' height under the cover at the last frame
  CoverTurnWindow turn_;
  bool turn_on_ = false;             // this flip is the window's
  double cov_hide_ = 0;              // the engine leaves the cover out (> 0) and this much of its shadow
  double turn_restart_t_ = -1;
  RECT turn_cover_{};                // the cover on screen when the turn began (a moved window ends it)
  std::shared_ptr<CoverArtJob> card_art_, next_art_;  // the cover in the card, and the next song's
  std::string card_art_path_;
  uint32_t next_art_id_ = 0;
  struct Ahead { uint32_t id = 0; std::shared_ptr<CoverArtJob> job; } ahead_next_, ahead_prev_;  // the songs either side, read ahead
  void card_art_prefetch();
  bool card_cover_screen(RECT& cover, RECT& clip) const;
  bool step_card_turn(double t);
  void end_card_flip(bool play_pending);  // at once; a song still waiting for the turn opens (or not)
  void queue_play_now(uint32_t id);
  SingleInstance* instance_ = nullptr;
  Rgb backdrop_sent_{0, 0, 0};  // the window's colour around the music's picture (the engine's background-color)
  bool backdrop_known_ = false;
  double veil_sent_ = 0;
  Rect list_cover_seen_{};
  bool edge_sent_ = false;  // the music picture's soft edges toward the window's black
  double light_latency_ = 0.25;  // how far the meter runs ahead of the speakers
  bool step_music_light(double dt);
  // the lock screen's and the volume flyout's media card (Windows' media controls)
  MediaControls media_controls_;
  // "Skip intro": the parts from the chapters' names, and for an episode without them, from its
  // sound, compared with another episode of the show (sound_parts.h)
  SoundFinder sound_finder_;
  // (1.5, Biel 6/12; track_mix.h) a recording in parts whose first track may already hold the
  // others: the first plays alone while the sound helper compares them (mix_answer)
  TrackMixFinder track_mix_finder_;
  struct MixWait { uint64_t gen = 0; std::string path; std::vector<int64_t> parts; double at = -1; };
  MixWait mix_wait_;
  void mix_answer(const TrackMixFinder::Answer& a);
  std::vector<SkipPart> sound_parts_;
  int sound_state_ = 0;  // 0 not looked at yet, 1 waiting to ask, 2 done, 3 being looked up (look_up)
  double sound_due_ = -1;
  int sound_tries_ = 0;
  void refresh_skip_parts();
  // (1.4.2, "sincronia") the subtitle's timing, kept per track, and the automatic that hears the
  // film to set it (app_sync.cpp; the helper and its arithmetic in sub_sync.h)
  SubSyncer sub_syncer_;
  struct SyncRun {
    uint64_t id = 0;
    std::string path, track;  // the film and the track (sync_key) it was asked for
    bool asked = false, whole = false, by_key = false;  // by_key: the `a` key (says when it is not sure)
    bool touched = false;     // the person moved the delay meanwhile: their choice stands
    std::string print;        // what the track was when it was asked (sub_sync_cache.h)
    double t0 = 0;            // (1.5) when it started listening: cue.log says how long it took
  } sync_run_;
  bool sync_running_ = false;
  uint64_t sync_seq_ = 0;
  std::string sync_track_;     // the track whose timing is on now ("" none)
  bool sync_text_ = false;     // its kind was known as text (it comes a moment after the track)
  int sync_phase_ = 0;         // as PlayInput::sub_sync_phase
  double sync_speed_ = 1;      // sub-speed as set
  double sync_expect_ = NAN;   // a sub-delay we set ourselves (its echo is not a choice)
  std::set<std::string> sync_tried_;  // tracks heard on their own this session (path + track)
  struct SyncUndo {
    bool ok = false;
    std::string path, track;
    bool had = false;          // the track had a timing of its own before
    TrackSync before;
    int64_t sid = 0;           // the track to go back to when a corrected copy took its place
    std::string copy;          // that copy (its track is removed)
  } sync_undo_;
  // (1.5, 8/12) the subtitle's notices in words (App::sub_notice): when the last was shown, and the
  // film whose subtitle was said set right (once a film)
  static constexpr double kSubNoticeGap = 30;   // s
  static constexpr double kSubFixedSaid = 1.0;  // s the lines moved, at least, for "legenda acertada"
  double sub_notice_at_ = -1e9;
  std::string sub_fixed_film_;
  void sub_notice(const char* words);
  std::string sync_key(int64_t sid) const;   // "file:<path>" / "id:<n>:<lang>"; "" none
  const Track* sync_sub() const;              // the subtitle track shown
  TrackSync* sync_entry(const std::string& track, bool create);
  void sync_track_changed();
  void sync_schedule();
  void sync_view();
  void sync_set(double delay, double speed);
  void sync_start(bool asked, bool whole, bool by_key);
  void sync_look();
  void sync_cancel();
  void sync_answer(SubSyncer::Answer* a);
  // (1.5) subtitles found online (app_online.cpp; the network in sub_online.cpp, the rules in
  // core/sub_fetch.h): looked for on their own once the person said yes, or from the menu
  struct Online {
    uint64_t gen = 0;          // the look under way or last answered (a new film or look: a new one)
    std::string film;          // the film it is for
    bool looked = false;       // this film was looked for already (on its own: once)
    bool apply_best = false;   // the answer's best is fetched and put on (on its own, or the notice's yes)
    bool fetching = false;
    bool auto_pick = false;    // the version being fetched is Cue's choice (the best, on its own)
    std::vector<sub_fetch::Candidate> list;
    std::map<int64_t, std::wstring> got;  // by the service's file id: where it was written (fetched once a film)
    int chosen = -1;
    // (1.5, B2) the version on now was Cue's own choice; the day's downloads left after the last
    // fetch; the second try (once a film): the first version and the second
    bool by_cue = false;
    int remaining = -1;
    int first = -1, second = -1;
    bool back = false;
    double asked_at = -1, fetch_at = -1;  // (1.5) when the look and the download began: their times in cue.log
  } online_;
  std::string since_text(double at) const;
  void online_film_opened();   // a new film: nothing found yet, the row as this film allows
  void online_consider();      // its tracks known: look on its own, or ask the first time
  void online_search(bool apply_best);
  void online_auto_changed(bool on);  // (1.5, 12/12) "auto" turned on: at once, as opening the film would
  sub_fetch::Why online_why(std::string* heard = nullptr) const;
  void online_pick(size_t index);
  void online_put(const std::wstring& file);
  void online_unsure(const std::string& track);  // (1.5, B2) the sync, the whole film heard, still not sure
  void online_answer(WPARAM kind, LPARAM p);
  void online_view();          // the menu's rows as the state says
  bool online_can() const;     // this film could look (the key, a file on this PC, a language)
  // (1.5) the person's own OpenSubtitles account (sub_account.h): the session from Windows'
  // Credential Manager, the login from the account's page, "sair"
  struct Account {
    sub_account::Session session;  // signed in when valid()
    sub_account::Gate gate;        // refusals in a row: the next try waits
    uint64_t gen = 0;              // the login under way
    bool working = false;
    bool loaded = false;           // looked for in the Credential Manager already
    bool limit = false;            // the day's downloads without an account used (till Cue closes, or signed in)
    int pending = -1;              // the version the limit stopped: fetched again once signed in
    bool tried_email = false;      // the last try's name looked like an e-mail (refused: "use o nome de usuário")
    double asked_at = -1;          // (1.5, 5/12) when the login was sent: its time in cue.log
    // (1.5, 5/12) an answer that came back before "entrando…" was seen: held a moment (kShown), so
    // the word doesn't only flash; its token is wiped if the window closes meanwhile
    std::unique_ptr<sub_online::LoggedIn> held;
    static constexpr double kShown = 0.8;
  } account_;
  wchar_t typed_high_ = 0;         // a character typed in two halves (WM_CHAR's surrogates)
  void account_load();
  void account_login();
  void account_logout();
  void account_answer(LPARAM p);
  void account_told(std::unique_ptr<sub_online::LoggedIn> l);  // the answer shown on the page
  void account_view();
  void account_tick();             // the wait after refusals, counted down on the page
  void account_paste();
  void caps_refresh();  // (1.5, 5/12) Caps Lock read for the account page
  void sync_undo();
  void sync_mode(bool automatic);
  void sync_delay_changed(double v);
  void sync_dress_copies(std::vector<Track>& subs, int& external);
  std::string sync_print(const std::string& track) const;  // what a track is now (sub_sync_cache.h), "" unknown
  bool sync_due(const std::string& track);   // the automatic may look at this track on its own
  void sync_tidy();                          // the corrected copies' rotation (at start)
  // the skip's passage: picture and sound dim out (0.16 s), the jump, then back (0.24 s) once the
  // engine plays again. Only the engine's own brightness and gain move: nothing is drawn.
  int dip_stage_ = 0;  // 1 out, 2 waiting for the new place, 3 in
  double dip_t0_ = 0, dip_to_ = 0;
  void skip_to(double t);
  void step_dip(double t);
  void end_dip();
  void sound_looked_up(const SoundFinder::LookUp& r);
  void sound_tick();
  std::string sound_partner();
  bool media_attached_ = false;
  std::string media_key_;        // file whose card words were parsed
  bool media_words_audio_ = false;
  std::shared_ptr<CoverJob> media_cover_job_;
  std::shared_ptr<CardStillJob> media_still_job_;
  std::string media_title_, media_sub_;
  double media_still_due_ = -1;  // a film: when to take its still (in memory, see media_still_request_)
  int media_still_tries_ = 0;
  uint64_t media_still_request_ = 1ull << 47;  // reject screenshots from an earlier file
  void media_sync();
  PlaybackWarmup background_warmup_;
  bool atmosphere_sampled_ = false;
  bool background_ready(double delay = PlaybackWarmup::kDelay) const;
  bool atmosphere_ready() const;
  void reset_atmosphere(bool keep_music_light = false);
  void sample_atmosphere(const std::vector<uint32_t>& px, int w, int h, double sample_t = -1);
  void light_pending_check();
  void apply_frame_colours(const FrameColors& fc);
  bool step_atmosphere(double dt);
  // the welcome's second screen: the window's halo in its little scene's colours (and its fade
  // out afterwards, on the home); true while it moves
  bool step_welcome_light(double dt);
  bool welcome_lit_ = false;  // the halo is the welcome's (until it has faded)
  void welcome_size();  // the welcome laid out for the window, with each interface size's scale in it
  double atmo_t_ = 0;
  // the window follows the content: portrait video -> portrait window, landscape -> landscape
  int64_t vid_w_ = 0, vid_h_ = 0, vid_rot_ = 0;
  MediaGeometry media_geometry_;
  bool geometry_query_pending_=false;
  bool geometry_query_dirty_=false;
  void request_video_geometry();
  void video_geometry_reply(const mpv_event* event);
  bool open_timed_ = false;     // the song's opening time logged
  // a song's artist, for the home's list: asked without waiting (a read that waited for the engine
  // held the window while the engine opened the sound, 70 ms at times)
  uint64_t artist_request_ = 1ull << 40;
  std::string artist_path_;
  bool song_audio_seen_ = false, song_cover_seen_ = false;
  // the "video ..." line of cue.log: its codec and pixel format asked for, not waited for (four reads
  // that waited for the engine held the window 40-60 ms as a song opened)
  uint64_t hw_log_request_ = 1ull << 41;
  // --log: where the engine puts the picture in the window during a transition (osd-dimensions'
  // margins: above 0, black between the picture and the window's edge)
  uint64_t rect_log_request_ = 1ull << 42;
  // the codecs the engine can decode (its decoder-list, read once): a track it cannot decode (an
  // iPhone's spatial sound, Apple Positional Audio) is never put in a mix of tracks, which would
  // keep the whole file from opening
  static constexpr uint64_t kReplyDecoders = (1ull << 43) + 1;
  std::vector<std::string> decoders_;
  bool can_decode(const Track& t) const;
  std::string rect_log_what_;
  void trace_video_rect(const char* what);
  int hw_log_parts_ = 0;
  std::string hw_codec_, hw_profile_, hw_pix_;  // (cue.log: a song's opening, step by step)
  VideoShape early_shape_{};  // the film's shape from its file, before its first picture (0: unknown)
  bool geom_done_ = true;          // this file's adaptation already happened (or is not wanted)
  bool user_sized_ = false;        // the person resized during this media: respect it
  bool auto_portrait_ = false;     // the current portrait shape came from us
  bool in_sizemove_ = false;
  SIZE sizemove_start_{0, 0};
  bool film_centre_ = false;      // (1.4.1) this file came from the home: its window grows from the screen's centre
  double pending_ar_ = 0;          // decided while fullscreen: applied on the way out
  SIZE landscape_size_{0, 0};      // last landscape window size, to come back to
  // kind: 0 a shape change, 1 growing into fullscreen, 2 coming back out of it
  struct GeomAnim { bool on = false; RECT from{}, to{}; GlideClock clock; double dur = 0.26; int kind = 0; } geom_;
  double geom_end_t_ = -10;    // when the last window glide landed
  double first_frame_t_ = -1;  // when this file's first frame was up
  bool window_settled() const;  // the window has its shape for this file (the iris may open)
  void begin_fullscreen_motion();
  // fullscreen zoom, drawn by the compositor (see begin_fullscreen_motion)
  struct FullscreenZoom {
    bool entering = true, animate = true;
    double t0 = 0, ready_at = -1, video_ar = 16.0/9.0;
    bool rect_mid = false;
    RECT monitor{}, from{}, to{};  // screen coordinates
  } fz_;
  // fullscreen snap: uniforms of the video shader (see step_fullscreen_transition)
  struct Snap {
    bool on = false, was_on = false, subs_hidden = false, subs_were = true;
    double dark = 0, px = 1, gray = 0;
  } snap_;
  // moving the subtitle: the film pauses and goes grey under it (0..1), and plays on after
  // the grey spreads from the subtitle in a ring of pixel blocks; on release the colour comes back
  // the same way from where it was left. The subtitle itself is lifted a little (sub-scale).
  struct SubFx { bool on = false; double t_in = -1, t_out = -1, ax = .5, ay = .5, bx = .5, by = .5; } subfx_;
  Spring sub_lift_ = [] { Spring k = Spring::rd(0.30, 0.58, 0.0004); k.snap(1.0); return k; }();  // sub-scale
  std::string sub_scale_sent_ = "1.000";
  bool sub_edit_resume_ = false;
  bool step_sub_fx(double t, double dt);
  double scale_for(int cw, int ch, int choice) const;  // DPI + window + choice
  double play_scale(int choice) const;                 // the player's: portrait and music framed close raise it
  int overlay_corner() const { return corners_round_ ? MulDiv(8, (int)dpi_, 96) : 0; }  // (1.5, 10/12) the overlays keep the window's rounded corners
  double view_scale() const;  // the player's view: the home's scale over the home, the player's otherwise
  double play_scale_from(double base, int choice) const;  // (1.4.2) the same, from a given interface scale
  void rescale();   // a new interface scale: laid out again as for a new size
  void relayout();  // the window's size or scale changed: everything measured in them, music's framing too
  void refresh_ui_scale();
  std::pair<double, double> sub_center_out() const;
  void set_snap(double dark, double px, double gray);
  void snap_subtitles(bool hide);
  void end_snap();
  int logged_fs_stage_ = -1;
  double video_aspect() const;
  void settle_fullscreen_motion();
  void maybe_adapt_window();
  void decide_window();
  void release_open_subs(double t);
  std::string video_sync_ = "display-resample", hwdec_;
  bool logged_hw_ = false;
  double hw_log_t_ = 0;
  void adapt_window(double ar);
  RECT film_window_rect(double ar) const;
  RECT home_default_rect() const;
  double sub_ref_h() const;  // (1.4.1) the picture of the window Cue opens in, here: 0 in the mini player (its own rule)
  double sub_q_ = 1, sub_font_factor_ = 1;  // (1.4.1) sub-scale = the style's factor (sub_style_props) x the lift and the mini player's floor
  void send_sub_scale();  // (1.4.1) the engine's sub-scale now (the lift, the mini player's floor): the line spacing follows it
  bool shell_batch_more_ = false, shell_batch_listed_ = false, shell_batch_cold_ = false;
  static constexpr double kShellBatchGap = 0.6, kShellBatchCold = 1.5;  // (s) one Explorer selection's hand-overs
  double shell_batch_t_ = -10;  // when Explorer last handed files over (a selection opened at once arrives one by one)
  void animate_window_to(const RECT& r);
  void step_geom(double t);
  RECT window_rect() const;
  void save_position(bool finished = false);
  void apply_style(bool live = false);
  std::map<std::string, std::string> prop_name_, applied_;
  void run_actions();
  void upload_overlays();
  void remove_overlays();
  void ensure_anim();
  void frame();
  void kick();
  bool fine_timer_ = false;                      // input arrived: draw now, not on the next timer tick
  void on_play_mouse(int x, int y);
  void make_cursors();
  void schedule_wake();
  void toggle_fullscreen();
  void toggle_maximize();
  void begin_window_drag();
  void update_cursor(double t);
  void release_video_window();
  void let_go_if_released();  // (1.5) a held control whose release never came
  void try_hide_video();
  void shutdown_engine(DWORD max_ms);
  void step_light_out();
  void fine_clock_for_light();  // the halo's last frames on the way out of the Cue
  double light_out_t_ = 0;
  void quit_now();
  bool closing_video_ = false, hide_video_pending_ = false, closing_app_ = false;
  double hide_video_since_ = 0;
  bool home_enter_pending_ = false;  // black during the return glide; home fades in at its final size
  // Esc / close: the picture closes in the pixel iris and the sound breathes out, then the engine
  // stops and the home comes in (see close_to_home)
  bool home_closing_ = false, close_stopped_ = false, close_gain_pending_ = false, close_hid_subs_ = false;
  bool open_hid_subs_ = false;  // a film's subtitles held until its picture opens (release_open_subs)
  double close_gain_ = 1;
  // the close's sound: its own fine timer from when Esc was pressed (it used to step once a
  // picture frame, a fifth of the level at a time: a crackle as the song left; 28/11)
  double close_t0_ = -1;
  static constexpr double kCloseSound = 0.22;  // (the closing iris' own length)
  void step_close_gain();
  void load_soft(const std::string& path, bool sounding);
  void close_to_home();
  void stop_to_home();
  bool step_close_to_home(double t);
  void cancel_close_to_home();
  bool resume_keyframe_ = false;  // this film resumes at a keyframe: precise seeking comes back once it plays
  bool clock_fixed_ = false;      // this film's video-sync is chosen (film_clock): it stays until the next file
  // the volume glides to where it was asked (set_volume): an instant jump of the engine's gain
  // cut the wave in one step, a click (a slider drag: a row of them)
  void set_volume(double v);
  void step_volume();
  VolumeGlide vol_glide_;
  double vol_to_ = -1, vol_now_ = -1, vol_settle_until_ = 0;
  bool vol_gliding_ = false;
  bool interp_sent_ = false;      // the engine's interpolation as last sent (starts "no", see start_engine)
  HWND mpv_win_ = nullptr;
  void set_title(const std::string& t);
  void set_edge_highlight(bool on);
  void apply_theme_frame();
  void apply_window_corners(bool force = false);
  void key(const std::string& k, bool shift, bool ctrl);
  void mouse_wheel(WPARAM keys,LPARAM screen_point);
  // the phone remote (src/win/remote_server, src/ui/remote_view)
  RemoteServer remote_;
  RemoteScene scene_;
  std::string remote_code_;
  double remote_pair_deadline_ = 0;
  int remote_timer_ = 0;               // 0 off, -1 the end of this episode, else minutes
  double remote_timer_end_ = 0;
  double what_until_ = -1;             // "what did they say?": subtitles shown until here
  int64_t what_sid_ = 0;               // ... then given back as they were
  bool what_vis_ = true;
  double what_restored_at_ = -10;      // its own echo is not the person's choice
  std::shared_ptr<FileThumbnailJob> next_thumb_job_;
  bool next_thumb_requested_ = false;
  bool next_auto_ = false, next_cancelled_ = false;
  uint64_t folder_queue_rev_ = 0;  // (1.5) the folder's rows shown in the queue: their own revisions
  void folder_queue_show();
  // (1.5, 6/12: "a fila já vem com o resto da pasta") the series of a film opened from a folder, in
  // order (remote::series_files: the same order "a seguir" follows), the playing one among them;
  // shown as the queue's rows (QueueEntry::kFolderFirst + index), to play any of them
  std::vector<std::string> folder_series_;
  std::vector<uint32_t> folder_row_ids_;               // (each row's id, as folder_series_)
  std::map<std::string, uint32_t> folder_ids_;         // a file's row id while Cue is open
  uint32_t folder_next_id_ = QueueEntry::kFolderFirst;
  uint32_t folder_id_of(const std::string& path);
  int folder_index_of(uint32_t id) const;
  std::string folder_shown_;  // (the series the rows show, joined: shown again only when it changes)
  bool folder_advance_ = false;  // this file was opened by auto-play from the folder (a failure skips it)
  int next_count_ = -1;
  bool media_idle_ = false;
  // (1.5, 13/12, tarde) a file that would not open was skipped and the next one asked for: the
  // engine's "idle" from the failed one still arrives after that ask, and was taken as the end of
  // everything (home, the list let go, the folder's songs as an album). Until the next file loads
  // (or ends, or a long while passes), that idle is not a reason to go home.
  double skip_hold_until_ = -1;
  EpisodeAdvance next_advance_;
  bool queue_next_episode();
  std::string next_ep_;                // the next file of this series, or ""
  uint32_t next_pick_ = 0;             // (1.5, 12/12) the list's "next": the one N and the song's end play
  double remote_toast_at_ = -1000;
  int remote_ticks_ = 0;
  bool remote_start();
  void remote_stop(bool tell_phones);
  void remote_tick();
  void remote_publish();
  void remote_events();
  void remote_command(const remote::Command& c);
  uint64_t remote_queue_revision_=~uint64_t(0),remote_queue_epoch_=0;
  struct RemotePathJob {
    remote::Command cmd;
    std::string source;
    uint64_t epoch = 0, open_epoch = 0, add_epoch = 0;
    bool allowed = false;
    // the PC chose this file (an item of its queue, or the next episode it found): the phone
    // only picks it, so it plays from any folder; the shared folders guard what the phone opens
    bool from_pc = false;
    std::atomic<bool> done{false}, cancelled{false};
  };
  std::unique_ptr<AsyncWorker> remote_path_worker_;
  std::deque<std::shared_ptr<RemotePathJob>> remote_path_jobs_;
  uint64_t remote_path_epoch_ = 0, remote_open_epoch_ = 0, remote_add_epoch_ = 0, remote_media_epoch_ = 0;
  void remote_validate(remote::Command cmd);
  void remote_paths_ready();
  void remote_boot();
  void remote_roots();
  void remote_progress();
  void remote_default_folders();
  std::vector<RemoteChip> remote_chips() const;
  void open_remote_scene();
  // every audio track at once (a recording in parts: game, microphone, voice chat)
  bool amix_ = false;
  void set_audio_mix(std::vector<int64_t> ids, bool remember);
  std::vector<int64_t> all_audio_ids() const;
  void apply_chapters();
  std::vector<Chapter> chapters_all_;  // the engine's list for this file (shown only when Settings allow)
  void select_audio(int64_t id);
  void add_audio_file();
  void add_sub_files(const std::vector<std::string>& files);
  void adopt_added_audio();
  bool change_audio_graph(const std::string& graph, int64_t single_track);
  struct AudioSwitch {
    int stage = 0, retries = 0;
    double at = 0, position = 0;
    bool paused = false, dirty = false;
    bool opening_mix = false;  // restore saved video audio with the fullscreen visual transition
    bool reopen = false;  // music: the song is opened again at the same moment, not rebuilt
    std::string graph;
    int64_t track = 0;
  } audio_switch_;
  bool step_audio_switch(double t);
  void audio_switch_restart();
  void cancel_audio_switch();
  int64_t sid_reselect_ = 0;  // a subtitle track taken again after an audio change
  void select_subtitle(int64_t id);
  void subtitle_selection_reply(uint64_t request, int error);
  void set_subtitle_visibility(bool visible);
  void refresh_subtitles();
  int64_t aid_reselect_ = 0;  // a track being chosen again after a mix (its passing "no" is ignored)
  // the sound device (16/11): the engine's output in use ("" none), the track that last played,
  // whether the output was lost while a file played, and the tries since
  std::string ao_;
  int64_t audio_want_ = 0;
  bool audio_lost_ = false, audio_devices_seen_ = false;
  int audio_tries_ = 0;
  void recover_audio();
  // (1.5) Windows' default sound output, as it was the last time it was looked at: a change in
  // the list of outputs that leaves it where it was (a screen's HDMI sound waking or sleeping,
  // another device paired) does not reopen the film's sound (app_measure.cpp)
  std::wstring default_output_;
  bool default_output_changed();
  // (1.5) the start, the minute's use and a change of screen scale, said in cue.log (app_measure.cpp)
  double engine_dll_ms_ = -1;         // mapping libmpv-2.dll (written by the engine thread before WM_APP_ENGINE)
  double window_drawn_at_ = -1;       // the window shown and painted once
  // (1.5, 7/12, Biel: "tem alguma oportunidade de melhorar o tempo de abertura?") the first file's
  // way from the start: when the engine was ready and when the file was asked for (said once, at
  // its first picture: app.cpp); a start with a film showed 0.8 s between the two
  double engine_ready_at_ = -1, first_open_at_ = -1;
  bool first_open_said_ = false, pending_from_start_ = false;
  bool startup_said_ = false;
  void say_startup(bool engine_ok);
  struct UsageClock { ULONGLONG cpu = 0; double at = -1; int states[6] = {}; int battery = -1; double lost = -1; std::string lost_path; } usage_;
  void usage_tick();
  struct DpiChange { double at = -1; UINT from = 0, to = 0; double from_s = 0, handler_ms = 0; int sizes = 0, scales = 0; } dpi_change_;
  void dpi_change_settled();
  void clear_audio_mix();
  void pick_subs_only(const RecentItem* r);
  void subs_at_open(const RecentItem* r);  // the remembered subtitle, the series', or Cue's own
  int size_wheel_ = 0;  // ctrl + wheel, summed until a notch
  bool pinned_ = false;  // always on top (this session)
  void toggle_pin();
  void say_ui_size();
  // while the pairing scene is up the film waits, in black and white
  bool scene_paused_ = false;
  double gray_ = 0, gray_target_ = 0, gray_last_ = -1;
  void scene_gray(double t);
  // (1.5, 7/12) the film's picture, the "imagem" panel's: its light, contrast, colour and detail
  // (picture_adjust.h). It belongs to the film and stays for the next one of the same folder (a
  // series' next episode); a film from another folder starts at the default ("usar como padrão")
  PictureSteps picture_;
  std::string picture_folder_;
  double picture_live_[4] = {NAN, NAN, NAN, NAN};  // a slider under the hand: its level between steps
  bool picture_compare_ = false;  // the original, while the panel's button is held
  PictureGlide picture_glide_;
  PictureSent picture_sent_;
  double dip_dark_ = 0;  // the skip's passage through black (step_dip), given to the engine with the picture
  double gray_k_ = 0;    // the pairing scene's grey (scene_gray), the same
  PictureLevels picture_aim() const;
  void picture_for_file();
  void picture_changed();
  bool step_picture(double dt);
  void send_picture();
  std::vector<std::string> remote_devices_;  // phones connected now, by name
  double remote_peek_want_ = -1;              // a phone's wheel points here (its preview)
  int remote_peek_sent_ = INT_MIN;
  bool remote_preview_pending() const;
  void remote_peek(double t);
  void remote_peek_send();
  // "saiu do forno": once, after an update, over the home
  Overlay news_host_;
  NewsView news_;
  bool news_due_ = false;
  void show_news(bool asked = false);
  void close_news_line();
  void remote_scene_action(RemoteAction a);
  void find_next_episode();
  void end_what(bool restore);
  void mouse_button(int which, bool down, int x, int y);  // coordinates at the event, in Play mode
  POINT cursor_client() const;
  void log(const std::string& msg);
  double seek_goal_ = -1;     // where the arrows' last step was asked to land (see seek_landed)
  int seek_goal_tries_ = 0;
  uint32_t seek_serial_ = 0;
  Rgb strip_light_{0, 0, 0};
  static constexpr double kLightPushInterval = 1.0 / 30;  // the music light's pace to the engine
  double light_push_t_ = -10;
  // this PC's address on the network, looked up on a worker (Windows' list of adapters can take a
  // good part of a second): the remote control's scene opens on the last one found, and the
  // worker's answer corrects it (15/11: opening the remote made the window hitch)
  struct LanLookup { std::mutex mu; std::string ip; bool busy = false, known = false; };
  std::shared_ptr<LanLookup> lan_ = std::make_shared<LanLookup>();
  void lan_refresh();
  std::string lan_now();  // the strip's room light at its picture's right edge (see update_blur_cloud)
  double seek_offset_ = 0;    // this file's hr-seek-demuxer-offset (s); 0: the engine's default
  void seek_landed();
  void seek_landed_at(uint64_t request, double at);  // (1.5, 7/12: the answer to seek_landed's question)
  uint32_t landed_serial_ = 0;   // the step whose restart asked
  uint64_t landed_request_ = 0, landed_seq_ = 0;
  void trace(const std::string& msg);  // a routine step: written only with --log
};
