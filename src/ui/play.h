// Playback UI: everything drawn over the video. The video is the interface;
// this layer appears only when the mouse moves and leaves after 2 s.
#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>

#include "../core/audio_mode.h"
#include "../core/cover_turn.h"
#include "../core/model.h"
#include "../core/picture_adjust.h"
#include "../core/skip_parts.h"
#include "../core/media_info.h"
#include "../core/subtitle_selection.h"
#include "anim.h"
#include "queue_view.h"
#include "chrome.h"
#include "gfx.h"
#include "blur_cloud.h"

struct PlayInput {
  int w = 0, h = 0; double s = 2;
  bool fullscreen = false;
  // (1.4.2, Biel 26/11) an edge of the window held: the interface's scale holds until it is let
  // go, but the menus are laid out in the one the window will have then (0: not sizing), so they
  // fit the window as it is at every step, as if opened at that size
  double sizing_s = 0, sizing_base = 0;
  // (1.4.2, Biel 26/11) the smallest pixel the home's Settings, a sheet across, may take before it
  // turns into a column instead: the smallest interface size's, on this screen (0: no floor)
  double home_floor_s = 0;
  // (1.5, Biel 8/12) the small and the standard interface sizes: from 2 up, whole art px only
  // (whole_size in ui_scale.h), in the menus and lists that step down from the interface's own
  // scale and in the words music sets larger than the type, as in the bar
  bool whole_px = false;
  bool paused = false;
  bool audio_only = false;
  double time = 0, dur = 0, volume = 100;
  double preview_aspect = 0;  // current file's display aspect, known before its first thumbnail
  double sub_ref_h = 0;  // (1.4.1) the picture height the subtitles were designed at, on this screen (subtitle_typography_scale)
  bool previews_off = false;  // no pictures to come (the helper resting, or this file failed): the timeline's tip is the time alone
  bool muted = false;
  std::vector<Track> subs, audios;
  std::vector<Track> all_audio;  // (every sound track, also one the engine cannot play: audios lists only those it can)
  std::vector<Chapter> chapters;  // in order of time (the engine's chapter list)
  uint64_t chapters_revision = 0;
  // the parts a viewer may skip (recap, opening, ending, preview): from the chapters' names and,
  // for an episode without them, from its sound (see core/skip_parts.h)
  std::vector<SkipPart> skip_parts;
  uint64_t tracks_revision=0;  // metadata/track list changes, not playback ticks
  int64_t sid = 0, aid = 0;  // 0 = none
  SubtitleSelection sub_selection;  // the latest requested track until its command finishes
  bool amix = false;          // several audio tracks at once (aid is then the last single one)
  std::vector<int64_t> amix_ids;  // the tracks playing together (2 or more while amix)
  bool sub_visible = true;
  double sub_delay = 0;
  // subtitle sync (1.4.2, "sincronia"): what the CC panel's sync line says
  int sub_sync_mode = 1;         // the word beside the number: 0 manual, 1 auto (this track, as kept)
  int sub_sync_phase = 0;        // 0 nothing to say, 1 listening, 2 set by the automatic one, 3 not sure (shown as 0)
  double sub_sync_since = 0;     // listening since (the clock given to tick): the light in "auto" runs from it
  SubStyle style, default_style;
  // (1.5, 7/12) the film's picture: its light, contrast, colour and detail, in steps (0: as the
  // file is; picture_adjust.h). "usar como padrão" makes it every film's start; this film keeps its own
  using Picture = PictureSteps;
  Picture picture, picture_default;
  bool picture_compare = false;  // the original shown while the header's button is held
  bool picture_detail = true;    // the detail can be drawn (a graphics card: DeviceTier::picture_detail)
  SubKind kind = SubKind::None;  // kind of the selected subtitle track
  int sub_lines = 1, sub_chars = 28;
  bool sub_shown = false;  // a subtitle line is on screen right now
  // the lines on screen right now (from the engine); laid out like libass to know where they are
  std::vector<std::string> sub_text;
  double speed = 1.0;
  int ui_scale = 2;         // -1 small, 2 medium (default), 0 large, 3 larger (as Store keeps it: ui_scale.h)
  bool controls_free = false;
  bool ambient = true;
  double ambient_strength = 0.15;  // 0.05..1, starts soft
  Rgb accent{255, 255, 255};  // atmosphere of the film (already smoothed); white when unknown
  double accent_k = 0;        // 0 = neutral, 1 = full accent
  InfoFields file_info;
  FileCard file_card;  // (1.5, 8/12) the same, as the page shows it now (media_info.h)
  // updates: "" when there is nothing to say; otherwise what the row should read
  std::string update_label;    // "check for updates", "update to 1.2", "downloading 42%"
  bool update_ready = false;   // a newer version is known: the More menu shows it too
  // (1.4.1) the answer to "check for updates", in that row itself for a moment (Settings over the
  // home): "you already have the latest version"; `update_reply_ok` gives it the tick
  std::string update_reply;
  bool update_reply_ok = false;
  bool loop = false;           // repeat the file forever (music videos, loops)
  bool loop_all = false;       // repeat the queue: after its last item, the first again
  bool shuffle = false;        // music: the list plays in a shuffled order (each song once a round)
  int language = -1;           // interface language as saved: -1 automatic (follow Windows), else i18n::Lang
  using QueueItem = QueueEntry;
  std::vector<QueueItem> queue;
  uint64_t queue_revision=0;
  // (1.5, 10/12) the item that "next" (and auto-play) goes to, as the app picks it: with shuffle
  // on, the shuffle's pick, not the row under the playing one (the list said "proximo" on the row
  // below while N played another song); 0: none; -1: not told (the row under the playing one)
  int64_t queue_next_id=-1;
  bool queue_active=false;
  bool has_next = false;
  bool has_prev = false;  // an explicit queue has an entry before the playing one
  // music's level as the light's meter hears it (0..1, smoothed) and the meter's clock (s); a level
  // below 0: nothing is measured now (Micro's equalizer rests)
  double music_level = -1, music_level_t = 0;
  bool ended = false;          // stopped on the last frame (the controls stay in view)
  // what this platform offers (the macOS and Linux ports have no ambient light or phone remote yet)
  bool ambient_available = true;
  bool remote_available = true;
  std::string open_shortcut = "ctrl+o";  // as the platform writes it ("cmd+o" on macOS)
  uint64_t file_info_revision = 0;
  // music: the file has a cover (the right-click menu offers both looks); the cover look is on
  // screen (the cover can be tilted); which look the person chose; the captions under the cover
  bool has_cover = false, cover_scene = false;
  int music_look = 0;  // 0 cover and spectrum, 1 spectrum only, 2 cover only
  bool music_mono = false;  // music in black and white
  bool cover_tilt = true;   // the cover leans under the pointer (a choice; on by default)
  bool home_covers = true;  // the home's recents with their pictures (Settings over the home)
  bool new_window_available = false;  // supplied by Win32
  bool open_in_new_window = false;  // Explorer launches, never opens made in this window
  bool settings_examples = true;   // Settings shows each setting at work (the "i" in its header)
  int mini_sub_size = 0;    // the film's mini player's subtitles: 0 as the full player's (kept readable), 1 larger, 2 largest
  bool mini_player = false;      // the window is the mini player (small, in a corner, on top)
  bool smooth_available = false; // the film's frame rate does not match the screen's: smoothing helps
  bool smooth_motion = false;    // blend frames at their changes (no judder on pans), a choice (off by default)
  bool even_volume = false;      // films: loud sounds held down, the voice forward (the audio menu, 1.5)
  int even_where = 0;            // (1.5, 7/12) where it acts: EvenWhere (audio_mode.h), 0 "smart"
  bool auto_next = true;         // (1.5, GitHub #25) a film's next episode starts by itself (the queue's switch)
  // (1.5) subtitles found online (the subtitle menu's "online", the author's choice A, 30/11)
  bool online_available = false;  // this film can look (a build with the service's key, a file on this PC)
  bool online_auto = false;       // "automático": looks on its own (after the person's first yes)
  enum class OnlineState { Idle, Searching, Found, None, Limit, Offline, Busy };
  OnlineState online_state = OnlineState::Idle;
  struct OnlineVersion {
    std::string label;  // "WEB · 1080p" (sub_fetch::shown); empty: "versão {n}"
    int number = 0;
    int tag = 0;        // sub_fetch::Tag: 0 nothing, 1 your file, 2 most downloaded, 3 AI
    bool hearing = false, chosen = false;
  };
  std::vector<OnlineVersion> online;  // the versions found for this film, best first
  // (1.5) the person's own OpenSubtitles account (sub_account.h; the service's terms, 1/12)
  std::string account_name;     // signed in as (empty: not signed in)
  bool online_limit = false;    // the day's downloads without an account used: the page offers the account
  enum class AccountState { Idle, Working, Refused, Offline, Wait, Email, Busy };
  AccountState account_state = AccountState::Idle;
  int account_wait_s = 0;       // with Wait: seconds before the next try (after refusals in a row)
  bool caps_lock = false;       // (1.5, Biel 5/12) Caps Lock on: the account page says so under the password
  bool chapters_on = true;       // chapters shown and used (Settings; when off, `chapters` stays empty)
  std::string music_title, music_artist;
  // who alone, without the album (music_artist reads "artist · album" when the file names both):
  // the strip shows only this one; empty, it shows music_artist
  std::string music_by;
  // the card's cover drawn by Cue (the spectrum-alone look has no cover in the engine's picture):
  // read ahead at the card's size; shown while the card is up and no turn is drawing it
  std::shared_ptr<const CoverArt> card_art;
  bool card_art_show = false;
  MusicScene music_scene;  // the cover look's composition (the engine's picture)
  bool cover_art = false;  // the scene shows a cover (the file's or Cue's tile): it tilts under the pointer
  MusicView music_view;    // how the window frames it (all of it, tall, the cover alone); f = 0: fit
  std::string next_title;  // music: what plays next, as it will be named (shown as the song ends)
  bool music_leaving = false;  // music: the song is being changed (its words step out before the next)
  // the engine draws the opening iris on the picture (its video shader): the interface keeps the
  // iris's timing but draws no full-window bitmap for it
  bool iris_engine = false;
  // the subtitle style's sample, drawn by the platform with the real typeface (premultiplied,
  // transparent around it) for `sub_sample_for` (sample_request()); empty: the pixel font stands in
  std::shared_ptr<const Canvas> sub_sample;
  std::string sub_sample_for;
};

enum class PA {
  TogglePause, SeekRel, SeekAbs, SeekAbsExact, Volume, ToggleMute, Fullscreen, SelectSub, SelectAudio, AudioMix,
  AddSubFile, OpenFile, CloseVideo, Style, StyleLive, StyleDefault, SubDelay, SubVisible, Placement, SubLift,
  SubDim,  // v: 0..1, how much of the subtitle shows (a panel over it dims it)
  WinMin, WinMax, WinClose, WinPin, WinDragBegin, Preview, Speed, SaveFrame, UiScale, Ambient, AmbientStrength,
  OpenFrameFolder, OpenLinkedIn, OpenGitHub, OpenEmail, OpenLicenses, FileInfo, ControlsFree, Update, Loop, SubEdit,
  Language,  // v: -1 automatic, else i18n::Lang
  NextEpisode, PreviousInQueue, CancelNext, QueueAdd, QueueFolder, QueuePlay, QueueRemove, QueueMove, QueueReorder, QueueClear,
  Remote,    // the phone remote's pairing scene
  MusicLook,  // v: 0 cover and spectrum, 1 spectrum only, 2 cover only
  MusicMono,  // v: 0 colour, 1 black and white
  CoverTilt,  // v: 0 still, 1 leans under the pointer
  ChaptersOn,  // v: 0 a film's chapters ignored, 1 shown and used
  MiniPlayer,    // v: 1 into the mini player, 0 back
  Shuffle,       // v: 1 on, 0 off (music)
  SmoothMotion,  // v: 0 off, 1 on
  SettingsExamples,  // v: 0 the settings alone, 1 each one shown at work
  MiniSubSize,       // v: 0, 1, 2 (the film's mini player's subtitles)
  AddAudioFile,      // a film: an audio file of its own (a dub, a commentary) joins its tracks
  SkipPart,          // v: where the part's skip lands (s): past the opening, the credits...
  OpenInNewWindow,  // v: 1 opens media from Explorer in a separate Cue window
  HomeCovers,        // v: 1 the home's recents with their pictures, 0 a list of words
  // (1.4.2) the subtitle's sync
  SubSyncMode,       // v: 1 auto (and this film now), 0 manual: a click (or Enter) on the line's word
  SubSyncNow,        // the `a` key: this film's subtitle now
  SubSyncUndo,       // the notice's "desfazer": the delay from before
  SubSyncCancel,     // Esc on the line while it listens
  SubSyncLook,       // the subtitle menu opened with "sincronia automática" on: a track never checked is checked now (and seen at work)
  EvenVolume,        // (1.5) v: 0 off, 1 on: films' loud sounds held down, the voice forward
  EvenWhere,         // (1.5, 7/12) v: where it acts (EvenWhere: 0 smart, 1 films and music, 2 films, 3 music)
  OnlineAuto,        // (1.5) v: 0 off, 1 on: subtitles looked for online on their own (the notice's "buscar" too, and a look now)
  OnlinePick,        // (1.5) v: which of in.online
  OnlineSearch,      // (1.5) "buscar de novo"
  SeekScrubExact,    // (1.5) v: the exact frame under the hand while it drags slowly or rests (Biel, 30/11)
  AutoNext,          // (1.5) v: 0 a film's next episode waits for the person, 1 it starts by itself
  OpenOpenSubtitles, // (1.5) the online page's credit: the service's site (its terms ask for the link)
  AccountLogin,      // (1.5) "entrar": the app takes the name and the password (take_login)
  AccountLogout,     // (1.5) "sair"
  OpenSignUp,        // (1.5) "criar uma conta": the service's site
  FrameStep,         // (1.5) v: +1 the next frame, -1 the one before (pauses; the engine's frame step)
  Picture,           // (1.5) id: which (0 light, 1 contrast, 2 colour, 3 detail) | PlayView::kPictureLive while
                     // the hand is on its slider; v: its level (between steps while held, a whole step after)
  PictureDefault,    // (1.5) "usar como padrão": this film's picture is every film's start
  PictureCompare,    // (1.5) v: 1 the original while the header's button is held, 0 back
  OpenDonate         // (1.5, 13/12) "doar um café": buymeacoffee.com/tinypeep
};
struct PlayAction { PA a; double v = 0; int64_t id = 0; };

struct Layer {
  Canvas c;
  int x = 0, y = 0;
  bool visible = false;
  bool dirty = true;  // contents or position changed since the last upload
  // what was last composed, so unchanged frames are never re-uploaded
  int lx = -1, ly = -1, la = -1;
  const void* lsrc = nullptr;
  uint64_t lgen = 0;
  // the last change was a move alone (restage: the same pixels somewhere else). The app sends
  // the picture the engine already holds, not a copy of it (a list 1470 x 1547 at 4K is 9 MB,
  // copied every frame it glided). Cleared by the app at each upload
  bool moved_only = false;
};

class PlayView {
 public:
  enum { L_ART, L_MUSIC, L_REST /* Micro at rest, or the tall window's queue */, L_NEXT, L_DOCK, L_PANEL, L_TOAST, L_SKIP, L_TIP, L_G0, L_G1, L_G2, L_HINT, L_WIN, L_FLASH, L_BACK, L_IRIS, L_COUNT };
  PlayInput in;
  DockPlace place;
  std::array<Layer, L_COUNT> layers;
  WindowChrome chrome;

  void resize(int w, int h, double s);
  // the window's own scale, before a portrait or square window raises the bar's: menus follow
  // the approved bar scale as far as the window width and each panel's height allow
  void set_base_scale(double b) { base_s_ = b; }
  double panel_s() const {
    // (1.4.2) mid-drag, the scale the window will have when the edge is let go
    const double ss = in.sizing_s > 0 ? in.sizing_s : s_, bs = in.sizing_s > 0 ? in.sizing_base : base_s_;
    if (bs <= 0 || bs >= ss) return ss;
    // Portrait controls already have the approved size. Keep their menus at that size too;
    // averaging with the landscape scale made the More sheet one half-step too small.
    const double fit = px_floor(w_ * 0.80 / 230.0);
    return std::max(1.0, std::min(ss, std::max(bs, fit)));
  }
  // (1.5, Biel 8/12) a scale on the art grid: half steps, or whole ones from 2 up (in.whole_px)
  double px_floor(double v) const { return in.whole_px && v >= 2 ? std::floor(v + 1e-9) : std::floor(v * 2) / 2; }
  // (Biel 9/12: "ficou gigante") a size music sets larger than the type that falls on a half step
  // goes down, as the bar's raises do (4.5 -> 4); otherwise the nearer whole one
  double px_round(double v) const { return in.whole_px && v >= 2 ? std::ceil(v - 0.5 - 1e-9) : std::round(v * 2) / 2; }
  double px_down(double v) const { return in.whole_px && v > 2 ? std::max(2.0, std::ceil(v - 1 - 1e-9)) : std::max(1.0, v - 0.5); }

  void changed(double now);   // App updated `in`
  void reset(double now);     // new file
  void begin_viewport_transition(double now, bool instant = false);
  void end_viewport_transition(double now);
  bool viewport_hidden() const { return viewport_transition_ && viewport_vis_.v <= 0; }
  bool tick(double now, double dt);
  std::vector<PlayAction> take_actions() { auto a = std::move(acts_); acts_.clear(); return a; }

  void mouse_move(int x, int y, double now);
  void pointer_left();  // the pointer left the window: a tilted cover settles back
  void rehover(double now);  // the bar came or slid under a pointer at rest: what is under it, again
  // music: the cover's turn (degrees) and how much of its light shows, for the shader
  struct CoverTilt { double rx = 0, ry = 0, k = 0; };
  CoverTilt cover_tilt() const { return {cov_rx_.x, cov_ry_.x, cov_k_}; }
  // where the music scene's cover is on screen (the scene fills the window like a 16:9 picture)
  Rect cover_screen_rect() const;
  // set by the window just before mouse_down: the click that activated an inactive window
  // only wakes it (controls appear), the picture never pauses on it
  bool activation_click = false;
  void mouse_down(int x, int y, double now);
  void mouse_up(int x, int y, double now);
  void right_click(int x, int y, double now);
  void wheel(double dir, double now);
  void key(const std::string& k, bool shift, bool ctrl, double now);
  bool set_shift(bool on);  // Shift held or let go (a dragged bar: centred while it is held); true: it moved
  bool dock_dragging() const { return dragging_dock_; }
  void toast(const std::string& text, const char* icon, double now, bool icon_after = false);
  void resume_notice(double at, double now);
  // the home's "configurações": this view's own Settings panel, alone, rising from that line (the
  // home draws its panel layers over itself; back and Esc close it, there is no "..." under it)
  // beside: the panel opens to the right of the line (its middle on the line's), not rising from
  // it ("mostrar na tela inicial" off: the line sits in the list's column, 25/11, Biel)
  // column (1.4.2, Biel 26/11): the home's column of the eyes and its two lines, with the list
  // beside it. Settings then opens beside that column (its middle on the column's), the rows on
  // the left and the picture on the right, over the list (the home dims it); a window without that
  // room has it rise from the line
  void open_settings_over_home(const Rect& anchor, double now, bool beside = false, const Rect& column = {});
  void move_over_home(const Rect& anchor, bool beside = false, const Rect& column = {});
  bool over_home() const { return anchored_ && panel_ != Panel::None; }
  Rect over_home_rect() const { return over_home() ? panel_rect() : Rect{}; }  // (where it stands over the home)
  bool over_home_hit(int x, int y) const { return over_home() && panel_rect().contains(x, y); }
  void close_over_home() { if (over_home()) close_panel(); }  // "▸ 12:34" at the top: where a film was taken up again
  // "frame saved ✓ | folder": stays a little longer, and its folder button opens where the frame went
  void set_next_details(const std::string& name);
  void set_next_picture(const std::vector<uint32_t>& pixels,int w,int h);
  // what comes next, at the top (a film's last seconds). counting: it starts by itself when the
  // film ends, and a line along the notice's foot runs out with the film's time left (1.4.1)
  void next_notice(const std::string& label, double now, bool counting = false);
  static constexpr int64_t kPictureLive = 0x100;  // (1.5) PA::Picture: the slider is still under the hand
  static constexpr double kNextCount = 10;  // the seconds the line counts (the notice shows from there)
  void toast_folder(const std::string& text, double now);
  // a notice with an action after a divider: `action` in words, or (empty) the undo arrow
  void toast_action(const std::string& text, const std::string& action, double now);
  // (1.5) the first time a film has no subtitle in the person's language: "legenda em português? | buscar"
  void online_ask(double now);
  // (1.5) a version found online as its row says it: "WEB · 1080p" ("versão 3" without one; the word
  // for the deaf when two are alike), and its word at the right ("seu arquivo", "mais baixada")
  // (7/12: the phone's online page says them the same way)
  std::string online_label(size_t i) const;
  std::string online_word(size_t i) const;
  // (1.5) the person's own OpenSubtitles account (sub_account.h). Its page has two fields; while one
  // has the keyboard, typing() is true and the app sends it the keys instead of the player's
  // shortcuts. The password lives here only until "entrar" (take_login moves it out) and is wiped
  // when the page is left any way at all; it is never put in a row, only counted as dots
  bool typing() const { return panel_ == Panel::Account && login_focus_ >= 0; }
  void type_text(const std::string& utf8, double now);           // typed or pasted: one line, no control characters, capped
  void type_key(const std::string& k, bool shift, double now);  // "back", "ctrl-back", "delete", "select-all", "tab", "enter", "esc"
  // (1.5) "entrar": the name and password go to the app (an e-mail address too: refused, the page
  // says to use the username, App::account_answer; a username with "@" still gets in)
  void try_login();
  void take_login(std::string& name, std::string& password);    // "entrar": both moved out (the view keeps the name to show)
  void open_account(double now);   // the account's page (the day's-limit notice's "entrar")
  void limit_notice(bool again, double now);  // "limite de hoje atingido" (again: "entre de novo na sua conta") with "entrar"
  void wipe_password();
  int password_length() const;      // in characters (the dots), for the tests
  const std::string& login_name() const { return login_name_; }
  bool panel_is_account() const { return panel_ == Panel::Account; }
  void back_to_online(double now) { open_panel(Panel::Online, panel_btn_, now); }  // (signed in: the versions again)
  static constexpr int kListRows = 10;  // the subtitles' and chapters' lists: rows in view at most
  static constexpr int kOnlineRows = 5;  // (1.5, 5/12) the online versions: in view at most, the rest scrolls
  // "manual" <-> "auto": the old word's letters go in kTagOut, the new one's come in kTagIn (just
  // after), each letter kTagStagger after the one before
  static constexpr double kTagOut = 0.16, kTagIn = 0.30, kTagStagger = 0.025;
  static constexpr double kShimmer = 1.6;  // listening: the seconds the light takes through the word "auto"
  static constexpr double kSyncSignalAfter = 2.0;  // (1.5) listening this long with the menu closed: the sign
  bool sync_signal_on(double now) const;  // the sign is due now (shown on the bar's CC button while the bar is in view)
  // the listening ended (App): the light just stops (1.5, 8/12: no "CC ✓" any more; a notice in
  // words, when one is due, is the app's: App::sub_notice)
  void sync_signal_end(double now);
  // (1.5) words at work (the sync listening, subtitles being looked for online): a light runs through them
  void shimmer_text(Canvas& c, const std::string& label, int x, int y, double s, double since, Rgb base);
  double online_since_ = -1;  // (1.5) when the look online started (its light runs from there)
  bool online_working() const { return in.online_state == PlayInput::OnlineState::Searching && !reduce_motion(); }
  // (1.5, Biel 5/12) signing in: "entrando…" runs its light, as "procurando" does
  double login_since_ = -1;
  // (1.5, Biel 5/12: "ao clicar em capslock ele não aparece imediatamente") the key's state from
  // Windows: the account page's rows are rebuilt at once, not at the next letter
  void set_caps_lock(bool on, double now);
  bool login_working() const { return panel_ == Panel::Account && in.account_state == PlayInput::AccountState::Working && !reduce_motion(); }
  // the sound changed language: its name turns over letter by letter, like a departures board
  void announce_audio(double now);
  void activity(double now);
  double last_activity() const { return last_activity_; }
  uint64_t dock_signature() const { return dock_revision_; }
  int cursor_kind() const;  // 0 arrow, 1 link, 2 open hand (subtitle), 3 closed hand (dragging it)
  void flash(const std::string& text, double now);  // tiny centred feedback ("+15", "1.25×")
  // the phone remote drives the same actions as the dock (and shows the same feedback)
  void remote_toggle_pause(double now) { activate(B_PLAY, now); }
  void remote_act(PA a, double v = 0, int64_t id = 0) { act(a, v, id); }
  void flash_pause(bool paused, double now);
  void flash_seek(int sec, double now);    // the keyboard's seek, at the window's edge
  void flash_volume(double v, double now); // the volume's meter, at the right edge
  // timeline preview: a small frame near the hovered time (BGRA, opaque)
  void set_thumb(const std::vector<uint32_t>& px, int w, int h, double t);
  int thumb_width() const { return 80 * s_; }
  bool preview_active() const { return tip_want(); }
  bool preview_hovering() const { return (hover_ == B_TIMELINE || scrubbing_) && panel_ == Panel::None && !viewport_transition_; }
  uint64_t preview_epoch() const { return preview_epoch_; }
  bool show_thumb(const std::vector<uint32_t>& px, int w, int h, double t, uint64_t epoch);
  // Cache/source resolution is independent of the current window and tooltip geometry.
  // Hover images use one quarter of their display width (versus half for colours).
  int thumb_hover_width() const { return std::max(16, (int)std::lround(20 * s_)); }
  int thumb_decode_width() const { return std::max(32, (int)(40 * s_ / 2) * 2); }

  // opening a video: black until the first frame is up, then it opens in a pixel ellipse
  void begin_cover();
  void start_iris(double now);
  bool iris_waiting() const { return iris_ == 1; }
  bool iris_active() const { return iris_ != 0; }
  // going home (Esc): the same pixel ellipse closes over the picture, from where it is
  void close_iris(double now);
  bool iris_closing() const { return iris_ == 3; }
  bool iris_closed(double now) const { return iris_ == 3 && iris_open(now) < 1e-4; }
  void cancel_close() { if (iris_ == 3) iris_ = 0; }
  static constexpr double kIrisCloseFrom = 0.9;  // where the closing ellipse starts (just inside the corners)
  // how far the iris is open: -1 none, 0 covered (waiting for the picture), up to 1 (eased)
  double iris_open(double now) const;
  // Music's whole composition and the sound leave together; no cropped cover fragment.
  double close_opacity(double now) const {
    const double k = iris_closing() ? std::clamp(iris_open(now) / kIrisCloseFrom, 0.0, 1.0) : 1.0;
    return k * k;
  }
  void prepare(double now) { compose(now); }  // compose the layers right away (before the first tick)

  bool pinned() const;
  // the stacked composition (music framed close): what the app reserves under and over the cover
  bool music_stacked() const { return stack_; }
  bool music_card() const { return card_; }
  // music's list open over the cover (the close compositions): how far the picture steps back (0..1)
  double list_veil() const;
  // Music's list where the words' column cannot hold it (the close compositions, small windows):
  // one column, centred, using the window's height. A header (the cover, shrunk to a thumbnail on
  // the column's left, the title and artist beside it), the list under it, the bar under the list;
  // the three centred as a group when the list is short. The cover's thumbnail is where the app
  // frames the picture (it glides there).
  struct ListLayout { bool on = false; Rect thumb, words, list; double bar_y = 0; };
  ListLayout list_layout() const;
  Rect list_cover() const { ListLayout L = list_layout(); return L.on ? L.thumb : Rect{}; }
  double list_header_mix() const { return list_header_ ? ease_out(std::clamp(list_k_.x, 0.0, 1.0)) : 0.0; }
  bool list_compact() const;
  double music_words_w() const;  // the words beside the cover, as the composition centres them
  Rect card_cover() const { return card_cover_; }
  double music_stack_below() const;
  double music_stack_above() const;
  double music_centre_below() const;  // Centre: the words under the cover, with the air above them
  bool music_list_beside() const;     // Centre: the album's list open in the right half
  double centre_words_gap() const;
  Rect subtitle_rect() const { return sub_rect(); }  // where the subtitle sits on screen (client px)
  void toggle_sync_mode(double now);
  void toggle_loop(double now);
  void begin_sub_edit(double now);  // a subtitle drag starts: pause + grey, controls step aside
  bool dragging() const;  // a button is held on a control
  bool win_dragging() const { return win_drag_; }  // UI must stay (scrubbing, panel, dragging...)
  void handoff_window_drag(double now); // clear gesture before Windows takes over its move loop
  void set_double_click_time(double seconds) { double_click_time_ = std::clamp(seconds, 0.1, 5.0); }
  // (1.5, 12/12) the file under a held button is let go (a song ends while the timeline is held:
  // Biel's PC, a click at 95%). The release goes to the engine's window that is leaving and never
  // arrives, and a song that follows a song keeps the interface: the timeline stayed held, every move
  // of the mouse seeking the next songs. The gesture ends here, as if the button had come up where
  // the pointer is, except the timeline (its press belonged to the song that left: no jump in the
  // next one) and a click still waiting for its release (dropped)
  void drop_gesture(double now);
  // (1.5, 12/12) the button is up but its release never came (any other way it can be lost): the
  // release, where the pointer last was while held
  void release_lost(double now);
  void cancel_queue_gesture() { cc_drag_=false;if(queue_open())queue_view_.cancel();pic_release();panel_dirty_=true; }
  // (1.5) the press taken away (another window, a menu of Windows'): a picture's slider settles on
  // its step and the held original lets go, as if the button had been released
  void pic_release();
  bool queue_open() const { return panel_ == Panel::Queue; }
  // Files dragged over the window while music plays: the list opens and invites the drop (and
  // closes again if they leave without being dropped). Films keep their own drop behaviour.
  void drag_files(bool over, double now);
  void drag_dropped() { drop_opened_ = false; queue_view_.set_dropping(false); panel_dirty_ = true; }
  // An action from outside the window (the taskbar's buttons), handled like the dock's own.
  void request(PA a, double v = 0) { act(a, v); }
  uint32_t queue_thumbnail_request() const { return queue_open()?queue_view_.thumbnail_request():0; }
  void queue_thumbnail(uint32_t id,const std::vector<uint32_t>& pixels) { queue_view_.thumbnail(id,pixels);panel_dirty_=true; }
  bool panel_open() const { return panel_ != Panel::None; }
  bool dock_visible() const { return vis_.v > 0; }
  BlurCloud blur_cloud() const { return {dock_rect(), (mini_row_ ? 1.0 : style_mix_) * ease_out(vis_.v) * ease_out(viewport_vis_.v) * (1 - ease_out(edit_.x)) * (1 - ease_out(std::clamp(solo_.x, 0.0, 1.0)))}; }
  // something of the UI is on screen or about to change (otherwise playback updates draw nothing)
  bool needs_frame() const {
    if (!cov_rx_.settled() || !cov_ry_.settled() || (cov_k_ > 0 && !cov_hot_) || music_vis_.v != music_vis_.target) return true;
    if (!list_k_.settled() || !music_w_motion_.settled()) return true;
    if (next_vis_.v != (next_wanted() ? 1.0 : 0.0) || !next_drop_.settled()) return true;
    if (vis_.v > 0 || vis_.target > 0 || pvis_.v > 0 || edit_.x > 0 || edit_.target > 0 || solo_.x > 0 || solo_.target > 0 || iris_ != 0 || sub_settling_ || dragging() || pending_click_ != P_NONE) return true;
    for (auto& L : layers) if (L.dirty) return true;
    if (skip_alpha_ > 0 || (skip_i_ >= 0 && last_now_ - skip_t0_ < kSkipFirst + 0.4)) return true;  // (while it shows: its line moves)  // "skip intro" coming or going
    return !toast_text_.empty() || last_now_ - flash_t0_ < 0.9;
  }
  double lifted_pos() const;  // sub-pos to apply now (rises above the dock)
  double placed_pos(double pos) const;
  double picture_pos(double wpos) const;  // (preview) a window position as the picture's  // (1.4.1) next to the picture when there are black bands
  double sub_font_px() const;  // (1.4.1) the subtitle's font size on screen, px
  // for previews
  void open_panel_for_preview(int which, double now);
  void set_hover_for_preview(int x, int y, double now) { mouse_move(x, y, now); }
  void begin_sub_drag_for_preview(double now);

 private:
  enum Btn { B_NONE = 0, B_VOL, B_VOLBAR, B_REW, B_PLAY, B_FWD, B_CC, B_AUDIO, B_FS, B_MORE, B_TIMELINE, B_DOCKBG, B_SPEED, B_TIME, B_LOOP, B_QUEUE, B_NEXT, B_PREV, B_EXPAND, B_MINI, B_SHUFFLE, B_COUNT };
  enum class Panel { None, CC, Style, Audio, AudioMix, More, Speed, Context, About, FileInfo, Language, Queue, Keys, Volume, Interface, Settings,
                     SubMini, Chapters, VideoSet, MusicSet, Online, Account, Picture, EvenVol };  // EvenVol (1.5, 7/12): where "volume equilibrado" acts  // Account (1.5): the OpenSubtitles account's page  // (1.5) Online: the versions of a subtitle found online  // VideoSet, MusicSet: Settings' pages for films and for music; SubMini: the film's mini player's subtitles (a few rows: on, which, how big)
  enum class RK { Header, Option, Action, Submenu, Slider, Fonts, Stepper, Segmented, Hint, Separator, Links, Toggle,
                  SpeedBar, Chips, Brand, Credit, Profile, Info, CloseHeader, Contacts, Keys, Tools, VSlider, Preview, Picker, Sample,
                  Field, Badges };  // Field (1.5): a line to type in (the account's name and password); Badges (8/12): the file's words at a glance
  enum RowId {
    R_NONE, R_SUB_TOGGLE, R_SUB_TRACK, R_ADD_SUB, R_STYLE, R_DELAY, R_BACK, R_FONTS, R_SIZE, R_TEXT, R_BG, R_OUTLINE, R_LINEGAP, R_TRACK,
    R_ASS, R_LINKS, R_AUDIO_TRACK, R_AUDIO_MIX, R_AUDIO_MIX_TRACK, R_AUDIO_MIX_ALL, R_BACK_AUDIO, R_STYLE_RESET, R_OPEN, R_CLOSE, R_SPEED, R_SPEED_OPT, R_BACK_MORE, R_UISCALE, R_AMBIENT,
    R_FRAME, R_FRAME_CLEAN, R_FS_ROW, R_AUDIO_ROW, R_AMBIENT_STR, R_SPEED_VALUE, R_SPEED_BAR, R_SPEED_CHIPS,
    R_ABOUT, R_LINKEDIN, R_GITHUB, R_EMAIL, R_CONTACTS, R_LICENSES, R_FILE_INFO, R_DISMISS, R_CONTROLS_FREE, R_UPDATE,
    R_LANGUAGE, R_LANG_OPT, R_REMOTE, R_QUEUE, R_MUSIC_LOOK, R_MUSIC_COLOR, R_KEYS, R_COVER_TILT,
    R_VOLUME, R_MUTE, R_OVF_LOOP, R_OVF_CC, R_OVF_AUDIO, R_MINI, R_SMOOTH, R_TOOLS, R_INTERFACE,
    R_SETTINGS, R_BACK_SETTINGS, R_PREVIEW, R_SUB_PICK, R_SUB_SIZE, R_ADD_AUDIO, R_CHAPTERS, R_CHAPTER, R_CHAPTERS_ON,
    R_VIDEO_SET, R_MUSIC_SET, R_HOME_COVERS, R_OPEN_IN_NEW_WINDOW,
    R_SUB_SYNC_AUTO,  // (1.4.2) "sincronia automática": on, the Cue keeps the timing; off, the delay's row
    R_EVEN_VOLUME,    // (1.5) "volume equilibrado": films' loud sounds held down, the voice forward
    R_EVEN_WHERE, R_BACK_EVEN, R_EVEN_NOTE,  // (1.5, 7/12) its page: where it acts, back, what that choice does
    R_ONLINE, R_ONLINE_AUTO, R_ONLINE_PICK, R_ONLINE_AGAIN, R_BACK_CC, R_ONLINE_LOOKING,  // (1.5) subtitles found online
    R_ONLINE_CREDIT,  // (1.5) "legendas do OpenSubtitles.com" (the service's terms, 1/12)
    R_ACCOUNT_OPEN, R_ACCOUNT_OUT, R_BACK_ONLINE, R_LOGIN_NAME, R_LOGIN_PASS, R_LOGIN_GO, R_LOGIN_SIGNUP, R_LOGIN_CAPS, R_LOGIN_MSG,
    R_DONATE,  // (1.5, 13/12) "doar um café"
    R_PICTURE, R_PIC_BRIGHT, R_PIC_CONTRAST, R_PIC_COLOR, R_PIC_SHARP, R_PIC_LINKS  // (1.5) the film's picture  // (1.5) the account
  };
  struct Row {
    RK k;
    RowId id = R_NONE;
    std::string label, right;
    std::string reason;  // unavailable: why, said beside it (dark grey)
    bool checked = false;
    bool enabled = true;
    int64_t track = 0;
    double value = 0, minv = 0, maxv = 1;
    double mark = -1e9;  // a slider's usual value: a notch under its track (the handle sticks to it)
    int seg = 0;
    double opt = 0;  // value carried by an option (speed)
    std::vector<std::string> segs;
    std::vector<const char*> seg_icons;  // a small icon before each segment's words (optional)
    bool icons_only = false;  // a compact control at the row's end; the row's words name the choice
    const char* icon = nullptr;
    std::string tag;  // a stepper's small word before its minus (the sync's "auto")
    bool tag_on = false;  // the tag lit (the sync's "auto": the automatic keeps it)
    // layout (panel-local physical px)
    Rect r;
    std::string display_label;
    std::vector<Rect> parts;  // slider bar, stepper -/+, segments, links
    // the shortcut sheet: one or two columns, each a section's name or an entry and its keys
    struct KeyHalf { std::string label; std::vector<std::string> caps; bool section = false; } kh;
    int kcol = 0;  // its column
  };
  void even_row(Row* ev);  // (1.5) "volume equilibrado"'s switch, and its word on a clip
  int keys_cols_ = 2, keys_col_w_ = 0;  // the shortcut sheet: columns, and each one's width (art px)
  bool keys_compact_ = false;
  bool keys_fit_ = true;  // (1.5, QA) the whole sheet fits the window (the song's strip at its lowest does not)
  bool keys_fit_now();     // measured as build_keys lays it out, without opening it
  double keys_s_ = 2;  // its own scale: a small window gets the whole sheet, a little smaller
  void build_keys();
  static int key_cap_w(const std::string& cap);  // art px

  QueueView queue_view_;
  void queue_event(QueueView::Event event,double now);
  bool layout_queue_=false,layout_next_=false,layout_music_=false,layout_cc_=true;
  int layout_ends_=0;  // has_prev | has_next << 1, as last drawn
  size_t queue_count_seen_=0;
  Fade queue_mark_{0,0,.12,.14};
  int w_ = 0, h_ = 0; double s_ = 2, base_s_ = 0;
  std::vector<PlayAction> acts_;
  void act(PA a, double v = 0, int64_t id = 0) {
    if (a == PA::SeekRel || a == PA::SeekAbs || a == PA::SeekAbsExact || a == PA::SeekScrubExact) {
      chap_seek_t_ = -1;  // (a chapter step sets it again after)
      // (1.5, 11/12) the chapter's note leaves with any other jump: after Shift+→ it still said
      // "capítulo 1 · Abertura" over the end of the film (a chapter step puts its own after)
      if (toast_chapter_) { toast_chapter_ = false; toast_text_.clear(); toast_alpha_ = 0; toast_dirty_ = true; }
    }
    acts_.push_back({a, v, id});
  }

  // dock
  int dw_ = 0, dh_ = 0;  // physical
  Spring px_{17, 0.86, 0.3}, py_{17, 0.86, 0.3};
  Fade vis_{0, 0, tok::dock_in, tok::dock_out};
  double last_activity_ = -10;
  int hover_ = B_NONE, focus_ = B_NONE;
  bool kb_ = false;
  bool dock_dirty_ = true;
  Canvas dock_base_;
  uint64_t dock_gen_ = 0, panel_gen_ = 0, toast_gen_ = 0;
  std::array<int64_t, 18> dock_state_{};
  int layout_speed_w_ = -1;  // width of the speed label the dock was laid out for
  double style_mix_ = 0;
  PolishedMotion style_motion_;
  bool style_animating_ = false;
  bool layout_free_ = false;
  bool dock_state_valid_ = false, layout_hours_ = false;
  size_t layout_audio_count_ = 0;
  uint64_t dock_revision_ = 0;
  std::string panel_sig_;
  int info_label_w_ = 68;    // "about file": the label column fits the longest label (art px)
  static constexpr int kInfoSign = 11;  // (1.5) the card's lines: the sign's room before the label (art px)
  bool about_compact_ = false, about_retry_ = false;  // "about Cue" in a window shorter than the card
  Spring morph_{26, 1.0, 0.01};  // 0 = play, 1 = pause
  // moving the subtitle: the video pauses and turns grey, the controls step aside (0..1)
  Spring edit_ = Spring::rd(0.26, 1.0, 0.004);
  // (1.5) a picture's slider held: the rest of the panel, the bar and the back arrow step aside and
  // the slider stays over the film alone, in its place (0..1)
  Spring solo_ = Spring::rd(0.22, 1.0, 0.004);
  Spring rise_{34, 1.0, 0.01};  // dock entrance, art px (soft overshoot)
  double last_vis_target_ = 0;
  std::array<double, B_COUNT> hov_{};  // hover fade per dock button
  // magnetic hover: each icon leans (physical px) toward the cursor inside its hitbox
  std::array<Spring, B_COUNT> magx_{}, magy_{};
  // The bar's switches changing state (repeat: off, the list, this one; shuffle; subtitles): the
  // colour comes on (or goes) on a short motion, the underline pixel and repeat's "1" fade in, and
  // as it comes on the icon lights up bright for a moment and settles into the film's colour.
  // Nothing moves: at the bar's few pixels a glyph that moved read as a glitch (it jumped).
  struct SwitchFx {
    EaseOutMotion lit, dot, one, flash;
    int state = -1;  // last seen (-1: not yet: the first is taken as it is, never animated)
  };
  enum { SF_LOOP, SF_SHUFFLE, SF_CC, SF_MUTE, SF_COUNT };
  std::array<SwitchFx, SF_COUNT> sfx_{};
  bool step_switches(double dt);
  bool remaining_ = false;
  // the speed's number rolls when it changes (16/11): the old one leaves up (or down, going
  // slower), the new one comes from the other side; whole pixels of art, 0.18 s
  std::string speed_shown_;        // the number on the button now
  std::string speed_roll_from_;    // the one leaving
  double speed_roll_t0_ = -10;
  int speed_roll_dir_ = 1;         // +1 faster (rolls up), -1 slower (rolls down)
  static double next_speed(double v);  // the click's cycle: 1, 1.25, 1.5, 2, 0.5, then 1 again
  bool compact_ = false;           // the bar is narrower than all its buttons need
  // The bar by priority (see layout_dock): as the window narrows it first shortens the volume
  // line, then folds the volume into its icon (a click opens it above) and hands its least
  // needed buttons to "..." one by one. Play stays centred, "..." stays at the right end.
  int dock_step_ = 0;              // how far it has folded (0: everything shown)
  int fold_left_ = 0, fold_right_ = 0;  // each side's fold (see layout_dock)
  bool fold_steps_ = false;        // the 15-second steps left the bar (a playlist keeps previous/next)
  bool more_collapsed_ = false;    // a short window: "..." folds its interface section into a submenu
  std::vector<int> tool_ids_;      // "..."'s first row: the buttons the bar handed over, in its order
  void tool_click(int part, double now);
  uint32_t overflow_ = 0;          // buttons (1 << Btn) living in "..." right now
  bool vol_folded_ = false;        // the volume line is folded into its icon
  bool dur_shown_ = true;          // the duration beside the timeline (a narrow bar drops it)
  bool mini_ = false;              // mini player: play, volume, the timeline, back to full size and "..."
  bool film_bar_ = false;          // the film's own bar (not music's, not the mini player's): mockup of 16/11
  bool mini_row_ = false;           // the film's mini player: two rows on its bottom edge, no bar behind them
  bool mini_times_ = false;         // the film's mini player shows the times beside its timeline
  double mini_t0_ = 0, mini_t1_ = 0;  // where they go (art px)
  bool card_ = false;
  // the card's own compositions for a song in a small window (the rascunho of 14/11): 0 the mini
  // player's card; 1 Compacto (the cover large, the timeline on its foot, previous · play · next
  // under it); 2 Micro (the cover is the window); 3 Micro in a strip (a thumbnail, the words, the
  // playback on the right). 1-3: the spectrum's wings step out, as in the mini player
  int cmode_ = 0;
  int micro_k_ = 1;  // Micro: how many times larger its playback is drawn
  // the strip: how far previous and next stand from play's middle (art px), and whether it was
  // laid out for the spectrum standing in the cover's place (framed smaller: see layout_dock)
  double strip_beat_ = 44;
  bool layout_strip_spec_ = false;
  // the wide strip: the timeline between its two times (the length's right end, in the bar's art
  // px), when the window has the room for it
  bool strip_line_ = false;
  double strip_t1_ = 0;
  // (art px, Biel's drawing: the words to the time played, the time to the line, the line to the
  // length, the length to previous' middle, the playback's beat, next's middle to the edge)
  static constexpr double kStripWordsGap = 36, kStripLineIn = 26, kStripLineOut = 16, kStripToPrev = 41, kStripBeat = 49, kStripNextEdge = 61;
  std::string layout_strip_words_;  // the song's words the strip was laid out for
  bool strip_tag() const { int fw, fh; tip_frame_size(fw, fh); return card_ && cmode_ == 3 && fw <= 0 && tip_chapter_.empty(); }  // (its time tag: tip_size)
  bool strip_spectrum() const { return in.cover_scene && !in.cover_art && !(in.card_art_show && in.card_art); }
  int card_mode_for() const;   // the composition the app's frame asks for now
  uint32_t layouts_ = 0;       // how many times the bar was laid out (tests: never again and again at rest)
  bool layout_fila_ = false;   // the tall window's queue was wanted when the bar was laid out
public:
  int music_card_mode() const { return cmode_; }
  // a song in a window smaller than the full composition (Compacto, Micro, the strip, wide and
  // low, tall, or the list's header there): its bar is always without background (15/11: the
  // background took room those windows do not have); the choice stays for the full window
  bool music_small_window() const {
    return in.audio_only && in.cover_scene && !in.fullscreen && (card_ || (in.music_view.f > 0 && in.music_view.frame != MusicFrame::Centre));
  }
  // Micro at rest (no pointer): an equalizer of four pixel bars at the cover's foot on the left,
  // moving with the song (still when paused, with reduced motion or with nothing measured), and
  // the progress a thin line on the cover's bottom edge. True when its picture would change: the
  // app asks at its poll and draws a frame only then
  bool micro_rest_due() const;
  double DWi_micro() const { return dw_ / std::max(0.5, s_); }  // (Micro: the cover's side, art px)
private:
  // tall (the rascunho's 3): the queue under the words (see render_fila)
  static constexpr double kFilaHead = 20, kFilaRow = 26;  // art px: the heading with its rule, a song's line
  Rect fila_{};             // its place (px); empty: no queue, or no room for one
  int fila_hot_ = -1;       // the song under the pointer (its place in the queue)
  int fila_top_ = 0;        // the first song shown
  uint32_t fila_seen_ = 0;  // the playing song the list last brought into view
  Canvas fila_base_;
  uint64_t fila_gen_ = 0;
  std::array<int64_t, 10> fila_key_{};
  int fila_shown() const;
  uint32_t fila_playing() const;
  void fila_follow();
  int fila_row_at(int x, int y) const;
  void render_fila();
public:
  Rect music_queue_rect() const { return fila_; }  // tests and previews
  bool music_card_wings() const { return cmode_ == 4 || cmode_ == 5; }  // the card's compositions that keep the spectrum's wings
private:
  Canvas rest_base_;
  uint64_t rest_gen_ = 0;
  std::array<int, 6> rest_key_{-1, -1, -1, -1, -1, -1};  // the four bars' heights, the line's played px, its width
  std::array<int, 6> micro_rest_now() const;
  bool expand_on_release_ = false;  // the mini player's corner arrow: back to full size on release              // a song's mini player: cover left, words and bar beside it
  Rect card_cover_{}, card_col_{};
  bool stack_ = false;             // music framed close, and a song's mini player: cover, words, bar as one
  bool music_full_ = false;        // music in a roomy window: the bar along the window's foot, the timeline over the buttons
  int list_room_h_ = -1;  // the room music's list was laid out in (its height)
  bool layout_scene_ = false;  // the cover's scene the bar was laid out for (music's full bar needs it)
  int layout_badge_ = 0;       // the list button's count: how many digits it was laid out for (0: none)
  int settings_w_ = 0;         // Settings' rows' width (art px)
  int settings_sheet_w_ = 0;   // all of Settings (its picture's column beside included), for its About page
  Spring list_top_ = Spring::rd(0.22, 1.0, 0.5);  // music's list: its middle, gliding to where it is given
  bool list_top_on_ = false, list_mid_ = false;
  const CoverArt* art_drawn_ = nullptr;  // the card's drawn cover: the art and place it was drawn for
  Rect art_rect_{};
  int layout_frame_ = -1;          // the music composition the bar was laid out for
  void music_full_place(double& x, double& y) const;
  // the card's controls (art px): where they start, the rows' middles, the time's place
  double card_dock_x_ = 0, card_dock_y_ = 0, card_rows_[3] = {0, 0, 0}, card_time_x_ = -1;
  int card_words_y_ = 0, card_words_h_ = 0;  // the card's words: the room they are centred in (px)
  int card_list_bottom_ = 0;       // the card's list ends here (px): above its timeline
  // (1.5, 9/12) the song's mini player: one block centred on the cover's height, laid out on its
  // words as last drawn (their height and where the title's capitals start, px) and placed with
  // their foot this far down (art px); laid out again when they change
  int card_words_px_ = 0, card_cap_px_ = 0, layout_card_words_ = -1, layout_card_cap_ = -1;
  double card_words_foot_ = 0;
  double stack_words_h() const;
  void stack_place(double& x, double& y) const;
  bool music_compact_ = false;     // music in a reduced window: previous, play, next and the timeline
  bool slots_ready_ = false;
  // each button glides to its new place and fades in or out when the bar re-folds; offsets are
  // kept from the button's anchor (left edge, centre, right edge), so a window being dragged
  // wider or narrower moves nothing on a spring, only a change of fold does
  struct Slot { int anchor = 0; double y = 0, w = 0, h = 0; Spring rel{38, 1.0, 0.02}, wid{38, 1.0, 0.02}, ys{38, 1.0, 0.02}; Fade vis{0, 0, 0.16, 0.12}; bool shown = false; };
  std::array<Slot, B_COUNT> slots_{};
  bool step_slots(double dt);
  Rect slot_rect(int id) const;    // where a button is drawn now (dock-local px), empty when gone
  double slot_alpha(int id) const;
  bool in_bar(int id) const { return id >= 0 && id < B_COUNT && slots_[id].shown; }
  bool overflowed(int id) const { return (overflow_ >> id) & 1u; }
  bool viewport_transition_ = false;
  Fade viewport_vis_{1,1,.22,.11};  // in: with the rise spring; out: quick, before the zoom gets going
  double tl_near_ = 0;             // 0..1: the cursor approaches the timeline           // narrow window (portrait video): the dock recomposes
  int still_x_ = -1, still_y_ = -1;  // where the pointer rested when the dock left (jitter guard)
  bool swallow_up_ = false;        // the press closed a panel: its release does nothing
  int ctx_x_ = 0, ctx_y_ = 0;      // context menu anchor
  bool measuring_ = false;  // (big_width builds the pages to measure them: the update row as it rests)
  bool anchored_ = false;          // the panel opened from the home (see open_settings_over_home)
  Rect anchor_{};
  bool anchor_beside_ = false;     // (see open_settings_over_home)
  Rect column_{};                  // (see open_settings_over_home: w 0, none)
  Rect closing_rect_;              // a closing panel fades where it was
  int contact_k_ = 0;              // About's contact icons: the one the keyboard is on
  double queue_s_ = 2;  // the up-next panel's own scale (compacted in small windows)
  std::string flash_text_;
  int flash_icon_ = -1;            // -1 text, 0 play, 1 pause
  // (16/11, Biel's preview `proposta-avisos-teclado-final.png`) the keyboard's own feedback, without a box:
  // 0 the old text in a box (repeat, speed, the bar's -15/+15), 1 play/pause in the middle (the bar's glyph,
  // morphing), 2 a seek at the window's left/right edge ("◀◀ 5 s", summed while keys follow), 3 the volume as a
  // short meter at the right edge
  int flash_kind_ = 0;
  int flash_seek_ = 0;             // seconds, signed, summed while the sign stays up
  bool bar_press_ = false;         // a button of the bar pressed with the pointer (no sign: see flash_pause)
  double flash_vol_ = 0;
  double flash_mt_ = -1;           // the play/pause morph last drawn
  double flash_t0_ = -10;
  double last_now_ = 0;
  uint64_t flash_gen_ = 0;
  Canvas flash_base_;
  std::vector<double> phov_;      // hover fade per panel row
  double hover_since_ = 0, ack_until_ = 0, content_t0_ = -10;
  bool ack_now_ = false;
  std::string chrome_sig_;
  enum Press { P_NONE, P_VIDEO, P_SUB, P_STRIP, P_GRIP };  // P_GRIP: the mini player's bar background (moves the window, a click does nothing)
  Press press_ = P_NONE;
  int press_x_ = 0, press_y_ = 0;
  bool win_drag_ = false;
  bool close_on_release_ = false;
  bool fs_on_release_ = false;  // Micro's corner button: full screen on release
  static constexpr int kStrip = 26;  // top strip (art px) that drags the window
  bool sub_draggable() const;
  Canvas thumb_;
  int thumb_slot_w_ = 0, thumb_slot_h_ = 0;
  double thumb_t_ = -1, last_preview_req_ = -100;
  uint64_t preview_epoch_ = 1;
  void begin_preview();
  void wait_thumb();  // only a new hover clears pixels; an ordinary cache miss keeps the card
  uint64_t thumb_gen_ = 0;
  struct Hot { int id; Rect r; };
  std::vector<Hot> hots_;
  Rect tl_;  // timeline track, dock-local
  double tl_left_at_ = -1;  // (the mini player) when the hand last left the timeline
  static constexpr double kTimelineBack = 0.5;  // back within this: the picture shown stays
  std::string shown_time_;
  int shown_tl_px_ = -1;
  bool drag_pending_ = false, dragging_dock_ = false;
  bool free_dock_grab_ = false;  // a press on the empty places of the bar without background
  bool shift_ = false;           // Shift held: a dragged bar keeps its centre on the window's middle
  void dock_drag_to(int x, int y);
  double side_room() const;
  // the subtitle's way back: to the person's default (or Cue's), and once more to undo it
  SubStyle undo_style_, undo_target_;
  bool undo_ok_ = false, resetting_ = false;
  // something to restore (the line's place does not count: a restore leaves it where it is)
  bool style_customized() const {
    SubStyle mine = in.default_style, factory;
    mine.pos = factory.pos = in.style.pos;
    return in.style != mine || in.style != factory;
  }
  void reset_style(double now);
  static constexpr double kSnap = 28;  // art px: a dock place pulls, and catches it when dropped
  int ghost_ = -1, ghost_drawn_ = -2;  // the place the dock would land in (-1: none)
  void update_ghost();
  int grab_x_ = 0, grab_y_ = 0, down_x_ = 0, down_y_ = 0;
  bool scrubbing_ = false, vol_drag_ = false;
  double scrub_t_ = 0;
  // a click on the timeline is one exact jump; quick keyframe jumps only once the hand drags
  int scrub_x0_ = 0;
  bool scrub_live_ = false;
  double scrub_sent_ = -1;
  // (1.5, Biel 30/11: "dando umas puladinhas") a fast hand gets quick keyframe pictures; a slow
  // one, or one resting, the exact frame under it (kScrubExactSpeed: the interface's pixels a second,
  // the hand's own speed whatever the film's length)
  static constexpr double kScrubExactSpeed = 120, kScrubRest = 0.09;
  double scrub_moved_at_ = -1, scrub_prev_now_ = 0, scrub_speed_ = 0, scrub_exact_sent_ = -1;
  int scrub_prev_x_ = 0;
  int mx_ = -1, my_ = -1;
  double last_click_t_ = -10;
  int last_click_x_ = 0, last_click_y_ = 0;
  double double_click_time_ = 0.35;
  Press pending_click_ = P_NONE;
  bool activation_press_ = false;
  bool click_toggled_ = false;     // the first click of a possible double click paused or played  // this press only brought the window forward
  bool second_click_ = false;
  bool click_was_paused_ = false;
  double click_at_ = 0;  // where the film was at a click on the picture (a double click goes back there)
  void commit_click();

  // panel
  Panel panel_ = Panel::None;
  int panel_btn_ = B_NONE;
  int panel_own_btn_ = B_NONE;  // (1.5) the bar's button the open menu belongs to, even while it hangs from "..."
  std::vector<Row> rows_;
  int pw_ = 0, ph_ = 0;
  int phover_ = -1, ppart_ = -1, pfocus_ = -1;
  int slider_row_ = -1;
  // (1.5) the film's picture ("imagem"). A slider pressed: it stays alone over the film once the
  // hand moves it or holds it a moment (a plain click leaves the panel as it is); the last one held
  // is kept while the panel comes back
  int pic_solo_ = 0, pic_solo_last_ = 0;
  int pic_press_ = 0, pic_press_x_ = 0;
  double pic_press_t_ = 0;
  // each slider's handle, in steps: under the hand it follows the pointer; a key, a click on the
  // track or "restaurar padrão" make it glide to the new step (the film's picture glides with it)
  Spring pic_knob_[4] = {Spring::rd(0.22, 1.0, 0.003), Spring::rd(0.22, 1.0, 0.003), Spring::rd(0.22, 1.0, 0.003),
                         Spring::rd(0.22, 1.0, 0.003)};
  bool pic_knob_live_[4] = {false, false, false, false};
  Spring cmp_k_ = Spring::rd(0.18, 1.0, 0.004);  // the header's button held: its title turns to "original" (0..1)
  bool pic_undo_ok_ = false;  // right after "restaurar padrão": "desfazer" in its place, as the style's
  PlayInput::Picture pic_undo_, pic_undo_target_;
  Canvas solo_canvas_;  // the held slider's own panel, while the whole one fades into it
  double pic_tip_since_ = -1;  // the pointer on the header's button since (its "segure para ver o original")
  static int pic_which(int row_id) { return row_id == R_PIC_BRIGHT ? 0 : row_id == R_PIC_CONTRAST ? 1 : row_id == R_PIC_COLOR ? 2 : 3; }
  static bool pic_row(int row_id) { return row_id == R_PIC_BRIGHT || row_id == R_PIC_CONTRAST || row_id == R_PIC_COLOR || row_id == R_PIC_SHARP; }
  int pic_solo_index() const;
  double pic_solo_k() const;
  Rect pic_solo_frame() const;
  void pic_reset(double now);
  void pic_send_all();
  void render_panel_rows(Canvas& c, int only);
  Fade pvis_{0, 0, 0.12, 0.10};
  Spring prise_ = Spring::rd(0.36, 0.8, 0.03);  // panel entrance, art px
  // the music cover under the pointer: its turn in degrees (a soft spring, a touch of overshoot)
  // and its light; the captions under it (title, artist, what comes next) fade with the look
  Spring cov_rx_ = Spring::rd(0.42, 0.74, 0.02), cov_ry_ = Spring::rd(0.42, 0.74, 0.02);
  double cov_k_ = 0;
  bool cov_hot_ = false;
  void cover_hover(int x, int y);
  bool next_wanted() const {
    return in.audio_only && !in.next_title.empty() && in.dur > 20 && in.dur - in.time <= 12 && !in.ended && !viewport_transition_ &&
           !(in.mini_player && !in.fullscreen);  // (the mini player: no notice, the next song just comes)
  }
  // the film's mini player (not a small window of the full player, not a song's card)
  bool film_mini() const { return in.mini_player && !in.audio_only && !in.fullscreen;
  }
  Fade music_vis_{0, 0, 0.22, 0.18};
  // music: "up next" at the top as the song ends: it drops in on a spring and fades
  Fade next_vis_{0, 0, 0.20, 0.24};
  Spring next_drop_ = Spring::rd(0.42, 0.78, 0.05);
  Canvas next_base_;
  uint64_t next_gen_ = 0;
  std::string next_key_;
  Canvas music_base_;
  uint64_t music_gen_ = 0;
  struct MusicKey {
    std::string title, artist;
    std::array<int64_t, 7> state{};
    bool valid = false;
    void clear() { valid = false; }
    bool update(const std::string& t, const std::string& a, const std::array<int64_t, 7>& v) {
      if (valid && title == t && artist == a && state == v) return false;
      title = t; artist = a; state = v; valid = true;
      return true;
    }
  } music_key_;
  uint32_t lang_rev_ = 0;  // the interface language the cached words were drawn in
  std::string music_song_;  // title and artist last drawn: a new song's words come in afresh
  void render_music();
  // music: "12 tracks" under the artist opens the album's list beside the cover; the captions
  // rise to the cover's top to make room (list_k_: 0 centred on the cover, 1 at its top)
  Rect music_link_, music_link_local_;
  bool link_hot_ = false;
  Spring list_k_ = Spring::rd(0.34, 0.9, 0.004);
  bool music_list_ok() const;
  MusicView view() const;  // the framing, or the plain fit when none was given
  Rect scene_list_rect() const;
  Rect beside_list_rect() const;
  Rect beside_list_rect_for(const MusicView& V) const;
  double beside_scale_for(const MusicView& V) const;
  MusicView target_view() const;
  Rect over_list_rect() const;
  Rect centre_list_rect() const;
  Rect centre_list_area() const;
  double beside_scale() const;
  double over_scale() const;
  bool list_over() const;  // music's list goes over the cover (the words' column cannot hold it)
  mutable ListLayout list_lay_;
  bool list_header_ = false;  // the list's header composition is up (or the list closing from it)  // the last one: what the words and the bar glide back from as the list closes
  double list_mix() const { return ease_out(std::clamp(list_k_.x, 0.0, 1.0)); }
  bool scene_list() const;
  double scene_list_scale() const;
  // music's bar is narrower than a film's; the width eases between the two
  PolishedMotion music_w_motion_;
  double music_w_ = 0;
  bool music_w_init_ = false;
  bool drop_opened_ = false;  // the list was opened by files being dragged in
  bool panel_dirty_ = true;
  Canvas panel_base_;
  // Settings' "i" (its examples on or off): the menu changes size; its box glides from the old
  // size to the new one (the corner it hangs from stays put) while the old content fades out and
  // the new fades in, instead of jumping
  Canvas morph_old_, morph_canvas_;
  Rect morph_from_{};
  double morph_t0_ = -1;
  uint64_t morph_gen_ = 0;
  bool morphing(double now) const { return morph_t0_ >= 0 && now - morph_t0_ < kMorphDur; }
  static constexpr double kMorphDur = 0.26;
  void morph_frame(Layer& PL, const Rect& to, double alpha, int rise_y, double now);

  // The two long lists, the subtitle tracks and a film's chapters, scroll inside the menu; only
  // their rows move, the rows around them stay where they are.
  // (1.5, Biel 5/12) the online versions scroll too: nine of them made the menu so tall that, on a
  // wide window, its pixels stepped down and it looked smaller than the others
  // (in a window too small for its list and its other rows above the bar, the online menu is laid
  // out as before 5/12, its rows smaller: online_list_ off)
  bool online_list_ = true;
  bool list_panel() const { return panel_ == Panel::CC || panel_ == Panel::Chapters || (panel_ == Panel::Online && online_list_); }
  RowId list_row() const { return panel_ == Panel::Chapters ? R_CHAPTER : panel_ == Panel::Online ? R_ONLINE_PICK : R_SUB_TRACK; }
  int list_rows_max() const { return panel_ == Panel::Online ? kOnlineRows : kListRows; }
  // chapters: Page Up / Page Down step through them; a press before the last one's jump has
  // landed counts from where that jump goes (in.time still says where the film was)
  double chap_seek_t_ = -1, chap_seek_at_ = -1e9;
  int chapters_built_k_ = -2;
  uint64_t chapters_rev_built_ = 0;  // the chapter the open list marks (rebuilt when playback moves on)
  void chapter_step(int dir, double now);
  double chapter_base(double now) const;  // where the next chapter step counts from
  // Only track rows scroll; their original labels and stable IDs are retained.
  double cc_scale_=2;
  int cc_first_=1,cc_count_=0,cc_row_h_=36;
  Rect cc_viewport_,cc_bar_,cc_thumb_;
  Canvas cc_list_;
  Spring cc_scroll_{40,1,.05};
  bool cc_drag_=false;
  double cc_grab_=0;
  bool layout_sub_list();  // false: the online menu's list doesn't fit (laid out as the other menus)
  void render_sub_list();
  void sub_scrollbar();
  double cc_scroll_max() const;
  void sub_ensure_visible(int row,bool instant=false);

  // subtitle drag
  bool sub_drag_ = false, sub_hover_ = false;
  double sub_start_pos_ = 0;
  int sub_start_y_ = 0;
  Spring sub_spring_{20, 0.9, 0.02};
  bool sub_settling_ = false;

  // toast
  std::string toast_text_;
  const char* toast_icon_ = nullptr;
  bool toast_icon_after_ = false;
  double toast_t0_ = -10;
  double flap_t0_ = -10;  // the toast's letters are turning over (announce_audio)
  bool toast_dirty_ = false;
  Canvas toast_base_;
  double toast_hold_ = 1.1;      // seconds at full opacity
  std::string next_name_;
  Canvas next_picture_;
  bool next_toast_ = false;
  bool next_counting_ = false;   // its line counts down to the next file
  int next_line_ = -1;           // that line's length as last staged
  bool toast_btn_ = false;       // has the folder button
  std::string toast_btn_label_;  // the button's words (toast_action), else its picture
  bool toast_btn_undo_ = false;  // the button is the undo arrow
  bool toast_sync_ = false;      // the button undoes the subtitle's sync (toast_action)
  bool toast_online_ = false;    // (1.5) the button says yes to subtitles found online (online_ask)
  bool toast_account_ = false;   // (1.5) the button opens the account's page (limit_notice)
  std::string login_name_, login_pass_;  // (1.5) the account page's fields (the password: wiped on leaving)
  int login_focus_ = 0;                  // 0 the name, 1 the password, -1 neither
  // (1.5, Biel 5/12: "ctrl+a pra selecionar tudo e apagar a senha") the field with the keyboard is
  // selected whole: the next letter replaces it, backspace or delete empties it
  bool login_all_ = false;
  // (1.5, Biel 6/12, the login's good practices) the password shown as typed, by the eye in its field;
  // hidden again each time the page opens
  bool login_show_ = false;
  // (the password field's own marks, at its right end: Caps Lock when on, then the eye; the eye's
  // cell is the field's clickable part)
  int pass_marks_w() const;
  // (1.5, Biel 5/12: "não dá a entender que ele tá logando, porque ele apaga a senha") while signing
  // in, the password field keeps showing as many dots as were sent (only the count: the password
  // itself already went to the login and was wiped here), both fields locked until the answer
  int sending_dots_ = 0;
  // the sync's word as last drawn, and the one it is turning from (render_panel)
  std::string tag_shown_, tag_from_;
  Rgb tag_shown_ink_{}, tag_from_ink_{};
  double tag_t0_ = -1;
  double delay_t0_ = -1;      // the delay's row came in (the switch turned off with the menu open)
  double delay_out_t0_ = -1;  // ... or is going (turned on): it closes up before it leaves the rows
  static constexpr double kDelayRow = 0.3;  // its coming and going (s)
  double delay_grow() const;  // 0..1: how open the delay's row is now
  double row_units(const Row& r) const { return r.k == RK::Separator ? 5 : r.id == R_DELAY ? 18 * delay_grow() : 18; }
  // (24/11, Biel) holding − or + on the delay: it repeats, faster the longer it is held, and the
  // number ticks a pixel the way it moves at each step
  int hold_dir_ = 0;            // -1, +1 while a delay button is held down
  double hold_t0_ = -1, hold_next_ = -1;
  int hold_steps_ = 0;
  double tick_t0_ = -1;         // the number's last step (its little move runs from it)
  int tick_dir_ = 0;
  static constexpr double kTickLen = 0.12;
  void delay_step(int dir, double now);
  void delay_reset(double now);
  // the delay's way back to zero: a small arrow before its minus, there once it moved (fading in)
  bool reset_shown_ = false;
  double reset_t0_ = -10;
  bool toast_hot_ = false;       // the cursor is on that button
  bool toast_over_ = false;  // the pointer on the notice (anywhere on it): it stays while it is there
  double toast_alpha_ = 0;
  Rect toast_rect_, toast_btn_rect_;  // window coords / toast-local
  bool toast_hit(int x, int y, bool* on_btn) const;
  // the notice of a film resumed ("▸ 12:34"): with the pointer on it, it reads "from the start"
  // and a click (or Home while it shows) goes back to 0:00, with the same dark passage as a skip
  bool toast_resume_ = false;
  bool toast_chapter_ = false;  // the note is a chapter step's (Page Up / Page Down)
  // (1.5, Biel 3/12, his option 1) the subtitle sync at work with its menu closed: after
  // kSyncSignalAfter s of listening the CC button on the bar carries the menu's light; a sure answer
  // ends it in "CC ✓" (with the bar away too: the subtitle may have moved)
  bool sync_signal_shown_ = false;  // the sign was due for this listening (its end says "CC ✓")
  void resume_from_start(double now);

  // "Skip intro": over the bar's right end while a part to skip plays. It shows for its first
  // 10 s, then with the rest of the controls; the click (or Enter) jumps to the part's end.
  int skip_i_ = -1;              // the part offered (index in in.skip_parts), -1 for none
  int skip_left_ = -1;           // the part just skipped (its time may lag the jump a moment)
  SkipKind skip_kind_ = SkipKind::None;
  double skip_t0_ = -10;         // when that part began to be offered
  static constexpr double kSkipFirst = 8;  // its first showing, counted down
  int skip_line_ = -1;           // the countdown line's length as last staged
  double skip_alpha_ = 0;
  bool skip_hot_ = false, skip_dirty_ = true;
  Rect skip_rect_{};             // window coords
  Canvas skip_base_;
  uint64_t skip_gen_ = 0;
  void update_skip(double now);  // which part plays, and the button's picture
  double skip_leave_t0_ = -10, skip_leave_a_ = 0;  // its click: when, and how visible it was
  bool skip_hit(int x, int y) const { return skip_i_ >= 0 && skip_alpha_ >= 0.5 && skip_rect_.w > 0 && skip_rect_.grow((int)s_).contains(x, y); }
  void skip_now();
 public:
  // the part offered now, for the phone ("opening"... or "" for none) and where its skip lands
  std::string offered_skip(double* to) const;
  void remote_skip() { skip_now(); }  // the phone's "skip": the same as the click
 private:

  // back to the home: a small arrow in the top-left corner, with the rest of the UI
  Fade back_vis_{0, 0, 0.14, 0.30};
  double back_hov_ = 0;
  bool back_hot_ = false;
  std::string back_sig_;
  Rect back_rect() const;
  int card_words_at() const;  // (the song's mini player's words' top: layout_dock, render)
  bool back_hit(int x, int y) const;

  // tooltip on the timeline
  bool tip_on_ = false;
  std::string tip_text_;
  Spring tipx_{55, 1.0, 0.3};    // the preview glides after the cursor, ~35 ms behind, no wobble
  Fade tipvis_{0, 0, 0.08, 0.09};
  std::string tip_ts_;           // last time shown, kept while it fades out
  std::string tip_chapter_;      // "5 · A travessia": the chapter of that moment ("" without chapters)
  bool tip_want() const;
  void tip_frame_size(int& W, int& H) const;
  void tip_size(int& W, int& H) const;

  // "legenda" switch in the CC panel
  Spring sw_ = Spring::rd(0.3, 0.66, 0.01);

  // layout + helpers
  void layout_dock();
  // layout_dock, then the bar sent to its new place (a song's small-window composition that steps
  // aside for the list, or comes back, moves the controls)
  void relayout_card_dock();
  Rect dock_rect() const;  // physical, current animated position
  void anchor_pos(DockAnchor a, double& x, double& y) const;
  void place_target(double& x, double& y) const;
  int hit_dock(int x, int y) const;  // window coords
  int dock_btn_at(int lx, int ly) const;
  void render_dock();
  void render_panel();
  void compose(double now);
  double time_at(int x) const;
  void seek_scrub(int x, bool final);
  void set_volume_from(int x);
  void activate(int btn, double now);
  std::vector<int> focus_order() const;

  void open_panel(Panel p, int btn, double now);
  void close_panel();
  void build_rows();
  // Settings: what Cue keeps between files (the light, smoothing, the interface's size and
  // style, the language), each shown at work in a small picture at the top of the panel as the
  // pointer (or the keyboard) rests on it, with a line that says what it does
  enum Demo { D_AMBIENT, D_SMOOTH, D_SIZE, D_BG, D_LANGUAGE, D_LOOK, D_COLOR, D_TILT, D_ABOUT, D_CHAPTERS, D_VIDEO, D_MUSIC, D_EVEN };  // (D_EVEN: 1.5. D_VIDEO, D_MUSIC: the pages' rows, drawn as the light and the looks)
  int demo_ = D_AMBIENT;       // what the picture shows (the last setting pointed at)
  int demo_seg_ = -1;          // a segment under the pointer (size, background): shown before it is taken
  double demo_t0_ = 0;         // when the picture changed (it fades in)
  double hints_t0_ = -10;
  bool hints_entering_ = false;  // finite entry of the whole visual-hints block
  Canvas hints_canvas_;  // clipped to the hint column; released when hidden/closed
  int demo_frame_ = -1;        // the moving pictures are drawn at 30 frames a second
  bool settings_compact_ = false;  // a short window: no picture, only the settings
  // the interface's page shows Settings' picture as Settings does (on top or beside, with the "i"
  // on); itf_pic_ goes off only when the page with it cannot fit the window
  bool itf_pic_ = true;
  // Settings' pages (interface, video, music): Settings' width and picture, back goes to Settings
  static bool settings_page(Panel p) { return p == Panel::Interface || p == Panel::VideoSet || p == Panel::MusicSet; }
  bool settings_page() const { return settings_page(panel_); }
  bool pic_page() const { return panel_ == Panel::Settings || (settings_page() && itf_pic_); }
  bool pic_top() const { return pic_page() && in.settings_examples && !settings_compact_; }
  bool pic_side() const { return pic_page() && settings_side_; }
  bool settings_side_ = false;     // a short, wide window: the picture beside the rows, on the left
  bool settings_fold_ = false;
  bool settings_tight_ = false;    // shorter still: the groups closer together (settings_fold_: the interface one row deeper)
  // the layouts Settings tries, in order, until one fits (see kSettingsStages): with the examples,
  // the picture on top, beside the rows, then the rows closing up, and only then no picture
  int settings_stage_ = 0;
  bool settings_no_side_ = false;  // over the home, beside would cover the line (a short window): not beside
  // (1.4.2, Biel 26/11) the picture's stages tried again without the rows' air, before the settings
  // go on alone: a window a little shorter (under the air's threshold) kept its picture beside,
  // and a menu being resized went beside, small, beside again, small
  bool settings_breathless_ = false;
  double panel_fit_ = 0;             // > 0: a menu's scale stepped down so it fits whole (see layout_rows)
  bool panel_fit_wanted() const;
  double panel_draw_s() const;       // the open menu's scale: panel_s(), or smaller to fit
  int panel_room_h() const;
  bool settings_over_list() const;
  int home_room_h() const;
  int column_x() const;            // where Settings starts beside the home's column
  int column_fit_x() const;        // (the same, for what fits there: steady as the eyes change size)
  bool beside_column(int w) const;  // a panel this wide fits there
  int across_room_w(double s) const; // the width the sheet across may take
  double home_s() const;
  Rect home_chrome() const;
  void settings_stage(int stage);  // sets the four flags for a stage
  void settings_restart();         // decided afresh: the first stage for the examples' choice
  bool settings_across() const;    // over the home with its list: the stages beside first (kHomeStages)
  int settings_next(int stage) const;
  int settings_first() const;
  bool lang_from_settings_ = false;  // the language list was opened from Settings (back goes there)
  Panel even_from_ = Panel::Settings;  // (1.5, 7/12) "volume equilibrado"'s page was opened from here (back goes there)
  double note_t0_ = -1;  // its footnote changed then: the new words fade in
  static constexpr int kWordButton = 13;  // a switch's word with its arrow: 4 art px before, 3 between, the arrow's 3, 3 after
  static constexpr int kArrowButton = 9;  // the arrow alone (a window too narrow for the word): 3, the arrow's 3, 3
  int toggle_base_w(const Row& r) const;  // art px a switch's row needs without its word
  bool word_room(const Row& r) const;     // its word fits in the panel as wide as its other rows make it (else the arrow alone)
  int rows_w_ = 0;                        // the rows' width in art px, as the last layout made it (without a picture beside)
  void settings_demo_track(double now);
  void render_preview(Canvas& c, const Rect& box, double s, bool tall = false);  // tall: beside the rows, the whole column
  std::array<Spring, 96> tsw_{};  // each switch in a menu glides on its own
  bool switch_on() const { return panel_ == Panel::More || panel_ == Panel::Settings ? in.ambient : panel_ == Panel::Context ? in.cover_tilt : (in.sid != 0 && in.sub_visible); }
  void layout_rows();
  int slider_label_w() const;
  // The one panel: the big panels (Settings and its pages, the subtitles, their style, up next,
  // chapters, the file's details) share one width and one place, their right edge on the bar's,
  // the same distance above it. Small menus (audio, speed, "...") open over their own button.
  bool big_panel() const;
 public:
  // The style panel's sample: what the platform should draw (the box's size in px, the style,
  // the words), "" when no sample is shown. Its key goes back in in.sub_sample_for.
  struct SampleRequest { int w = 0, h = 0; double px = 0; SubStyle style; std::string text, key; };
  SampleRequest sample_request() const;
  // the App's picture of that line (drawn by Windows in the real font); the panel draws again
  void set_sub_sample(std::shared_ptr<const Canvas> pic, std::string key) {
    in.sub_sample = std::move(pic);
    in.sub_sample_for = std::move(key);
    panel_dirty_ = true;
  }
 private:
  bool big_panel(Panel p) const;
  int big_width();                 // art px, the widest of the big panels' rows in this language
  int big_w_ = 0;
  std::string big_key_;
  int rows_need_w() const;         // art px the current rows need
  int seg_need(const Row& r) const;
  Rgb state_ink() const;           // a state that is on: the film's colour, never too dark to read
  int slider_value_w() const;
  int seg_inset() const;
  bool seg_inset_on_ = false;
  bool icon_grid() const;
  // (1.5, 10/12) the menu's place, held while the bar changes shape under it: the controls' background
  // switched on from "interface" made the bar a pill in the middle and the menu went with it, its
  // switch out from under the pointer (a second click hit the picture). -1: not held
  int panel_hold_x_ = -1, panel_hold_y_ = -1;
  void hold_panel_place() { const Rect r = panel_rect(); panel_hold_x_ = r.x; panel_hold_y_ = r.y; }
  Rect panel_rect() const;
  int chrome_room() const;
  int keys_top() const;  // (1.5, 8/12) the shortcut sheet's top: under the window's buttons or the back arrow   // below the window's own buttons
  Rect chrome_rect() const;
  int hit_panel(int x, int y, int* part) const;
  void panel_click(int row, int part, int x, double now);
  void panel_adjust(int row, int dir, double now);
  void slider_set(int row, int x, bool live);
  bool selectable(const Row& r) const;
  void set_speed(double v);  // rounded to 0.05, 0.25..3; tells the engine and redraws
  void style_changed(bool live);

  Rect sub_rect() const;              // where the subtitle is drawn right now
  Rect sub_rect_at(double pos) const;
  Rect sub_band() const;
  bool sub_hit(int x, int y) const;  // over the subtitle's actual lines (where the hand appears)
  bool sub_line_rects(double pos, std::vector<Rect>& out) const;  // false when the layout is not known
  mutable int style_y_ = -1, style_x_ = 0;
  void update_sub_layers();
  double snap_sub(double pos) const;
  double last_lift_ = -1;
  EaseOutMotion subtitle_lift_;  // moves with the dock: starts on the same tick, lands with it
  bool sub_was_shown_ = false;
  double wanted_subtitle_lift() const;
  // a panel over the subtitle: the line stays where it is and steps back (dims) under it, and
  // comes back when the panel goes. Only text the engine colours (not original ASS, not images).
  double wanted_subtitle_dim() const;
  EaseOutMotion subtitle_dim_ = [] { EaseOutMotion m; m.snap(1); return m; }();
  double last_dim_ = 1;
  bool dim_was_shown_ = false;
  static constexpr double kSubDim = 0.28;
  mutable bool lift_cache_valid_=false;
  mutable SubStyle lift_style_;
  mutable Rect lift_dock_;
  mutable int lift_w_=0,lift_h_=0,lift_lines_=0,lift_chars_=0;
  mutable double lift_scale_=0,lift_value_=0,lift_aspect_=0;
  mutable std::vector<std::string> lift_text_;

  int iris_ = 0;  // 0 none, 1 covered (waiting for the picture), 2 opening, 3 closing (going home)
  double iris_t0_ = 0, iris_drawn_ = -1;
  int iris_frame_ = -1;
  void render_iris(double k);
};
