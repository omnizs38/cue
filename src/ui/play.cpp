#include "play.h"
#include "../core/sub_account.h"
#include "../core/version.h"

#include <algorithm>
#include <functional>
#include <bit>
#include <cmath>
#include <cstdlib>

#include "../core/audio_mode.h"
#include "../core/i18n.h"
#include "../core/sub_metrics.h"
#include "../core/sub_style.h"
#include "../core/subtitle_geometry.h"
#include "../core/util.h"
#include "../core/ui_scale.h"

namespace {
constexpr int kDockH = 38;         // art px
constexpr int kRowH = 13;          // Omni row-sheet

// (1.5, 5/12) words in lines no wider than max_w art px (at scale 1): broken at spaces, or between
// characters where a word alone is wider (Japanese and Chinese have no spaces)
// (1.5, 7/12) where "volume equilibrado" acts: each place's word and what it does (EvenWhere's order)
static const str::Id kEvenWhereNames[kEvenWhereCount] = {str::even_smart, str::even_both, str::even_films, str::even_music};
static const str::Id kEvenWhereNotes[kEvenWhereCount] = {str::even_note_smart, str::even_note_both, str::even_note_films, str::even_note_music};
// beside the switch, the same in a word ("tudo", "filmes", "músicas"): a value is short, the page says it whole
static const str::Id kEvenWhereShort[kEvenWhereCount] = {str::even_smart, str::even_both_short, str::even_films_short, str::even_music_short};

static std::vector<std::string> wrap_words(const std::string& t, int max_w) {
  std::vector<std::string> lines;
  std::string line;
  size_t i = 0;
  while (i < t.size()) {
    size_t j = t.find(' ', i);
    if (j == std::string::npos) j = t.size();
    const std::string word = t.substr(i, j - i);
    const std::string joined = line.empty() ? word : line + " " + word;
    if (text_w(joined, 1) <= max_w) line = joined;
    else if (!line.empty() && text_w(word, 1) <= max_w) { lines.push_back(line); line = word; }
    else {  // (a word wider than the line: its characters, as many as fit)
      std::string rest = line.empty() ? word : line + " " + word;
      line.clear();
      size_t k = 0;
      while (k < rest.size()) {
        const size_t from = k;
        next_cp(rest, k);
        const std::string ch = rest.substr(from, k - from);
        if (!line.empty() && text_w(line + ch, 1) > max_w) { lines.push_back(line); line.clear(); if (ch == " ") continue; }
        line += ch;
      }
    }
    i = j + 1;
  }
  if (!line.empty() || lines.empty()) lines.push_back(line);
  return lines;
}
constexpr int kMargin = 14;        // art px from the window edge
// The control bar's rhythm, centre to centre (art px): inside a group, and between groups.
constexpr double kDockBeat = 22;
// The film's bar (Biel's mockup, 16/11): the timeline further under the buttons (row gap 15 -> 21
// art px, so the bar is 44 tall instead of 38), the bar closer to the window's foot (7% of the
// height instead of 12%), and the playback larger and wider apart: -15/+15 at 27 art px from play
// instead of 22, their glyphs in cells of 1.2 art px, play/pause in cells of 1.4 (whole screen
// pixels, so the pixel art stays even; 16/11 13:07: a touch smaller than the first 1.25 / 1.5). Music, the mini player and the card keep their own.
constexpr int kFilmDockH = 41, kFilmTimelineY = 31;  // (16/11: 3 px of art closer than the mockup's, "mais conciso")
constexpr double kFilmFloor = 0.07, kTransportBeat = 27;
// a transport glyph's cell (screen px): k art px, on whole pixels
inline double transport_cell(double s, double k) { return std::max(s, std::round(s * k)); }
// (1.5, 10/12) the film's mini player's -15/+15 and previous/next: 1.2, never as large as play's
// 1.4 on a whole pixel (at 3 both came out 4, and play lost its place as the largest): there, the
// other icons' cell, as at 2 (2 and 3)
inline double mini_skip_cell(double s) {
  const double t = transport_cell(s, 1.2), p = transport_cell(s, 1.4);
  return t >= p && p > s && s == std::floor(s) ? s : t;
}
// (approved 16/11 13:07; the volume keeps its own colours) On the film's bar the playback and the times are always white;
// the rest (volume, speed, the right-hand buttons) rests grey and turns white under the pointer
// (the same 110 ms fade), in both styles. Without the background the rest grey is lighter (150),
// over the picture; with it, the bar's own dim (120), as today.
#ifndef CUE_QUIET_SECONDARIES
#define CUE_QUIET_SECONDARIES 1
#endif
constexpr bool kQuietSecondaries = CUE_QUIET_SECONDARIES;
// The film's mini player with the bar's refinements of 14b (16/11, item 2, approved): the
// secondaries grey at rest, and the pause and the 15-second steps a little larger, in whole
// pixels, as on the film's bar (the volume and the times white, as there)
#ifndef CUE_MINI_REFINED
#define CUE_MINI_REFINED 1
#endif
constexpr bool kMiniRefined = CUE_MINI_REFINED;
constexpr Rgb kFreeDim{150, 150, 150};
// the list button's count: the number itself beside the icon, in the bar's type, a shade quieter
// than the icon (like the speed's "1x"); "99+" past that
std::string queue_badge_text(size_t n) { return n > 99 ? "99+" : std::to_string(n); }
// where a chapter begins, as a list writes it: "6:10", "1:12:30" (no leading zero)
std::string chapter_clock(double t) {
  // (1.5, 11/12) the engine moves a Matroska file's chapters by its first frame's delay (a chapter
  // at 4 s came as 3.979 s in the author's test file, 0.021 s early) and the list said 0:03 for a
  // chapter a click takes to the frame at 0:04, where the bar says 00:04. A chapter less than a
  // tenth of a second before a whole second is that second
  const long long v = (long long)std::floor(std::clamp(std::isfinite(t) ? t : 0.0, 0.0, 1e9) + 0.1);
  char b[32];
  if (v >= 3600) std::snprintf(b, sizeof b, "%lld:%02lld:%02lld", v / 3600, v / 60 % 60, v % 60);
  else std::snprintf(b, sizeof b, "%lld:%02lld", v / 60, v % 60);
  return b;
}
int queue_badge_w(const std::string& t) { return text_w(t, 1); }  // art px
constexpr int kBadgeGap = 3;   // art px between the icon and its number
constexpr int kCapTop = 2;     // art px: where the capitals start in a line of text
constexpr double kCardListGap = 13;  // art px: the card's artist to its list's line
// the film's mini player: two rows (the buttons, then the timeline) along its bottom edge
constexpr int kMiniRowH = 40, kMiniSide = 10, kMiniFoot = 8;  // art px
constexpr int kMiniTimelineKeep = 6;  // art px: how far a hand on the mini player's timeline may drift and keep it
// Settings with its picture beside the rows (a short window): the picture's column, art px
constexpr int kSettingsSide = 196;
constexpr double kHintsEnter = 0.14;
// music's bar along the window's foot (the timeline over the buttons), and the card's inset
constexpr int kMusicDockH = 48, kCardInset = 4;  // art px
// the song's mini player: the timeline to the playback row's middle, the words' foot to the
// timeline, and half the play button's glyph (art px)
constexpr double kCardWordsAir = 12;  // (1.5, 10/12) art px: the song's mini player's words over its playback's box, at the least
// Up next in roomy windows (from this width, art px): this wide, kept this far below the top.
constexpr int kQueueRoomyW = 760, kQueueRoomyPanelW = 320, kQueueTop = 34;
const std::vector<int> kDockProfile = {3, 2, 1};
const std::vector<int> kPanelProfile = {2, 1};
constexpr double kDockFill = 0.92, kPanelFill = 1.0;  // the panels: flat black (no colour shows through)

// ── the floating plates (29/11, Biel) ───────────────────────────────
// The buttons' names, the time over the line and the notices speak the menus' own language: their
// black, their edge, their corners (2, 1 art px), no light or shadow of their own (a first try had
// both, and next to a menu they read as another family: Biel, 29/11). What they add is a caret,
// three art px of steps in the same edge, pointing at what they name.
// The plate W x H (px) at (0, oy) of `c` (the canvas keeps three art px over or under it for the
// caret). caret_x: the caret's middle cell (its left edge, px), -1 for none; up: it points up
static void draw_plate(Canvas& c, int oy, int W, int H, double s, const Palette& p, int caret_x = -1, bool up = false) {
  draw_panel(c, 0, oy, (int)std::lround(W / s), (int)std::lround(H / s), s, kPanelProfile, p.bg, kPanelFill, p.edge, 1.0);
  if (caret_x < 0) return;
  const double a = s, x = caret_x;
  const Rgb fill = p.bg, edge = p.edge;
  if (!up) {
    const double b = oy + H;  // its foot opens over the caret
    c.fill(x - a, b - a, 3 * a, a, fill);
    c.fill(x - 2 * a, b, a, a, edge); c.fill(x - a, b, 3 * a, a, fill); c.fill(x + 2 * a, b, a, a, edge);
    c.fill(x - a, b + a, a, a, edge); c.fill(x, b + a, a, a, fill); c.fill(x + a, b + a, a, a, edge);
    c.fill(x, b + 2 * a, a, a, edge);
  } else {
    const double t = oy;  // its top opens under the caret
    c.fill(x - a, t, 3 * a, a, fill);
    c.fill(x - 2 * a, t - a, a, a, edge); c.fill(x - a, t - a, 3 * a, a, fill); c.fill(x + 2 * a, t - a, a, a, edge);
    c.fill(x - a, t - 2 * a, a, a, edge); c.fill(x, t - 2 * a, a, a, fill); c.fill(x + a, t - 2 * a, a, a, edge);
    c.fill(x, t - 3 * a, a, a, edge);
  }
}
// Play/pause as column spans (7 columns, centered on row 3). Morphing the
// spans keeps every frame a real pixel shape: nothing is resampled.
const double kPlayCols[7] = {7, 7, 5, 5, 3, 3, 1};
const double kPauseCols[7] = {7, 7, 0, 0, 0, 7, 7};

std::string speed_label(double v) {
  char b[16];
  std::snprintf(b, sizeof b, "%.2f", v);
  std::string s = b;
  while (s.back() == '0') s.pop_back();
  if (s.back() == '.') s.pop_back();
  return s + "\xc3\x97";  // ×
}

// Speed: the slider covers 0.25..3 in steps of 0.05; the chips are the usual stops.
constexpr double kSpeedMin = 0.25, kSpeedMax = 3.0;
const double kSpeedChips[6] = {0.5, 1.0, 1.25, 1.5, 2.0, 3.0};
constexpr double kSpeedRoll = 0.18;  // the speed's number rolling to the next (16/11)
const double kSpeedLadder[10] = {0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0};  // [ and ]

std::string speed_plain(double v) {  // "1.25", "2", "0.5": no sign, for the chips
  std::string s = speed_label(v);
  return s.substr(0, s.size() - 2);
}


void draw_playpause(Canvas& c, int x, int y, double s, double t, Rgb col, double a) {
  t = clamp01(t);
  double dip = 1.0 - 0.22 * std::sin(t * 3.14159265);
  int shift = (int)std::lround((1 - t) * s * 0.5);  // optical centre of the triangle
  bool rest = t < 0.001 || t > 0.999;
  for (int i = 0; i < 7; ++i) {
    double hgt = lerp(kPlayCols[i], kPauseCols[i], ease_in_out(t));
    if (rest) {
      // at rest: exact art pixels, spans odd so they stay centred
      int hh = (int)std::lround(hgt);
      if (hh % 2 == 0) hh += (hgt > hh) ? 1 : -1;
      if (hh <= 0) continue;
      c.fill(x + i * s + shift, y + (3 - hh / 2) * s, s, hh * s, col, a);
    } else {
      // in motion: physical px, so the morph glides instead of stepping
      int hp = (int)std::lround(hgt * s);
      if (hp <= 0) continue;
      c.fill(x + i * s + shift, y + (7 * s - hp) / 2, s, hp, col, a * dip);
    }
  }
}
}  // namespace

// ── layout ──────────────────────────────────────────────────────────
// Settings' layouts, tried in this order until one fits: the picture on top, then beside the rows
// (all of Settings still, the sizes in place), and only then the rows closing up (the interface
// one row deeper, then the groups closer), on top or beside; the settings alone last
static const int kSettingsStages[9][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0, 2}, {1, 2}, {2, 0}, {2, 1}, {2, 2}};
void PlayView::settings_stage(int stage) {
  settings_stage_ = std::clamp(stage, 0, 8);
  const int where = kSettingsStages[settings_stage_][0], close = kSettingsStages[settings_stage_][1];
  settings_compact_ = where > 0;
  settings_side_ = where == 1;
  // (since 1.4 the interface's choices are always one row deeper: one line in Settings, with
  // what is chosen written beside it, like the language; Settings is short and of one rhythm)
  settings_fold_ = true;
  settings_tight_ = close >= 2;
}
// (1.4.2, Biel 26/11) over the home with its list, Settings is a sheet across: the picture beside the
// rows first, and the list steps out under it while it is open ("não tem problema tampar os
// recentes"); the picture on top only where the window is too narrow for that. The same stages,
// the ones beside first: as the window shrinks it goes one way, beside, (on top,) alone
static const int kHomeStages[9] = {1, 3, 5, 0, 2, 4, 6, 7, 8};
bool PlayView::settings_across() const { return anchored_ && !anchor_beside_; }
int PlayView::settings_next(int stage) const {
  if (!settings_across()) return stage + 1;
  for (int i = 0; i < 8; ++i) if (kHomeStages[i] == stage) return kHomeStages[i + 1];
  return 8;
}
int PlayView::settings_first() const { return in.settings_examples ? (settings_across() ? kHomeStages[0] : 0) : 6; }
void PlayView::settings_restart() { settings_no_side_ = false; settings_breathless_ = false; settings_stage(settings_first()); }  // (6: no picture, as they are)

void PlayView::resize(int w, int h, double s) {
  bool first = w_ == 0;
  if (first) { style_mix_ = in.controls_free ? 1 : 0; style_motion_.snap(style_mix_); }
  int ow = w_, oh = h_;
  const double old_s = s_;
  if (w != ow || h != oh || s != old_s) panel_hold_x_ = panel_hold_y_ = -1;  // (a new size: the menu finds its place again)
  style_y_ = -1;cc_drag_=false;
  panel_fit_ = 0;  // (decided again for the new size)
  w_ = w; h_ = h; s_ = std::max(1.0, s);
  in.w = w; in.h = h; in.s = s_;
  const int folds_before = (compact_ ? 1000 : 0) + fold_left_ * 100 + fold_right_ * 10 + (fold_steps_ ? 1 : 0);
  layout_dock();
  // (1.5, 9/12) "..." open while the bar folds or unfolds: its rows again, with the buttons the bar
  // just put into it or took back (they appeared only when it was opened again)
  if (panel_ == Panel::More && !first && folds_before != (compact_ ? 1000 : 0) + fold_left_ * 100 + fold_right_ * 10 + (fold_steps_ ? 1 : 0)) build_rows();
  double x, y;
  place_target(x, y);
  if (!first && w == ow && h == oh) {
    if (!dragging_dock_) { px_.target = x; py_.target = y; }  // same size (frame refresh)
  } else if (first || !dragging_dock_) { px_.snap(x); py_.snap(y); }
  dock_dirty_ = panel_dirty_ = true;
  // pictures kept between frames that are drawn in the interface's scale: drawn again in the new
  // one at once (the "skip intro" plate kept its old size in fullscreen until the pointer touched it)
  if (s_ != old_s) skip_dirty_ = toast_dirty_ = true;
  if (panel_ == Panel::More && more_collapsed_ && (w != ow || h != oh || s_ != old_s)) { more_collapsed_ = false; build_rows(); }  // a taller window (or a smaller interface) may hold it all again
  if (panel_ == Panel::Settings && (w != ow || h != oh || s_ != old_s)) {
    settings_restart();  // decided afresh for the new size (or the new interface size)
    build_rows();
  }
  // the interface's page of Settings (Settings folded it there, short of room): a size picked in
  // it (or a window grown) can leave room for all of Settings again, which then comes back with
  // the size in place; still short, the page stays
  if (settings_page() && !first && (w != ow || h != oh || s_ != old_s)) {
    const Panel page = panel_;
    const int btn = panel_btn_;
    const bool kb = pfocus_ >= 0;
    panel_ = Panel::Settings;
    settings_restart();
    build_rows();
    layout_rows();
    if (settings_fold_) { panel_ = page; itf_pic_ = true; }  // (still folded: the same page, its picture decided afresh)
    else {
      // all of Settings again, the pointer or the keyboard on the size
      panel_btn_ = btn;
      phover_ = -1; ppart_ = -1;
      pfocus_ = -1;
      if (kb) for (int i = 0; i < (int)rows_.size(); ++i) if (rows_[i].id == R_UISCALE) pfocus_ = i;
    }
    build_rows();
  }
  if (panel_ != Panel::None) layout_rows();
}

void PlayView::layout_dock() {
  ++layouts_;
  const int W = w_ / s_, H = h_ / s_;
  const bool music = in.audio_only, cc = !music || !in.subs.empty();
  const bool audio_btn = in.audios.size() > 1;
  const int slot = 17;
  const double beat = kDockBeat;
  layout_free_ = in.controls_free;
  layout_queue_=in.queue_active;layout_next_=in.queue_active||music;layout_ends_=(in.has_prev?1:0)|(in.has_next?2:0);
  layout_music_=music;layout_cc_=cc;
  // the bar keeps 14 px of air from the window's sides; a narrow window (a vertical video) gives
  // some of it back, down to 4, before anything else has to go
  int avail = std::max(0, W - 2 * kMargin);
  const int ssw = text_w(speed_plain(in.speed), 1) + 4 + 8;  // the speed slot hugs its words
  // The bar folds by priority until it fits. Play stays on the bar's centre, so each side must
  // fit its own half: the left side (how it sounds) first shortens the volume line, hands
  // speed to "...", then folds the volume into its icon; the right side hands over repeat, up
  // next, audio and subtitles, in that order. A side folds only as far as it has to. When
  // even that is not enough with a playlist, the 15-second steps go (previous/next stay); and
  // when nothing fits, the bar becomes the mini player. Every key keeps working throughout.
  struct Fold { int vol_w; bool speed, loop, queue, audio, cc, steps, mini, shuffle; };
  struct Left { int vol_w; bool speed; };
  const bool portrait = !music && compact_video_dock(s_, w_, h_);
  const Left lefts[] = {{portrait ? 0 : 49, true}, {portrait ? 0 : 30, true}, {portrait ? 0 : 30, portrait}, {0, false}};
  // right side: how many of loop, queue, audio, subtitles remain (dropped in that order)
  std::vector<int> right_ids;  // the optional right buttons, in the order they leave
  // (the mini player's button, films and music alike: one click away; it is the first to step
  // into "..." when room runs out. A film keeps it in the picture's menu too)
  const bool mini_btn = !in.mini_player && !in.fullscreen;
  if (mini_btn) right_ids.push_back(B_MINI);
  // (music: shuffle beside repeat; it steps into "..." right after the mini player's button)
  const bool shuffle_btn = music;
  if (shuffle_btn) right_ids.push_back(B_SHUFFLE);
  right_ids.push_back(B_LOOP); right_ids.push_back(B_QUEUE);
  if (audio_btn) right_ids.push_back(B_AUDIO);
  if (cc) right_ids.push_back(B_CC);
  const int n_left = 4, n_right = (int)right_ids.size() + 1;
  // music's list button carries how many songs the list holds: its slot grows by the tag
  const bool badge = music && !mini_ && in.queue_active && in.queue.size() > 1;
  const double badge_w = badge ? kBadgeGap + queue_badge_w(queue_badge_text(in.queue.size())) : 0.0;
  layout_badge_ = badge ? (int)queue_badge_text(in.queue.size()).size() : 0;
  auto left_w = [&](int i) { const Left& l = lefts[i]; return 23.0 + (l.vol_w > 0 ? 2 + l.vol_w : 0) + (l.speed ? 7 + ssw : 0); };
  const int queue_at = (mini_btn ? 1 : 0) + (shuffle_btn ? 1 : 0) + 1;
  auto right_w = [&](int j) { int n = 2 + (int)right_ids.size() - j; return 5.0 + slot + (n - 1) * beat + (j <= queue_at ? badge_w : 0); };  // j buttons gone (the list's tag goes with the list)
  const bool can_drop_steps = !music && layout_next_;
  auto reach_of = [&](bool steps) { return (!music ? (layout_next_ && steps ? kTransportBeat + beat : kTransportBeat) : beat) + 8; };
  auto need = [&](int i, int j, bool steps) { return 2 * std::max(left_w(i), right_w(j)) + 2 * (reach_of(steps) + 8); };
  const double need_full = need(0, 0, true);
  const double need_least = need(n_left - 1, n_right - 1, !can_drop_steps);
  if (avail < need_least) avail = std::max(avail, std::min((int)std::ceil(need_least), W - 8));
  // the bar's own width, as before: grows with the window within reason, a touch tighter for
  // music, wide in the free style, never past the window's margins
  // (the room a fold needs to come back is part of the bar's own width: a window that can hold
  // the whole bar always gives it enough to unfold again)
  constexpr int kHyst = 10;  // art px
  double DW = std::clamp((int)std::lround(W * 0.44), 290, 360);
  DW = std::max(DW, need_full + kHyst);
  if (music_w_ > 0) {
    const double tight = need_full + 16;
    DW = std::max(need_full + kHyst, lerp(DW, std::min(DW, tight), music_w_));
  }
  // music's room, the bar with its background (29/11, Biel): from the tip of one wing to the
  // other, the composition's own width. At 44% of the window, capped at 360, it stood at the
  // least its buttons need and crowded them; the film's bar keeps that rule. Never narrower than
  // before, and the same width with the list open or closed (the framing without the list)
  if (music && in.cover_scene && !(in.mini_player && !in.fullscreen) && view().frame == MusicFrame::Centre) {
    int top = h_;
    if (const Rect d = blur_cloud().controls; d.h > 0 && d.cy() > h_ / 2) top = d.y;
    const MusicScene& S = in.music_scene;
    const MusicView V = music_view(S, MusicFrame::Centre, w_, h_, top, music_centre_below(), music_stack_above(), -1, false);
    const double wings = std::floor((S.side + 2.0 * (S.wing_gap + S.wing_w)) * V.f / s_);
    if (std::isfinite(wings) && wings > DW) DW = wings;
  }
  {
    int free_width = std::clamp((int)(W * 0.85), (int)DW, 800);
    DW = lerp(DW, free_width, style_mix_);
  }
  // music in a roomy window (and the strip), without the bar's background: the bar along the
  // window's foot, nearly edge to edge, the timeline over the buttons. With its background it is
  // the film's bar (a compact panel, centred low), a long dark band read as heavy under a cover
  // (switching the background in Settings: one bar becomes the other halfway through its fade)
  const bool music_full = music && in.cover_scene && style_mix_ >= 0.5 && !(in.mini_player && !in.fullscreen) && !music_frame_stacked(view().frame);
  if (music_full) {
    const double mx = std::max<double>(kMargin, W * 0.05);
    DW = std::max(need_full + kHyst, std::min(W - 2 * mx, 1500.0));
  }
  if (portrait) DW = std::min(DW, std::max(need(n_left - 1, n_right - 1, true) + 40.0, 230.0));
  DW = std::min(DW, (double)avail);
  // mini player: the window cannot hold even the folded bar (or is too short for it); leaving
  // it asks for a little room to spare, so a window at the edge does not flicker between them
  music_compact_ = false;
  const int short_h = kDockH + 2 * kMargin + 30;
  bool mini = DW < need_least || H < short_h;
  if (mini_ && !mini && (DW < need_least + kHyst || H < short_h + kHyst)) mini = true;
  if (in.mini_player && !in.fullscreen) mini = true;  // asked for: the window is the mini player
  mini_ = mini;
  // music framed close (the cover alone, or with its words under it), and the mini player of a
  // song: one composition, the cover, its words, then the bar right under them (not pinned to
  // the window's floor), the timeline above previous · play · next
  // a song's mini player is a card: the cover on the left, its words and the bar beside it
  // (not tied to the cover's picture being up: a song change takes it down for a moment, and the
  // card must not fall back to the full composition and its spectrum meanwhile)
  cmode_ = card_mode_for();
  if ((cmode_ == 2 || cmode_ == 3) && panel_ == Panel::Queue) {
    card_ = true;
    close_panel();  // (lays the bar out again, without the list)
    if (panel_ != Panel::Queue) return;
  }
  layout_fila_ = in.queue_active && in.queue.size() > 1;
  card_ = music && ((in.mini_player && !in.fullscreen) || cmode_ > 0);
  stack_ = !card_ && music && in.cover_scene && music_frame_stacked(view().frame) && !mini_;
  music_full_ = music_full && !mini_;
  layout_frame_ = (int)view().frame;
  layout_scene_ = in.cover_scene;
  // the film's mini player: two rows along the bottom edge, the buttons over the timeline
  const bool mini_row = mini_ && !stack_ && !card_;
  mini_row_ = mini_row;
  film_bar_ = !music && !mini_row && !stack_ && !card_;
  dh_ = (mini_row ? kMiniRowH : music_full_ ? kMusicDockH : film_bar_ ? kFilmDockH : kDockH) * s_;
  compact_ = !mini_ && DW < need_full;
  Fold F{0, false, false, false, false, false, false, false, false};
  if (!mini_ || stack_ || card_) {
    // each side: the least folded level that fits its half; unfolding needs room to spare
    auto pick = [&](int count, int prev, auto width, double half) {
      int i = count - 1;
      for (int k = 0; k < count; ++k) if (width(k) <= half) { i = k; break; }
      if (i < prev) {
        int roomy = count - 1;
        for (int k = 0; k < count; ++k) if (width(k) + kHyst / 2.0 <= half) { roomy = k; break; }
        i = std::min(prev, std::max(i, roomy));
      }
      return i;
    };
    bool steps = !(can_drop_steps && fold_steps_);
    if (can_drop_steps) {
      // the steps come back only when both sides fit with them, with room to spare
      double half_with = (DW - 2 * (reach_of(true) + 8)) / 2;
      bool fits_with = left_w(n_left - 1) <= half_with - (fold_steps_ ? kHyst / 2.0 : 0) && right_w(n_right - 1) <= half_with - (fold_steps_ ? kHyst / 2.0 : 0);
      steps = fits_with;
    }
    fold_steps_ = can_drop_steps && !steps;
    const double half = (DW - 2 * (reach_of(steps) + 8)) / 2;
    if (music_full_) {
      // music's bar along the foot lays its rows out on its own measures (see the music_full_ layout:
      // previous and next 36 from the middle, the right row 25 apart, the volume from 24 and the speed
      // 10 after it); folded by the bar's measures, its list's tag ran over "next" in a tight window
      // (17/11: "maior" at 960 x 520, 100%)
      auto left_mf = [&](int i) { const Left& l = lefts[i]; return (l.vol_w > 0 ? 24.0 + l.vol_w : 22.0) + (l.speed ? 10 + ssw : 0); };
      auto right_mf = [&](int j) { int n = 2 + (int)right_ids.size() - j; return 5.0 + slot + (n - 1) * 25.0 + (j <= queue_at ? badge_w : 0); };
      const double half_mf = DW / 2 - (36 + 8) - 8;
      fold_left_ = pick(n_left, fold_left_, left_mf, half_mf);
      fold_right_ = pick(n_right, fold_right_, right_mf, half_mf);
    } else {
      fold_left_ = pick(n_left, fold_left_, left_w, half);
      fold_right_ = pick(n_right, fold_right_, right_w, half);
    }
    // the steps are worth more than anything the sides hold: they leave last, and the room they
    // free never brings back something of lower priority
    if (fold_steps_) { fold_left_ = n_left - 1; fold_right_ = n_right - 1; }
    // music in a reduced window (the cover framed alone or with its words under it): the bar is
    // only what a song needs at a glance, previous, play, next and the timeline, with the volume
    // as its icon; the rest is in "..." (full screen too: a double click still does it)
    music_compact_ = stack_ || card_;
    if (music_compact_) { fold_left_ = n_left - 1; fold_right_ = n_right - 1; }
    if (portrait) fold_right_ = n_right - 1;
    const Left& L = lefts[fold_left_];
    F.vol_w = L.vol_w; F.speed = L.speed; F.steps = steps;
    auto kept = [&](int id) {
      for (size_t k = 0; k < right_ids.size(); ++k) if (right_ids[k] == id) return (int)k >= fold_right_;
      return false;
    };
    F.loop = kept(B_LOOP); F.queue = kept(B_QUEUE); F.audio = audio_btn && kept(B_AUDIO); F.cc = cc && kept(B_CC); F.mini = mini_btn && kept(B_MINI); F.shuffle = shuffle_btn && kept(B_SHUFFLE);
  }
  dock_step_ = mini_row ? 99 : fold_left_ + fold_right_ + (fold_steps_ ? 1 : 0);
  if (music_compact_) DW = std::min(DW, std::max(need(n_left - 1, n_right - 1, true) + 40, 196.0));  // compact: just the controls' width
  if (card_ && cmode_ == 1) {
    // Compacto, in art px: the cover large in the middle under the window's top strip, the
    // timeline a line on its foot (its whole width), previous · play · next under it. No words,
    // no spectrum, no volume, no "..." (the window's buttons, the right click and the keys stay)
    const double top = kStrip + 4, below = 34, pad = std::max(10.0, W * 0.06);
    const double side = std::max(40.0, std::min(W - 2 * pad, H - top - below - std::max(8.0, H * 0.04)));
    const double cx = (W - side) / 2, cy = top + std::max(0.0, (H - top - below - side) * 0.45);
    card_cover_ = {(int)std::lround(cx * s_), (int)std::lround(cy * s_), (int)std::lround(side * s_), (int)std::lround(side * s_)};
    card_col_ = {(int)std::lround(cx * s_), (int)std::lround((cy + side) * s_), (int)std::lround(side * s_), (int)std::lround(below * s_)};
    card_dock_x_ = cx; card_dock_y_ = cy + side - 4;
    card_rows_[1] = 3; card_rows_[0] = 3 + 22; card_rows_[2] = card_rows_[0];
    card_list_bottom_ = 0;
    dh_ = (int)std::lround((card_rows_[0] + 12) * s_);
    card_words_y_ = card_words_h_ = 0;
    DW = side;
  } else if (card_ && cmode_ == 4) {
    // wide and low (the rascunho's 4), in art px: the cover with its wings on the left, a column
    // beside it with the title, the artist, the timeline (its times at both ends) and previous ·
    // play · next under it. No list line, no bar's sheet, no volume or "..."
    const MusicScene& S = in.music_scene;
    const double top = kStrip, pad = std::max(10.0, H * 0.08);
    const double side = std::max(40.0, H - top - 2 * pad);
    const double k = side / std::max(1, S.side), wing = (S.wing_gap + S.wing_w) * k;
    const double colw = std::clamp(W * 0.34, 170.0, 360.0), gap = 28;
    const double group = side + 2 * wing + gap + colw;
    const double gx = std::max(pad, (W - group) / 2), cx = gx + wing, cy = top + (H - top - side) / 2;
    card_cover_ = {(int)std::lround(cx * s_), (int)std::lround(cy * s_), (int)std::lround(side * s_), (int)std::lround(side * s_)};
    const double colx = cx + side + wing + gap;
    const double cw = std::max(60.0, std::min(colw, W - colx - pad));
    card_col_ = {(int)std::lround(colx * s_), (int)std::lround(cy * s_), (int)std::lround(cw * s_), (int)std::lround(side * s_)};
    // the words, the timeline and the playback as one block, its middle on the cover's (15/11: placed
    // by fractions of the cover, a low window's block ran past the cover's foot, the pause against
    // the window's edge); in a window too low for it, from the top, never past the foot's margin
    card_rows_[1] = 6; card_rows_[0] = 6 + 24; card_rows_[2] = card_rows_[0];
    const double words_h = 40, gapw = 8, dock_h = card_rows_[0] + 12, block = words_h + gapw + dock_h;
    const double by = std::max(top + 2, std::min(cy + side / 2 - block / 2, H - std::max(6.0, pad * 0.6) - block));
    card_words_y_ = (int)std::lround(by * s_);
    card_words_h_ = (int)std::lround(words_h * s_);
    card_dock_x_ = colx; card_dock_y_ = by + words_h + gapw;
    card_list_bottom_ = 0;
    dh_ = (int)std::lround((card_rows_[0] + 12) * s_);
    DW = cw;
  } else if (card_ && cmode_ == 5) {
    // tall (the rascunho's 3), in art px: the cover with its wings at the top, the title and the
    // artist centred under it, the queue under them (when there is one and it has room), and along
    // the foot the timeline between its two times over one row: the volume, previous · play ·
    // next, "..."
    const MusicScene& S = in.music_scene;
    const double pad = std::clamp(W * 0.045, 10.0, 22.0), top = kStrip + 4;
    const double bar_h = 48, bar_y = H - std::max(6.0, pad * 0.5) - bar_h;
    const double wing = (S.wing_gap + S.wing_w) / (double)std::max(1, S.side);  // each wing, in cover sides
    const double words = 46, gap = 14, room = bar_y - 8 - top;
    const double side_w = (W - 2 * pad) / (1 + 2 * wing);
    bool list = in.queue_active && in.queue.size() > 1;
    const double list_least = kFilaHead + 3 * kFilaRow + 2;  // (the heading and three songs, whole pixels at any scale)
    double side = std::min({side_w, H * 0.34, room - 4 - gap - words - 12 - list_least});
    if (list && side < 64) list = false;  // (no room for both: the cover and its words alone)
    if (!list) side = std::min(side_w, room - gap - words);
    side = std::max(40.0, std::floor(side));
    const double cx = (W - side) / 2, cy = list ? top + 4 : top + std::max(0.0, (room - side - gap - words) * 0.45);
    card_cover_ = {(int)std::lround(cx * s_), (int)std::lround(cy * s_), (int)std::lround(side * s_), (int)std::lround(side * s_)};
    card_col_ = {(int)std::lround(pad * s_), (int)std::lround((cy + side + gap) * s_), (int)std::lround((W - 2 * pad) * s_), (int)std::lround(words * s_)};
    card_words_y_ = card_col_.y; card_words_h_ = card_col_.h;
    const double ly = cy + side + gap + words + 12;
    fila_ = list ? Rect{card_col_.x, (int)std::lround(ly * s_), card_col_.w, (int)std::lround((bar_y - 8 - ly) * s_)} : Rect{};
    card_dock_x_ = pad; card_dock_y_ = bar_y;
    card_rows_[1] = 8; card_rows_[0] = 8 + 26; card_rows_[2] = card_rows_[0];
    card_list_bottom_ = 0;
    dh_ = (int)std::lround(bar_h * s_);
    DW = W - 2 * pad;
  } else if (card_ && cmode_ == 3) {
    // the strip (Micro in a strip), in art px: the cover on the left, the title and the artist
    // beside it, previous · play · next right after them. No timeline, volume or "..."
    // (28/11, Biel's sketch: the cover a little larger; more air between it and the words; cover,
    // words and playback one group from the left, whatever a wide window has to spare on the
    // right: the playback no longer runs to the window's far end, a void between it and the words)
    const double pad = std::clamp(std::floor(H * 0.10), 6.0, 12.0), side = std::max(16.0, H - 2 * pad);
    // (the cover starts after the corner arrow's column: the arrow lay over its corner)
    const double cx = std::max(pad, (double)(WindowChrome::kInset + WindowChrome::kSize + 4)), cy = std::floor((H - side) / 2);
    // without a cover the engine's spectrum stands in its place, wider than the cover (768 x 400
    // of the scene for a 520 cover): framed smaller, all of it stays inside the cover's square
    // and never reaches the words (28/11: it ran over the title's first letter)
    layout_strip_spec_ = strip_spectrum();
    const double q = layout_strip_spec_ ? std::max(8.0, std::floor(side * in.music_scene.side / std::max(in.music_scene.side, kMusicSpectrumW))) : side;
    const double qo = std::floor((side - q) / 2);
    card_cover_ = {(int)std::lround((cx + qo) * s_), (int)std::lround((cy + qo) * s_), (int)std::lround(q * s_), (int)std::lround(q * s_)};
    // the words' column, then the playback: the gaps give way before the words go under 72 px
    double gap = std::clamp(std::round(side * 0.36), 16.0, 32.0), beat = 44;
    const double after = 8, right = 8, words_max = 176, words_min = 72;
    auto dock_w = [&] { return 2 * beat + 30; };
    auto room = [&] { return W - right - dock_w() - after - (cx + side + gap); };
    if (room() < words_min) gap = std::max(12.0, gap - (words_min - room()));
    if (room() < words_min) beat = 38;  // (as the strip had it before)
    const double colx = cx + side + gap, colw = std::clamp(std::floor(room()), 0.0, words_max);
    // (the words centred on the cover's middle, as the playback is: see render_dock)
    card_col_ = {(int)std::lround(colx * s_), (int)std::lround(cy * s_), (int)std::lround(colw * s_), (int)std::lround(side * s_)};
    // (the playback is level with the cover's middle, under the window's buttons' row, never on it:
    // the window is at least 80 px of art high, the buttons end at 18 and the playback starts at 26)
    strip_beat_ = beat;
    card_dock_x_ = colx + colw + after; card_dock_y_ = 0;
    // (28/11, Biel's drawing) a strip wide enough for it takes the timeline between its two
    // times, the playback at its right end; a narrower one stays as above (a timeline of a few
    // dozen px there was too short to aim at and squeezed the title). Measured on the drawing, in
    // art px: the words as wide as they are, 36 to the time played, the times at the title's
    // size, 26 to the line and 16 after it, the length 41 from previous' middle, previous · play
    // · next 49 apart, next's middle 61 from the window's edge. 16 px of slack, so a window
    // dragged at that width does not flicker between the two
    {
      const double tts = px_round(s_ * 1.5);  // (the title's size: one and a half, render_music)
      auto art_w = [&](const std::string& t, double sc) { return t.empty() ? 0.0 : std::ceil(text_w(t, sc) / s_); };
      const std::string& who = !in.music_by.empty() ? in.music_by : in.music_artist;
      layout_strip_words_ = in.music_title + "\n" + who;
      const double words_w = std::clamp(std::max(art_w(in.music_title, tts), art_w(who, std::max(s_, px_floor(s_ * 1.25)))), 60.0, words_max);
      const double tw = art_w(in.dur >= 3600 ? "0:00:00" : "00:00", tts);
      const double x0 = colx + words_w + kStripWordsGap;  // the time played starts here
      const double need = 2 * tw + kStripLineIn + 120 + kStripLineOut + kStripToPrev + 2 * kStripBeat + kStripNextEdge;
      strip_line_ = W - x0 >= need + (strip_line_ ? 0.0 : 16.0);
      if (strip_line_) {
        card_col_.w = (int)std::lround(words_w * s_);
        card_dock_x_ = x0;
        strip_beat_ = kStripBeat;
        DW = W - x0;
      }
    }
    card_rows_[0] = card_rows_[1] = card_rows_[2] = H / 2.0;
    card_list_bottom_ = 0;
    dh_ = (int)std::lround(H * s_);
    card_words_y_ = card_col_.y; card_words_h_ = card_col_.h;
    if (!strip_line_) DW = dock_w();
  } else if (card_ && cmode_ == 2) {
    // Micro, in art px: the cover is the window (its largest square, in the middle). The controls
    // are a veil over the whole cover, up only with the pointer: previous · play · next large in
    // the middle, the title at the foot on the left, the time on the right, the timeline the
    // cover's bottom edge. (The bar hides like a film's: see pinned)
    // (17/11: from the window's own px, not its whole art px: at the half scales the cover and its
    // veil came out 1 or 2 px short of the window, a sliver of the scene along the right and the foot)
    const double Wd = w_ / (double)s_, Hd = h_ / (double)s_;
    const double side = std::max(40.0, std::min(Wd, Hd));
    const double cx = (Wd - side) / 2.0, cy = (Hd - side) / 2.0;
    card_cover_ = {(int)std::lround(cx * s_), (int)std::lround(cy * s_), (int)std::lround(side * s_), (int)std::lround(side * s_)};
    card_col_ = card_cover_;
    card_dock_x_ = cx; card_dock_y_ = cy;
    // (15/11: the timeline 12 px of art up from the cover's foot, the words over it. On the very
    // edge it lay inside Windows' own border for sizing the window: a press there sized the window)
    card_rows_[0] = side / 2; card_rows_[1] = side - 12; card_rows_[2] = side - 30;
    card_list_bottom_ = 0;
    dh_ = (int)std::lround(side * s_);
    card_words_y_ = card_words_h_ = 0;
    DW = side;
  } else if (card_) {
    // The song's mini player (the card), in art px: the cover a square low on the left, under the
    // window's top strip (the back arrow and the window's buttons), and beside it one block centred
    // on the cover's height, on one axis: the title, the artist and the album's list; previous ·
    // play · next; the timeline with the time at its end; the volume and "..." on the column's ends
    // (1.5, 9/12, Biel's B: the words held to the cover's top and the controls to its foot left a
    // gap of whatever was over between them; 10/12: the controls back as 1.4.2 had them, under the
    // words). The same air everywhere: left of the cover, under it, between it and the words and
    // right of them
    const double pad = std::max(10.0, H * 0.075), top = kStrip + 4;
    const double side = std::max(40.0, std::min({H * 0.75, H - pad - top, W * 0.40}));
    const double cy = H - pad - side;
    card_cover_ = {(int)std::lround(pad * s_), (int)std::lround(cy * s_), (int)std::lround(side * s_), (int)std::lround(side * s_)};
    // (in whole px from the cover's own: the same air on both sides of the words, not 1 or 2 px
    // apart by rounding each edge on its own)
    const int air = card_cover_.x, col_x = card_cover_.r() + air;
    card_col_ = {col_x, card_cover_.y, std::max((int)std::lround(100 * s_), w_ - air - col_x), card_cover_.h};
    const double bx = card_col_.x / (double)s_, bw = card_col_.w / (double)s_;
    // (1.5, Biel 10/12: "gosto muito dos ícones da 1.4.2 e da posição dos elementos, porém o nome
    // da música e artista prefiro a atual") the controls as 1.4.2 drew them, on one even step: the
    // playback, the timeline, the volume and "..." level with the cover's foot (as 1.4.2); the
    // words centred in the room over them, from the cover's top to kCardWordsAir over the
    // playback: the same air over and under them, two groups apart (as B had them)
    const double step = std::clamp(side * 0.17, 22.0, 34.0);
    const double below = 2 * step + 5;                            // down to the volume's foot
    const double yt = cy + side - below;  // (the words shrink to the room over it: render_music)
    const double yl = yt + step, yb = yl + step;
    card_dock_x_ = bx - kCardInset; card_dock_y_ = yt - 10;
    // the album's list open: it takes the column down to the timeline, which comes down to the
    // foot's row, and the playback steps into that row, between the volume and "..." (1.4.2)
    const bool list = panel_ == Panel::Queue;
    const double ll = list ? yb - 18 : yl;
    card_rows_[0] = 10 + (list ? yb - yt : 0); card_rows_[1] = 10 + (ll - yt); card_rows_[2] = 10 + (yb - yt);
    card_list_bottom_ = (int)std::lround((ll - 10) * s_);
    dh_ = (int)std::lround((yb - yt + 15) * s_);
    // the words: centred in the room from the cover's top to kCardWordsAir over the playback's
    // box (render_overlays), which is the most they may take
    card_words_foot_ = yt - 10 - kCardWordsAir;
    card_words_y_ = (int)std::lround(cy * s_);
    card_words_h_ = (int)std::lround(std::max(20.0, card_words_foot_ - cy) * s_);
    layout_card_words_ = card_words_px_; layout_card_cap_ = card_cap_px_;
    DW = bw + 2 * kCardInset;
  } else { card_cover_ = card_col_ = {}; }
  if (!(card_ && cmode_ == 5)) fila_ = {};
  if (mini_row) DW = std::max(120, W - 2 * kMiniSide);  // edge to edge, a little in from the window's sides
  dw_ = (int)std::lround(DW * s_);
  vol_folded_ = mini_ || F.vol_w == 0;  // the mini player's volume is its icon too
  // what lives in "..." now (only buttons that exist for this file)
  overflow_ = 0;
  auto ovf = [&](int id, bool exists, bool shown) { if (exists && !shown) overflow_ |= 1u << id; };
  ovf(B_SPEED, true, F.speed); ovf(B_LOOP, true, F.loop); ovf(B_QUEUE, true, F.queue);
  ovf(B_AUDIO, audio_btn, F.audio); ovf(B_CC, cc, F.cc); ovf(B_MINI, mini_btn, F.mini); ovf(B_SHUFFLE, shuffle_btn, F.shuffle);
  if (mini_ || music_compact_) { ovf(B_FS, true, false); }

  hots_.clear();
  std::array<bool, B_COUNT> seen{};
  // anchors: 0 the left edge, 1 the centre, 2 the right edge (offsets in art px from it)
  auto add = [&](int id, int anchor, double rel, double y, double ww, double hh, bool hit = true) {
    double base = anchor == 0 ? 0 : anchor == 1 ? DW / 2 : DW;
    if (hit) hots_.push_back({id, {(base + rel) * s_, y * s_, ww * s_, hh * s_}});
    Slot& sl = slots_[id];
    seen[id] = true;
    const bool fresh = !sl.shown || !slots_ready_ || sl.anchor != anchor;
    sl.anchor = anchor; sl.y = y; sl.h = hh; sl.shown = true;
    sl.rel.target = rel; sl.wid.target = ww; sl.ys.target = y;
    if (fresh && sl.vis.v <= 0) { sl.rel.snap(rel); sl.wid.snap(ww); sl.ys.snap(y); }
    if (!slots_ready_) { sl.rel.snap(rel); sl.wid.snap(ww); sl.ys.snap(y); sl.vis.v = 1; }
    sl.vis.target = 1;
  };
  const int y1 = 13, row_y = stack_ || card_ ? 20 : y1 - 8;  // stacked and the card: the timeline first, the buttons under it
  if (mini_row) {
    // the buttons: the volume on the left, the playback in the middle, "..." on the right; under
    // them the timeline, the time on each side of it (back to full size: the arrow at the top-left)
    const double by = 3;
    add(B_VOL, 0, 10, by, 17, 16);
    add(B_MORE, 2, -10 - slot, by, slot, 16);
    if (layout_next_ && DW >= 4 * beat + 80) {
      add(B_PREV, 1, -2 * beat - 8, by, 16, 16);
      add(B_NEXT, 1, 2 * beat - 8, by, 16, 16);
    }
    add(B_REW, 1, -beat - 8, by, 16, 16);
    add(B_PLAY, 1, -8, by, 17, 16);
    add(B_FWD, 1, beat - 8, by, 16, 16);
    const bool hours = in.dur >= 3600;
    const int tw = text_w(hours ? "-0:00:00" : "-00:00", 1);
    const int ty = kMiniRowH - 9;  // the timeline's line
    double tx0 = 8, tx1 = DW - 8;
    mini_times_ = tx1 - tx0 - 2 * (tw + 9) >= 60;
    if (mini_times_) { mini_t0_ = 8; mini_t1_ = DW - 8 - tw; tx0 += tw + 9; tx1 -= tw + 9; }
    tl_ = {(int)std::lround(tx0 * s_), ty * s_, (int)std::lround((tx1 - tx0) * s_), s_};
    // (1.4.2, Biel: the hover was touchy, a hand drifting 3 px off the thin line ended the
    // preview. The line takes the whole lower row, from just under the buttons to the bar's foot;
    // once on it, hit_dock keeps it a little further: see kMiniTimelineKeep)
    add(B_TIMELINE, 0, tx0 - 3, ty - 10, tx1 - tx0 + 6, kMiniRowH - (ty - 10));
    if (mini_times_) add(B_TIME, 0, DW - 12 - tw, ty - 7, tw + 8, 14);  // (the length's side: it turns into what is left)
    dur_shown_ = false;
    layout_hours_ = hours;
    layout_audio_count_ = in.audios.size();
  } else if (card_ && cmode_ == 4) {
    // wide and low: the timeline between its two times, the playback centred under it
    const double b = 30, r0 = card_rows_[0], r1 = card_rows_[1];
    const bool hours = in.dur >= 3600;
    const int tw = text_w(hours ? "0:00:00" : "00:00", 1) + 8;
    tl_ = {(int)std::lround(tw * s_), (int)std::lround(r1 * s_), (int)std::lround((DW - 2 * tw) * s_), s_};
    add(B_TIMELINE, 0, tw, r1 - 5, DW - 2 * tw, 10);
    add(B_TIME, 2, -(tw - 4), r1 - 7, tw - 4, 14);  // (the length's side: it turns into what is left)
    add(B_PREV, 1, -b - 8, r0 - 8, 16, 16);
    add(B_PLAY, 1, -11, r0 - 10, 22, 20);
    add(B_NEXT, 1, b - 8, r0 - 8, 16, 16);
    layout_hours_ = hours;
    layout_audio_count_ = in.audios.size();
    dur_shown_ = true;
  } else if (card_ && cmode_ == 5) {
    // tall: the timeline between its two times; under it the volume at the left end, the playback
    // in the middle, "..." at the right end
    const double b = 30, r0 = card_rows_[0], r1 = card_rows_[1];
    const bool hours = in.dur >= 3600;
    const int tw = text_w(hours ? "0:00:00" : "00:00", 1) + 8;
    tl_ = {(int)std::lround(tw * s_), (int)std::lround(r1 * s_), (int)std::lround((DW - 2 * tw) * s_), s_};
    add(B_TIMELINE, 0, tw - 3, r1 - 7, DW - 2 * tw + 6, 14);
    add(B_TIME, 2, -(tw - 4), r1 - 7, tw - 4, 14);  // (the length's side: it turns into what is left)
    add(B_PREV, 1, -b - 8, r0 - 8, 16, 16);
    add(B_PLAY, 1, -11, r0 - 10, 22, 20);
    add(B_NEXT, 1, b - 8, r0 - 8, 16, 16);
    // (the icons' own edges on the column's: the volume starts where the time does, "..." ends
    // where the length does)
    const BitmapDef* vb = bmp("sound-on");
    const BitmapDef* mb = bmp("more");
    const double vw = vb ? vb->w : 9, mw = mb ? mb->w : 9;
    add(B_VOL, 0, -(17 - vw) / 2, r0 - 8, 17, 16);
    add(B_MORE, 2, -(slot + mw) / 2, r0 - 8, slot, 16);
    layout_hours_ = hours;
    layout_audio_count_ = in.audios.size();
    dur_shown_ = true;
  } else if (card_ && cmode_ == 3) {
    // the strip: the playback alone, right after the words, level with the cover's middle
    // (28/11: a little wider apart, 44 px of art from play's middle; 38 in a tight window)
    const double b = strip_beat_, r0 = card_rows_[0];
    tl_ = {};
    const bool hours = in.dur >= 3600;
    if (strip_line_) {
      // the wide strip: the time played, the timeline, the length (clicked: what is left), then
      // previous · play · next at the right end, all on the cover's middle
      const double pc = DW - kStripNextEdge - b;  // play's middle
      add(B_PREV, 0, pc - b - 14, r0 - 14, 28, 28);
      add(B_PLAY, 0, pc - 16, r0 - 14, 32, 28);
      add(B_NEXT, 0, pc + b - 14, r0 - 14, 28, 28);
      const double tw = std::ceil(text_w(hours ? "0:00:00" : "00:00", px_round(s_ * 1.5)) / s_);
      strip_t1_ = pc - b - kStripToPrev;  // the length's right end
      const double lx = tw + kStripLineIn, lw = std::max(0.0, strip_t1_ - tw - kStripLineOut - lx);
      tl_ = {(int)std::lround(lx * s_), (int)std::lround(r0 * s_), (int)std::lround(lw * s_), (int)s_};
      add(B_TIMELINE, 0, lx - 3, r0 - 7, lw + 6, 14);
      add(B_TIME, 0, strip_t1_ - tw - 4, r0 - 10, tw + 8, 20);  // (it turns into what is left)
    } else {
      add(B_PREV, 1, -b - 14, r0 - 14, 28, 28);
      add(B_PLAY, 1, -16, r0 - 14, 32, 28);
      add(B_NEXT, 1, b - 14, r0 - 14, 28, 28);
    }
    layout_hours_ = hours;
    layout_audio_count_ = in.audios.size();
    dur_shown_ = strip_line_;
  } else if (card_ && cmode_ == 2) {
    // Micro: the playback large in the middle, the timeline on the cover's foot, the time above
    // its right end (the title is drawn at the left of that row: render_dock)
    // (large: the glyphs a whole number of the interface's pixels bigger, about a tenth of the cover)
    // (15/11: larger and easier to hit. The glyphs twice or three times the interface's pixel, at
    // least 19 px of art between a button's middle and the next; the timeline's line takes a press
    // anywhere in the 12 px of art over the cover's foot)
    micro_k_ = std::clamp((int)std::lround(DW / 70.0), 2, 4);
    while (micro_k_ > 1 && DW / 2 < 27.0 * micro_k_ + 9) --micro_k_;  // (a cover too small for it: a step down)
    const double k = micro_k_, b = std::clamp(DW * 0.30, 19.0 * k + 3, std::max(19.0 * k + 3, DW / 2 - 8 * k - 6)), r0 = card_rows_[0], r1 = card_rows_[1], r2 = card_rows_[2];
    tl_ = {(int)std::lround(8 * s_), (int)std::lround(r1 * s_), (int)std::lround((DW - 16) * s_), s_};
    add(B_TIMELINE, 0, 6, r1 - 7, DW - 12, 14);
    add(B_PREV, 1, -b - 8 * k, r0 - 8 * k, 16 * k, 16 * k);
    add(B_PLAY, 1, -11 * k, r0 - 10 * k, 22 * k, 20 * k);
    add(B_NEXT, 1, b - 8 * k, r0 - 8 * k, 16 * k, 16 * k);
    const bool hours = in.dur >= 3600;
    const int tw = text_w(hours ? "-0:00:00" : "-00:00", 1);
    add(B_TIME, 2, -8 - tw, r2 - 7, tw + 4, 14);
    card_time_x_ = DW - 8;
    layout_hours_ = hours;
    layout_audio_count_ = in.audios.size();
    dur_shown_ = false;
  } else if (card_ && cmode_ == 1) {
    // Compacto: the timeline along the cover's foot, the playback under it (as the card's)
    const double b = 30, r0 = card_rows_[0], r1 = card_rows_[1];
    tl_ = {0, (int)std::lround(r1 * s_), (int)std::lround(DW * s_), s_};
    add(B_TIMELINE, 0, 0, r1 - 5, DW, 10);
    add(B_PREV, 1, -b - 8, r0 - 8, 16, 16);
    add(B_PLAY, 1, -11, r0 - 10, 22, 20);
    add(B_NEXT, 1, b - 8, r0 - 8, 16, 16);
    layout_hours_ = in.dur >= 3600;
    layout_audio_count_ = in.audios.size();
    dur_shown_ = false;
  } else if (card_) {
    // the card's column (see above): the playback, a little wider apart, the play button larger;
    // under it the timeline with the time where it ends; under that the volume and "..." on the
    // column's two ends (1.5, Biel 10/12: the buttons as in 1.4.2, their sizes and places)
    const double I = kCardInset, b = 30;
    const double r0 = card_rows_[0], r1 = card_rows_[1], r2 = card_rows_[2];  // the rows' middles
    add(B_PREV, 1, -b - 8, r0 - 8, 16, 16);
    add(B_PLAY, 1, -11, r0 - 10, 22, 20);
    add(B_NEXT, 1, b - 8, r0 - 8, 16, 16);
    // the timeline, the time where it ends (a click on it shows what is left)
    const bool hours = in.dur >= 3600;
    layout_hours_ = hours;
    layout_audio_count_ = in.audios.size();
    const int tw = text_w(hours ? "-0:00:00" : "-00:00", 1);
    const double tx0 = I, tx1 = DW - I - tw - 10;
    tl_ = {(int)std::lround(tx0 * s_), (int)std::lround(r1 * s_), (int)std::lround((tx1 - tx0) * s_), s_};
    add(B_TIMELINE, 0, tx0 - 3, r1 - 7, tx1 - tx0 + 6, 14);
    add(B_TIME, 0, DW - I - tw - 4, r1 - 7, tw + 8, 14);
    card_time_x_ = DW - I;  // (its right end: the time ends where the column ends)
    dur_shown_ = false;
    // the volume's icon starts where the timeline starts; "..." ends where the time ends
    const BitmapDef* vb = bmp("sound-on");
    const BitmapDef* mb = bmp("more");
    const double vw = vb ? vb->w : 9, mw = mb ? mb->w : 9;
    add(B_VOL, 0, I - (17 - vw) / 2, r2 - 8, 17, 16);
    add(B_MORE, 2, -I - (slot + mw) / 2, r2 - 8, slot, 16);
  } else if (music_full_) {
    // music's bar along the window's foot: the timeline across it, the time at each end; under
    // it the sound on the left (volume, speed), the playback in the middle, the rest on the right
    const double ty = 9, ry = 30, rb = 25;
    bool hours = in.dur >= 3600;
    layout_hours_ = hours;
    layout_audio_count_ = in.audios.size();
    int tw = text_w(hours ? "-0:00:00" : "-00:00", 1);
    dur_shown_ = true;
    const double tx0 = 8 + tw + 14, tx1 = DW - 8 - tw - 14;
    tl_ = {(int)std::lround(tx0 * s_), (int)std::lround(ty * s_), (int)std::lround((tx1 - tx0) * s_), s_};
    add(B_TIMELINE, 0, tx0 - 3, ty - 7, tx1 - tx0 + 6, 14);
    add(B_TIME, 0, DW - tw - 12, ty - 7, tw + 8, 14);  // (the length's side: it turns into what is left)
    add(B_VOL, 0, 5, ry, 17, 16);
    double left_end = 22;
    // (17/11, Biel: the volume's line as long as the film bar's, 49 px of art; it steps down to 30 with the
    // rest of the bar when the room runs out, as there. It was held at 30 here)
    if (F.vol_w > 0) { const double vw = F.vol_w; add(B_VOLBAR, 0, 24, ry, vw, 16); left_end = 24 + vw; }
    if (F.speed) add(B_SPEED, 0, left_end + 10, ry, ssw, 16);
    double c = -5 - slot / 2.0;
    auto put = [&](int id) {
      const double ww = slot + (id == B_QUEUE ? badge_w : 0);
      add(id, 2, c + slot / 2.0 - ww, ry, ww, 16); c -= rb;
    };
    put(B_MORE); put(B_FS);
    if (F.mini) put(B_MINI);
    if (F.audio) put(B_AUDIO);
    if (F.cc) put(B_CC);
    if (F.loop) put(B_LOOP);
    if (F.shuffle) put(B_SHUFFLE);
    if (F.queue) put(B_QUEUE);
    const double b = 36;
    add(B_PREV, 1, -b - 8, ry, 16, 16);
    add(B_PLAY, 1, -11, ry - 2, 22, 20);
    add(B_NEXT, 1, b - 8, ry, 16, 16);
  } else {
    add(B_VOL, 0, 6, row_y, 17, 16);
    double left_end = 23;
    if (F.vol_w > 0) { add(B_VOLBAR, 0, 25, row_y, F.vol_w, 16); left_end = 25 + F.vol_w; }
    if (F.speed) { add(B_SPEED, 0, left_end + 7, row_y, ssw, 16); left_end += 7 + ssw; }
    // the right row, from "..." inwards, on one beat
    double c = -5 - slot / 2.0;
    auto put = [&](int id) {
      const double ww = slot + (id == B_QUEUE ? badge_w : 0);
      add(id, 2, c + slot / 2.0 - ww, row_y, ww, 16); c -= beat + (id == B_QUEUE ? badge_w : 0);
    };
    put(B_MORE); if (!music_compact_) put(B_FS);
    if (F.mini) put(B_MINI);
    if (F.audio) put(B_AUDIO);
    if (F.cc) put(B_CC);
    if (F.loop) put(B_LOOP);
    if (F.shuffle) put(B_SHUFFLE);
    if (F.queue) put(B_QUEUE);
    // playback on the centre: previous · -15 · play · +15 · next (music: previous · play · next)
    const double tb = film_bar_ ? kTransportBeat : beat;  // play to its neighbours
    if (music || (layout_next_ && !F.steps)) {
      add(B_PREV, 1, -tb - 8, row_y, 16, 16);
      add(B_PLAY, 1, -8, row_y, 17, 16);
      add(B_NEXT, 1, tb - 8, row_y, 16, 16);
    } else {
      if (layout_next_) add(B_PREV, 1, -tb - beat - 8, row_y, 16, 16);
      add(B_REW, 1, -tb - 8, row_y, 16, 16);
      add(B_PLAY, 1, -8, row_y, 17, 16);
      add(B_FWD, 1, tb - 8, row_y, 16, 16);
      if (layout_next_) add(B_NEXT, 1, tb + beat - 8, row_y, 16, 16);
    }
    // timeline row; a short bar drops the duration and gives its room to the timeline
    bool hours = in.dur >= 3600;
    layout_hours_ = hours;
    layout_audio_count_ = in.audios.size();
    int tw = text_w(hours ? "-0:00:00" : "-00:00", 1);
    const int timeline_y = stack_ || card_ ? 11 : film_bar_ ? kFilmTimelineY : 28;
    double room = DW - 2 * (8 + tw + 7);
    bool dur = room >= (dur_shown_ ? 80 : 80 + kHyst);
    dur_shown_ = dur;
    double tx0 = 8 + tw + 7, tx1 = dur ? DW - 8 - tw - 7 : DW - 8;
    tl_ = {(int)std::lround(tx0 * s_), timeline_y * s_, (int)std::lround((tx1 - tx0) * s_), s_};
    add(B_TIMELINE, 0, tx0 - 3, timeline_y - 7, tx1 - tx0 + 6, 14);
    // with the length shown, a click on it turns it into what is left (06:02 · −00:43), as in Apple's
    // players, and the time on the left stays the time played (16/11); without it, the one time
    // there turns, as before
    if (dur) add(B_TIME, 0, DW - tw - 12, timeline_y - 7, tw + 8, 14);
    else add(B_TIME, 0, 4, timeline_y - 7, tw + 8, 14);
  }
  // what left the bar fades where it was (its slot keeps its last place while it goes)
  for (int id = 0; id < B_COUNT; ++id)
    if (!seen[id] && slots_[id].shown) { slots_[id].shown = false; slots_[id].vis.target = 0; if (!slots_ready_) slots_[id].vis.v = 0; }
  slots_ready_ = true;
  // nobody sees the bar: the next time it shows, everything is already in place
  if (vis_.v <= 0)
    for (auto& sl : slots_) { sl.rel.snap(sl.rel.target); sl.wid.snap(sl.wid.target); sl.ys.snap(sl.ys.target); sl.vis.v = sl.vis.target; }
  // a menu whose button just left the bar re-anchors on "...", where the button went
  if (panel_btn_ >= 0 && panel_btn_ < B_COUNT && panel_btn_ != B_NONE && !in_bar(panel_btn_) && panel_ != Panel::None) panel_btn_ = B_MORE;
  // (1.5, 9/12) and back over its own button when that returns to the bar (the window made wider,
  // or shorter: a smaller bar has room again); it stayed on "...", 12 to 24 px off its button
  if (panel_ != Panel::None && panel_btn_ == B_MORE && panel_own_btn_ > B_NONE && panel_own_btn_ < B_COUNT && panel_own_btn_ != B_MORE && in_bar(panel_own_btn_)) panel_btn_ = panel_own_btn_;
  if (focus_ != B_NONE && focus_ < B_COUNT && !in_bar(focus_)) focus_ = B_NONE;
  if (hover_ != B_NONE && hover_ < B_COUNT && !in_bar(hover_)) hover_ = B_NONE;
  if (vol_drag_ && !in_bar(B_VOLBAR)) vol_drag_ = false;
  if (panel_ == Panel::Volume && !vol_folded_) close_panel();  // the line is back on the bar
}

// a song in a small window: the card's compositions (see cmode_), never in the mini player
int PlayView::card_mode_for() const {
  const MusicFrame vf = in.music_view.f > 0 ? in.music_view.frame : MusicFrame::Centre;  // (only a frame the app gave)
  const bool own = in.audio_only && in.cover_scene && !(in.mini_player && !in.fullscreen);
  // (the list opened by its key: the header composition, as before; Micro and the strip keep
  // theirs, the list a sheet over it)
  return !own ? 0 : vf == MusicFrame::Cover ? (panel_ == Panel::Queue ? 0 : 1) : vf == MusicFrame::Micro ? 2 : vf == MusicFrame::Strip ? 3
       : vf == MusicFrame::Scene && !in.fullscreen ? (panel_ == Panel::Queue ? 0 : 4)
       : vf == MusicFrame::Tall && !in.fullscreen ? (panel_ == Panel::Queue ? 0 : 5) : 0;
}

// Where a button is drawn this frame: its anchor on the bar's current width plus its gliding
// offset. Hit-testing never uses this (it uses the target places in hots_).
Rect PlayView::slot_rect(int id) const {
  if (id < 0 || id >= B_COUNT) return {};
  const Slot& sl = slots_[id];
  if (sl.vis.v <= 0 && !sl.shown) return {};
  const double DW = dw_ / (double)s_;
  double base = sl.anchor == 0 ? 0 : sl.anchor == 1 ? DW / 2 : DW;
  return {(int)std::lround((base + sl.rel.x) * s_), (int)std::lround(sl.ys.x * s_), (int)std::lround(sl.wid.x * s_), (int)std::lround(sl.h * s_)};
}

double PlayView::slot_alpha(int id) const {
  if (id < 0 || id >= B_COUNT) return 0;
  return ease_out(std::clamp(slots_[id].vis.v, 0.0, 1.0));
}

bool PlayView::step_slots(double dt) {
  bool moving = false;
  for (auto& sl : slots_) {
    bool m = sl.rel.step(dt) | sl.wid.step(dt) | sl.ys.step(dt) | sl.vis.step(dt);
    moving |= m;
  }
  return moving;
}

void PlayView::anchor_pos(DockAnchor a, double& x, double& y) const {
  double m = kMargin * s_;
  const double floor_k = film_bar_ ? kFilmFloor : 0.12;  // (the film's bar sits lower: see kFilmFloor)
  const double side = std::min(m, std::max(0.0, (w_ - dw_) / 2.0));  // a narrow window's bar keeps what side room there is
  switch (a) {
    case DockAnchor::TopCenter: x = (w_ - dw_) / 2.0; y = m; break;
    case DockAnchor::BottomLeft: x = side; y = h_ - dh_ - std::max(m, h_ * floor_k); break;
    case DockAnchor::BottomRight: x = w_ - dw_ - side; y = h_ - dh_ - std::max(m, h_ * floor_k); break;
    default: x = (w_ - dw_) / 2.0; y = h_ - dh_ - std::max(m, h_ * floor_k); break;
  }
}

// The stacked composition (music framed close): the bar right under the cover's words (or under
// the cover, when there are none), centred on the cover, kept inside the window.
double PlayView::stack_words_h() const {
  if (!view().words_under()) return 0;
  if (music_base_.h > 0) return music_base_.h;
  const bool list = in.queue_active && in.queue.size() > 1;
  return (list ? 80 : 54) * s_;  // before the words are first drawn: two-size title, artist, the list's line
}
double PlayView::music_stack_below() const {
  const double words = stack_words_h();
  return (words > 0 ? 14 * s_ + words + 18 * s_ : 20 * s_) + (stack_ ? dh_ : kDockH * s_) + 10 * s_;
}
double PlayView::music_stack_above() const { return kStrip * s_; }
// Centre: the air between the cover and its words, and how much the words take under the cover
double PlayView::centre_words_gap() const { return std::max(14 * s_, h_ * 0.05); }
double PlayView::music_centre_below() const {
  const double words = music_base_.h > 0 ? music_base_.h : 58 * s_;  // before they are first drawn: the title at twice the type, the artist
  return centre_words_gap() + words;
}
// Centre with the album's list open beside the cover (the right half), when the half holds it
bool PlayView::music_list_beside() const {
  // (the frame the app chose, also before its first framing is made: a song picked in the open
  // list is framed for the list beside it from its first picture)
  return !card_ && panel_ == Panel::Queue && music_list_ok() && in.music_view.frame == MusicFrame::Centre && !list_over();
}
void PlayView::stack_place(double& x, double& y) const {
  Rect cr = cover_screen_rect();
  if (cr.w <= 0) { anchor_pos(DockAnchor::BottomCenter, x, y); return; }
  const double words = stack_words_h();
  x = cr.cx() - dw_ / 2.0;
  y = cr.b() + (words > 0 ? 14 * s_ + words + 18 * s_ : 20 * s_);
  const double m = 4 * s_;
  x = std::clamp(x, m, std::max(m, w_ - dw_ - m));
  y = std::clamp(y, m, std::max(m, h_ - dh_ - m));
}

// music's bar along the window's foot (or its top, if it was put there), centred
void PlayView::music_full_place(double& x, double& y) const {
  x = (w_ - dw_) / 2.0;
  const double m = std::max(kMargin * s_, h_ * 0.075);
  y = place.anchor == DockAnchor::TopCenter ? std::max(kMargin * s_, (double)chrome_room()) : h_ - dh_ - m;
}

// how far the bar can move sideways from the centre in this window
double PlayView::side_room() const { return std::max(0.0, (w_ - dw_) / 2.0 - kMargin * s_); }

void PlayView::place_target(double& x, double& y) const {
  if (card_) {  // the card's controls: in the column beside the cover (see layout_dock)
    x = std::round(card_dock_x_ * s_);
    y = std::round(card_dock_y_ * s_);
    return;
  }
  if (list_header_ && !card_) {
    // between the bar's own place and the one under the list, as the list opens or closes
    double bx, by;
    if (stack_) stack_place(bx, by);
    else if (music_full_) music_full_place(bx, by);
    else anchor_pos(place.anchor == DockAnchor::Free ? DockAnchor::BottomCenter : place.anchor, bx, by);
    const double k = list_mix();
    x = std::round(lerp(bx, (w_ - dw_) / 2.0, k));
    y = std::round(lerp(by, list_lay_.bar_y, k));
    return;
  }
  if (stack_) { stack_place(x, y); x = std::round(x); y = std::round(y); return; }
  if (music_full_) { music_full_place(x, y); x = std::round(x); y = std::round(y); return; }
  // the mini player's bar lies along the bottom edge, whatever place the full bar was given
  if (mini_) { x = std::round((w_ - dw_) / 2.0); y = std::round(h_ - dh_ - kMiniFoot * s_); return; }
  if (place.anchor != DockAnchor::Free) { anchor_pos(place.anchor, x, y); }
  else {
    double m = kMargin * s_;
    const double mx = std::min(m, std::max(0.0, (w_ - dw_) / 2.0));  // a narrow window: what side room there is
    x = mx + place.fx * std::max(0.0, w_ - dw_ - 2 * mx);
    y = m + place.fy * std::max(0.0, h_ - dh_ - 2 * m);
  }
  x = std::round(x);
  y = std::round(y);
}

Rect PlayView::dock_rect() const {
  // enters on a spring (6 px of art, a hair of overshoot), leaves with a small eased descent
  double art = rise_.x;
  if (viewport_transition_) art += (1 - ease_out(viewport_vis_.v)) * 4;  // stepping aside: sinks as it fades
  int rise = (int)std::lround(art * s_);
  bool top = py_.x + dh_ / 2.0 < h_ / 2.0;
  return {(int)std::lround(px_.x), (int)std::lround(py_.x) + (top ? -rise : rise), dw_, dh_};
}

int PlayView::dock_btn_at(int lx, int ly) const {
  for (auto& hb : hots_)
    if (hb.r.contains(lx, ly)) return hb.id;
  return (!in.controls_free && !music_small_window() && lx >= 0 && ly >= 0 && lx < dw_ && ly < dh_) ? B_DOCKBG : B_NONE;
}

int PlayView::hit_dock(int x, int y) const {
  if (viewport_transition_ || vis_.v <= 0.01) return B_NONE;
  Rect d = dock_rect();
  const int b = dock_btn_at(x - d.x, y - d.y);
  // Micro: its controls lie over the whole cover, the window's corner buttons included; those
  // answer first (full screen, the pin, close), not the controls' empty ground under them
  if (b == B_DOCKBG && card_ && cmode_ == 2 && (back_hit(x, y) || chrome.hit(x, y, w_) != WindowChrome::None)) return B_NONE;
  // the film's mini player: a hand on its timeline keeps it while it drifts a little off, up
  // toward the buttons (they still answer where they are) or down to the window's foot, and a
  // little past either end (1.4.2: the preview came and went with every small move)
  if (mini_row_ && hover_ == B_TIMELINE && (b == B_DOCKBG || b == B_NONE))
    for (const auto& hb : hots_)
      if (hb.id == B_TIMELINE) {
        const int lx = x - d.x, ly = y - d.y, k = (int)std::lround(kMiniTimelineKeep * s_);
        if (lx >= hb.r.x - k && lx < hb.r.x + hb.r.w + k && ly >= hb.r.y - k && ly < (int)std::lround((kMiniRowH + kMiniFoot) * s_) + k)
          return B_TIMELINE;
      }
  return b;
}

double PlayView::time_at(int x) const {
  Rect d = dock_rect();
  double f = (x - d.x - tl_.x) / (double)std::max(1, tl_.w);
  return clamp01(f) * std::max(0.0, in.dur);
}

// ── render: dock ────────────────────────────────────────────────────
void PlayView::render_dock() {
  // the card (a song's mini player) has no bar of its own: its controls sit on the card, drawn
  // like the bar without background (white, with their soft shadow over the light)
  struct Hold { double& r; double v; ~Hold() { r = v; } } hold{style_mix_, style_mix_};
  // (the film's mini player too: small, over the picture, its buttons are always free of a bar;
  // the person's choice comes back with the full player)
  if (card_ || mini_row_ || music_small_window()) style_mix_ = 1;
  Palette p = P();
  const double ink_white = style_mix_;
  const bool film_mini = kMiniRefined && mini_row_ && !in.audio_only;  // (the film's mini player: see kMiniRefined)
  const bool quiet = kQuietSecondaries && (film_bar_ || film_mini);
  const Rgb volume_rest = mix(p.dim, {255,255,255}, ink_white);  // (the volume as before: white without the background)
  p.dim = mix(p.dim, quiet ? kFreeDim : Rgb{255,255,255}, ink_white);
  p.fg = mix(p.fg, {255,255,255}, ink_white);
  p.pixel = {255,255,255};
  p.faint = mix(p.faint, {255,255,255}, ink_white);
  Canvas& c = dock_base_;
  c.resize(dw_, dh_);
  if (card_ && cmode_ == 2) {
    // Micro: the title at the foot on the left, as far as the time leaves it (the veil: below)
    const int tx = (int)std::lround(8 * s_), ty = (int)std::lround((card_rows_[2] - 6) * s_);
    const int room = std::max(0, (int)std::lround((DWi_micro() - 16) * s_) - text_w("-00:00", s_) - (int)std::lround(8 * s_));
    if (!in.music_title.empty() && room > 0) text(c, fit_end(in.music_title, room, s_), tx, ty, s_, p.fg);
  }
  // the film tints the whole toolbar a little: its glass, its edge, what is active
  double ak = std::clamp(in.accent_k, 0.0, 1.0) * (1 - ink_white);
  double s = s_;
  const double secondary = 1.;
  // every button fades its hover in and out (Omni: 110 ms ease-out), nothing snaps
  auto hv = [&](int id) {
    double h = ease_out(hov_[id]);
    if ((id == B_CC || id == B_AUDIO || id == B_MORE) && panel_btn_ == id) h = 1.0;
    return h;
  };
  // where each button is drawn this frame (it glides and fades when the bar re-folds)
  auto rect_of = [&](int id) { return slot_rect(id); };
  auto al = [&](int id) { return slot_alpha(id); };
  auto bg = [&](int id, double h) {
    if (h <= 0 || style_mix_ >= 1) return;
    Rect r = rect_of(id).inset(s);
    c.cornered(r, s, mix(p.hover, in.accent, 0.22 * std::clamp(in.accent_k, 0.0, 1.0)), h * (1-style_mix_) * al(id));
  };
  // magnetic hover: the glyph leans a pixel or two toward the cursor; the hitbox never moves
  auto lean = [&](int id, int& x, int& y) {
    x += (int)std::lround(magx_[id].x);
    y += (int)std::lround(magy_[id].x);
  };
  // a switch's state as it comes and goes (0..1, eased)
  auto lit_of = [&](int k) { return std::clamp(sfx_[k].lit.x, 0.0, 1.0); };
  auto dot_of = [&](int k) { return std::clamp(sfx_[k].dot.x, 0.0, 1.0); };
  // a switch's colour: dim off, the film's on, bright for a moment as it comes on
  auto sw_ink = [&](int k, Rgb on_col) {
    const double f = std::clamp(sfx_[k].flash.x, 0.0, 1.0);
    return mix(mix(p.dim, on_col, lit_of(k)), p.pixel, 0.75 * f * f);
  };
  auto icon = [&](int id, const char* name, Rgb rest = Rgb{0, 0, 0}, bool use_rest = false) {
    const BitmapDef* b = bmp(name);
    if (!b) return;
    Rect r = rect_of(id);
    if (r.w == 0 || al(id) <= 0) return;
    double h = hv(id);
    bg(id, h);
    double cell = std::string_view(name).starts_with("cue:") ? s / 2 : s;
    if (card_ && cmode_ == 2 && (id == B_PREV || id == B_NEXT)) cell *= micro_k_;  // (Micro: large)
    // (16/11: on the bar the transport is the size of the other icons again; the mini player keeps it larger)
    if (film_mini && (id == B_REW || id == B_FWD || id == B_PREV || id == B_NEXT)) cell = mini_skip_cell(s);
    int x = style_animating_ ? (int)std::lround(r.x + (r.w - b->w * cell) / 2) : (int)((r.x + (r.w - b->w * cell) / 2) / s) * s, y = (r.y + (r.h - b->h * cell) / 2) / s * s;
    lean(id, x, y);
    // hovered glyphs warm toward the film's colour, at rest they stay neutral
    Rgb hot = mix(p.fg, in.accent, 0.35 * ak);
    c.bitmap(b, x, y, cell, mix(use_rest ? rest : p.dim, hot, h), al(id));
  };
  // the film's atmosphere, kept subtle: only what shows progress and activity takes it
  Rgb acc = mix(p.fg, in.accent, std::clamp(in.accent_k, 0.0, 1.0) * .85 * (1-style_mix_));
  Rgb acc_px = mix(p.pixel, in.accent, std::clamp(in.accent_k, 0.0, 1.0) * .85 * (1-style_mix_));

  bool muted = in.muted || in.volume <= 0;
  icon(B_VOL, muted ? "sound-off" : "sound-on", volume_rest, true);
  // Draw after the white-ink pass so the volume boost keeps its semantic colour.
  auto volume_slider = [&] {
    auto neutral = [&](Rgb colour) { return mix(colour, {255,255,255}, style_mix_); };
    if (Rect r = rect_of(B_VOLBAR); r.w > 6 * s && al(B_VOLBAR) > 0) {
      const double va = al(B_VOLBAR);
      int bx = r.x + 2 * s, bw = r.w - 4 * s, by = r.cy() / s * s - s;
      c.fill(bx, by, bw, 2 * s, neutral(p.faint), lerp(1., .28, ink_white) * va);
      const bool boosted = !muted && in.volume > 100;
      double v = muted ? 0 : std::clamp(in.volume / kVolMax, 0.0, 1.0);
      int fw = (int)std::lround(bw * v / s) * s;
      int f100 = (int)std::lround(bw * 100 / kVolMax / s) * s;  // where the natural level ends
      double h = vol_drag_ ? 1.0 : std::max(hv(B_VOLBAR), hv(B_VOL));
      Rgb fillc = mix(mix(p.dim, acc, 0.5), acc, h);
      c.fill(bx, by, std::min(fw, f100), 2 * s, neutral(fillc), va);
      // the booster stretch: past 100% the line turns warm, so you always see you are pushing it
      Rgb boost = mix(Rgb{255, 170, 90}, in.accent, 0.25 * std::clamp(in.accent_k, 0.0, 1.0));
      if (fw > f100) c.fill(bx + f100, by, fw - f100, 2 * s, mix(mix(p.dim, boost, 0.6), boost, h), va);
      // a small notch marks 100%, a point the handle sticks to
      c.fill(bx + f100, by - s, s, s, boosted ? boost : neutral(p.faint), (boosted ? 0.9 : 0.6 + 0.4 * h) * va);
      int handle_h = (7 + (int)std::lround(2 * h)) * s;
      c.fill(bx + fw - s, r.cy() - handle_h / 2, 2 * s, handle_h,
             boosted ? mix(acc_px, boost, 0.7) : neutral(mix(p.dim, acc_px, 0.65 + 0.35 * h)), va);
    }
  };
  {
    // an active queue takes the film's colour, like subtitles that are on
    double k = queue_mark_.v > 0 ? ease_out(queue_mark_.v) : 0.0;
    Rect r = rect_of(B_QUEUE);
    const BitmapDef* qb = bmp("queue");
    if (layout_badge_ > 0 && qb && r.w > 0 && al(B_QUEUE) > 0) {
      // music: the icon and how many songs the list holds, as one group in the middle of its slot
      // (the number's capitals level with the icon, top to bottom)
      const std::string num = queue_badge_text(in.queue.size());
      const int gw = qb->w + kBadgeGap + queue_badge_w(num);
      const double h = hv(B_QUEUE);
      bg(B_QUEUE, h);
      int x = (int)std::lround(r.x + (r.w - gw * s) / 2), y = (r.y + (r.h - qb->h * s) / 2) / s * s;
      lean(B_QUEUE, x, y);
      const Rgb ink = mix(mix(p.dim, acc, k), mix(p.fg, in.accent, 0.35 * ak), h);
      c.bitmap(qb, x, y, s, ink, al(B_QUEUE));
      // (whole pixels from the icon's own grid at half-step scales too)
      const int tx = x + (int)std::lround((qb->w + kBadgeGap) * s);
      text(c, num, tx, y - (int)std::lround(kCapTop * s), s, mix(ink, p.bg, 0.25), al(B_QUEUE));
    } else icon(B_QUEUE, "queue", mix(p.dim, acc, k), true);
  }
  icon(B_REW, "rewind", p.fg, quiet);
  icon(B_FWD, "forward", p.fg, quiet);
  // previous / next file: dimmed and inert at either end of the queue
  for (int id : {B_PREV, B_NEXT}) {
    bool live = id == B_PREV ? in.has_prev : in.has_next;
    const char* name = id == B_PREV ? "prev-file" : "next-file";
    if (live) { icon(id, name, p.fg, quiet); continue; }
    Rect r = rect_of(id); const BitmapDef* b = bmp(name);
    if (r.w == 0 || !b || al(id) <= 0) continue;
    const double cell = card_ && cmode_ == 2 ? s * micro_k_ : s;  // (Micro: large, like the live ones)
    c.bitmap(b, (int)((r.x + (r.w - b->w * cell) / 2) / s) * s, (r.y + (r.h - b->h * cell) / 2) / s * s, cell, p.faint, 0.6 * al(id));
  }
  {
    // repeat: lit and underlined by a pixel while it is on; repeating just this one adds a
    // small 1 at the icon's shoulder (repeating the list is the plain lit icon)
    // (each part on its own motion: the colour, the pixel rising under it, the "1" rising to its
    // shoulder; see step_switches)
    const double lk = lit_of(SF_LOOP), dk = dot_of(SF_LOOP), ok = std::clamp(sfx_[SF_LOOP].one.x, 0.0, 1.0);
    icon(B_LOOP, "loop", sw_ink(SF_LOOP, acc), true);
    (void)lk;
    Rect r = rect_of(B_LOOP);
    if ((dk > 0.01 || ok > 0.01) && r.w > 0 && al(B_LOOP) > 0) {
      int dx = (int)((r.x + r.w / 2) / s) * s + (int)std::lround(magx_[B_LOOP].x);
      int dy = (int)((r.y + (r.h + 7 * s) / 2) / s) * s + 2 * s + (int)std::lround(magy_[B_LOOP].x);
      const Rgb ink = sw_ink(SF_LOOP, acc);
      if (dk > 0.01) c.fill(dx, dy, s, s, ink, al(B_LOOP) * dk);
      if (ok > 0.01)
        if (const BitmapDef* one = bmp("loop-one"))
          c.bitmap(one, dx + 5 * s, (int)((r.y + (r.h - 7 * s) / 2) / s) * s - 2 * s + (int)std::lround(magy_[B_LOOP].x), s, ink, al(B_LOOP) * ok);
    }
  }
  {
    // shuffle: lit and underlined by a pixel while it is on, like repeat
    const double lk = lit_of(SF_SHUFFLE), dk = dot_of(SF_SHUFFLE);
    icon(B_SHUFFLE, "shuffle", sw_ink(SF_SHUFFLE, acc), true);
    (void)lk;
    Rect r = rect_of(B_SHUFFLE);
    if (dk > 0.01 && r.w > 0 && al(B_SHUFFLE) > 0) {
      int dx = (int)((r.x + r.w / 2) / s) * s + (int)std::lround(magx_[B_SHUFFLE].x);
      int dy = (int)((r.y + (r.h + 7 * s) / 2) / s) * s + 2 * s + (int)std::lround(magy_[B_SHUFFLE].x);
      c.fill(dx, dy, s, s, sw_ink(SF_SHUFFLE, acc), al(B_SHUFFLE) * dk);
    }
  }
  {
    Rect r = rect_of(B_PLAY);
    double h = hv(B_PLAY);
    bg(B_PLAY, h);
    // (the card and music's bar along the foot: the play button is the largest of all)
    // (16/11: the bar with its background: the pause the size of the other icons; without it, a
    // little larger, 1.25x, as before 14b; the film's mini player, larger)
    double play_cell = film_mini ? transport_cell(s, 1.4) : (card_ || music_full_ ? 1.6 : 1 + 0.25 * style_mix_) * s;
    if (card_ && cmode_ == 2) play_cell = 2.0 * micro_k_ * s;  // (Micro: large, whole pixels)
    if (card_ && cmode_ == 3 && strip_line_) play_cell = 1.75 * s;  // (the wide strip: as Biel's drawing)
    int x = (int)std::lround(r.x + (r.w - 7 * play_cell) / 2), y = (int)std::lround(r.y + (r.h - 7 * play_cell) / 2);
    lean(B_PLAY, x, y);
    draw_playpause(c, x, y, play_cell, morph_.x, mix(p.fg, p.pixel, h), 1.0);
  }
  if (sync_signal_on(last_now_) && rect_of(B_CC).w > 0 && al(B_CC) > 0) {
    // (1.5, Biel 3/12: it used to show only in the menu, 24/11; now, past 2 s of listening with the
    // menu closed) the menu's light runs through the CC button, column by column of its pixels
    const BitmapDef* b = bmp("cc");
    const Rect r = rect_of(B_CC);
    bg(B_CC, hv(B_CC));
    int x = (int)((r.x + (r.w - b->w * s) / 2) / s) * s, y = (r.y + (r.h - b->h * s) / 2) / s * s;
    lean(B_CC, x, y);
    const double u = std::fmod(std::max(0.0, last_now_ - in.sub_sync_since), kShimmer) / kShimmer * 1.8 - 0.4;
    const Rgb rest = sw_ink(SF_CC, acc);
    const Rect was = c.clip;
    const bool was_clipped = c.clipped;
    for (int col = 0; col < b->w; ++col) {
      const double d = reduce_motion() ? 0.0 : ((col + 0.5) / b->w - u) / 0.22;  // (still: lit all over, without moving)
      // one column of the icon's pixels at a time (within any clip the canvas already had)
      int x0 = x + (int)std::lround(col * s), x1 = x + (int)std::lround((col + 1) * s), y0 = 0, y1 = c.h;
      if (was_clipped) { x0 = std::max(x0, was.x); x1 = std::min(x1, was.r()); y0 = was.y; y1 = was.b(); }
      if (x1 <= x0) continue;
      c.set_clip({x0, y0, x1 - x0, y1 - y0});
      c.bitmap(b, x, y, s, mix(mix(p.dim, rest, 0.5), mix(p.fg, state_ink(), 0.6), 0.25 + 0.75 * std::exp(-d * d)), al(B_CC));
    }
    if (was_clipped) c.set_clip(was); else c.reset_clip();
  } else
    icon(B_CC, "cc", sw_ink(SF_CC, acc), true);  // an active state takes the accent (on its motion)
  // (24/11: the automatic sync at work shows only in the menu, Biel: a button lighting up by itself
  // on the bar would puzzle more than help; 3/12: after 2 s of listening it does, see sync_signal_on)
  
  if (in.audios.size() > 1) icon(B_AUDIO, "k-audio");
  icon(B_FS, in.fullscreen ? "fs-exit" : "fs-enter");
  icon(B_MINI, "mini");
  icon(B_EXPAND, "expand");  // the mini player: back to full size
  {
    Rect r = rect_of(B_MORE);
    double h = hv(B_MORE);
    bg(B_MORE, h);
    const BitmapDef* dots = bmp("more");
    int dx = style_animating_ ? (int)std::lround(r.x + (r.w - dots->w * s) / 2) : (int)((r.x + (r.w - dots->w * s) / 2) / s) * s;
    int dy = (r.y + (r.h - dots->h * s) / 2) / s * s;
    lean(B_MORE, dx, dy);
    c.bitmap(dots, dx, dy, s, mix(p.dim, p.fg, h), secondary * al(B_MORE));
  }

  // time · timeline · duration
  double t = scrubbing_ ? scrub_t_ : in.time;
  bool hours = in.dur >= 3600;
  // both times shown: the left one is always the time played and the right one is the length or,
  // clicked, what is left; one time alone: that one turns (16/11)
  const bool both = mini_ && !stack_ && !card_ ? mini_times_ : dur_shown_;
  const std::string left = "-" + fmt_time(std::max(0.0, in.dur - t), hours);
  std::string ts = remaining_ && !both ? left : fmt_time(t, hours), ds = remaining_ && both ? left : fmt_time(in.dur, hours);
  shown_time_ = ts;
  int ty = card_ && cmode_ == 2 ? (int)std::lround((card_rows_[2] - 6) * s) : tl_.y - 6 * s;  // (Micro: level with the title)
  if (card_ && cmode_ == 1) {}  // (the Compacto: no time, only the line)
  else if (card_ && cmode_ == 3) {  // the strip: neither; the wide strip, on each side of its timeline
    if (strip_line_) {  // (at the title's size, in its ink: Biel's drawing)
      const double tts = px_round(s * 1.5);
      const int tty = tl_.y - (int)std::lround(6 * tts);
      text(c, ts, 0, tty, tts, p.fg);
      text(c, ds, (int)std::lround(strip_t1_ * s) - text_w(ds, tts), tty, tts, p.fg);
    }
  }
  else if (card_ && (cmode_ == 4 || cmode_ == 5)) {  // wide and low, and tall: the time on the left of the timeline, the length on its right
    text(c, ts, 0, ty, s, p.dim);
    text(c, ds, dw_ - text_w(ds, s), ty, s, p.dim);
  }
  else if (card_) text(c, ts, (int)std::lround(card_time_x_ * s) - text_w(ts, s), ty, s, p.dim);  // the card: the time where its timeline ends
  else if (!mini_ || stack_) text(c, ts, 8 * s, ty, s, quiet ? p.fg : p.dim);
  if ((!mini_ || stack_) && !card_ && dur_shown_) text(c, ds, dw_ - 8 * s - text_w(ds, s), ty, s, quiet ? p.fg : p.dim);
  if (mini_ && !stack_ && !card_ && mini_times_) {  // the film's mini player: on each side of its timeline
    const int my = tl_.y - 6 * s;
    text(c, ts, (int)std::lround(mini_t0_ * s), my, s, quiet ? p.fg : p.dim);  // (the times stay white, as on the bar)
    text(c, ds, (int)std::lround(mini_t1_ * s), my, s, quiet ? p.fg : p.dim);
  }
  {
    Rect sr = rect_of(B_SPEED);
    if (sr.w > 0 && al(B_SPEED) > 0) {
      double h = hv(B_SPEED);
      bg(B_SPEED, h);
      bool other = std::fabs(in.speed - 1.0) > 0.01;  // not 1x: a touch brighter, so it is noticed
      // the number, then a 3x3 pixel × on the digits' middle (the font's × sits low and small)
      const int ly = sr.y + (sr.h - 12 * s) / 2 / s * s;
      Rgb col = mix(other ? acc : p.dim, acc, h);
      auto label = [&](const std::string& num, int dy, double a) {
        const int nw = text_w(num, s);
        const int lx = sr.x + (sr.w - nw - 4 * s) / 2 / s * s + (int)std::lround(magx_[B_SPEED].x);
        text(c, num, lx, ly + dy, s, col, secondary * al(B_SPEED) * a);
        c.cells("#.#.#.#.#", 3, 3, lx + nw + s, ly + dy + 4 * s, s, col, secondary * al(B_SPEED) * a);
      };
      const double rk = (last_now_ - speed_roll_t0_) / kSpeedRoll;
      if (rk >= 0 && rk < 1 && !speed_roll_from_.empty()) {
        // the old number leaves and the new one comes in, each 8 px of art in whole steps, within
        // the button's row (its width glides to the new number's meanwhile: not cut at its sides)
        const double k = ease_out(rk);
        const int run = (int)std::lround(k * 8) * (int)s, dir = speed_roll_dir_;
        int x0, y0, x1, y1;
        c.reach(x0, y0, x1, y1);
        const bool had = c.clipped; const Rect keep = c.clip;
        Rect band{x0, std::max(ly - 2 * (int)s, y0), 0, 0};
        band.w = x1 - band.x; band.h = std::min(ly + 12 * (int)s, y1) - band.y;
        if (band.w > 0 && band.h > 0) {
          c.set_clip(band);
          label(speed_roll_from_, -dir * run, 1 - k);
          label(speed_plain(in.speed), dir * (8 * (int)s - run), k);
        }
        if (had) c.set_clip(keep); else c.reset_clip();
      } else label(speed_plain(in.speed), 0, 1);
    }
  }
  double f = in.dur > 0 ? clamp01(t / in.dur) : 0;
  int played = (int)std::lround(tl_.w * f / s) * s;
  shown_tl_px_ = played;
  // under the cursor the track thickens and the handle grows, in physical px so it is smooth
  double e = scrubbing_ ? 1.0 : ease_out(tl_near_);
  int th = s + (int)std::lround(e * s);
  int cy2 = 2 * tl_.y + s;  // track centre, doubled to stay exact
  int ty0 = (cy2 - th) / 2;
  c.fill(tl_.x, ty0, tl_.w, th, p.faint, lerp(1., .28, ink_white));
  if (e > 0 && !scrubbing_ && hover_ == B_TIMELINE && mx_ >= 0) {
    // the stretch you would jump to, lit a little ahead of the playhead
    int gx = std::clamp(mx_ - dock_rect().x - tl_.x, 0, tl_.w);
    if (gx > played) c.fill(tl_.x + played, ty0, gx - played, th, p.dim, 0.55 * e);
  }
  c.fill(tl_.x, ty0, played, th, acc);
  // chapters: the track breaks for one art pixel where each one begins (never two breaks closer
  // than four art pixels: a film with a hundred short chapters keeps a readable line)
  if (chapters_shown(in.chapters) && in.dur > 0) {
    int last = tl_.x;
    for (const auto& ch : in.chapters) {
      if (!(ch.t > 0) || ch.t >= in.dur) continue;
      const int gx = tl_.x + (int)std::lround(tl_.w * (ch.t / in.dur) / s) * s;
      if (gx - last < 4 * s || gx > tl_.r() - 4 * s) continue;
      last = gx;
      for (int y = std::max(0, ty0); y < std::min(c.h, ty0 + th); ++y)
        std::fill_n(&c.px[(size_t)y * c.w + gx], std::min<int>((int)s, c.w - gx), 0u);
    }
  }
  // (29/11) the place the time over the line points at: a mark of one art px across the track,
  // an art px over and under it, under the time's own caret
  if (e > 0 && !scrubbing_ && hover_ == B_TIMELINE && mx_ >= 0 && tl_.w > 0) {
    const int gx = std::clamp(mx_ - dock_rect().x - tl_.x, 0, tl_.w - (int)s) / div_px(s) * (int)s;
    c.fill(tl_.x + gx, ty0 - s, s, th + 2 * s, p.pixel, e);
  }
  int hs = (int)std::lround((3 + 2 * e) * s);
  int hx = tl_.x + played - hs / 2;
  if (tl_.w > 0) c.fill(hx, (cy2 - hs) / 2, hs, hs, mix(acc_px, p.pixel, 0.25 * (1 - e)));
  if (style_mix_ > 0) {
    // Ink brightens continuously with the same motion as geometry and backdrop.
    for (auto& pixel : c.px) {
      unsigned a = pixel >> 24;
      if (quiet) {  // (the greys stay grey: only the colour goes, as the bar loses its background)
        const unsigned r = (pixel >> 16) & 255, g = (pixel >> 8) & 255, b = pixel & 255, v = std::max({r, g, b});
        auto grey = [&](unsigned channel) { return (unsigned)std::lround(lerp(channel, v, style_mix_)); };
        pixel = (a << 24) | (grey(r) << 16) | (grey(g) << 8) | grey(b);
        continue;
      }
      auto white = [&](unsigned channel) { return (unsigned)std::lround(lerp(channel, a, style_mix_)); };
      pixel = (a << 24) | (white((pixel>>16)&255) << 16) | (white((pixel>>8)&255) << 8) | white(pixel&255);
    }
  }
  volume_slider();
  if (style_mix_ > 0) white_control_shadow(c, style_mix_);
  if (card_ && cmode_ == 2) {
    // Micro: the cover steps back under the controls, a flat black veil laid under what is drawn
    // (after the controls' shadow, which would turn it into a grey glow)
    const uint32_t va = 140;  // 0.55
    for (auto& px : c.px) {
      const uint32_t a0 = px >> 24, add = va * (255 - a0) / 255;
      px = ((a0 + add) << 24) | (px & 0xFFFFFFu);  // (black: only the alpha grows, premultiplied)
    }
  }
  if (style_mix_ < 1) {
    Canvas panel; panel.resize(dw_, dh_);
    draw_panel(panel, 0, 0, dw_ / s_, dh_ / s_, s_, kDockProfile,
               mix(p.bg, in.accent, 0.10 * ak), kDockFill * (1 - style_mix_),
               mix(p.edge, in.accent, 0.45 * ak), 0.9 * (1 - style_mix_));
    // The pixel-art panel renderer accepts whole art cells. Fill the fractional
    // width by extending its flat centre, so the right edge travels in screen
    // pixels instead of jumping one whole cell during the morph.
    int drawn_w = (int)std::lround((int)(dw_/s_) * s_);
    if (drawn_w > 1 && drawn_w < dw_) {
      int extra=dw_-drawn_w, middle=drawn_w/2;
      for(int y=0;y<dh_;++y) {
        auto row=panel.px.begin()+(size_t)y*dw_;
        auto flat=row[middle];
        std::move_backward(row+middle,row+drawn_w,row+dw_);
        std::fill(row+middle,row+middle+extra,flat);
      }
    }
    panel.blit(c, 0, 0); c = std::move(panel);
  }
  dock_dirty_ = false;
  ++dock_gen_;
}

// ── panel ───────────────────────────────────────────────────────────
// The sample's box (panel px) and its words' size: a strip of picture with the subtitle on it.
static Rect sample_inner(const Rect& row, double s) {
  return {row.x + (int)std::lround(4 * s), row.y + (int)std::lround(3 * s), row.w - (int)std::lround(8 * s), row.h - (int)std::lround(6 * s)};
}
// the line in the sample: a little larger than the pixel font's line at the default size, so the
// words read; as the style's size grows, it grows, up to what the strip holds
static double sample_px(const SubStyle& st, double s) { return s * 14.0 * st.size / 44.0; }

PlayView::SampleRequest PlayView::sample_request() const {
  SampleRequest q;
  if (panel_ != Panel::Style) return q;
  for (const Row& r : rows_)
    if (r.k == RK::Sample && r.r.w > 0) {
      const double s = panel_draw_s();
      const Rect b = sample_inner(r.r, s);
      q.w = b.w; q.h = b.h; q.px = std::min(sample_px(in.style, s), b.h * 0.72); q.style = in.style; q.text = r.label;
      q.key = std::to_string(q.w) + "x" + std::to_string(q.h) + "/" + std::to_string(q.px) + "/" + std::to_string(in.style.font) + "/" +
              std::to_string(in.style.size) + "/" + std::to_string(in.style.text_op) + "/" + std::to_string(in.style.bg_op) + "/" +
              std::to_string(in.style.outline) + "/" + std::to_string(in.style.tracking) + "/" + r.label;
      return q;
    }
  return q;
}

bool PlayView::selectable(const Row& r) const {
  if (r.k == RK::Sample) return false;
  if (r.k == RK::Credit) return r.id == R_LINKEDIN || r.id == R_ONLINE_CREDIT || r.id == R_LOGIN_SIGNUP;  // the name: their profile, the service's site
  return r.k != RK::Hint && r.k != RK::Separator && r.k != RK::Brand && r.k != RK::Info && r.k != RK::Keys && r.k != RK::Preview;
}

// The speed button's click (16/11): the few speeds people actually use, in a short loop, as the
// Podcasts app does: 1 → 1.25 → 1.5 → 2 → 0.5 → 1. From a speed the menu left between them, the
// next one up; past 2, back to 0.5; under 1, back to 1. (The rest, 0.25 to 3, stays in the menu:
// the right click, or the menu's row.)
double PlayView::next_speed(double v) {
  if (v < 1.0 - 0.001) return 1.0;
  for (double st : {1.25, 1.5, 2.0}) if (st > v + 0.001) return st;
  return 0.5;
}

void PlayView::set_speed(double v) {
  v = std::clamp(std::round(v * 20.0) / 20.0, kSpeedMin, kSpeedMax);
  if (std::fabs(v - in.speed) < 0.001) return;
  act(PA::Speed, v);
  in.speed = v;
  dock_dirty_ = true;
  if (panel_ == Panel::Speed) {
    int keep = pfocus_;
    build_rows();
    layout_rows();
    pfocus_ = keep;
  }
}

namespace {
// what Settings' interface row names: the size, and (when there is room) the control background
std::string interface_value(const PlayInput& in, bool with_bg) {
  static const str::Id kSizeName[kUiSizes] = {str::size_small, str::size_medium, str::size_large, str::size_larger};
  std::string v = tr(kSizeName[ui_size_index(in.ui_scale)]);
  if (with_bg) v += std::string(" \xc2\xb7 ") + tr(in.controls_free ? str::more_without_bg : str::more_with_bg);
  return v;
}
}  // namespace

void PlayView::build_rows() {
  rows_.clear();
  auto R = [&](RK k, RowId id, std::string label = "") { Row r; r.k = k; r.id = id; r.label = std::move(label); rows_.push_back(r); return &rows_.back(); };
  if (panel_ == Panel::CC) {
    if (in.subs.empty()) {
      R(RK::Hint, R_NONE, tr(str::cc_none));
    } else {
      // one switch turns subtitles on and off; the tracks below only pick which one
      bool on = in.sid != 0 && in.sub_visible;
      R(RK::Toggle, R_SUB_TOGGLE, tr(str::cc_toggle))->checked = on;
      auto labels=track_labels(in.subs);
      for (size_t i=0;i<in.subs.size();++i) {
        const auto& t=in.subs[i];
        Row* r = R(RK::Option, R_SUB_TRACK, std::move(labels[i]));
        r->track = t.id;
        r->checked = in.sub_selection.shown(in.sid) == t.id;
        r->enabled = on;
      }
    }
    Row* add = R(RK::Action, R_ADD_SUB, tr(str::cc_load));
    add->icon = "cue:open-file";
    // (1.5) subtitles found online: one short row, its versions a page of their own
    if (in.online_available) {
      Row* o = R(RK::Submenu, R_ONLINE, tr(str::online_row));
      o->icon = "globe";
      if (in.online_auto) o->right = tr(str::online_auto_short);
    }
    if (in.sid != 0) {
      R(RK::Separator, R_NONE);
      // every action row shares one icon column, so the labels line up
      R(RK::Submenu, R_STYLE, tr(str::cc_style))->icon = "text-style";  // (its way back is in its own footer)
      // the sync (1.4.2): the line says how it is kept, "auto" or "manual" beside the number (a click
      // on the word switches). Listening, the word itself shows it is at work (a light running
      // through its letters; with "reduzir movimento", "auto…"); not sure, nothing changes and nothing
      // is said: the number by hand, as always (24/11, Biel: no words or buttons to learn)
      // (24/11, Biel) as the iPhone's "set automatically": a switch, on by default, and nothing else;
      // off, the delay's row comes in under it with its minus and plus. Listening, a light runs
      // through the switch's words
      if (in.kind == SubKind::Bitmap) {
        // pictures (PGS): nothing to line up with, only the delay by hand
        Row* d = R(RK::Stepper, R_DELAY, tr(str::cc_sync_delay));
        d->right = fmt_delay(in.sub_delay);
        d->icon = "clock";
      } else {
        // (each film's subtitle on its own: off here is off for this one, new films start on)
        Row* t = R(RK::Toggle, R_SUB_SYNC_AUTO, tr(str::cc_sync_auto_row));
        t->icon = "clock";
        t->checked = in.sub_sync_mode == 1;
        if (in.sub_sync_mode == 1 && in.sub_sync_phase == 1 && reduce_motion()) t->label += "\xe2\x80\xa6";  // (listening, still)
        // the delay's row: off, or (just turned on) closing up before it goes
        if (in.sub_sync_mode == 0 || (delay_out_t0_ >= 0 && last_now_ - delay_out_t0_ < kDelayRow)) {
          Row* d = R(RK::Stepper, R_DELAY, tr(str::cc_sync_delay));
          d->right = fmt_delay(in.sub_delay);
        }
      }
    }
  } else if (panel_ == Panel::Chapters) {
    // a film's chapters: where each begins, the one playing marked; a click goes there
    R(RK::Header, R_BACK_MORE, tr(str::more_chapters));
    const int now_k = chapter_at(in.chapters, in.time);
    chapters_built_k_ = now_k;
    chapters_rev_built_ = in.chapters_revision;
    for (int i = 0; i < (int)in.chapters.size(); ++i) {
      const Chapter& ch = in.chapters[i];
      Row* r = R(RK::Option, R_CHAPTER, ch.title.empty() ? i18n::format(str::toast_chapter, {{"n", std::to_string(i + 1)}}) : ch.title);
      r->track = i;
      r->right = chapter_clock(ch.t);
      r->checked = i == now_k;
    }
  } else if (panel_ == Panel::SubMini) {
    // The film's mini player: no long list over a small picture. On or off, which track (one
    // at a time, by its arrows), how big; the style and the sync stay in the full player.
    if (in.subs.empty()) {
      R(RK::Hint, R_NONE, tr(str::cc_none));
      R(RK::Action, R_ADD_SUB, tr(str::cc_load))->icon = "cue:open-file";
    } else {
      const bool on = in.sid != 0 && in.sub_visible;
      R(RK::Toggle, R_SUB_TOGGLE, tr(str::cc_toggle))->checked = on;
      auto labels = track_labels(in.subs);
      Row* pick = R(RK::Picker, R_SUB_PICK);
      size_t cur = 0;
      const int64_t shown = in.sub_selection.shown(in.sid);
      for (size_t i = 0; i < in.subs.size(); ++i) if (in.subs[i].id == shown) cur = i;
      pick->label = labels[cur];
      pick->track = in.subs[cur].id;
      pick->enabled = on && in.subs.size() > 1;
      pick->value = (double)in.subs.size();
      R(RK::Hint, R_NONE, tr(str::cc_mini_size));
      Row* sz = R(RK::Segmented, R_SUB_SIZE);
      sz->segs = {tr(str::cc_size_normal), tr(str::cc_size_big), tr(str::cc_size_huge)};
      sz->seg = std::clamp(in.mini_sub_size, 0, 2);
      sz->enabled = on;
      R(RK::Separator, R_NONE);
      R(RK::Hint, R_NONE, tr(str::cc_mini_more));
    }
  } else if (panel_ == Panel::Style) {
    R(RK::Header, R_BACK, tr(str::style_title));
    StyleCaps caps = style_caps(in.style, in.kind);
    if (caps.ass_toggle) {
      Row* r = R(RK::Segmented, R_ASS);
      r->segs = {tr(str::style_original), tr(str::style_mine)};
      r->seg = in.style.ass_mode;
    }
    // the typeface (the chosen one underlined), then two named groups: the letters (size and
    // spacing) and the opacities (the text, what is behind it, the outline). Every slider has a
    // pixel where Cue's own setting is (the handle sticks to it); there it says "default", moved
    // from it the value takes the state colour
    const SubStyle home;
    const std::string dflt = tr(str::style_default_value);
    auto value = [&](Row* r, int v, int home_v, const std::string& shown) { r->right = v == home_v ? dflt : shown; };
    auto signed_px = [](int v) { return v > 0 ? "+" + std::to_string(v) : std::to_string(v); };
    if (caps.font) {
      Row* r = R(RK::Fonts, R_FONTS);
      r->seg = in.style.font;
    }
    // a sample of the subtitle as it is, changing as the style changes
    if (caps.size || caps.opacity) R(RK::Sample, R_NONE, tr(str::style_sample));
    if (caps.font && (caps.size || caps.opacity)) R(RK::Separator, R_NONE);
    if (caps.size) {
      R(RK::Hint, R_NONE, tr(str::style_group_letter))->checked = true;  // a group's name
      Row* r = R(RK::Slider, R_SIZE, tr(str::style_size));
      r->value = in.style.size; r->minv = 28; r->maxv = 72; r->mark = home.size;
      value(r, in.style.size, home.size, std::to_string(in.style.size));
      Row* g = R(RK::Slider, R_LINEGAP, tr(str::style_line_gap));
      g->value = in.style.line_gap; g->minv = kLineGapMin; g->maxv = kLineGapMax; g->mark = home.line_gap;
      value(g, in.style.line_gap, home.line_gap, signed_px(in.style.line_gap));
      g = R(RK::Slider, R_TRACK, tr(str::style_kerning));
      g->value = in.style.tracking; g->minv = -3; g->maxv = 10; g->mark = home.tracking;
      value(g, in.style.tracking, home.tracking, signed_px(in.style.tracking));
    }
    if (caps.size && caps.opacity) R(RK::Separator, R_NONE);
    if (caps.opacity) {
      R(RK::Hint, R_NONE, tr(str::style_group_opacity))->checked = true;
      Row* r = R(RK::Slider, R_TEXT, tr(str::style_text));
      r->value = in.style.text_op; r->minv = 10; r->maxv = 100; r->mark = home.text_op;
      value(r, in.style.text_op, home.text_op, std::to_string(in.style.text_op) + "%");
      r = R(RK::Slider, R_BG, tr(str::style_background));
      r->value = in.style.bg_op; r->minv = 0; r->maxv = 100; r->mark = home.bg_op;
      value(r, in.style.bg_op, home.bg_op, std::to_string(in.style.bg_op) + "%");
      // the outline lives on transparent backgrounds; with a box it has nothing to draw
      r = R(RK::Slider, R_OUTLINE, tr(str::style_outline));
      r->value = in.style.outline; r->minv = 0; r->maxv = 6; r->mark = home.outline;
      r->enabled = in.style.bg_op == 0;
      if (!r->enabled) r->reason = tr(str::reason_outline_box);
      if (!r->enabled) r->right = "-";
      else value(r, in.style.outline, home.outline, in.style.outline == 0 ? std::string(tr(str::style_outline_none)) : std::to_string(in.style.outline));
    }
    if (in.kind == SubKind::Bitmap) R(RK::Hint, R_NONE, tr(str::style_bitmap));
    else if (in.kind == SubKind::Ass && in.style.ass_mode == 0) R(RK::Hint, R_NONE, tr(str::style_from_file));
    // always present, so the panel never changes height under the cursor
    SubStyle factory;
    R(RK::Separator, R_NONE);
    Row* r = R(RK::Links, R_LINKS);
    // the footer: keep this look as the default (left), and the one way back (right): restore, or
    // undo right after a restore. Both always there (faint when there is nothing to do)
    const bool undo = undo_ok_ && in.style == undo_target_;
    r->segs = {tr(str::style_set_default), tr(undo ? str::style_undo : str::style_restore)};
    r->seg = (in.style != in.default_style ? 1 : 0) | (undo || style_customized() ? 2 : 0);  // enabled bits
    (void)factory;
  } else if (panel_ == Panel::Picture) {
    // (1.5, 7/12) the film's picture, in the style panel's words: a header (back to "..."; its
    // button, held, shows the film as the file is), three named groups of sliders, each with its
    // pixel where the file's own picture is ("padrão" there), and the style panel's footer
    const std::string dflt = tr(str::style_default_value);
    auto signed_step = [](int v) { return v > 0 ? "+" + std::to_string(v) : std::to_string(v); };
    const auto& p = in.picture;
    auto slider = [&](RowId id, str::Id label, bool sign) {
      const int w = pic_which(id), v = p.get(w);
      Row* r = R(RK::Slider, id, tr(label));
      r->value = pic_knob_[w].x;  // (the handle on its glide; the words say the step it goes to)
      r->minv = PictureSteps::lowest(w); r->maxv = PictureSteps::highest(w); r->mark = 0;
      r->right = v == 0 ? dflt : sign ? signed_step(v) : std::to_string(v);
      return r;
    };
    R(RK::Header, R_BACK_MORE, tr(str::picture_title))->icon = "compare";
    R(RK::Separator, R_NONE);
    R(RK::Hint, R_NONE, tr(str::picture_group_light))->checked = true;
    slider(R_PIC_BRIGHT, str::picture_bright, true);
    slider(R_PIC_CONTRAST, str::picture_contrast, true);
    R(RK::Separator, R_NONE);
    R(RK::Hint, R_NONE, tr(str::picture_group_color))->checked = true;
    slider(R_PIC_COLOR, str::picture_color, true);
    R(RK::Separator, R_NONE);
    R(RK::Hint, R_NONE, tr(str::picture_group_detail))->checked = true;
    if (Row* d = slider(R_PIC_SHARP, str::picture_sharp, false); !in.picture_detail) {
      d->enabled = false;  // (no graphics card: the slider rests and says why, as the style's outline does)
      d->reason = tr(str::picture_detail_off);
      d->right = "-";
    }
    R(RK::Separator, R_NONE);
    // the footer, as the style's: this picture as every film's start (left), and the one way back
    // (right): the default, then the file's own; "desfazer" right after
    Row* links = R(RK::Links, R_PIC_LINKS);
    const bool undo = pic_undo_ok_ && p == pic_undo_target_;
    links->segs = {tr(str::style_set_default), tr(undo ? str::style_undo : str::style_restore)};
    links->seg = (p != in.picture_default ? 1 : 0) | (undo || !p.plain() || p != in.picture_default ? 2 : 0);
  } else if (panel_ == Panel::Audio) {
    for (auto& t : in.audios) {
      Row* r = R(RK::Option, R_AUDIO_TRACK, track_label(t, in.audios));
      r->track = t.id;
      r->checked = !in.amix && in.aid == t.id;
    }
    // a recording in parts (game, microphone, voice chat): several tracks at once, chosen inside
    R(RK::Separator, R_NONE);
    Row* mix = R(RK::Submenu, R_AUDIO_MIX, tr(str::audio_mix_some));
    mix->icon = "mixer";
    mix->checked = in.amix;
    if (in.amix) mix->right = i18n::format(str::audio_mix_count, {{"n", std::to_string(in.amix_ids.size())}, {"total", std::to_string(in.audios.size())}});
    // an audio file of its own (a dub in a separate file), as subtitles have theirs
    if (!in.audio_only) R(RK::Action, R_ADD_AUDIO, tr(str::audio_load))->icon = "k-audio";
    // ((1.5) "volume equilibrado" lives in Settings: this menu shows only for a film with several
    // sounds, and most have one; Biel, 30/11)
  } else if (panel_ == Panel::Online) {
    // (1.5) the versions found: where each came from and how it looks ("WEB · 1080p"), and a word only
    // where it matters (the author's choice, 30/11: "fonte + etiqueta")
    R(RK::Header, R_BACK_CC, tr(str::online_row));
    Row* a = R(RK::Toggle, R_ONLINE_AUTO, tr(str::online_auto));
    a->checked = in.online_auto;
    R(RK::Separator, R_NONE);
    using OS = PlayInput::OnlineState;
    if (in.online_state == OS::Searching) R(RK::Hint, R_ONLINE_LOOKING, tr(str::online_searching));
    for (size_t i = 0; i < in.online.size(); ++i) {
      Row* r = R(RK::Option, R_ONLINE_PICK, online_label(i));
      r->track = (int64_t)i;
      r->checked = in.online[i].chosen;
      r->right = online_word(i);
    }
    if (in.online.empty() && in.online_state != OS::Searching && in.online_state != OS::Idle)
      R(RK::Hint, R_NONE, tr(in.online_state == OS::Limit     ? str::online_limit
                             : in.online_state == OS::Offline ? str::online_offline
                             : in.online_state == OS::Busy    ? str::online_busy
                                                              : str::online_none));
    R(RK::Separator, R_NONE);
    Row* again = R(RK::Action, R_ONLINE_AGAIN, tr(str::online_again));
    again->icon = "search-again";
    again->enabled = in.online_state != OS::Searching;
    // (1.5) the person's own account: signed in, its name and "sair"; otherwise "entrar com sua conta",
    // always there (the author, 2/12: it was found only once the day's downloads were gone; the
    // service's terms ask for the login to be optional, not hidden), with the day's limit above it
    // once reached
    if (!in.account_name.empty()) {
      // (Biel, 5/12: "não precisa estar escrito conta: biel") the person's mark and their name, as
      // the account page's own field had it, and "sair" at the end
      // (6/12: "o sair fosse um ícone de porta de saída") the door at the end, no word
      Row* ac = R(RK::Option, R_ACCOUNT_OUT, in.account_name);
      ac->icon = "user";
    } else {
      if (in.online_limit && !in.online.empty()) R(RK::Hint, R_NONE, tr(str::online_limit));  // (an empty list says it above)
      R(RK::Submenu, R_ACCOUNT_OPEN, tr(str::account_enter));
    }
    // (1.5) where the subtitles come from, where they are chosen: the service's terms for apps (their
    // e-mail, 1/12) ask for "Subtitles provided by OpenSubtitles.com", the name a link to its site
    R(RK::Credit, R_ONLINE_CREDIT, "OpenSubtitles.com");
  } else if (panel_ == Panel::Account) {
    // (1.5) the account's page: the name, the password (its row holds no character of it: only how
    // many, drawn as dots), what the last try said, "entrar", and a link to make an account
    using AS = PlayInput::AccountState;
    R(RK::Header, R_BACK_ONLINE, tr(str::account_title));
    // (Biel, 5/12) signing in: the two fields stay as they were sent, greyed and locked, the
    // "entrando…" under them, until the answer; refused, the password empties for a new try
    const bool sending = in.account_state == AS::Working;
    if (!sending) sending_dots_ = 0;
    Row* nm = R(RK::Field, R_LOGIN_NAME, login_name_);
    nm->icon = "user";  // (Biel, 2/12: an icon beside each field, as the menus' other rows)
    nm->right = tr(str::account_name);
    nm->checked = login_focus_ == 0 && !sending;
    nm->enabled = !sending;
    Row* pw = R(RK::Field, R_LOGIN_PASS, std::string());
    pw->icon = "lock";
    pw->right = tr(str::account_password);
    pw->track = sending ? sending_dots_ : password_length();
    pw->checked = login_focus_ == 1 && !sending;
    pw->enabled = !sending;
    // (Biel, 6/12: "o caps lock não dá pra ficar no campo da senha? só um ícone") Caps Lock is a mark
    // inside the password's field now (see the Field's drawing), no row of its own
    // what the last try said: one line under the fields that wraps in the page's width (Biel, 5/12:
    // "os textos estão expandindo a interface"); an e-mail typed as the name is said while typing,
    // before it is sent (the service takes only the username: it answers 400 to an e-mail)
    if (in.account_state == AS::Refused) R(RK::Hint, R_LOGIN_MSG, tr(str::account_refused));
    else if (in.account_state == AS::Offline) R(RK::Hint, R_LOGIN_MSG, tr(str::online_offline));
    else if (in.account_state == AS::Busy) R(RK::Hint, R_LOGIN_MSG, tr(str::online_busy));
    else if (in.account_state == AS::Email || (in.account_state == AS::Idle && login_name_.find('@') != std::string::npos))
      R(RK::Hint, R_LOGIN_MSG, tr(str::account_email));
    else if (in.account_state == AS::Wait)
      R(RK::Hint, R_LOGIN_MSG, i18n::format(str::account_wait, {{"s", std::to_string(std::max(1, in.account_wait_s))}}));
    R(RK::Separator, R_NONE);
    // (Biel, 5/12: "a animação do entrando está bugada") "entrando…" takes the button's place, its
    // light running through it: no row comes and goes, the page keeps its height while it waits
    Row* go = R(RK::Action, R_LOGIN_GO, tr(sending ? str::account_working : str::account_go));
    go->enabled = !login_name_.empty() && !login_pass_.empty() && in.account_state != AS::Working && in.account_state != AS::Wait;
    R(RK::Credit, R_LOGIN_SIGNUP, tr(str::account_signup));
  } else if (panel_ == Panel::AudioMix) {
    R(RK::Header, R_BACK_AUDIO, tr(str::audio_mix_some));
    auto on = [&](int64_t id) {
      if (!in.amix) return id == in.aid;
      return std::find(in.amix_ids.begin(), in.amix_ids.end(), id) != in.amix_ids.end();
    };
    for (auto& t : in.audios) {
      Row* r = R(RK::Option, R_AUDIO_MIX_TRACK, track_label(t, in.audios));
      r->track = t.id;
      r->checked = on(t.id);
      r->icon = r->checked ? "box-on" : "box-off";
    }
    R(RK::Separator, R_NONE);
    Row* all = R(RK::Option, R_AUDIO_MIX_ALL, tr(str::audio_mix_all));
    all->checked = in.amix && in.amix_ids.size() == in.audios.size();
    all->icon = all->checked ? "box-on" : "box-off";
  } else if (panel_ == Panel::Volume) {
    // the volume folded into its icon: a click opens it here, right above the icon
    // a column that grows upward from the icon: the level on top, the line under it
    bool muted = in.muted || in.volume <= 0;
    Row* v = R(RK::VSlider, R_VOLUME, tr(str::tip_volume));
    v->value = (int)std::lround(muted ? 0 : in.volume); v->minv = 0; v->maxv = (int)kVolMax;
    v->right = std::to_string((int)std::lround(muted ? 0 : in.volume)) + "%";
  } else if (panel_ == Panel::More) {
    // what the bar handed over when it folded (or the mini player's whole bar): first, with
    // its state, so nothing that left the bar is ever more than one click away
    bool handed = false;

    // the rest of the bar continues here as one row of its own icons, in the bar's order
    tool_ids_.clear();
    for (int id : {B_QUEUE, B_SHUFFLE, B_LOOP, B_CC, B_AUDIO, B_SPEED, B_MINI, B_FS})
      // full screen: from the full player only; up next: not in a film's mini player (a quick look
      // at the film, not a list to manage; a song's card has its list in itself)
      if (overflowed(id) && !(id == B_FS && in.mini_player) && !(id == B_QUEUE && film_mini())) tool_ids_.push_back(id);
    if (!tool_ids_.empty()) {
      Row* t = R(RK::Tools, R_TOOLS);
      for (int id : tool_ids_) {
        const bool list = in.queue_active && in.queue.size() > 1;
        t->segs.push_back(tr(id == B_QUEUE ? str::queue_title : id == B_LOOP ? (in.loop && list ? str::tip_loop_one : in.loop_all && list ? str::tip_loop_all : in.loop ? str::tip_loop_on : str::tip_loop)
                             : id == B_CC ? str::tip_subtitles : id == B_AUDIO ? str::tip_audio : id == B_MINI ? str::more_mini_player : id == B_SHUFFLE ? (in.shuffle ? str::tip_shuffle_on : str::tip_shuffle) : id == B_FS ? (in.fullscreen ? str::tip_exit_fullscreen : str::tip_fullscreen) : str::speed_title));
      }
      handed = true;
    }
    if (handed) R(RK::Separator, R_NONE);
    if (mini_) {
      // the mini player's menu stays short: what a small picture needs; the rest of "..." is
      // back as soon as the window is the full player again
      // back to full size: the arrow in the window's corner, and here too, by name
      R(RK::Action, R_MINI, tr(str::more_mini_exit))->icon = "expand";
      R(RK::Action, R_CLOSE, tr(in.audio_only ? str::more_close_audio : str::more_close_video))->icon = "cue:close-video";
      return;
    }

    // the file, then places to go; Settings last (everything Cue keeps between files, the light
    // and about Cue included, each choice shown at work there)
    Row* open = R(RK::Action, R_OPEN, tr(str::more_open));
    open->right = in.open_shortcut; open->icon = "cue:open-file";
    // a film with a single sound has no audio button (nothing to choose): its own audio file
    // (a dub, a commentary) is loaded from here; with several, from the audio menu
    if (!in.audio_only && in.audios.size() <= 1) R(RK::Action, R_ADD_AUDIO, tr(str::audio_load))->icon = "k-audio";
    R(RK::Action, R_CLOSE, tr(in.audio_only ? str::more_close_audio : str::more_close_video))->icon = "cue:close-video";
    R(RK::Separator, R_NONE);
    if (in.update_ready && !in.update_label.empty()) R(RK::Action, R_UPDATE, in.update_label)->icon = "cue:open-file";
    // a film with chapters: their list, first of the places to go (only when there are some)
    if (chapters_shown(in.chapters)) R(RK::Submenu, R_CHAPTERS, tr(str::more_chapters))->icon = "chapters";
    // (1.5) the film's picture: its light, contrast, colour and detail; "ajustada" while it is not
    // as the file is
    if (!in.audio_only) {
      Row* pic = R(RK::Submenu, R_PICTURE, tr(str::picture_title));
      pic->icon = "picture";
      if (in.picture != PlayInput::Picture{}) pic->right = tr(str::picture_adjusted);
    }
    if (in.remote_available) R(RK::Submenu, R_REMOTE, tr(str::remote_title))->icon = "phone";
    R(RK::Submenu, R_SETTINGS, tr(str::settings_title))->icon = "gear";
  } else if (panel_ == Panel::Settings && anchored_) {
    // Settings over the home (nothing plays): two pages first, one for films and one for music
    // (each with its own choices and their pictures), then the interface, the language and about
    // Cue. In a player, Settings shows that player's own choices instead (below)
    R(RK::Header, R_BACK_MORE, tr(str::settings_title))->icon = "cue:info";
    if (in.settings_examples && !settings_compact_) { R(RK::Preview, R_PREVIEW); R(RK::Separator, R_NONE); }
    R(RK::Submenu, R_VIDEO_SET, tr(str::settings_video))->icon = "set-video";
    R(RK::Submenu, R_MUSIC_SET, tr(str::settings_music))->icon = "set-music";
    R(RK::Separator, R_NONE);
    Row* itf = R(RK::Submenu, R_INTERFACE, tr(str::more_interface));
    itf->icon = "ui-size";
    itf->right = interface_value(in, true);
    // (the home's own choice, here since 15/11: it was in the "..." of the recents)
    R(RK::Toggle, R_HOME_COVERS, tr(str::home_show_pictures))->checked = in.home_covers;
    if (in.new_window_available) R(RK::Toggle, R_OPEN_IN_NEW_WINDOW, tr(str::settings_open_in_new_window))->checked = in.open_in_new_window;
    R(RK::Separator, R_NONE);
    Row* lang = R(RK::Submenu, R_LANGUAGE, tr(str::more_language));
    lang->icon = "globe";
    lang->right = i18n::native_name(in.language < 0 ? i18n::language() : (i18n::Lang)in.language);  // the one in use, in itself
    R(RK::Submenu, R_ABOUT, tr(str::more_about))->icon = "cue:about-cue";
  } else if (panel_ == Panel::Settings) {
    // what is playing decides the first group: music's looks (the cover and its spectrum, colour,
    // the tilt), or the film's smoothing; the light, the interface and the rest are for both
    // its own small button: each setting shown at work (a picture and a line), or the settings
    // alone (the default: a short menu)
    R(RK::Header, R_BACK_MORE, tr(str::settings_title))->icon = "cue:info";
    if (in.settings_examples && !settings_compact_) { R(RK::Preview, R_PREVIEW); R(RK::Separator, R_NONE); }
    const bool music = in.audio_only;
    if (music) {
      Row* look = R(RK::Segmented, R_MUSIC_LOOK);
      look->segs = {tr(str::music_cover), tr(str::music_spectrum), tr(str::music_still)};
      look->seg_icons = {"look-both", "look-bars", "look-cover"};
      look->icons_only = true;  // icons at the end; the row says which one is on (or pointed at)
      look->seg = in.music_look;
      look->enabled = in.cover_scene;
      if (!look->enabled) look->reason = tr(str::reason_no_cover);
      look->icon = "look-both";
      Row* tone = R(RK::Segmented, R_MUSIC_COLOR);
      tone->segs = {tr(str::music_color), tr(str::music_mono)};
      tone->seg_icons = {"look-color", "look-mono"};
      tone->icons_only = true;
      tone->seg = in.music_mono ? 1 : 0;
      tone->enabled = in.cover_scene && in.music_look != 2;  // the cover alone has no spectrum or light to colour
      if (!tone->enabled) tone->reason = tr(in.cover_scene ? str::reason_no_spectrum : str::reason_no_cover);
      tone->icon = "look-color";
      Row* tilt = R(RK::Toggle, R_COVER_TILT, tr(str::music_tilt));
      tilt->checked = in.cover_tilt; tilt->icon = "look-cover";
      tilt->enabled = in.cover_scene && in.music_look != 1;  // the spectrum alone has no cover to tilt
      if (!tilt->enabled) tilt->reason = tr(str::reason_no_cover);
      // an audiobook's chapters, as a film's (the same choice for both)
      Row* ch = R(RK::Toggle, R_CHAPTERS_ON, tr(str::more_chapters));
      ch->checked = in.chapters_on; ch->icon = "chapters";
      // (1.5, 7/12) "volume equilibrado" here too: music can be one of its places now
      even_row(R(RK::Toggle, R_EVEN_VOLUME, tr(str::audio_even_volume)));
      R(RK::Separator, R_NONE);
    }
    // (music: its room's light is part of the look, always on but for the cover alone: no switch)
    if (in.ambient_available && !music) {
      Row* amb = R(RK::Toggle, R_AMBIENT, tr(str::more_ambient));
      amb->checked = in.ambient; amb->icon = "sun";
      // its strength: always present so the panel never jumps, usable when the light is on
      Row* g = R(RK::Slider, R_AMBIENT_STR, tr(str::more_ambient_strength));
      g->value = std::lround(in.ambient_strength * 100);
      g->minv = 5; g->maxv = 100;
      g->right = std::to_string((int)std::lround(in.ambient_strength * 100)) + "%";
      g->mark = 15;  // Cue's own strength: a pixel under the track (the value says when it is moved)
      g->enabled = in.ambient;
      if (!g->enabled) { g->reason = tr(str::reason_light_off); g->right = "-"; }
    }
    if (!music) {
      // kept for every film; it acts only where the film's rhythm and the screen's differ
      Row* sm = R(RK::Toggle, R_SMOOTH, tr(str::more_smooth_motion));
      sm->checked = in.smooth_motion; sm->icon = "smooth";
      // (1.5) films' loud sounds held down: here, where every film reaches it (the audio button
      // shows only for a film with several sounds; Biel, 30/11)
      even_row(R(RK::Toggle, R_EVEN_VOLUME, tr(str::audio_even_volume)));
      // a film's chapters: the timeline's breaks, their list in "..." and Page Up / Page Down
      Row* ch = R(RK::Toggle, R_CHAPTERS_ON, tr(str::more_chapters));
      ch->checked = in.chapters_on; ch->icon = "chapters";
      // ("auto-play" lives in the queue now, with what comes next; Biel, 1/12)
    }
    if (!music) R(RK::Separator, R_NONE);
    if (settings_fold_) {
      Row* itf = R(RK::Submenu, R_INTERFACE, tr(str::more_interface));
      itf->icon = "ui-size";
      itf->right = interface_value(in, !music_small_window());
    } else {
      R(RK::Hint, R_NONE, tr(str::more_interface))->icon = "ui-size";
      Row* u = R(RK::Segmented, R_UISCALE);
      u->segs = {tr(str::size_small), tr(str::size_medium), tr(str::size_large), tr(str::size_larger)};
      u->seg = ui_size_index(in.ui_scale);
      // (a song's smaller windows: the bar is always without background, no choice there)
      if (!music_small_window()) {
        // the controls' background: a yes or no, so a switch on its own line (16/11: two cells
        // stretched across the row read as a bigger control than the size's four)
        Row* appearance = R(RK::Toggle, R_CONTROLS_FREE, tr(str::more_controls_bg));
        appearance->icon = "dock-bg";
        appearance->checked = !in.controls_free;
      }
    }
    if (in.new_window_available) R(RK::Toggle, R_OPEN_IN_NEW_WINDOW, tr(str::settings_open_in_new_window))->checked = in.open_in_new_window;
    R(RK::Separator, R_NONE);
    Row* lang = R(RK::Submenu, R_LANGUAGE, tr(str::more_language));
    lang->icon = "globe";
    lang->right = i18n::native_name(in.language < 0 ? i18n::language() : (i18n::Lang)in.language);  // the one in use, in itself
    R(RK::Submenu, R_ABOUT, tr(str::more_about))->icon = "cue:about-cue";
  } else if (panel_ == Panel::VideoSet) {
    // a page of Settings, as the interface's: its picture on top (or beside), then a film's choices
    R(RK::Header, R_BACK_SETTINGS, tr(str::settings_video));
    if (pic_top()) { R(RK::Preview, R_PREVIEW); R(RK::Separator, R_NONE); }
    if (in.ambient_available) {
      Row* amb = R(RK::Toggle, R_AMBIENT, tr(str::more_ambient));
      amb->checked = in.ambient; amb->icon = "sun";
      // its strength: always present so the panel never jumps, usable when the light is on
      Row* g = R(RK::Slider, R_AMBIENT_STR, tr(str::more_ambient_strength));
      g->value = std::lround(in.ambient_strength * 100);
      g->minv = 5; g->maxv = 100;
      g->right = std::to_string((int)std::lround(in.ambient_strength * 100)) + "%";
      g->mark = 15;  // Cue's own strength: a pixel under the track (the value says when it is moved)
      g->enabled = in.ambient;
      if (!g->enabled) { g->reason = tr(str::reason_light_off); g->right = "-"; }
    }
    // kept for every film; it acts only where the film's rhythm and the screen's differ
    Row* sm = R(RK::Toggle, R_SMOOTH, tr(str::more_smooth_motion));
    sm->checked = in.smooth_motion; sm->icon = "smooth";
    even_row(R(RK::Toggle, R_EVEN_VOLUME, tr(str::audio_even_volume)));
    // a film's chapters: the timeline's breaks, their list in "..." and Page Up / Page Down
    Row* ch = R(RK::Toggle, R_CHAPTERS_ON, tr(str::more_chapters));
    ch->checked = in.chapters_on; ch->icon = "chapters";
  } else if (panel_ == Panel::MusicSet) {
    // music's looks: the cover and its spectrum, colour, the tilt (and an audiobook's chapters,
    // the same choice as a film's). Away from a song (the home, a film) they are only choices for
    // the next one, always open; on a song, they follow what its scene can show
    R(RK::Header, R_BACK_SETTINGS, tr(str::settings_music));
    if (pic_top()) { R(RK::Preview, R_PREVIEW); R(RK::Separator, R_NONE); }
    const bool scene = !in.audio_only || in.cover_scene || anchored_;  // (anchored: over the home, nothing plays)
    Row* look = R(RK::Segmented, R_MUSIC_LOOK);
    look->segs = {tr(str::music_cover), tr(str::music_spectrum), tr(str::music_still)};
    look->seg_icons = {"look-both", "look-bars", "look-cover"};
    look->icons_only = true;  // icons at the end; the row says which one is on (or pointed at)
    look->seg = in.music_look;
    look->enabled = scene;
    if (!look->enabled) look->reason = tr(str::reason_no_cover);
    look->icon = "look-both";
    Row* tone = R(RK::Segmented, R_MUSIC_COLOR);
    tone->segs = {tr(str::music_color), tr(str::music_mono)};
    tone->seg_icons = {"look-color", "look-mono"};
    tone->icons_only = true;
    tone->seg = in.music_mono ? 1 : 0;
    tone->enabled = scene && in.music_look != 2;  // the cover alone has no spectrum or light to colour
    if (!tone->enabled) tone->reason = tr(scene ? str::reason_no_spectrum : str::reason_no_cover);
    tone->icon = "look-color";
    Row* tilt = R(RK::Toggle, R_COVER_TILT, tr(str::music_tilt));
    tilt->checked = in.cover_tilt; tilt->icon = "look-cover";
    tilt->enabled = scene && in.music_look != 1;  // the spectrum alone has no cover to tilt
    if (!tilt->enabled) tilt->reason = tr(str::reason_no_cover);
    Row* ch = R(RK::Toggle, R_CHAPTERS_ON, tr(str::more_chapters));
    ch->checked = in.chapters_on; ch->icon = "chapters";
    even_row(R(RK::Toggle, R_EVEN_VOLUME, tr(str::audio_even_volume)));  // (1.5, 7/12: music can be one of its places)
  } else if (panel_ == Panel::Interface) {
    // a page of Settings, and like it: its picture on top (or beside), each group named with its
    // icon; the page is "interface", so its first group is the size
    R(RK::Header, R_BACK_SETTINGS, tr(str::more_interface));
    if (pic_top()) { R(RK::Preview, R_PREVIEW); R(RK::Separator, R_NONE); }
    R(RK::Hint, R_NONE, tr(str::more_ui_size))->icon = "ui-size";
    Row* u = R(RK::Segmented, R_UISCALE);
    u->segs = {tr(str::size_small), tr(str::size_medium), tr(str::size_large), tr(str::size_larger)};
    u->seg = ui_size_index(in.ui_scale);
    if (!music_small_window()) {
      R(RK::Separator, R_NONE);  // (the size's group, then the switch: a rule between them, as in Settings)
      Row* appearance = R(RK::Toggle, R_CONTROLS_FREE, tr(str::more_controls_bg));  // (as in Settings)
      appearance->icon = "dock-bg";
      appearance->checked = !in.controls_free;
    }
  } else if (panel_ == Panel::Queue) {
    queue_view_.sync(in.queue,in.queue_revision);
    queue_view_.set_next(in.queue_next_id);
    queue_view_.set_autoplay(!in.audio_only, in.auto_next, state_ink());  // (1.5) a film's next by itself, or not
  } else if (panel_ == Panel::EvenVol) {
    // (1.5, 7/12) where "volume equilibrado" acts: a page of its own, as the language's. Its four
    // places, "smart" first (what it always did: "padrão" beside it), and under them, in the
    // footnote's grey, what the chosen one does
    R(RK::Header, R_BACK_EVEN, tr(str::audio_even_volume));
    R(RK::Separator, R_NONE);
    R(RK::Hint, R_NONE, tr(str::even_where))->checked = true;
    for (int k = 0; k < kEvenWhereCount; ++k) {
      Row* o = R(RK::Option, R_EVEN_WHERE, tr(kEvenWhereNames[k]));
      o->opt = k;
      o->checked = (int)even_where_of(in.even_where) == k;
      if (k == 0) o->right = tr(str::style_default_value);
    }
    R(RK::Separator, R_NONE);
    R(RK::Hint, R_EVEN_NOTE, tr(kEvenWhereNotes[(int)even_where_of(in.even_where)]));
  } else if (panel_ == Panel::Language) {
    // each language is written in itself, so a wrong pick is easy to undo
    R(RK::Header, lang_from_settings_ ? R_BACK_SETTINGS : R_BACK_MORE, tr(str::language_title));
    Row* a = R(RK::Option, R_LANG_OPT, tr(str::language_auto));
    a->opt = -1;
    a->checked = in.language < 0;
    for (int i = 0; i < i18n::kLangCount; ++i) {
      Row* r = R(RK::Option, R_LANG_OPT, i18n::native_name((i18n::Lang)i));
      r->opt = i;
      r->checked = in.language == i;
    }
  } else if (panel_ == Panel::About) {
    R(RK::Header, R_BACK_SETTINGS, tr(str::more_about));  // (About lives in Settings)
    // the name and the version on one line, who made it on the next (the name: their profile)
    R(RK::Brand, R_NONE);
    R(RK::Credit, R_LINKEDIN, "Gabriel Benzoni");
    R(RK::Separator, R_NONE);
    // then rows as Settings' are: contact (its three ways on the right), the credits, the keys
    // (and the key that opens them), and the edition's own way to look for a new version
    Row* ct = R(RK::Contacts, R_CONTACTS, tr(str::about_contact));
    ct->segs = {"linkedin", tr(str::about_code), tr(str::about_email)};
    ct->icon = "about:mail";
    // (1.5, Biel 13/12) a coffee for the one who made it: Buy Me a Coffee's page, in the browser
    R(RK::Action, R_DONATE, tr(str::about_donate))->icon = "coffee";
    R(RK::Submenu, R_LICENSES, tr(str::about_licenses));
    R(RK::Submenu, R_KEYS, tr(str::keys_title))->right = "?";  // the sheet, and the key that opens it
    if (!in.update_label.empty()) {  // (it acts here: no other screen)
      // (1.4.1) its answer takes its place for a moment, then it is the row again; measured as it
      // rests, so the sheet never changes width for it (the answer is cut first)
      const bool reply = !in.update_reply.empty() && !measuring_;
      Row* u = R(RK::Action, R_UPDATE, reply ? in.update_reply : in.update_label);
      if (reply && in.update_reply_ok) u->icon = "check";
    }
  } else if (panel_ == Panel::Speed) {
    // Keep the value on the title line, at the same scale as the dock.
    R(RK::Hint, R_NONE, tr(str::speed_title))->right = speed_label(in.speed);
    Row* bar = R(RK::SpeedBar, R_SPEED_BAR);
    bar->value = in.speed; bar->minv = kSpeedMin; bar->maxv = kSpeedMax;
    Row* ch = R(RK::Chips, R_SPEED_CHIPS);
    ch->seg = -1;
    for (int i = 0; i < 6; ++i) {
      ch->segs.push_back(speed_plain(kSpeedChips[i]));
      if (std::fabs(in.speed - kSpeedChips[i]) < 0.01) ch->seg = i;
    }
  } else if (panel_ == Panel::Context) {
    // three groups: the file (what it is, a still of it), where it goes next (up next, the mini
    // player), and closing it last, apart. Music's looks live in Settings, with their pictures
    R(RK::Action, R_FILE_INFO, tr(str::ctx_file_info))->icon = "cue:info";
    if (!in.audio_only) R(RK::Action, R_FRAME, tr(str::ctx_save_frame))->icon = "cue:save-frame";  // the picture only, never the subtitle or the UI
    R(RK::Separator, R_NONE);
    R(RK::Submenu,R_QUEUE,tr(str::queue_title))->icon="queue";
    // the picture in a small window of its own, in a corner, above everything (like a browser's
    // picture in picture): where the picture's own menu is. Music too: its card (also a button
    // on its bar, which may have folded into "···")
    if (!in.fullscreen) {
      Row* mp = R(RK::Action, R_MINI, tr(in.mini_player ? str::more_mini_exit : str::more_mini_player));
      mp->icon = in.mini_player ? "expand" : "mini";
    }
    R(RK::Separator, R_NONE);
    R(RK::Action, R_CLOSE, tr(in.audio_only ? str::more_close_audio : str::more_close_video))->icon = "cue:close-video";
  } else if (panel_ == Panel::Keys) {
    build_keys();
  } else if (panel_ == Panel::FileInfo && !in.file_card.name.empty()) {
    // (1.5, 8/12) the card: the name, its words at a glance, a line each for the picture, the
    // sound, the file and its length (media_info_card)
    R(RK::CloseHeader, R_DISMISS, tr(str::info_title));
    R(RK::Info, R_NONE, in.file_card.name)->checked = true;  // (the name spans the row)
    if (!in.file_card.badges.empty()) R(RK::Badges, R_NONE, "")->segs = in.file_card.badges;
    R(RK::Separator, R_NONE, "");
    for (const FileCard::Line& l : in.file_card.lines) {
      Row* f = R(RK::Info, R_NONE, l.label);
      f->right = l.value;
      f->tag = l.icon ? l.icon : "";  // (its sign, before the label: kept out of `icon`, which moves every menu's text)
    }
  } else if (panel_ == Panel::FileInfo) {
    R(RK::CloseHeader, R_DISMISS, tr(str::info_title));
    if (in.file_info.empty()) R(RK::Info, R_NONE, tr(str::info_loading));
    for (size_t i = 0; i < in.file_info.size(); ++i) {
      Row* f = R(RK::Info, R_NONE, in.file_info[i].first);
      f->right = in.file_info[i].second;
      f->checked = i == 0;  // the file name spans the whole row
    }
  }
}

// The label column fits the longest slider name, so no label ever touches its track.
bool PlayView::icon_grid() const {
  if (panel_ == Panel::Account) return true;  // (1.5) the fields on the menus' text column, as the online page's rows
  for (auto& r : rows_) if (r.icon) return true;
  return false;
}

// the value column: as wide as the widest value, so "100%" never touches the track's end
int PlayView::slider_value_w() const {
  int w = 18;
  for (auto& r : rows_) if (r.k == RK::Slider) w = std::max(w, text_w(r.right, 1));
  // the style's column always holds its "default": moving every slider off it never widens the tracks
  if (panel_ == Panel::Style || panel_ == Panel::Picture) w = std::max(w, text_w(tr(str::style_default_value), 1));
  return w + 12;
}

// a segmented control's track: from the labels' column (or the rule's start) to the rule's end, so
// names, tracks and rules share two vertical edges
int PlayView::seg_inset() const { return seg_inset_on_ ? 23 : 4; }

int PlayView::slider_label_w() const {
  int w = 40;
  for (auto& r : rows_) if (r.k == RK::Slider) w = std::max(w, text_w(r.label, 1));
  return w + 14;
}

int PlayView::seg_need(const Row& r) const {  // five sizes: tighter cells; an icon adds its width and a gap
  int pad = r.segs.size() > 4 ? 8 : 14, sw = 8;
  if (r.icons_only) {
    int words = 0;
    for (auto& sg : r.segs) words = std::max(words, text_w(sg, 1));
    return 23 + words + 12 + (int)r.segs.size() * 20 + 4;
  }
  for (auto& sg : r.segs) sw += text_w(sg, 1) + pad + (r.seg_icons.empty() ? 0 : 13);
  return sw;
}

int PlayView::toggle_base_w(const Row& r) const {
  return (icon_grid() ? 23 : 8) + text_w(r.label, 1) + 14 + kSwitchW + 6 + (r.reason.empty() ? 0 : text_w(r.reason, 1) + 6);
}

// (1.5, 7/12) a switch's word ("smart ›"): beside it when the panel, as wide as its other rows
// make it, has room for it; else the arrow alone (the page still opens from it). The word never
// widens a menu: the big ones share one width, and a long word ("inteligente") made them all wider
bool PlayView::word_room(const Row& r) const {
  if (r.tag.empty()) return false;
  return toggle_base_w(r) + text_w(r.tag, 1) + kWordButton + 4 <= rows_w_;
}

int PlayView::rows_need_w() const {
  int W = 0;
  for (auto& r : rows_) {
    int need = 0;
    switch (r.k) {
      case RK::Toggle: need = toggle_base_w(r) + (r.tag.empty() ? 0 : kArrowButton + 4); break;  // an icon column moves the words in (and a word with its arrow: 7/12)
      case RK::Tools: {
        int tw = 3;
        for (int id : tool_ids_) tw += (id == B_SPEED ? text_w(speed_plain(in.speed), 1) + 12 : 17) + 3;
        need = tw + 6;
        break;
      }
      case RK::Option: case RK::Action: case RK::Submenu: case RK::Hint: case RK::Header:
        if (r.id == R_LOGIN_MSG || r.id == R_EVEN_NOTE) break;  // (it wraps in the page's width instead, 5/12)
        need = 26 + text_w(r.label, 1) + 10 + (r.right.empty() ? 0 : text_w(r.right, 1) + 10) + (r.k == RK::Submenu ? 12 : 0);
        // (the mini player's "...": its longest line ends as far from the edge as its icons start,
        // as the full player's menu ends with its arrows; 24/11, it had twice the air on the right)
        if (panel_ == Panel::More && mini_ && r.k == RK::Action) need -= 5;
        break;
      case RK::Stepper: need = (r.icon ? 25 : 8) + text_w(r.label, 1) + 14 + 7 + text_w("+0.0s", 1) + 7 + 7 + 8; break;
      case RK::Fonts: need = 3 * 54 + 8; break;  // "Readable" keeps air on both sides
      case RK::Segmented: need = seg_need(r) + seg_inset(); break;
      case RK::Links: { int lw = 8; for (auto& sg : r.segs) lw += text_w(sg, 1) + 14; need = lw; break; }
      case RK::Slider: need = slider_label_w() + 78 + slider_value_w() + (icon_grid() ? 17 : 0); break;
      case RK::SpeedBar: need = 4 + 13 + 4 + 90 + 4 + 13 + 4; break;
      case RK::Chips: need = 4 + 6 * (text_w("1.25", 1) + 4) + 5 * 2 + 4; break;
      case RK::Preview: need = 200; break;  // two small screens side by side, and their words
      case RK::Picker: need = 4 + 17 + 6 + std::min(150, text_w(r.label, 1)) + 6 + 17 + 4; break;
      case RK::Profile: need = text_w(r.label, 1) + 24 + (r.icon ? 14 : 0) + (r.right.empty() ? 0 : key_cap_w(r.right) + 5); break;
      case RK::Contacts: { int ww = 23 + text_w(r.label, 1) + 14; for (auto& sg : r.segs) ww += text_w(sg, 1) + 10; need = ww + 4; break; }
      case RK::Credit:
        if (r.id == R_ONLINE_CREDIT) need = 26 + text_w(i18n::format(str::online_credit, {{"name", r.label}}), 1) + 10;
        if (r.id == R_LOGIN_SIGNUP) need = 26 + text_w(r.label, 1) + 10;
        break;
      case RK::Field: need = 26 + std::max(text_w(r.right, 1), 96) + 10; break;  // (room for a name, and its placeholder)
      default: break;
    }
    W = std::max(W, need);
  }
  return std::max(W, 112);
}

// ── the one panel ───────────────────────────────────────────────────
bool PlayView::big_panel(Panel p) const {
  switch (p) {
    // (the shortcut sheet, two columns wide, keeps its own size and its place clear of the bar)
    case Panel::Settings: case Panel::Language: case Panel::Interface: case Panel::VideoSet: case Panel::MusicSet: case Panel::About:
    case Panel::CC: case Panel::Style: case Panel::Chapters: case Panel::FileInfo: case Panel::Picture: case Panel::EvenVol: break;
    case Panel::Queue: if (scene_list()) return false; break;
    default: return false;
  }
  // the mini players and a portrait bar keep their menus over the bar's own width
  // (1.4.2) over the home there is no bar: its menus keep their width whatever shape the player's
  // bar would take there (mid-drag, held at the old size, a short window made it a mini bar, and
  // the menu was narrower until the edge was let go)
  if (anchored_ && !in.mini_player) return true;
  return !mini_ && !card_ && !compact_ && !stack_;
}
bool PlayView::big_panel() const { return big_panel(panel_); }

// The width every big panel shares: what the widest of them needs in this language (their rows
// built once to be measured, then the open one's rows back). Measured again only when the words
// or what the rows say can change.
int PlayView::big_width() {
  const std::string key = std::string(i18n::tag(i18n::language())) + (anchored_ ? "h" : "") + (in.audio_only ? "a" : "v") + (in.settings_examples ? "e" : "") +
                          (in.ambient_available ? "l" : "") + (in.remote_available ? "r" : "") + (in.new_window_available ? "w" : "") + in.update_label + "|" +
                          std::to_string((int)style_caps(in.style, in.kind).font) + std::to_string((int)in.kind);
  if (key == big_key_ && big_w_ > 0) return big_w_;
  const Panel keep = panel_;
  measuring_ = true;
  std::vector<Row> rows = rows_;
  const bool fold = settings_fold_, compact = settings_compact_, side = settings_side_;
  int W = 204;  // never narrower than this: a sheet, not a strip (the widest page sets the rest)
  for (Panel p : {Panel::Settings, Panel::Interface, Panel::VideoSet, Panel::MusicSet, Panel::Language, Panel::Style, Panel::About, Panel::CC}) {
    if ((p == Panel::VideoSet || p == Panel::MusicSet) && !anchored_) continue;  // (the home's pages only: a player's widths as they were)
    panel_ = p;
    settings_compact_ = false; settings_side_ = false; settings_fold_ = true;
    build_rows();
    // (1.4.2) the subtitle tracks' names never widen it: a long one ("Português (BR) · forçada ·
    // Portuguese (Brazil) [Forced]") made every big menu, the settings too, that wide; a name
    // longer than the menu ends in "…", as in a narrow window (Biel, 24/11)
    if (p == Panel::CC) rows_.erase(std::remove_if(rows_.begin(), rows_.end(), [](const Row& r) { return r.id == R_SUB_TRACK; }), rows_.end());
    int need = rows_need_w();
    if (p == Panel::Settings) need = std::max(need, 200);
    if (p == Panel::About) {
      need = std::max(need, text_w("v" CUE_VERSION_SHORT " · " + std::string(CUE_OFFICIAL_BUILD ? CUE_DISTRIBUTOR : tr(str::about_unofficial)), 1) + 12 + text_w("Cue", 2) + 24);
      need = std::max(need, text_w(tr(str::about_original), 1) + 12);
      if (CUE_OFFICIAL_BUILD) need = std::max(need, text_w(i18n::format(str::about_credit, {{"heart", ""}}), 1) + 19 + text_w("Gabriel Benzoni", 1) + 8);
    }
    if (p == Panel::CC)
      for (const auto& row : rows_) if (row.id != R_SUB_TRACK) need = std::max(need, text_w(row.label, 1) + (row.k == RK::Stepper ? 85 : row.k == RK::Toggle ? 48 : 38));
    W = std::max(W, need);
  }
  panel_ = keep;
  measuring_ = false;
  rows_ = std::move(rows);
  settings_fold_ = fold; settings_compact_ = compact; settings_side_ = side;
  big_key_ = key;
  return big_w_ = W;
}

// A state that is on (a switch, a value moved from Cue's own): the film's colour, as the bar's
// active states take it, lifted so a dark film never leaves it unreadable on the black panel.
Rgb PlayView::state_ink() const {
  const Palette& p = P();
  Rgb a = in.accent;
  const double luma = 0.2126 * a.r + 0.7152 * a.g + 0.0722 * a.b;
  if (luma < 150) a = mix(a, {255, 255, 255}, (150 - luma) / std::max(1.0, 255 - luma));
  return mix(p.fg, a, std::clamp(in.accent_k, 0.0, 1.0) * 0.85);
}

void PlayView::layout_rows() {
  double s = panel_ == Panel::Keys ? keys_s_ : panel_draw_s();
  if(panel_==Panel::Queue&&scene_list()) {
    // music: the list beside the cover, as tall as the room under the captions allows
    Rect r=scene_list_rect();list_room_h_=r.h;
    s=scene_list_scale();
    queue_view_.set_bare(true);
    queue_view_.set_compact(list_compact());  // (the card's one-line rows; a short window too)
    pw_=r.w;
    ph_=std::max(1,std::min(r.h,(int)std::lround(QueueView::bare_height(in.queue.size(),12,list_compact())*s)));
    queue_s_=s;
    queue_view_.layout(pw_,ph_,s);ph_=queue_view_.height();
    panel_dirty_=true;return;
  }
  if(panel_==Panel::Queue) {
    queue_view_.set_bare(false);
    queue_view_.set_compact(false);
    // A popover that comes out of its button: in wide windows it keeps the interface scale and
    // grows to about ten rows; small windows compact it. Its place is decided in panel_rect.
    Rect dock=dock_rect();
    const double ps=panel_s();
    bool roomy=w_/ps>=kQueueRoomyW&&h_/ps>=300;
    s=roomy?ps:std::min({ps,w_/240.,h_/200.});
    // clear of the bar with a few rows in view: in a small window at a large size its pixels step
    // down (it opened over the bar there)
    if(!roomy) {
      const int top=in.fullscreen?0:chrome_room();
      for(double sc=s;sc>1;sc-=0.5) {
        const int room=std::max(dock.y-top,h_-dock.b())-(int)std::lround(20*sc);
        if(168*sc<=room) break;
        s=std::max(1.0,sc-0.5);
      }
    }
    pw_=std::min((int)std::lround((big_panel()?big_width():roomy?kQueueRoomyPanelW:360)*s),std::max(1,w_-(int)std::lround(16*s)));
    // a portrait window's bar is a column: the list is exactly as wide as the bar, edge to edge
    if(compact_&&dw_>0)pw_=std::min(dw_,std::max(1,w_-(int)std::lround(8*s)));
    bool low=dock.cy()>h_/2;
    // never up under the window's own buttons (minimize, maximize, close): below their row
    // whenever they are shown, in a window of any size (issue #10)
    int top=in.fullscreen?(int)std::lround((roomy?kQueueTop:4)*s):std::max(chrome_room(),(int)std::lround((roomy?kQueueTop:4)*s));
    int room=low?dock.y-top:h_-dock.b()-(int)std::lround(12*s);
    room-=(int)std::lround(8*s);
    int available=room>=168*s?room:h_-top-(int)std::lround(12*s);
    ph_=std::max(1,std::min(available,(int)std::lround(QueueView::natural_height(in.queue.size(),roomy?10:6)*s)));
    queue_s_=s;
    queue_view_.layout(pw_,ph_,s);ph_=queue_view_.height();
    panel_dirty_=true;return;
  }
  if(panel_==Panel::Online)online_list_=true;
  if(list_panel()&&layout_sub_list())return;
  about_compact_ = about_retry_ && panel_ == Panel::About;  // decided afresh at every layout
  // the inset is a nicety: a narrow window (portrait, long words) gets the full width back
  seg_inset_on_ = icon_grid();
  for (auto& r : rows_) if (r.k == RK::Segmented && (seg_need(r) + 23) * s > w_ - 16 * s) seg_inset_on_ = false;
  int W = rows_need_w();
  // the big panels: one width for all of them (the widest one's, in this language)
  const bool big = big_panel();
  if (big) W = big_width();
  // The preview used to add four art pixels to Settings' width on every toggle.
  // Reserve the same base width in both states, so its header and "i" never nudge sideways.
  if (panel_ == Panel::Settings) W = std::max(W, 200);
  if (panel_ == Panel::About && !big) {
    // (a page of Settings: as wide as Settings was, so the sheet stays one sheet)
    W = std::max(168, settings_sheet_w_);  // (with its picture's column, when it had one beside)
    W=std::max(W,text_w("v" CUE_VERSION_SHORT " · "+std::string(CUE_OFFICIAL_BUILD?CUE_DISTRIBUTOR:tr(str::about_unofficial)),1)+12);
    W=std::max(W,text_w(tr(str::about_original),1)+12);
    if(CUE_OFFICIAL_BUILD)W=std::max(W,text_w(i18n::format(str::about_credit,{{"heart",""}}),1)+19);
    for (auto& r : rows_) if (r.k == RK::Profile) W = std::max(W, text_w(r.label, 1) + 24 + (r.icon ? 14 : 0) + (r.right.empty() ? 0 : key_cap_w(r.right) + 5));
  }
  if (panel_ == Panel::FileInfo) {
    info_label_w_ = in.file_card.name.empty() ? 68 : 56;  // (the card's labels are short words: a closer column)
    for (auto& r : rows_) if (r.k == RK::Info && !r.checked && !r.right.empty()) info_label_w_ = std::max(info_label_w_, text_w(r.label, 1) + 10 + (r.tag.empty() ? 0 : kInfoSign));
  }
  if (panel_ == Panel::FileInfo && !big) W = std::max(150, std::min(264, (int)(w_ / s) - 16));
  if (panel_ == Panel::Keys) W = std::min(keys_cols_ * keys_col_w_ + (keys_cols_ - 1) * 10 + 4, std::max(120, (int)(w_ / s) - 8));
  if (panel_ == Panel::Volume) W = text_w("125%", 1) + 10;  // a slim column over the icon
  // never wider than the window itself (a very narrow window: the rows share what there is)
  if (panel_ != Panel::More || more_collapsed_) W = std::min(W, std::max(80, (int)(w_ / s)));
  // Settings' interface row names what is chosen ("medium · without background"); in a window too
  // narrow for that it names the size alone, then nothing (the page a step deeper says it all)
  for (auto& r : rows_) if (r.id == R_INTERFACE) {
    auto need = [&] { return 26 + text_w(r.label, 1) + 10 + (r.right.empty() ? 0 : text_w(r.right, 1) + 10) + 12; };
    r.right = interface_value(in, !music_small_window());  // (whole again: a wider window may hold it now)
    if (need() > W) r.right = interface_value(in, false);
    if (need() > W) r.right.clear();
  }
  // Settings in a window too short for its picture on top: the picture beside the rows, on the left
  const int side = pic_side() ? kSettingsSide : 0;
  if (panel_ == Panel::Settings) settings_w_ = W;
  rows_w_ = settings_page() || panel_ == Panel::EvenVol ? std::max(W, settings_w_) : W;  // (a switch's word: word_room)
  if (settings_page() || panel_ == Panel::EvenVol) W = std::max(W, settings_w_);  // (Settings' width: the sheet keeps its size; 7/12, its "volume equilibrado" page too)
  W += side;
  if (panel_ == Panel::Settings) settings_sheet_w_ = W;
  pw_ = W * s;
  // (5/12) the account page's message: in lines as wide as the page's words (no wider page)
  // (1.5, 8/12) the account's: its lines end where the hairlines between the rows end (a row is
  // W - 4 wide, its words from 23, the hairline 4 short of its end); they ran 3 art px past them in
  // German and Russian
  for (auto& r : rows_) if (r.id == R_LOGIN_MSG) r.segs = wrap_words(r.label, std::max(40, W - 4 - 23 - 4));
  for (auto& r : rows_) if (r.id == R_EVEN_NOTE) r.segs = wrap_words(r.label, std::max(40, W - 23 - 5));
  int air = 3;  // a section starts: a little air above its name
  // the mini player's subtitles: two small groups (the track; its size) and a footnote, with
  // even air between them (closed up only when the window cannot hold it)
  int sub_air = panel_ == Panel::SubMini ? 4 : 0;
  auto row_h = [&](const Row& r, int breath) {
    if (panel_ == Panel::SubMini) {
      const bool after_rule = &r != rows_.data() && (&r - 1)->k == RK::Separator;
      // (24/11, Biel: "mais bem diagramado, mais próximo do player normal": the same air as the
      // full player's menus between one thing and the next, about 8 px, and around the edges;
      // a group's name stays close on its control. Each step of sub_air takes a little of it back)
      switch (r.k) {
        case RK::Toggle: return 15 + sub_air;
        case RK::Picker: return 16 + 2 * sub_air;  // a 15 px control in the middle of its air
        case RK::Segmented: return 19;
        case RK::Separator: return 6 + 2 * sub_air;  // the hairline in the middle
        case RK::Hint: return after_rule ? kRowH + sub_air : 11 + sub_air;  // the footnote; a group's name, on its control
        default: return kRowH + 2;
      }
    }
    // one row height for every line of a panel (a rule between groups is not a line)
    int rh = r.k == RK::Separator ? (panel_ == Panel::Settings && !settings_tight_ ? 8 : 5) : kRowH;
    rh += breath;
    // a section name sits right on its control (its text box ends 2 px above it); above it, air
    // after another control, none after a rule (the rule already opened the section)
    const bool sections = panel_ == Panel::More || settings_page() || panel_ == Panel::Settings || ((panel_ == Panel::Style || panel_ == Panel::Picture || panel_ == Panel::EvenVol) && r.checked);
    // (Settings and its pages, 16/11: 2 px more between a group's name and its track, and 2 more
    // under the track: they sat too close, "tudo muito próximo e apertado")
    const int roomy = panel_ == Panel::Settings || settings_page() ? 2 : 0;
    // (and none after the page's title either: it opens the page as a rule would; 16/11, the gap
    // under "interface" was the widest of the page)
    const bool opened = &r != rows_.data() && ((&r - 1)->k == RK::Separator || ((&r - 1)->k == RK::Header && settings_page()));
    if (r.k == RK::Hint && sections) rh = 14 + roomy + (opened ? 0 : (breath > 0 ? air : 0));
    // air under the track, before the next name; before a rule, only as much as the rule has above
    // the next line (the same air on both sides of the rule)
    const bool ruled = &r + 1 < rows_.data() + rows_.size() && (&r + 1)->k == RK::Separator;
    if (r.k == RK::Segmented && sections) rh += ruled && settings_page() ? 3 : 4 + roomy;
    if (r.k == RK::Preview) rh = 94;
    if (r.k == RK::Sample) rh = 32;  // a strip of picture with the subtitle on it  // the picture (60) and two lines that say what it shows
    if (r.k == RK::Segmented && (panel_ == Panel::Context || r.icons_only)) rh = 19;  // icons and words, with room around them
    if (r.k == RK::SpeedBar) rh = 17;
    if (r.k == RK::Chips) rh = 18;
    if (r.k == RK::Brand) rh = about_compact_ ? 22 : 28;  // the name, twice as big
    if (r.k == RK::Profile) rh = about_compact_ ? 14 : 20;
    if (r.k == RK::Tools) rh = 17;
    if (r.id == R_LOGIN_MSG || r.id == R_EVEN_NOTE) rh += 12 * std::max(0, (int)r.segs.size() - 1);  // (a second line)
    if (r.k == RK::VSlider) rh = 92;
    if (r.k == RK::Info) rh = 13;
    if (r.k == RK::Badges) rh = 17;  // (the caps, with a little air around them)
    if (r.k == RK::CloseHeader) rh = 18;
    if (r.k == RK::Keys) rh = keys_compact_ ? (r.kh.section ? 13 : 11) : (r.kh.section ? 17 : 13);  // a group's name: air above it
    return rh;
  };
  // menus breathe when the window has room (the same rhythm in ···, CC and audio), but only as
  // much as still lets the whole menu fit
  // (1.4.2) mid-drag, measured in the scale the window will have when the edge is let go (the
  // menu as it will be then, see panel_s)
  const double breath_s = in.sizing_s > 0 ? in.sizing_base : s_;
  int breath = (panel_ == Panel::More || panel_ == Panel::Settings || settings_page() || panel_ == Panel::Context || panel_ == Panel::Style || panel_ == Panel::CC || panel_ == Panel::Audio || panel_ == Panel::AudioMix || panel_ == Panel::Online || panel_ == Panel::Account || panel_ == Panel::Language || panel_ == Panel::SubMini || panel_ == Panel::About || panel_ == Panel::FileInfo || panel_ == Panel::Picture || panel_ == Panel::EvenVol) && (h_ / breath_s >= 230 || in.mini_player) ? 5 : 0;
  if (panel_ == Panel::Settings && settings_breathless_) breath = 0;  // (the mini players too, 16/11: their menus closed up in any window; they breathe as far as they fit, below)
  // (16/11) the menus of lines get one art px more under the last line: 10 above the first line's
  // capitals and 10 under the last one's, as Settings has (they had 10 and 9)
  const bool foot_air = panel_ == Panel::Context || panel_ == Panel::More || panel_ == Panel::Audio || panel_ == Panel::AudioMix || panel_ == Panel::Online ||
                        panel_ == Panel::Language || panel_ == Panel::About || panel_ == Panel::Style || panel_ == Panel::Picture || panel_ == Panel::EvenVol;
  // the picture beside the rows: as tall as it is on top (under the header)
  auto side_floor = [&] { return side > 0 ? 8 + kRowH + breath + 94 + 4 : 0; };
  auto fits = [&] {
    int total = foot_air ? 9 : 8, col[2] = {0, 0};
    for (auto& r : rows_) {
      if (r.k == RK::Keys) col[r.kcol] += row_h(r, breath);
      else total += row_h(r, breath);
    }
    total += std::max(col[0], col[1]);
    total = std::max(total, side_floor());
    // (over the home: where it will stand, above or below the line that opened it, measured as
    // tall as it is drawn, its last group's air included)
    if (settings_over_list()) return (total + 1) * s <= home_room_h();
    return total * s <= h_ - 12 * s;
  };
  auto fits_by_bar = [&] {  // "..." opens above (or below) the bar: it should fit that room, not only the window
    if ((vis_.target <= 0 && vis_.v <= 0) || settings_over_list()) return fits();  // (over the home: no bar there)
    int total = foot_air ? 9 : 8;
    for (auto& r : rows_) total += row_h(r, breath);
    total = std::max(total, side_floor());
    Rect d{(int)std::lround(px_.x), (int)std::lround(py_.x), dw_, dh_};
    const int top = in.fullscreen ? 0 : chrome_room();
    const int room = std::max(d.y - top, h_ - d.b()) - (int)std::lround(8 * s);
    return total * s <= room;
  };
  // a big panel (the one sheet) gives up its air before its pixel: closer rows beside the bar
  // keep the same size of pixel as Settings, rather than a smaller sheet (Settings closes up in
  // its own stages below)
  const bool sheet_air = big && panel_ != Panel::Settings;
  // a page of Settings keeps its air before its picture (16/11: the picture took the rows' air)
  if (settings_page() && itf_pic_ && (pic_top() || pic_side()) && breath > 0 && (!fits() || (sheet_air && !fits_by_bar()))) {
    itf_pic_ = false;
    build_rows();
    layout_rows();
    return;
  }
  while (breath > 0 && (!fits() || (sheet_air && !fits_by_bar()))) --breath;
  while (sub_air > 0 && !fits()) --sub_air;
  if (!fits()) air = 0;  // the smallest window at the largest size: the sections close up
  // (the sheet across too wide for the window, or in pixels under the floor: a window so small its
  // interface is under the smallest size's: the column)
  const bool too_wide_across = panel_ == Panel::Settings && settings_across() && settings_side_ &&
                               ((int)std::lround((settings_w_ + kSettingsSide) * s) > across_room_w(s) || s < in.home_floor_s - 1e-9);
  if (panel_ == Panel::Settings && settings_stage_ < 8 && (!fits() || !fits_by_bar() || too_wide_across)) {
    // too short: with the examples on, the picture goes beside the rows where the window is wide
    // enough, then the rows close up (the interface one row deeper, then the groups closer), the
    // picture on top or beside (it is how a setting explains itself), and only then the settings
    // alone, closing up the same way. All of Settings comes before a page for the interface: a
    // size picked there left the person on that page
    const int wide = (int)std::lround((settings_w_ + kSettingsSide) * s);
    int next = settings_next(settings_stage_);
    // (too narrow beside. 16/11: Settings, a big panel, goes beside too, wider than the others
    // for as long as it shows its picture: in the large sizes the picture on top never fit, and
    // the examples were gone; beside, they are back as they were, the rows in their place)
    // (over the home: the stages beside first, see kHomeStages)
    while (next < 8 && kSettingsStages[next][0] == 1 && (settings_no_side_ || wide > across_room_w(s))) next = settings_next(next);
    // (1.4.2, Biel 26/11) over the home, the sheet across leaving its stages (too short or too
    // narrow for them): first without the rows' air, then in smaller pixels, the same sheet, down
    // to the smallest interface size's; only then it turns into a column, once, in its own pixels.
    // Dropping the picture instead let a window a step smaller (where the interface itself steps
    // down) hold the sheet again: across, column, across as the window shrank. The pixels a sheet
    // needs only shrink with the window, so once it has turned it stays turned
    if (settings_across() && settings_side_ && !settings_no_side_ && kSettingsStages[next][0] != 1) {
      if (breath > 0 && !settings_breathless_ && in.settings_examples) {
        settings_breathless_ = true;
        next = settings_first();
      } else if (px_down(s) >= std::max(1.0, in.home_floor_s) - 1e-9 && s > 1) {
        panel_fit_ = px_down(s);
        next = settings_first();
      } else panel_fit_ = 0;  // (the column, in the pixels it was opened in)
      settings_stage(next);
      build_rows();
      layout_rows();
      return;
    }
    // (1.4.2, Biel 26/11) the stages with the picture used up while the rows still had their air:
    // the same stages again without it, before the settings go on alone. A window under the air's
    // threshold (a little shorter) found its place in them, so the menu went from beside to alone
    // and smaller, and back, as the window shrank; now each smaller window gets the same or a
    // closer menu, never a roomier one
    if (next >= 6 && breath > 0 && !settings_breathless_ && in.settings_examples) {
      settings_breathless_ = true;
      next = settings_first();
    }
    settings_stage(next);
    build_rows();
    layout_rows();
    return;
  }
  if (settings_page() && itf_pic_ && (pic_top() || pic_side()) && (!fits() || !fits_by_bar())) {
    itf_pic_ = false;  // (the page without its picture, rather than cut short)
    build_rows();
    layout_rows();
    return;
  }
  if (panel_ == Panel::More && !more_collapsed_ && (!fits() || !fits_by_bar() || pw_ > w_ - (int)std::lround(4 * s))) {  // too tall or too wide: fold the interface section
    more_collapsed_ = true;
    build_rows();
    layout_rows();
    return;
  }
  double y = 4 * s;
  double keys_top = -1, keys_y[2] = {0, 0};  // the shortcut sheet's two columns
  for (auto& r : rows_) {
    int rh = row_h(r, breath);
    // (Settings with its picture beside: every row but the header in the right-hand column)
    const int sx = side > 0 && r.k != RK::Header ? (int)std::lround(side * s) : 0;
    r.r = {2 * s + sx, y, pw_ - 4 * s - sx, rh * s};
    // (beside the home's column: every row, the header too, on the left, the picture on the right)
    if (side > 0 && column_.w > 0) r.r = {2 * s, y, pw_ - 4 * s - (int)std::lround(side * s), rh * s};
    if (r.k == RK::Keys) {
      if (keys_top < 0) keys_top = keys_y[0] = keys_y[1] = y;
      const int cw = keys_cols_ == 2 ? (int)std::lround(keys_col_w_ * s) : pw_ - 4 * (int)s;
      r.r = {2 * s + (int)std::lround(r.kcol * (keys_col_w_ + 10) * s), keys_y[r.kcol], cw, rh * s};
      keys_y[r.kcol] += rh * s;
      y = std::max(keys_y[0], keys_y[1]);
      continue;
    }
    r.parts.clear();
    int x0 = r.r.x, x1 = r.r.r();
    if (r.id == R_LOGIN_PASS) {
      // (6/12) the eye's cell, at the field's right end: a click there shows or hides the password
      const int bx_end = x1 - (int)std::lround(5 * s);
      r.parts.push_back({bx_end - 15 * s, r.r.y, 15 * s, r.r.h});
    } else if (r.k == RK::Slider) {
      // the whole strip around the track is clickable, not only the handle
      int bx = x0 + (slider_label_w() + (icon_grid() ? 17 : 0)) * s, bw = (x1 - slider_value_w() * s) - bx;
      r.parts.push_back({bx - 6 * s, r.r.y, bw + 12 * s, r.r.h});
    } else if (r.k == RK::Picker) {
      // ‹ the track › : an arrow cell at each end, the name between them
      // (in a quiet track, as wide as the size control under it: one column of controls)
      // (15 px tall in the middle of its row, whatever air the row has)
      const int py = r.r.y + (int)std::lround(std::round((r.r.h / s - 15) / 2) * s);
      r.parts.push_back({x0 + 4 * s, py, 17 * s, 15 * s});
      r.parts.push_back({x1 - 21 * s, py, 17 * s, 15 * s});
    } else if (r.k == RK::Stepper) {
      int vw = text_w("+0.0s", s);
      int px = x1 - (int)std::lround(5 * s) - (int)std::lround(7 * s);  // (its plus ends with the switch and the arrows)
      int vx = px - 3 * s - vw;
      int mxx = vx - 3 * s - 9 * s;
      r.parts.push_back({mxx, r.r.y, 9 * s, r.r.h});
      r.parts.push_back({px, r.r.y, 9 * s, r.r.h});
    } else if (r.k == RK::Header && r.icon) {
      r.parts.push_back({x1 - 16 * s, r.r.y, 16 * s, r.r.h});  // its own small button
    } else if (r.k == RK::Toggle && !r.tag.empty()) {
      // (1.5, 7/12) a switch with a page behind it: its word and arrow, a button of their own just
      // before the switch (a click there opens the page; anywhere else on the row, the switch)
      const int sx = x1 - (int)std::lround(5 * s) - (int)std::lround(kSwitchW * s);
      const int bw = (word_room(r) ? text_w(r.tag, 1) + kWordButton : kArrowButton) * s;
      r.parts.push_back({sx - 4 * s - bw, r.r.y + s, bw, r.r.h - 2 * s});
    } else if (r.k == RK::Fonts) {
      int cw = (r.r.w - 8 * s) / 3 / s * s;
      for (int i = 0; i < 3; ++i) r.parts.push_back({x0 + 4 * s + i * cw, r.r.y + 2 * s, cw, r.r.h - 4 * s});  // the rules' edges, air above and below
    } else if (r.k == RK::Segmented && r.icons_only) {
      // a compact pair of icon cells at the row's end
      int n = (int)r.segs.size(), cw = 20 * s, cx0 = x1 - 4 * s - n * cw;
      for (int i = 0; i < n; ++i) r.parts.push_back({cx0 + i * cw, r.r.y + 2 * s, cw, r.r.h - 4 * s});
    } else if (r.k == RK::Segmented) {
      // cells as wide as their words plus an even share of the room left: equal breathing
      int n = std::max(1, (int)r.segs.size());
      int words = 0;
      for (auto& sg : r.segs) words += text_w(sg, s);
      int inset = seg_inset() * s;
      int room = std::max(0, (int)((r.r.w - 4 * s - inset) - words)) / n;
      int cx0 = x0 + inset;
      for (int i = 0; i < n; ++i) {
        int cw = (text_w(r.segs[i], s) + room) / div_px(s) * (int)s;
        if (i == n - 1) cw = x1 - 4 * s - cx0;
        // (the track the same height in Settings and its pages; the rows' extra air stays under it)
        const bool roomy = panel_ == Panel::Settings || settings_page();
        const bool ruled = settings_page() && &r + 1 < rows_.data() + rows_.size() && (&r + 1)->k == RK::Separator;  // (no air of its own under it: see row_h)
        r.parts.push_back({cx0, r.r.y + s, cw, r.r.h - (ruled ? 5 : roomy ? 8 : panel_ == Panel::More ? 6 : 2) * s});
        cx0 += cw;
      }
    } else if (r.k == RK::SpeedBar) {
      // - · track · +   (the strip around the track is all slider)
      Rect minus{x0 + 2 * s, r.r.y + 2 * s, 13 * s, 13 * s}, plus{x1 - 15 * s, r.r.y + 2 * s, 13 * s, 13 * s};
      r.parts.push_back(minus);
      r.parts.push_back({minus.r() + 2 * s, r.r.y, plus.x - minus.r() - 4 * s, r.r.h});
      r.parts.push_back(plus);
    } else if (r.k == RK::Chips) {
      int n = std::max(1, (int)r.segs.size());
      int cw = (r.r.w - 4 * s - (n - 1) * 2 * s) / n / s * s;
      int left = x0 + 2 * s + (r.r.w - 4 * s - (n * cw + (n - 1) * 2 * s)) / 2 / s * s;
      for (int i = 0; i < n; ++i) r.parts.push_back({left + i * (cw + 2 * s), r.r.y + 2 * s, cw, 14 * s});
    } else if (r.k == RK::VSlider) {
      r.parts.push_back({r.r.x, r.r.y + 14 * s, r.r.w, r.r.h - 16 * s});  // under the level, to the bottom
    } else if (r.k == RK::Tools) {
      // the bar's own buttons, on the bar's slot and a tighter beat, from the left
      // (16/11: two art px further left, so the first icon stands in the rows' icon column, and one
      // lower, as much air above the icons as under them, down to the rule)
      int tx = x0 + s;
      for (int id : tool_ids_) {
        int w = id == B_SPEED ? (text_w(speed_plain(in.speed), 1) + 4 + 8) * s : 17 * s;
        r.parts.push_back({tx, r.r.y + 2 * s, w, 15 * s});
        tx += w + 3 * s;
      }
    } else if (r.k == RK::Contacts) {
      // the three ways, words on the right of the row (where Settings' rows have their values)
      int rx = x1;  // (16/11: the last way's words end on the arrows' column, as the rows under it)
      std::vector<Rect> parts;
      for (int k = (int)r.segs.size() - 1; k >= 0; --k) {
        const int lw = text_w(r.segs[k], s) + 8 * s;
        rx -= lw;
        parts.insert(parts.begin(), Rect{rx, r.r.y + s, lw, r.r.h - 2 * s});
        rx -= 2 * s;
      }
      r.parts = parts;
    } else if (r.k == RK::Links) {
      int lx = x0 + ((icon_grid() ? 23 : 6) - 4) * s;  // its words start on the labels' column
      for (size_t k = 0; k < r.segs.size(); ++k) {
        int lw = text_w(r.segs[k], s) + 8 * s;
        // the style's footer: the way back stands on the right, where the values are
        int px = k == 1 && r.id == R_LINKS ? std::max(lx, (int)(x1 - s - lw)) : lx;  // (ends where the values above it end)
        r.parts.push_back({px, r.r.y + s, lw, r.r.h - 2 * s});
        lx = px + lw + 4 * s;
      }
    }
    y += rh * s;
  }
  ph_ = y + ((panel_ == Panel::Settings && !settings_tight_) || foot_air ? 5 : 4) * s;  // (Settings: a little air under its last group)
  if (side > 0) ph_ = std::max(ph_, (int)std::lround(side_floor() * s));
  // over the home, Settings with its picture beside it, wider, could only sit over the line that
  // opened it (a short window at a large size): the picture on top (or none) there, as before
  if (panel_ == Panel::Settings && anchored_ && settings_side_ && settings_stage_ < 8) {
    const Rect pr = panel_rect();
    if (!(pr.b() <= anchor_.y || pr.y >= anchor_.b() || pr.x >= anchor_.r())) {
      settings_no_side_ = true;
      int next = settings_next(settings_stage_);
      while (next < 8 && kSettingsStages[next][0] == 1) next = settings_next(next);
      settings_stage(next);
      build_rows();
      layout_rows();
      return;
    }
  }
  // (or one that cannot sit clear of the control bar, above or below it)
  const Rect dock_now = dock_rect();
  const int beside_dock = std::max(dock_now.y - 8 * (int)s_, h_ - dock_now.b() - 8 * (int)s_);
  if (panel_ == Panel::About && (ph_ > h_ || ph_ > beside_dock) && !about_compact_) {
    // a small window at a large size: the centred card tightens its rhythm to stay whole
    about_retry_ = true;
    layout_rows();
    about_retry_ = false;
    return;
  }
  // the last resort of a menu that still cannot sit whole in the window, clear of the window's
  // buttons and of the control bar (a small window at the large sizes): its pixels a half step
  // smaller, until it does (the subtitles' style used to reach under the window's buttons and
  // over the bar at "grande" and "maior")
  // (the interface's page is as wide as Settings, which may fill a narrow window: only its height
  // steps it down, so the sheet keeps Settings' pixels)
  if (panel_fit_wanted() && s > 1 && (ph_ > panel_room_h() || (!settings_page() && pw_ > w_ - (int)std::lround(8 * s)))) {
    panel_fit_ = px_down(s);  // (whole from 2 up at the small and standard sizes: in.whole_px)
    build_rows();
    layout_rows();
    return;
  }
  panel_dirty_ = true;
}

// the menus that keep their own way of fitting: the lists (up next, the subtitle tracks scroll),
// the shortcut sheet; the rest steps its scale down when nothing else made it fit
bool PlayView::panel_fit_wanted() const {
  return panel_ != Panel::None && panel_ != Panel::Queue && panel_ != Panel::Keys && panel_ != Panel::CC && panel_ != Panel::Chapters &&
         !(panel_ == Panel::Settings && settings_stage_ < 8);
}
double PlayView::panel_draw_s() const { return panel_fit_ > 0 ? std::min(panel_s(), panel_fit_) : panel_s(); }
// the room a menu has: the window under its buttons, and beside the bar (above or below it)
int PlayView::panel_room_h() const {
  if (settings_over_list()) return std::max(1, home_room_h());
  const int top = in.fullscreen ? 0 : chrome_room();
  const Rect d = dock_rect();
  const int gap = (int)std::lround(8 * s_);
  int room = h_ - top - gap;
  // (the mini player's menus may reach over its few floating controls, never over its window's
  // buttons: a little window's menu stays the bar's own size)
  if (!mini_ && d.h > 0 && (vis_.target > 0 || vis_.v > 0)) room = std::max(d.y - top, h_ - d.b()) - gap;
  return std::max(1, room);
}

// (1.4.2, Biel 26/11) Settings over the home with its list: it rises from "configurações" (above
// the line, or below it), and is measured for that room, not the whole window's. It chose its
// stage for the window and only then its place: a menu that fitted the window but not above the
// line went beside it, over the list (the list stepped out), and a closer stage a little shorter
// fitted above again (the list back): above, beside, above as the window shrank. Now each smaller
// window gets the same place and the same or a closer menu; beside the line only as a last resort
// (the smallest window, at the smallest pixel)
bool PlayView::settings_over_list() const { return anchored_ && !anchor_beside_ && (panel_ == Panel::Settings || settings_page()); }
// (over the home its gaps are in the home's scale: mid-drag, the one the window will have when the
// edge is let go, as the home is laid out in; the same menu, in the same place, on release)
double PlayView::home_s() const { return in.sizing_base > 0 ? in.sizing_base : s_; }
Rect PlayView::home_chrome() const { WindowChrome c = chrome; c.s = home_s(); return c.area(w_); }
int PlayView::column_x() const { return column_.r() + (int)std::lround(12 * home_s()); }
// (the room is measured from the lines' end and not the eyes': the eyes change size in steps as the
// window changes, and the room beside them came and went with them, the menu across, in a column,
// across again. The eyes reach at most 15 art px past the lines, so what fits by this measure fits
// beside the eyes too; the menu itself stands 12 art px from them)
int PlayView::column_fit_x() const { return std::max(column_.r(), anchor_.r() + (int)std::lround(15 * home_s())) + (int)std::lround(12 * home_s()); }
bool PlayView::beside_column(int w) const { return column_.w > 0 && column_fit_x() + w <= w_ - (int)std::lround(8 * home_s()); }
int PlayView::across_room_w(double s) const { return column_.w > 0 ? w_ - (int)std::lround(8 * home_s()) - column_fit_x() : w_ - (int)std::lround(16 * s); }
int PlayView::home_room_h() const {
  const double hs = home_s();
  const int gap = (int)std::lround(4 * hs), m = (int)std::lround(8 * hs);
  if (beside_column(pw_)) {  // (beside the column: the window's height, clear of its buttons)
    const Rect cr = home_chrome();
    return h_ - m - (column_fit_x() + pw_ > cr.x ? cr.b() + (int)std::lround(4 * hs) : m);
  }
  const int x = std::clamp(anchor_.x + anchor_.w / 2 - pw_ / 2, m, std::max(m, w_ - pw_ - m));
  const Rect cr = home_chrome();
  const int top = x + pw_ > cr.x ? cr.b() + (int)std::lround(4 * hs) : m;
  return std::max(anchor_.y - gap - top, h_ - m - anchor_.b() - gap);
}

Rect PlayView::panel_rect() const {
  if (anchored_) {
    // over the home: centred on the line that opened it, rising from it (below it when the window
    // is too short above); never under the window's buttons
    const double hs = home_s();
    const Rect cr = home_chrome();
    const int croom = cr.b() + (int)std::lround(4 * hs);
    const int gap = (int)std::lround(4 * hs), m = (int)std::lround(8 * hs);
    if (beside_column(pw_)) {
      // (1.4.2, Biel 26/11) beside the home's column, its middle on the column's: the eyes and the
      // two lines in view, the rows next to them and the picture on the right, over the dimmed list
      const int bx = column_x();
      const int btop = column_fit_x() + pw_ > cr.x && h_ - ph_ >= croom + m ? croom : m;
      const int by = std::clamp(column_.y + column_.h / 2 - ph_ / 2, btop, std::max(btop, h_ - ph_ - m));
      return {bx, std::clamp(by, 0, std::max(0, h_ - ph_)), pw_, ph_};
    }
    if (anchor_beside_) {
      // to the right of the line, its middle on the line's, the line left lit beside it; a window
      // without that room has it rise from the line as always
      const int bx = anchor_.r() + (int)std::lround(12 * hs);
      if (bx + pw_ <= w_ - m) {
        const int btop = bx + pw_ > cr.x && h_ - ph_ >= croom + m ? croom : m;
        const int by = std::clamp(anchor_.y + anchor_.h / 2 - ph_ / 2, btop, std::max(btop, h_ - ph_ - m));
        return {bx, std::clamp(by, 0, std::max(0, h_ - ph_)), pw_, ph_};
      }
    }
    int x = std::clamp(anchor_.x + anchor_.w / 2 - pw_ / 2, m, std::max(m, w_ - pw_ - m));
    const int top = h_ - ph_ >= croom + m && x + pw_ > cr.x ? croom : m;
    int y = anchor_.y - gap - ph_;
    if (y < top) {
      if (anchor_.b() + gap + ph_ <= h_ - m) y = anchor_.b() + gap;
      else {
        // a short window: beside the line, its middle on the line's (over the list)
        x = std::clamp(anchor_.r() + gap, m, std::max(m, w_ - pw_ - m));
        y = anchor_.y + anchor_.h / 2 - ph_ / 2;
      }
    }
    return {x, std::clamp(y, 0, std::max(0, h_ - ph_)), pw_, ph_};
  }
  if (panel_hold_x_ >= 0 && panel_ != Panel::None)
    return {std::clamp(panel_hold_x_, 0, std::max(0, w_ - pw_)), std::clamp(panel_hold_y_, 0, std::max(0, h_ - ph_)), pw_, ph_};
  Rect d{(int)std::lround(px_.x), (int)std::lround(py_.x), dw_, dh_};
  if(panel_==Panel::Queue&&scene_list()) {
    Rect r=scene_list_rect();
    // (its top glides with its height: a list that grows or shrinks, or is cleared, stays centred
    // on the cover and its words all the way, instead of jumping there)
    // (beside the centred cover it is centred on the cover and its words: its middle glides; beside
    // the words of the split composition it hangs from its top)
    if (!list_top_on_) return {r.x,r.y,pw_,ph_};
    return {r.x,(int)std::lround(list_mid_ ? list_top_.x-ph_/2.0 : list_top_.x),pw_,ph_};
  }
  // the big panels: one place for all of them, their right edge on the bar's, the same distance
  // above it (below it when the bar was moved to the top); never under the window's buttons
  // what the file is: a reference card, read while the picture plays. In the top-right corner,
  // under the window's buttons and away from the bar and the subtitles (where players keep their
  // information); the big panels' width
  if (panel_ == Panel::FileInfo && big_panel() && d.w > 0) {
    // (the window's corner, its right edge where the window's buttons end: the bar may be narrow
    // and centred, and a card on its edge then floated in the middle)
    const int x = std::max(0, w_ - pw_ - (int)std::lround(8 * s_));
    const int top = in.fullscreen ? (int)std::lround(8 * s_) : chrome_room() + (int)std::lround(2 * s_);
    // (a bar moved to the top: the card goes under it instead)
    const bool bar_top = d.y + d.h / 2 <= h_ / 2;
    int y = bar_top ? d.b() + (int)std::lround(4 * s_) : top;
    y = std::clamp(y, 0, std::max(0, h_ - ph_));
    return {x, y, pw_, ph_};
  }
  if (big_panel() && d.w > 0) {
    const int gap = (int)std::lround(4 * s_);
    const bool above = d.y + d.h / 2 > h_ / 2;
    const double mg = std::min(kMargin * s_ / 2, std::max(0.0, (double)(w_ - pw_)));
    int x = std::clamp<int>(d.r() - pw_, (int)mg, std::max((int)mg, (int)(w_ - pw_ - mg)));
    int y = above ? d.y - gap - ph_ : d.b() + gap;
    int ymin = 0;
    if (!in.fullscreen && h_ - ph_ >= chrome_room() && x + pw_ > chrome_rect().x) ymin = chrome_room();
    y = std::clamp(y, ymin, std::max(ymin, h_ - ph_));
    // (1.5, QA) in full screen the back arrow keeps its corner: a wide menu that reaches it steps
    // right, as far as the window allows (Settings at "maior" on Full HD covered it in four
    // languages); only where it cannot does it go under the arrow
    const Rect back = back_rect().grow(gap);
    if (in.fullscreen && x < back.r() && y < back.b()) {
      x = std::min(back.r(), std::max(0, w_ - pw_ - (int)mg));
      if (x < back.r()) x = std::min(back.r(), std::max(0, w_ - pw_));  // (the margin gives way first)
      if (x < back.r() && h_ - ph_ >= back.b() && back.b() + ph_ <= (above ? d.y - gap : h_)) y = std::max(y, back.b());
    }
    return {x, y, pw_, ph_};
  }
  // About is a page of Settings: it opens where Settings was, over the "..." that opened it (the
  // shortcut sheet, larger, stays centred)
  if (panel_ == Panel::Keys || (panel_ == Panel::About && panel_btn_ == B_NONE)) {
    // centred, unless that would cover the bar: then it rises to sit above (or below) it
    int y = (h_ - ph_) / 2, gap = (int)(8 * s_);
    if (y + ph_ > d.y - gap && y < d.b() + gap) {
      int up = d.y - gap - ph_, down = d.b() + gap;
      if (up >= 0) y = up; else if (down + ph_ <= h_) y = down;
    }
    // under the window's buttons when it would reach them (and the back arrow, in full screen)
    const int top = panel_ == Panel::Keys ? keys_top() : !in.fullscreen && h_ - ph_ >= chrome_room() && (w_ + pw_) / 2 > chrome_rect().x ? chrome_room() : 0;
    return {(w_ - pw_) / 2, std::clamp(y, top, std::max(top, h_ - ph_)), pw_, ph_};
  }
  if (panel_ == Panel::FileInfo) {
    int margin = 8 * s_;
    int y = std::min((int)(26 * s_), std::max(margin, h_ - ph_ - margin));
    return {std::max(0, w_ - pw_ - margin), std::max(0, y), pw_, ph_};
  }
  if (panel_ == Panel::Style) {
    // beside the picture, never on top of the subtitle being edited
    // tries the middle, then the top, then just above the dock: the first place that touches
    // neither the dock nor the subtitle wins. Frozen while the subtitle is being dragged.
    // decided when the editor opens (or after the subtitle is moved), then it never moves under the cursor
    if (style_y_ >= 0) return {style_x_, style_y_, pw_, ph_};
    int m = kMargin * s_;
    auto area = [](const Rect& a, const Rect& b) {
      int w = std::min(a.r(), b.r()) - std::max(a.x, b.x), h = std::min(a.b(), b.b()) - std::max(a.y, b.y);
      return (w > 0 && h > 0) ? (long)w * h : 0L;
    };
    Rect sub = sub_rect().grow(4 * s_);
    // its band: under the window's buttons (and the back arrow, on the left), clear of the bar
    // (it reached under them, and over the bar's volume, at the large sizes)
    const int gap = (int)std::lround(4 * s_);
    int lo = in.fullscreen ? m : std::max(m, chrome_room()), hi = h_ - ph_ - m;
    if (d.h > 0 && d.cy() > h_ / 2) hi = std::min(hi, d.y - gap - ph_);
    else if (d.h > 0) lo = std::max(lo, d.b() + gap);
    if (hi < lo) { lo = std::clamp(lo, 0, std::max(0, h_ - ph_)); hi = std::max(lo, std::max(0, h_ - ph_)); }
    const Rect chrome_r = in.fullscreen ? Rect{} : chrome_rect().grow(2 * s_), back_r = back_rect().grow(2 * s_);  // (the back arrow stays in full screen)
    int xs[2] = {std::max(0, w_ - pw_ - m), m};  // right side first, then left
    double ys[6] = {(lo + hi) / 2.0, (double)lo, sub.b() + 2 * s_, sub.y - ph_ - 2 * s_, (double)hi, d.b() + 4 * s_};
    long best_cost = -1;
    Rect best{xs[0], lo, pw_, ph_};
    for (int xi : xs)
      for (double yv : ys) {
        const int yi = std::clamp((int)std::lround(yv), lo, hi);
        Rect r{(int)(std::floor(xi / s_) * s_), (int)(std::ceil(yi / s_) * s_), pw_, ph_};
        if (r.y > hi && hi >= lo) r.y = hi;
        long cost = area(r, sub) * 4 + area(r, d) * 3 + (area(r, chrome_r) + area(r, back_r)) * 3;  // hiding the subtitle is worst
        if (best_cost < 0 || cost < best_cost) { best_cost = cost; best = r; }
        if (cost == 0) goto done;
      }
  done:
    style_x_ = best.x;
    style_y_ = best.y;
    return best;
  }
  if (panel_ == Panel::Context) {
    int x = std::clamp(ctx_x_, 0, std::max(0, w_ - pw_)) / s_ * s_;
    int y = ctx_y_ + ph_ > h_ ? ctx_y_ - ph_ : ctx_y_;
    y = std::clamp(y, 0, std::max(0, h_ - ph_)) / s_ * s_;
    // (opened by the top edge: under the window's buttons and the back arrow, when it fits there;
    // 1.5, 8/12: in full screen too, where the back arrow stays and was drawn over the menu)
    const int below = in.fullscreen ? back_rect().grow(2 * s_).b() : chrome_room();
    if (y < below && h_ - ph_ >= below) {
      const Rect r{x, y, pw_, ph_}, c = in.fullscreen ? Rect{} : chrome_rect().grow(2 * s_), b = back_rect().grow(2 * s_);
      auto hit = [&](const Rect& q) { return q.w > 0 && r.x < q.r() && q.x < r.r() && r.y < q.b() && q.y < r.b(); };
      if (hit(c) || hit(b)) y = (int)(std::ceil(std::max({below, c.b(), b.b()}) / s_) * s_);
    }
    return {x, y, pw_, ph_};
  }
  if (panel_ == Panel::None) return closing_rect_;
  // up next, the subtitle menu, audio, speed and "...": each opens over the button that opened it
  int bx = d.x + d.w / 2;
  for (auto& hb : hots_) if (hb.id == panel_btn_) bx = d.x + hb.r.cx();
  // centred on its button, but never past the dock's edges: one clean silhouette
  // (a menu wider than the bar, in a narrow window, is centred on the bar instead)
  double want = pw_ >= d.w ? d.cx() - pw_ / 2.0 : std::clamp<double>(bx - pw_ / 2, d.x, std::max(d.x, d.r() - pw_));
  // Settings with its examples beside the rows, wider than the bar: it hangs from the bar's end
  // like Settings without them, so the "i" that switches between the two stays under the pointer
  // (centred on the bar, the whole menu jumped sideways at each click)
  // (About, a page of Settings, opens where Settings is)
  if ((panel_ == Panel::Settings || panel_ == Panel::About || settings_page()) && settings_side_ && pw_ >= d.w) want = bx >= d.cx() ? d.r() - pw_ : d.x;
  // inside the window, with a margin when there is room for one
  const double mg = std::min(kMargin * s_ / 2, std::max(0.0, (double)(w_ - pw_)));
  int x = std::clamp<double>(want, mg, std::max(mg, w_ - pw_ - mg));
  if (panel_btn_ == B_NONE) x = std::clamp(d.x + d.w - pw_, 0, std::max(0, w_ - pw_));
  bool above = d.y + d.h / 2 > h_ / 2;
  int gap = 4 * s_;
  int y = above ? d.y - gap - ph_ : d.b() + gap;
  // Short, wide windows (ultrawide video): when the menu is taller than the room above (or
  // below) the bar, it opens beside the bar instead, on its button's side, level with the bar's
  // outer edge, so it never covers the controls.
  const int top_room = in.fullscreen ? 0 : chrome_room();  // the window buttons' row
  bool cramped = above ? y < top_room : y + ph_ > h_;
  if (cramped && panel_btn_ != B_NONE) {
    bool right_side = bx >= d.cx();
    int side_x = right_side ? d.r() + gap : d.x - gap - pw_;
    if (side_x >= 0 && side_x + pw_ <= w_) {
      x = side_x;
      y = above ? d.b() - ph_ : d.y;
      y = std::clamp(y, 0, std::max(0, h_ - ph_));
      return {x / div_px(s_) * (int)s_, y / div_px(s_) * (int)s_, pw_, ph_};
    }
  }
  // nothing opens up under the window's buttons: they are drawn above every menu
  int ymin = 0;
  if (!in.fullscreen && h_ - ph_ >= chrome_room() && x + pw_ > chrome_rect().x) ymin = chrome_room();
  y = std::clamp(y, ymin, std::max(ymin, h_ - ph_));
  x = x / s_ * s_; y = y / s_ * s_;
  if (y < ymin) y += (int)s_;
  return {x, y, pw_, ph_};
}

// The row the window's own buttons take at the top (and a little air under them).
int PlayView::chrome_room() const { return chrome_rect().b() + (int)std::lround(4 * s_); }
// (1.5, 8/12) the shortcut sheet's top: under the window's buttons, or in full screen under the back
// arrow (the sheet, wide and centred, reaches the corner it stands in); 8 art px of air otherwise
int PlayView::keys_top() const {
  if (!in.fullscreen) return std::max(chrome_room(), (int)std::lround(8 * s_));
  return back_rect().grow((int)std::lround(2 * s_)).b() + (int)std::lround(2 * s_);
}
Rect PlayView::chrome_rect() const { WindowChrome c = chrome; c.s = s_; return c.area(w_); }

static bool restage(Layer& L, const Canvas& base, uint64_t gen, double alpha, int x, int y);

// (1.5) a picture of the film (the timeline's preview) as the film is shown with its "imagem": the
// engine's colour, then its gain and lift, then its gamma (picture_adjust.h), on opaque pixels. The
// detail is left out: on a picture this small it would only add grain
static void picture_look(uint32_t* px, int stride, int w, int h, const PictureSteps& steps) {
  const PictureEngine e = picture_engine(PictureLevels::of(steps));
  const double gain = (e.contrast + 100) / 100, lift = e.brightness / 100, sat = (e.saturation + 100) / 100;
  const double inv = 1 / std::exp(std::log(8.0) * e.gamma / 100);
  uint8_t lut[256];
  for (int i = 0; i < 256; ++i)
    lut[i] = (uint8_t)std::lround(255 * std::clamp(std::pow(std::max(0.0, i / 255.0 * gain + lift), inv), 0.0, 1.0));
  const bool colour = std::fabs(sat - 1) > 1e-6;
  for (int y = 0; y < h; ++y)
    for (uint32_t* q = px + (size_t)y * stride, *end = q + w; q < end; ++q) {
      int r = (*q >> 16) & 255, g = (*q >> 8) & 255, b = *q & 255;
      if (colour) {
        const double l = 0.2126 * r + 0.7152 * g + 0.0722 * b;
        r = (int)std::lround(std::clamp(l + (r - l) * sat, 0.0, 255.0));
        g = (int)std::lround(std::clamp(l + (g - l) * sat, 0.0, 255.0));
        b = (int)std::lround(std::clamp(l + (b - l) * sat, 0.0, 255.0));
      }
      *q = (*q & 0xFF000000u) | (uint32_t)lut[r] << 16 | (uint32_t)lut[g] << 8 | lut[b];
    }
}

// One frame of the "i" glide: the menu's box at a size between the old and the new (whole art
// pixels, hanging from the corner both share), the new content uncovered by its moving edge
// and the old one fading out under it; both shown inside the box, without their own frames.
void PlayView::morph_frame(Layer& PL, const Rect& to, double alpha, int rise_y, double now) {
  const Palette& p = P();
  const double s = panel_draw_s();
  auto px = [&](double art) { return (int)std::lround(art * s); };  // art pixels to screen pixels (s may be 1.5)
  const double k = clamp01((now - morph_t0_) / kMorphDur);
  const double e = ease_out(k);
  const Rect& from = morph_from_;
  // the corner it hangs from: the edges the two sizes share (right and bottom over the bar)
  const bool right = std::abs(from.r() - to.r()) <= std::abs(from.x - to.x);
  const bool bottom = std::abs(from.b() - to.b()) <= std::abs(from.y - to.y);
  // its size in screen pixels, its frame in whole art pixels within it, as the menu draws its own
  // (so the last frame of the glide is the menu itself, to the pixel)
  const int w = std::max(px(8), (int)std::lround(from.w + (to.w - from.w) * e)), h = std::max(px(8), (int)std::lround(from.h + (to.h - from.h) * e));
  const int ax = (int)std::lround((right ? from.r() : from.x) + ((right ? to.r() : to.x) - (right ? from.r() : from.x)) * e);
  const int ay = (int)std::lround((bottom ? from.b() : from.y) + ((bottom ? to.b() : to.y) - (bottom ? from.b() : from.y)) * e);
  const int x = right ? ax - w : ax, y = bottom ? ay - h : ay;
  Canvas& M = morph_canvas_;
  M.resize(w, h);
  M.clear_transparent();
  draw_panel(M, 0, 0, w / s, h / s, s, kPanelProfile, p.bg, kPanelFill, p.edge, 1.0);
  // inside the frame (two art pixels in: the frame and its rounded corners stay the box's own),
  // under the header (drawn on its own below): the old content cross-fades into the new, each
  // lined up on the shared corner; where neither reaches, the box's own ground
  const int pad = px(2);
  const int hb = !rows_.empty() && rows_[0].k == RK::Header ? std::max(pad, rows_[0].r.b()) : pad;
  const uint32_t ground = M.px[(size_t)(h / 2) * w + w / 2];
  const int iw = w - 2 * pad, ih = h - pad - hb;
  if (iw > 0 && ih > 0) {
    std::vector<uint32_t> inner((size_t)iw * ih, ground);
    auto place = [&](const Canvas& src, double a) {
      if (a <= 0) return;
      const int bw = src.w - 2 * pad, bh = src.h - pad - hb;
      if (bw <= 0 || bh <= 0) return;
      const int ox = right ? iw - bw : 0, oy = bottom ? ih - bh : 0;  // the body's place in the box
      const unsigned k8 = (unsigned)std::lround(std::clamp(a, 0.0, 1.0) * 256);
      for (int yy = std::max(0, oy); yy < std::min(ih, oy + bh); ++yy) {
        const uint32_t* sp = &src.px[(size_t)(yy - oy + hb) * src.w + pad];
        uint32_t* dp = &inner[(size_t)yy * iw];
        for (int xx = std::max(0, ox); xx < std::min(iw, ox + bw); ++xx) {
          const uint32_t sv = sp[xx - ox];
          if (k8 >= 256) { dp[xx] = sv; continue; }
          const uint32_t dv = dp[xx];
          uint32_t out = 0;
          for (int sh = 0; sh < 32; sh += 8) {
            const unsigned dc = (dv >> sh) & 255, sc = (sv >> sh) & 255;
            out |= (uint32_t)((dc * (256 - k8) + sc * k8) >> 8) << sh;
          }
          dp[xx] = out;
        }
      }
    };
    // the old content fades out; the new, uncovered by the moving edge, takes its place (what both
    // share, the rows on the side they hang from, never dims)
    place(morph_old_, 1 - ease_out(clamp01(k / 0.5)));
    place(panel_base_, 1.0);
    for (int yy = 0; yy < ih; ++yy) std::copy_n(&inner[(size_t)yy * iw], iw, &M.px[(size_t)(yy + hb) * w + pad]);
    // (1.4.2, Biel 26/11) beside the home's column the picture's pane reaches the top, beside the
    // header: that strip comes along too (it was left out with the header's band, and the pane's
    // top edge and its hairline popped in when the glide ended)
    if (column_.w > 0 && hb > pad && !rows_.empty() && rows_[0].k == RK::Header) {
      const int split = rows_[0].r.r();
      auto strip = [&](const Canvas& src, double a) {
        if (a <= 0 || src.w <= 0) return;
        const unsigned k8 = (unsigned)std::lround(std::clamp(a, 0.0, 1.0) * 256);
        const int ox = right ? w - src.w : 0;
        for (int yy = pad; yy < std::min({hb, h - pad, src.h - pad}); ++yy)
          for (int xx = std::max(split + ox, pad); xx < std::min(w - pad, src.w - pad + ox); ++xx) {
            const uint32_t sv = src.px[(size_t)yy * src.w + (xx - ox)];
            uint32_t& dv = M.px[(size_t)yy * w + xx];
            if (k8 >= 256) { dv = sv; continue; }
            uint32_t out = 0;
            for (int sh = 0; sh < 32; sh += 8) {
              const unsigned dc = (dv >> sh) & 255, sc = (sv >> sh) & 255;
              out |= (uint32_t)((dc * (256 - k8) + sc * k8) >> 8) << sh;
            }
            dv = out;
          }
      };
      strip(morph_old_, 1 - ease_out(clamp01(k / 0.5)));
      strip(panel_base_, 1.0);
    }
  }
  // its header stays whole the whole way, drawn as the menu draws it: the back arrow and the
  // title on the box's left edge, the "i" (lit, and under the pointer) on its right (in the
  // moving content they were cut, or gone, for a moment)
  if (!rows_.empty() && rows_[0].k == RK::Header && rows_[0].r.y >= pad && rows_[0].r.b() <= h - pad) {
    const Row& r = rows_[0];
    const int dx = right ? w - pw_ : 0;  // the right-hand parts follow the box's right edge
    const bool hot = (kb_ ? pfocus_ : phover_) == 0;
    const double ha = !phov_.empty() ? ease_out(phov_[0]) : (hot ? 1.0 : 0.0);
    const bool on_btn = hot && ppart_ == 0 && !r.parts.empty();
    const int ty = r.r.y + (r.r.h - 12 * s) / 2 + s;
    action_icon(M, "back", {r.r.x + 3 * s, r.r.y, 12 * s, r.r.h}, s, mix(p.dim, p.fg, on_btn ? 0 : ha));
    text(M, fit_end(r.label, std::max(0, w - r.r.x - px(43)), s), r.r.x + 23 * s, ty, s, p.fg);
    if (r.icon && !r.parts.empty() && std::string_view(r.icon) == "cue:info") {
      Rect b = r.parts[0];
      b.x += dx;
      if (on_btn) M.cornered(b, s, p.hover);
      const bool on = in.settings_examples;
      const Rgb ink = on || on_btn ? p.fg : p.dim;
      action_icon(M, r.icon, {b.x + (b.w - 12 * (int)s) / 2, b.y + (b.h - 12 * (int)s) / 2, 12 * (int)s, 12 * (int)s}, s, ink);
      if (on) M.fill(b.cx() - (int)s, b.b() - 2 * (int)s, 2 * (int)s, (int)s, ink);
    }
  }
  restage(PL, morph_canvas_, (1ull << 62) | ++morph_gen_, alpha, x, y + rise_y);
}

// (1.5) the picture's held slider: its own panel, where its row is in the whole one (the same
// width, the same air above and under it as the whole panel has above its first row and under
// its last), in the panel's own pixels
Rect PlayView::pic_solo_frame() const {
  const int i = pic_solo_index();
  if (i < 0 || rows_.empty()) return {0, 0, pw_, ph_};
  const Rect& r = rows_[(size_t)i].r;
  const int top = rows_[0].r.y, bottom = std::max(0, ph_ - rows_.back().r.b());
  return {0, r.y - top, pw_, r.h + top + bottom};
}

int PlayView::pic_solo_index() const {
  const int id = pic_solo_ ? pic_solo_ : pic_solo_last_;
  if (panel_ != Panel::Picture || !id) return -1;
  for (int i = 0; i < (int)rows_.size(); ++i) if (rows_[i].id == id) return i;
  return -1;
}

// how far the rest of the panel has stepped aside (0 all there, 1 the held slider alone), eased
double PlayView::pic_solo_k() const {
  if (panel_ != Panel::Picture || pic_solo_index() < 0) return 0;
  const double k = clamp01(solo_.x);
  return k * k * (3 - 2 * k);
}

void PlayView::render_panel() {
  if(panel_==Panel::Queue) {queue_view_.draw(panel_base_,in.paused);panel_dirty_=false;++panel_gen_;return;}
  // (1.5) the picture's slider held: the whole panel dissolves into the slider's own (both drawn,
  // mixed by how far it has gone); once there, only the slider's is drawn
  const double k = pic_solo_k();
  const int held = k > 0.001 ? pic_solo_index() : -1;
  if (held < 0) render_panel_rows(panel_base_, -1);
  else if (k >= 0.999) render_panel_rows(panel_base_, held);
  else {
    render_panel_rows(panel_base_, -1);
    render_panel_rows(solo_canvas_, held);
    panel_base_.mix_with(solo_canvas_, k);
  }
  if (held < 0 && !solo_canvas_.px.empty()) solo_canvas_ = Canvas{};
  if(list_panel())render_sub_list();
  panel_dirty_ = false;
  ++panel_gen_;
}

// The panel's rows into `c` (the whole panel's size): all of them in their box, or `only` that one
// in a box of its own around it (pic_solo_frame)
void PlayView::render_panel_rows(Canvas& c, int only) {
  const Palette& p = P();
  double s = list_panel()?cc_scale_:panel_==Panel::Keys?keys_s_:panel_draw_s();
  if (!pic_page() || !in.settings_examples || (settings_compact_ && !settings_side_)) hints_canvas_ = Canvas{};
  c.resize(pw_, ph_);
  if (only < 0) {
    draw_panel(c, 0, 0, pw_ / s, ph_ / s, s, kPanelProfile, p.bg, kPanelFill, p.edge, 1.0);
  } else {
    c.clear_transparent();
    const Rect f = pic_solo_frame();
    draw_panel(c, f.x, f.y, (int)std::lround(f.w / s), (int)std::lround(f.h / s), s, kPanelProfile, p.bg, kPanelFill, p.edge, 1.0);
  }
  int act_row = kb_ ? pfocus_ : phover_;
  const int text_col = icon_grid() ? 23 : 6;  // with any icon, every label starts on the same column
  if (only < 0 && pic_side() && !rows_.empty()) {
    // the picture beside the rows: under the header, on the left, a hairline between them
    const int top = rows_[0].r.b() + (int)s;
    // (whole pixels at a half-step scale: the column ends where the rows' column begins)
    const int col = (int)std::lround(kSettingsSide * s);
    if (column_.w > 0) {
      // (beside the home's column: on the right, the menu's whole height, the hairline before it)
      const int t2 = (int)std::lround(6 * s);
      render_preview(c, {pw_ - col + (int)std::lround(4 * s), t2, col - (int)std::lround(6 * s), ph_ - t2 - (int)std::lround(5 * s)}, s, true);
      c.fill(pw_ - col - (int)std::lround(2 * s), t2 + (int)std::lround(2 * s), std::max(1, (int)s), ph_ - t2 - (int)std::lround(8 * s), p.edge);
    } else {
      render_preview(c, {(int)std::lround(2 * s), top, col - (int)std::lround(6 * s), ph_ - top - (int)std::lround(5 * s)}, s, true);
      c.fill(col + (int)std::lround(s), top + (int)std::lround(4 * s), std::max(1, (int)s), ph_ - top - (int)std::lround(10 * s), p.edge);
    }
  }
  for (int i = 0; i < (int)rows_.size(); ++i) {
    Row& r = rows_[i];
    if(list_panel()&&r.id==list_row())continue;
    if (only >= 0 && i != only) continue;
    bool hot = act_row == i;
    double ha = i < (int)phov_.size() ? ease_out(phov_[i]) : (hot ? 1.0 : 0.0);
    int ty = r.r.y + (r.r.h - 12 * s) / 2 + s;  // text top, cap centered
    switch (r.k) {
      case RK::CloseHeader:
        if (ha > 0) c.cornered(r.r, s, p.hover, ha);
        text(c, r.label, r.r.x + 6 * s, ty, s, p.fg);
        // (16/11: on the title's capitals, ending where the menus' arrows end; it stood 1.5 art px
        // higher and 4 further in)
        c.bitmap(bmp("x-small"), r.r.r() - (int)std::lround(5 * s) - (int)std::lround(3 * s), ty + (int)std::lround(4 * s), s, p.dim);
        break;
      case RK::Keys:
        {
          const Row::KeyHalf& kh = r.kh;
          const int cx = r.r.x, cw = r.r.w;
          if (kh.section) { text(c, kh.label, cx + 6 * s, r.r.b() - 12 * s, s, p.dim); break; }
          // the keys, right-aligned: small filled caps, the key's name in them
          int x = cx + cw - 4 * s;
          const int kh_ = 11 * s, ky = r.r.y + (r.r.h - kh_) / 2;
          for (int j = (int)kh.caps.size() - 1; j >= 0; --j) {
            const std::string& cap = kh.caps[j];
            int kw = key_cap_w(cap) * s;
            x -= kw;
            c.cornered({x, ky, kw, kh_}, s, p.press, 1.0);
            text(c, cap, x + (kw - text_w(cap, s)) / 2 / s * s, ky, s, p.fg);
            x -= 2 * s;
          }
          std::string label = fit_middle(kh.label, std::max(0, (int)(x - cx - 12 * s)), s);
          text(c, label, cx + 6 * s, ty, s, mix(p.dim, p.fg, 0.7));
        }
        break;
      case RK::Info: {
        int label_width = r.checked || r.right.empty() ? 0 : info_label_w_ * s;
        // (1.5, 8/12) the card's lines: their small sign, in the labels' grey, before the label
        if (!r.tag.empty() && label_width) {
          if (const BitmapDef* b = bmp(r.tag)) c.bitmap(b, r.r.x + 6 * s + (7 - b->w) / 2 * s, ty + (9 - b->h) / 2 * s + s, s, p.dim);
          text(c, r.label, r.r.x + (6 + kInfoSign) * s, ty, s, p.dim);
        } else if (label_width) text(c, r.label, r.r.x + 6 * s, ty, s, p.dim);
        std::string value = r.right.empty() ? r.label : r.right;
        value = fit_middle(value, std::max(0, r.r.w - (int)(12 * s) - label_width), s);
        text(c, value, r.r.x + 6 * s + label_width, ty, s, p.fg);
        break;
      }
      case RK::Badges: {
        // (1.5, 8/12) the file's words at a glance: small filled caps, as the shortcut sheet's keys
        // but 2 art px taller, so a word's tail ("fps") stays inside its cap
        int x = r.r.x + 6 * s;
        const int bh = 13 * s, by = r.r.y + (r.r.h - bh) / 2;
        for (const std::string& b : r.segs) {
          const int bw = (text_w(b, 1) + 7) * s;  // (4 art px each side: a letter carries 1 after it)
          if (x + bw > r.r.r() - 4 * s) break;  // (a narrow window: the ones that fit)
          c.cornered({x, by, bw, bh}, s, p.press, 1.0);
          text(c, b, x + 4 * s, by + s, s, p.fg);
          x += bw + 3 * s;
        }
        break;
      }
      case RK::Brand: {
        // "Cue", twice as big, on the labels' column; the version and who makes it on the right,
        // their capitals ending where the name's end
        const int bx = r.r.x + text_col * s;
        const int by = r.r.y + (r.r.h - 12 * 2 * s) / 2 + s;
        text(c, "Cue", bx, by, 2 * s, p.pixel);
        const std::string line = "v" CUE_VERSION_SHORT " · " + std::string(CUE_OFFICIAL_BUILD ? CUE_DISTRIBUTOR : tr(str::about_unofficial));
        const int lx = std::max(bx + text_w("Cue", 2 * s) + 8 * (int)s, r.r.r() - (int)std::lround(4 * s) - text_w(line, s));
        text(c, line, lx, by + (9 * 2 - 9) * s, s, p.dim);
        break;
      }
      case RK::Credit: {
        // one line: "made with ♥ by" and the name, which is a link to their profile
        const int x0 = r.r.x + text_col * s;
        if (ha > 0) c.cornered(r.r, s, p.hover, ha);
        if (r.id == R_LOGIN_SIGNUP) {  // (1.5) "criar uma conta" (Biel, 2/12: only that): a link, as the credit's name
          const int nw = text(c, r.label, x0, ty, s, mix(p.fg, p.pixel, ha));
          if (hot) c.fill(x0, ty + 10 * s, nw, s, p.dim);
          break;
        }
        if (r.id == R_ONLINE_CREDIT) {  // (1.5) "legendas do OpenSubtitles.com": the words grey, the name a link
          const std::string credit = tr(str::online_credit);
          const size_t marker = credit.find("{name}");
          int x = x0;
          x += text(c, credit.substr(0, marker), x, ty, s, p.dim);
          const int nw = text(c, r.label, x, ty, s, mix(p.fg, p.pixel, ha));
          if (hot) c.fill(x, ty + 10 * s, nw, s, p.dim);
          if (marker != std::string::npos) text(c, credit.substr(marker + 6), x + nw, ty, s, p.dim);
          break;
        }
        if (!CUE_OFFICIAL_BUILD) {  // another build: whose project it comes from
          const int lw = text(c, std::string(tr(str::about_original)) + " · ", x0, ty, s, p.dim);
          const int nw = text(c, r.label, x0 + lw, ty, s, mix(p.fg, p.pixel, ha));
          if (hot) c.fill(x0 + lw, ty + 10 * s, nw, s, p.dim);
          break;
        }
        const std::string credit = tr(str::about_credit);
        const size_t marker = credit.find("{heart}");
        const std::string left = credit.substr(0, marker), right = marker == std::string::npos ? "" : credit.substr(marker + 7);
        int x = x0;
        x += text(c, left, x, ty, s, p.dim);
        // the heart, drawn on the art grid (no font or image needed), in the state colour
        c.cells(".##.##." "#######" "#######" ".#####." "..###.." "...#...", 7, 6, x, ty + 2 * s, s, state_ink());
        x += 7 * s;
        x += text(c, right, x, ty, s, p.dim);
        x += 4 * s;
        const int nw = text(c, r.label, x, ty, s, mix(p.fg, p.pixel, ha));
        if (hot) c.fill(x, ty + 10 * s, nw, s, p.dim);
        break;
      }
      case RK::Profile: {
        if (ha > 0) c.cornered(r.r, s, p.hover, ha);
        Rgb ink = mix(r.checked ? p.fg : p.dim, p.pixel, ha);
        // a key beside the words (the shortcut sheet's link and its "?"): a small cap, as in the sheet
        const int capw = r.right.empty() ? 0 : key_cap_w(r.right) * s;
        const int tw = text_w(r.label, s), x = (pw_ - tw - (capw ? capw + 5 * s : 0)) / 2 / s * s;
        text(c, r.label, x, ty, s, ink);
        if (hot) c.fill(x, ty + 10 * s, tw, s, p.dim);
        if (capw) {
          int kx = x + tw + 5 * s, ky = r.r.y + (r.r.h - 11 * s) / 2;
          c.cornered({kx, ky, capw, 11 * s}, s, p.press, 1.0);
          text(c, r.right, kx + (capw - text_w(r.right, s)) / 2 / s * s, ky, s, ink);
        }
        break;
      }
      case RK::VSlider: {
        // the level, then a line growing upward: natural up to the notch at 100%, warm past it
        const Rect& tr_ = r.parts.empty() ? r.r : r.parts[0];
        const std::string& label = r.right;
        text(c, label, r.r.x + (r.r.w - text_w(label, s)) / 2, r.r.y + 2 * s, s, mix(p.dim, p.fg, slider_row_ == i ? 1.0 : ha));
        int lx = (r.r.x + r.r.w / 2) / s * s - s, top = tr_.y + 4 * s, bot = tr_.b() - 4 * s, len = bot - top;
        c.fill(lx, top, 2 * s, len, p.faint);
        double f = clamp01((r.value - r.minv) / (double)std::max(1.0, r.maxv - r.minv));
        int fh = (int)std::lround(len * f / s) * s, f100 = (int)std::lround(len * 100 / kVolMax / s) * s;
        Rgb acc = mix(p.fg, in.accent, std::clamp(in.accent_k, 0.0, 1.0) * 0.85);
        Rgb boost = mix(Rgb{255, 170, 90}, in.accent, 0.25 * std::clamp(in.accent_k, 0.0, 1.0));
        c.fill(lx, bot - std::min(fh, f100), 2 * s, std::min(fh, f100), acc);
        if (fh > f100) c.fill(lx, bot - fh, 2 * s, fh - f100, boost);
        c.fill(lx + 2 * s, bot - f100, s, s, fh > f100 ? boost : p.faint, fh > f100 ? 0.9 : 0.7);  // 100%: the notch
        double hh = slider_row_ == i ? 1.0 : ha;
        int handle_w = (7 + (int)std::lround(2 * hh)) * s;
        c.fill(lx + s - handle_w / 2, bot - fh - s, handle_w, 2 * s, fh > f100 ? mix(acc, boost, 0.7) : mix(p.dim, p.pixel, 0.65 + 0.35 * hh));
        break;
      }
      case RK::Tools: {
        // the bar's buttons, drawn as on the bar (lit when on); the one pointed at names itself
        int active = kb_ && pfocus_ == i ? contact_k_ : (hot ? ppart_ : -1);
        Rgb on = mix(p.fg, in.accent, std::clamp(in.accent_k, 0.0, 1.0) * 0.85);
        for (int k = 0; k < (int)r.parts.size() && k < (int)tool_ids_.size(); ++k) {
          const Rect& cell = r.parts[k];
          const int id = tool_ids_[k];
          double h = k == active ? std::max(ha, kb_ ? 1.0 : 0.0) : 0.0;
          if (h > 0) c.cornered(cell, s, p.hover, h);
          const bool list = in.queue_active && in.queue.size() > 1;
          const bool lit = (id == B_CC && in.sid != 0 && in.sub_visible) || (id == B_LOOP && (in.loop || (in.loop_all && list))) ||
                           (id == B_QUEUE && !in.queue.empty()) || (id == B_SHUFFLE && in.shuffle) ||
                           (id == B_SPEED && std::fabs(in.speed - 1.0) > 0.01);
          Rgb ink = mix(lit ? on : p.dim, p.pixel, h);
          if (id == B_SPEED) {
            std::string num = speed_plain(in.speed);
            int nw = text_w(num, s);
            int lx = cell.x + (cell.w - nw - 4 * s) / 2 / s * s, ly = cell.y + (cell.h - 12 * s) / 2 / s * s;
            text(c, num, lx, ly, s, ink);
            c.cells("#.#.#.#.#", 3, 3, lx + nw + s, ly + 4 * s, s, ink);
          } else {
            const char* name = id == B_QUEUE ? "queue" : id == B_LOOP ? "loop" : id == B_CC ? "cc" : id == B_MINI ? "mini" : id == B_SHUFFLE ? "shuffle" : id == B_FS ? (in.fullscreen ? "fs-exit" : "fs-enter") : "k-audio";
            if (const BitmapDef* b = bmp(name)) c.bitmap(b, cell.x + (cell.w - b->w * s) / 2 / s * s, cell.y + (cell.h - b->h * s) / 2 / s * s, s, ink);
            if (id == B_LOOP && in.loop)
              if (const BitmapDef* one = bmp("loop-one"))
                c.bitmap(one, cell.cx() / s * s + 5*s, cell.y + (cell.h - 7*s) / 2 / s * s - 2*s, s, ink);
            if ((id == B_SHUFFLE || id == B_LOOP) && lit)
              c.fill(cell.cx()-s, cell.b()-2*s, 2*s, s, p.fg); // visible even on hover/dark artwork
          }
        }
        if (active >= 0 && active < (int)r.segs.size()) {
          const std::string& label = r.segs[active];
          int lx = r.r.r() - 6 * s - text_w(label, s);
          if (r.parts.empty() || lx >= r.parts.back().r() + 4 * s)
            text(c, label, lx, ty, s, p.dim, kb_ ? 1.0 : ha);
        }
        break;
      }
      case RK::Contacts: {
        // a row like Settings': an envelope, "contact", and the three ways on the right (grey words;
        // the one under the pointer or the keyboard brightens, underlined by a pixel)
        static const char* mail = "#########" "##.....##" "#.#...#.#" "#..#.#..#" "#...#...#" "#.......#" "#########";
        c.cells(mail, 9, 7, r.r.x + 4 * s, r.r.y + (r.r.h - 7 * s) / 2 / s * s, s, p.dim);
        text(c, r.label, r.r.x + text_col * s, ty, s, p.fg);
        int active = kb_ && pfocus_ == i ? contact_k_ : (hot ? ppart_ : -1);
        for (int k = 0; k < (int)r.parts.size() && k < (int)r.segs.size(); ++k) {
          const Rect& cell = r.parts[k];
          const bool on = k == active;
          if (on) c.cornered(cell, s, p.hover, std::max(ha, kb_ ? 1.0 : 0.0));
          const int tx = cell.x + 4 * s;
          const int tw = text(c, r.segs[k], tx, ty, s, on ? p.fg : p.dim);
          if (on) c.fill(tx, ty + 10 * s, tw, s, p.dim);
        }
        break;
      }
      case RK::Separator:
        // (Settings: the same hairline, in the middle of the wider space between its groups)
        // (16/11: at the half of its height, whole art px; it stood half an art px high, 9.5 of air
        // above the capitals and 10.5 below)
        c.fill(r.r.x + 4 * s, r.r.y + (int)std::lround((int)std::lround(r.r.h / s) / 2 * s), r.r.w - 8 * s, s, p.edge);
        break;
      case RK::Preview:
        render_preview(c, r.r, s);
        break;
      case RK::Sample: {
        // a strip of a still pixel picture (a sky and a ridge, Cue's own), the subtitle on it as it
        // is: the platform's drawing with the real typeface when it has one for this exact style,
        // otherwise the pixel font with the same opacity, box and outline
        const Rect b = sample_inner(r.r, s);
        const int cell = std::max(1, (int)std::lround(s));
        // (dim, like a film's dark scene: the words on it are what is looked at)
        const Rgb sky0{12, 30, 46}, sky1{30, 82, 88}, hill{6, 18, 26};
        for (int y = 0; y < b.h; y += cell) {
          const double v = (double)y / std::max(1, b.h);
          c.fill(b.x, b.y + y, b.w, std::min(cell, b.h - y), mix(sky0, sky1, std::floor(v * 6) / 6));
        }
        for (int x = 0; x < b.w; x += cell) {
          const double u = (double)x / std::max(1, b.w);
          const int hh = (int)(b.h * (0.30 + 0.10 * std::sin(u * 6.0 + 1.0))) / cell * cell;
          c.fill(b.x + x, b.b() - hh, std::min(cell, b.w - x), hh, hill);
        }
        c.fill(b.x + s, b.y - s, b.w - 2 * s, s, p.edge);
        c.fill(b.x + s, b.b(), b.w - 2 * s, s, p.edge);
        c.fill(b.x - s, b.y + s, s, b.h - 2 * s, p.edge);
        c.fill(b.r(), b.y + s, s, b.h - 2 * s, p.edge);
        const SampleRequest q = sample_request();
        if (in.sub_sample && in.sub_sample_for == q.key && !q.key.empty()) {
          c.blit(*in.sub_sample, b.x + (b.w - in.sub_sample->w) / 2, b.y + (b.h - in.sub_sample->h) / 2);
          break;
        }
        const double ts = std::max(1.0, std::round(q.px / 12.0 * 2) / 2);
        const std::string words = fit_end(r.label, b.w - (int)std::lround(8 * s), ts);
        const int tw = text_w(words, ts), th = (int)std::lround(12 * ts);
        const int tx = b.x + (b.w - tw) / 2, ty2 = b.y + (b.h - th) / 2;
        const double ta = in.style.text_op / 100.0;
        if (in.style.bg_op > 0) c.fill(tx - 3 * cell, ty2, tw + 6 * cell, th, {0, 0, 0}, in.style.bg_op / 100.0);
        else if (in.style.outline > 0)
          for (int oy = -1; oy <= 1; ++oy) for (int ox = -1; ox <= 1; ++ox) if (ox || oy) text(c, words, tx + ox * cell, ty2 + oy * cell, ts, {0, 0, 0}, ta);
        text(c, words, tx, ty2, ts, {255, 255, 255}, ta);
        break;
      }
      case RK::Hint:
        if (panel_ == Panel::More || panel_ == Panel::Settings || settings_page() || ((panel_ == Panel::Style || panel_ == Panel::Picture || panel_ == Panel::EvenVol) && r.checked) ||
            (panel_ == Panel::SubMini && !(i > 0 && rows_[i - 1].k == RK::Separator))) {
          // a section name: its icon and its words like any entry's, just not clickable
          int hy = r.r.b() - 14 * s;
          if (r.icon) action_icon(c, r.icon, {r.r.x + 3 * s, hy, 12 * s, 12 * s}, s, p.dim);
          text(c, r.label, r.r.x + text_col * s, hy + s, s, p.dim);
        } else {
          // (the mini player's footnote: its lowercase sits in the middle between the rule and the edge)
          const int fy = panel_ == Panel::SubMini ? r.r.y : ty;
          if (panel_ == Panel::Online && online_working() && r.id == R_ONLINE_LOOKING)
            shimmer_text(c, r.label, r.r.x + text_col * s, fy, s, online_since_, mix(p.faint, p.dim, 0.55));  // (1.5) "procurando"
          else if ((r.id == R_LOGIN_MSG || r.id == R_EVEN_NOTE) && !r.segs.empty()) {
            // ("volume equilibrado"'s: a new choice's words come in, 0.22 s)
            // (its lines in the middle of the row, as one line is in its own)
            const double in_k = r.id == R_EVEN_NOTE && note_t0_ >= 0 && !reduce_motion() ? clamp01((last_now_ - note_t0_) / 0.22) : 1.0;
            const int top = r.id == R_EVEN_NOTE ? fy - (int)(r.segs.size() - 1) * 6 * (int)s : fy;
            for (size_t k = 0; k < r.segs.size(); ++k)
              text(c, r.segs[k], r.r.x + text_col * s, top + (int)k * 12 * (int)s, s, mix(p.faint, p.dim, 0.55), in_k * (2 - in_k));
          }
          else if (r.id == R_LOGIN_CAPS) {
            // (1.5, 5/12) Caps Lock: its key's mark where the fields have theirs, the words in white
            // (grey with the fields while they are sent)
            const Rgb ink = in.account_state == PlayInput::AccountState::Working ? p.dim : p.fg;
            action_icon(c, "caps", {r.r.x + 3 * s, r.r.y, 12 * s, r.r.h}, s, ink);
            text(c, r.label, r.r.x + text_col * s, fy, s, ink);
          }
          else text(c, r.label, r.r.x + text_col * s, fy, s, mix(p.faint, p.dim, 0.55));
        }
        if (!r.right.empty()) text(c, r.right, r.r.r() - (int)std::lround(5 * s) - text_w(r.right, s), ty, s, p.fg);  // (over the plus's glyph)
        break;
      case RK::Header: {
        bool on_btn = hot && ppart_ == 0 && !r.parts.empty();
        if (ha > 0 && !on_btn) c.cornered(r.r, s, p.hover, ha);
        action_icon(c, "back", {r.r.x + 3 * s, r.r.y, 12 * s, r.r.h}, s, mix(p.dim, p.fg, on_btn ? 0 : ha));
        if (panel_ == Panel::Picture && cmp_k_.x > 0.001) {
          // (1.5) the header's button held: "imagem" rises away and "original" rises in, whole art
          // px at a time, while the film turns back to the file's own
          const double k = clamp01(cmp_k_.x), e = k * k * (3 - 2 * k);
          const int lift = (int)std::lround(e * 3) * (int)s, rise = (int)std::lround((1 - e) * 3) * (int)s;
          text(c, r.label, r.r.x + 23 * s, ty - lift, s, p.fg, 1 - e);
          text(c, tr(str::picture_original), r.r.x + 23 * s, ty + rise, s, p.fg, e);
        } else {
          text(c, r.label, r.r.x + 23 * s, ty, s, p.fg);
        }
        if (r.icon && !r.parts.empty() && std::string_view(r.icon) == "cue:info") {
          // Settings: the examples on or off; lit and underlined by a pixel while they show
          const Rect& b = r.parts[0];
          if (on_btn) c.cornered(b, s, p.hover);
          const bool on = in.settings_examples;
          const Rgb ink = on || on_btn ? p.fg : p.dim;
          action_icon(c, r.icon, {b.x + (b.w - 12 * (int)s) / 2, b.y + (b.h - 12 * (int)s) / 2, 12 * (int)s, 12 * (int)s}, s, ink);
          if (on) c.fill(b.cx() - (int)s, b.b() - 2 * (int)s, 2 * (int)s, (int)s, ink);
        } else if (r.icon && !r.parts.empty() && std::string_view(r.icon) == "compare") {
          // (1.5) the picture: held, the film as the file is; lit and underlined by a pixel while
          // held, as the Settings' "i" while its examples show
          const Rect& b = r.parts[0];
          const double k = clamp01(cmp_k_.x);
          const double lit = std::max(on_btn ? 1.0 : 0.0, k);
          if (lit > 0) c.cornered(b, s, p.hover, lit);
          const Rgb ink = mix(p.dim, p.fg, lit);
          action_icon(c, r.icon, {b.x, b.y, b.w, b.h}, s, ink);
          if (k > 0.001) c.fill(b.cx() - (int)s, b.b() - 2 * (int)s, 2 * (int)s, (int)s, ink, k);
        } else if (r.icon && !r.parts.empty()) {
          const Rect& b = r.parts[0];
          if (on_btn && r.enabled) c.cornered(b, s, p.hover);
          bool undo = std::string_view(r.icon) == "reset-undo";
          const BitmapDef* bm = bmp("reset");
          c.bitmap(bm, b.x + (b.w - bm->w * s) / 2, b.y + (b.h - bm->h * s) / 2 / s * s, s,
                   !r.enabled ? p.faint : on_btn ? p.fg : p.dim, 1.0, undo);
        }
        break;
      }
      case RK::Toggle: {
        if (!r.enabled) ha = 0;
        const bool on_word = hot && ppart_ == 0 && !r.tag.empty() && !r.parts.empty();  // (1.5, 7/12: its word and arrow)
        if (ha > 0 && !on_word) c.cornered(r.r, s, p.hover, ha);
        double k = std::clamp(tsw_[std::clamp((int)r.id, 0, (int)tsw_.size() - 1)].x, -0.15, 1.15);   // overshoots a hair, like a real switch
        double kc = r.enabled ? clamp01(k) : 0.0;
        if (r.icon) action_icon(c, r.icon, {r.r.x + 3 * s, r.r.y, 12 * s, r.r.h}, s, mix(mix(p.dim, p.fg, kc), p.fg, ha));
        if (r.id == R_ONLINE_AUTO && online_working()) {
          shimmer_text(c, r.label, r.r.x + text_col * s, ty, s, online_since_, p.dim);  // (1.5) looking online, as the sync listens
        } else if (r.id == R_SUB_SYNC_AUTO && in.sub_sync_phase == 1 && !reduce_motion()) {
          // listening: a light runs through the words, again and again, as a thing at work
          const double u = std::fmod(std::max(0.0, last_now_ - in.sub_sync_since), kShimmer) / kShimmer * 1.8 - 0.4;
          const int lx = r.r.x + text_col * s, lw = std::max(1, text_w(r.label, s));
          size_t i = 0;
          while (i < r.label.size()) {
            const size_t from = i;
            next_cp(r.label, i);
            const std::string ch = r.label.substr(from, i - from);
            const int cx = lx + text_w(r.label.substr(0, from), s);
            const double d = ((cx + text_w(ch, s) / 2.0 - lx) / lw - u) / 0.22;
            text(c, ch, cx, ty, s, mix(p.dim, mix(p.fg, state_ink(), 0.6), 0.35 + 0.65 * std::exp(-d * d)));
          }
        } else {
          text(c, r.label, r.r.x + text_col * s, ty, s, r.enabled ? p.fg : p.faint);  // a label: white (unavailable: dark grey)
        }
        // the welcome's switch, one art px a cell: the film's colour on, a black stone for a knob
        int sx = r.r.r() - (int)std::lround(5 * s) - (int)std::lround(kSwitchW * s), sy = (r.r.y + (r.r.h - kSwitchH * s) / 2) / s * s;
        int words_end = sx;  // (where the grey words end: before the switch, or before the word's button)
        if (!r.tag.empty() && !r.parts.empty()) {
          // (1.5, 7/12) where it acts, in a word, and the arrow into its page: grey as a value is,
          // white with its own light under the pointer (as the header's buttons)
          const Rect& b = r.parts[0];
          if (on_word) c.cornered(b, s, p.hover);
          const Rgb ink = on_word ? p.fg : r.checked ? p.dim : mix(p.faint, p.dim, 0.5);
          if (word_room(r)) text(c, r.tag, b.x + 4 * (int)s, ty, s, ink);  // (a narrow window: the arrow alone)
          c.bitmap(bmp("chev-right5"), b.r() - 3 * (int)s - 3 * (int)s, r.r.y + (r.r.h - 5 * s) / 2 / s * s, s, ink);
          words_end = b.x + 2 * (int)s;
        }
        if (!r.reason.empty()) text(c, r.reason, words_end - 6 * s - text_w(r.reason, s), ty, s, p.faint);  // (unavailable, or: where it acts)
        // (at work: the switch breathes in the film's colour, with the light in its words; Biel,
        // 24/11: "o status de trabalhando, com a cor do filme como nas outras coisas")
        Rgb on_ink = state_ink();
        if (r.id == R_SUB_SYNC_AUTO && in.sub_sync_phase == 1 && !reduce_motion()) {
          const double breath = 0.5 + 0.5 * std::cos(6.283185307179586 * (last_now_ - in.sub_sync_since) / kShimmer);
          on_ink = mix(mix(p.dim, state_ink(), 0.55), state_ink(), breath);
        }
        if (r.id == R_ONLINE_AUTO && online_working() && r.checked) {
          const double breath = 0.5 + 0.5 * std::cos(6.283185307179586 * (last_now_ - online_since_) / kShimmer);
          on_ink = mix(mix(p.dim, state_ink(), 0.55), state_ink(), breath);
        }
        draw_switch(c, sx, sy, s, k, on_ink, ha, r.enabled);
        (void)kc;
        break;
      }
      case RK::Field: {
        // (1.5) a line to type in: a box from the text column to the right edge, lighter and with a line
        // of light under it while it has the keyboard; the field's name inside, grey, while it is
        // empty; what is typed in white, a password as dots (as many as fit, the last ones); the caret
        // (Biel, 2/12: the boxes stood too close, unlike the other menus' rows: each box is the row's
        // height less 6 px, 4 above and 2 below, so two fields have the menus' own air between them
        // and the words, on the same line as every other row's, sit in the middle of their box)
        const int bx = r.r.x + (text_col - 4) * (int)s;
        const Rect box{bx, r.r.y + 4 * (int)s, r.r.r() - (int)std::lround(5 * s) - bx, r.r.h - 6 * (int)s};
        c.cornered(box, s, r.checked ? mix(p.hover, p.fg, 0.10) : p.hover, 1.0);
        if (r.checked) c.fill(box.x + (int)s, box.b() - (int)s, box.w - 2 * (int)s, (int)s, p.dim);
        if (r.icon) action_icon(c, r.icon, {r.r.x + 3 * (int)s, box.y, 12 * (int)s, box.h}, s, r.checked ? p.fg : mix(p.dim, p.fg, ha));
        const int tx = box.x + 4 * (int)s;
        const bool secret = r.id == R_LOGIN_PASS;
        const bool empty = secret ? r.track <= 0 : r.label.empty();
        const Rgb ink = r.enabled ? p.fg : p.dim;  // (locked while signing in: what was sent, greyed)
        int end = tx;
        // (Ctrl+A, 5/12) the whole field selected: a block of the accent behind what it holds, no caret
        const bool all = r.checked && login_all_ && !empty;
        // (6/12) the password's marks at the field's right end: Caps Lock (white, when on), the eye
        const int marks = secret ? pass_marks_w() * (int)s : 0;
        const int room = box.w - 10 * (int)s - marks;
        const bool plain = secret && login_show_;
        const std::string& plain_text = login_pass_;
        // (1.5, 8/12) a view of the field's end, never a copy: the password shown by the eye was copied
        // at every frame drawn, each copy left in freed memory
        auto tail = [&](const std::string& t) -> std::string_view {
          std::string_view shown = t;
          while (text_w(shown, s) > room && !shown.empty()) {
            size_t cut = 1;
            while (cut < shown.size() && ((unsigned char)shown[cut] & 0xC0) == 0x80) ++cut;
            shown.remove_prefix(cut);
          }
          return shown;
        };
        if (secret) {
          int mx = box.r() - 3 * (int)s;
          if (const BitmapDef* eb = bmp(login_show_ ? "eye" : "eye-shut")) {
            mx -= eb->w * (int)s;
            const bool eh = hot && ppart_ == 0;
            c.bitmap(eb, mx, box.y + (box.h - eb->h * (int)s) / 2 / div_px(s) * (int)s, s, eh || login_show_ ? p.fg : p.dim);
          }
          if (in.caps_lock)
            if (const BitmapDef* cb = bmp("caps")) {
              mx -= (cb->w + 4) * (int)s;
              c.bitmap(cb, mx, box.y + (box.h - cb->h * (int)s) / 2 / div_px(s) * (int)s, s, r.enabled ? p.fg : p.dim);
            }
        }
        if (all) {
          int w = 0;
          if (plain) w = text_w(tail(plain_text), s);
          else if (secret) w = (int)std::min<int64_t>(r.track, std::max(1, room / (6 * (int)s))) * 6 * (int)s - 2 * (int)s;
          else {
            std::string shown = r.label;
            while (text_w(shown, s) > room && !shown.empty()) {
              size_t cut = 1;
              while (cut < shown.size() && ((unsigned char)shown[cut] & 0xC0) == 0x80) ++cut;
              shown.erase(0, cut);
            }
            w = text_w(shown, s);
          }
          c.fill(tx - (int)s, box.y + 2 * (int)s, w + 2 * (int)s, box.h - 4 * (int)s, mix(p.hover, p.dim, 0.6));  // (a grey block: the white dots stay readable on it)
        }
        if (empty) text(c, r.right, tx + (r.checked ? 3 * (int)s : 0), ty, s, p.dim);
        else if (plain) end = tx + text(c, tail(plain_text), tx, ty, s, ink);  // (shown: as typed, its end)
        else if (secret) {
          const int fit = std::max(1, room / (6 * (int)s));
          const int dots = (int)std::min<int64_t>(r.track, fit);
          for (int k = 0; k < dots; ++k) c.cells(".##." "####" "####" ".##.", 4, 4, tx + k * 6 * (int)s, ty + 4 * (int)s, s, ink);
          end = tx + dots * 6 * (int)s - 2 * (int)s;
        } else {
          // (a name longer than the box: its end, where the caret is)
          end = tx + text(c, tail(r.label), tx, ty, s, ink);
        }
        if (r.checked && !all) c.fill(end + (empty ? 0 : (int)s), box.y + 2 * (int)s, (int)s, box.h - 4 * (int)s, p.fg);
        break;
      }
      case RK::Picker: {
        const bool live = r.enabled;
        if (r.parts.size() == 2) c.cornered({r.parts[0].x, r.parts[0].y, r.parts[1].r() - r.parts[0].x, r.parts[0].h}, s, p.hover, 0.4);
        for (int k = 0; k < 2 && k < (int)r.parts.size(); ++k) {
          const bool ph = hot && live && ppart_ == k;
          if (ph) c.cornered(r.parts[k], s, p.hover);
          const BitmapDef* b = bmp("chev-right5");
          if (!b) break;
          // (the same distance from each end of the track: one margin, mirrored)
          const int bw = (int)std::lround(b->w * s), m = (int)std::lround((r.parts[0].w - bw) / 2.0);
          c.bitmap(b, k == 0 ? r.parts[0].x + m : r.parts[1].r() - m - bw, r.r.y + (r.r.h - 5 * s) / 2 / s * s, s,
                          !live ? p.faint : ph ? p.fg : p.dim, 1.0, k == 0);
        }
        if (r.parts.size() == 2) {
          const int room = r.parts[1].x - r.parts[0].r() - 8 * s;
          const std::string name = fit_end(r.label, room, s);
          const int tw = text_w(name, s);
          text(c, name, r.parts[0].r() + (r.parts[1].x - r.parts[0].r() - tw) / 2, ty, s, in.sid != 0 && in.sub_visible ? p.fg : p.faint);
        }
        break;
      }
      case RK::Option: case RK::Action: case RK::Submenu: {
        if (ha > 0) c.cornered(r.r, s, p.hover, ha);
        Rgb on_col = r.enabled ? p.fg : p.dim;
        if (r.checked && !r.icon) action_icon(c, "check", {r.r.x + 3 * s, r.r.y, 12 * s, r.r.h}, s, r.enabled ? p.fg : p.faint);
        if (r.icon && std::string_view(r.icon) == "reset-undo") {
          const BitmapDef* bm = bmp("reset");
          c.bitmap(bm, r.r.x + 3 * s + (12 * s - bm->w * s) / 2, r.r.y + (r.r.h - bm->h * s) / 2 / s * s, s, mix(p.dim, p.fg, ha), 1.0, true);
        } else if (r.icon) action_icon(c, r.icon, {r.r.x + 3 * s, r.r.y, 12 * s, r.r.h}, s, r.checked ? p.fg : mix(p.dim, p.fg, ha));
        (void)on_col;
        if (r.id == R_ONLINE && online_working()) shimmer_text(c, r.label, r.r.x + 23 * s, ty, s, online_since_, p.dim);  // (1.5) looking online
        else if (r.id == R_LOGIN_GO && login_working()) shimmer_text(c, r.label, r.r.x + 23 * s, ty, s, login_since_, p.dim);  // (1.5, 5/12) "entrando…"
        else text(c, r.label, r.r.x + 23 * s, ty, s, r.enabled ? p.fg : p.faint);  // labels white, unavailable dark grey
        // the right-hand column, on whole pixels: the arrow, a shortcut and the switches end on the
        // same pixel at every scale (at 1.5, 2.5... the arrow ended one pixel further out)
        const int col_end = r.r.r() - (int)std::lround(5 * s), chev_x = col_end - (int)std::lround(3 * s);
        if (r.id == R_ACCOUNT_OUT)  // (6/12) "sair": a door, grey, white under the pointer
          if (const BitmapDef* bm = bmp("exit"))
            c.bitmap(bm, col_end + (int)std::lround(s) - bm->w * (int)s, r.r.y + (r.r.h - bm->h * (int)s) / 2 / div_px(s) * (int)s, s, mix(p.dim, p.fg, ha));
        if (!r.right.empty())  // values grey
          text(c, r.right, (r.k == RK::Submenu ? chev_x - (int)std::lround(4 * s) : col_end + (int)std::lround(s)) - text_w(r.right, s), ty, s, r.enabled ? p.dim : p.faint);
        if (r.k == RK::Submenu) c.bitmap(bmp("chev-right5"), chev_x, r.r.y + (r.r.h - 5 * s) / 2 / s * s, s, mix(p.dim, p.fg, ha));
        break;
      }
      case RK::Stepper: {
        // the delay's row coming in under the sync's switch (0.3 s). (24/11, Biel: it looked broken,
        // its words over the switch's line while the row was still short) It opens like a drawer:
        // its words stay where they will be, seen as far as the row has opened (clipped to it),
        // fading in with it
        const double ae = r.id == R_DELAY ? delay_grow() : 1.0;
        const bool opening = r.id == R_DELAY && ae < 0.999;
        const bool had_clip = c.clipped;
        const Rect old_clip = c.clip;
        if (opening) {
          Rect k = r.r;
          if (had_clip) {
            const int x0 = std::max(k.x, old_clip.x), y0 = std::max(k.y, old_clip.y);
            const int x1 = std::min(k.x + k.w, old_clip.x + old_clip.w), y1 = std::min(k.y + k.h, old_clip.y + old_clip.h);
            k = {x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
          }
          c.set_clip(k);
        }
        const int full_h = (int)std::lround(18 * s);
        const int ty0 = ty;
        if (r.id == R_DELAY) ty = r.r.y + (full_h - 12 * (int)s) / 2 + (int)s;
        auto fade = [&](Rgb col) { return mix(p.bg, col, ae); };
        if (r.icon) action_icon(c, r.icon, {r.r.x + 3 * s, r.r.y, 12 * s, r.r.h}, s, p.dim);
        text(c, r.label, r.r.x + (r.icon || r.id == R_DELAY ? 23 : 6) * s, ty, s, fade(p.fg));
        for (int k = 0; k < 2; ++k) {
          bool ph = hot && ppart_ == k;
          // held: its cell a little brighter the faster it goes
          const bool held = r.id == R_DELAY && hold_dir_ == (k == 0 ? -1 : 1);
          if (ph || held) c.cornered(r.parts[k], s, held ? mix(p.hover, p.fg, std::min(0.18, 0.04 * hold_steps_ / 4.0)) : p.hover);
          const BitmapDef* b = bmp(k == 0 ? "minus" : "plus");
          const int bh = r.id == R_DELAY ? full_h : r.parts[k].h;
          c.bitmap(b, r.parts[k].x + (int)std::lround(2 * s), r.parts[k].y + (bh - 5 * s) / 2 / s * s + (r.id == R_DELAY ? 0 : ty - ty0), s, fade(ph ? p.fg : p.dim));
        }
        if (r.id == R_DELAY && r.parts.size() > 2) {
          // back to zero: a small arrow before the minus, there only once the delay moved (fading in)
          const Rect& z = r.parts[2];
          const bool zh = hot && ppart_ == 2;
          const double za = reduce_motion() ? 1.0 : std::clamp((last_now_ - reset_t0_) / 0.2, 0.0, 1.0);
          if (zh) c.cornered(z, s, p.hover, za);
          if (const BitmapDef* bm = bmp("back-zero"))
            c.bitmap(bm, z.x + (z.w - bm->w * (int)s) / 2, z.y + (full_h - bm->h * (int)s) / 2 / div_px(s) * (int)s, s,
                     fade(mix(p.bg, zh ? p.fg : p.dim, za)), 1.0, false);
        }
        int vw = text_w(r.right, s);
        int vx = r.parts[0].r() + (r.parts[1].x - r.parts[0].r() - vw) / 2;
        // each step: the number comes from a pixel the other side and settles (a held button: a quick
        // little ticking, no more)
        int tick = 0;
        if (r.id == R_DELAY && tick_t0_ >= 0 && !reduce_motion()) {
          const double u = (last_now_ - tick_t0_) / kTickLen;
          if (u < 1) tick = -tick_dir_ * (int)std::lround(1 - u);
        }
        text(c, r.right, vx + tick * (int)s, ty, s, fade(std::abs(in.sub_delay) > 0.04 ? p.fg : p.dim));  // moved from zero: white (a number, not a state)
        if (!r.tag.empty()) {  // the sync's small word, just before the minus: a click switches it
          const bool th = hot && ppart_ == 2 && r.parts.size() > 2;
          if (th) c.cornered(r.parts[2], s, p.hover);
          const Rgb under = th ? p.hover : p.bg;
          const int right = r.parts[0].x - (int)std::lround(3 * s);  // (both words end here)
          const bool listening = r.id == R_DELAY && in.sub_sync_phase == 1 && !reduce_motion() && !th;
          const Rgb ink = th ? p.fg : r.tag_on ? state_ink() : p.dim;
          // (1.4.2) "manual" <-> "auto": the old word's letters sink and fade one after another as the
          // new one's rise into place, its colour coming with them; a word changed while the menu was
          // away is simply there (Biel, 24/11: a morph, subtle and organic)
          if (r.id == R_DELAY) {
            if (r.tag != tag_shown_) {
              if (!tag_shown_.empty() && !reduce_motion()) { tag_from_ = tag_shown_; tag_from_ink_ = tag_shown_ink_; tag_t0_ = last_now_; }
              tag_shown_ = r.tag;
            }
            tag_shown_ink_ = ink;
          }
          const double mt = r.id == R_DELAY && tag_t0_ >= 0 ? last_now_ - tag_t0_ : 1e9;
          // one letter's share of a move that starts at `from` and lasts `len` (each letter a little
          // after the one before it), eased out: quick, then settling
          auto letter = [&](size_t k, double from, double len) {
            const double u = std::clamp((mt - from - k * kTagStagger) / len, 0.0, 1.0);
            return 1 - (1 - u) * (1 - u) * (1 - u);
          };
          // a word letter by letter: `ink_at` its colour at a letter's middle, `at` how present (0..1)
          // and `rise` how far it still is from its place (art px, + below, - above)
          auto word = [&](const std::string& w, const std::function<Rgb(int)>& ink_at, const std::function<double(size_t)>& at,
                          const std::function<double(size_t)>& rise) {
            const int wx = right - text_w(w, s);
            size_t i = 0, k = 0;
            while (i < w.size()) {
              const size_t from = i;
              next_cp(w, i);
              const std::string ch = w.substr(from, i - from);
              const int cx = wx + text_w(w.substr(0, from), s);
              const double a = at(k), dy = rise(k);
              ++k;
              if (a <= 0.01) continue;
              text(c, ch, cx, ty + (int)std::lround(dy) * (int)s, s, mix(under, ink_at(cx + text_w(ch, s) / 2 - wx), a));
            }
          };
          const int tw = std::max(1, text_w(r.tag, s));
          std::function<Rgb(int)> new_ink = [&](int) { return ink; };
          if (listening) {
            // listening: a light runs through the word's letters, again and again, as a thing at
            // work (the word a little quieter, its letters lit as the light passes)
            const double u = std::fmod(std::max(0.0, last_now_ - in.sub_sync_since), kShimmer) / kShimmer * 1.8 - 0.4;
            new_ink = [&, u](int mid) { const double d = (mid / (double)tw - u) / 0.28; return mix(p.dim, state_ink(), 0.25 + 0.75 * std::exp(-d * d)); };
          }
          if (mt < 1.5 && !tag_from_.empty()) {
            // the old word lifts away and fades, then the new one rises into its place: one after the
            // other, so their letters never stand on each other
            const Rgb old_ink = tag_from_ink_;
            word(tag_from_, [&](int) { return old_ink; }, [&](size_t k) { return 1 - letter(k, 0, kTagOut); },
                 [&](size_t k) { return -3 * letter(k, 0, kTagOut); });
            word(r.tag, new_ink, [&](size_t k) { return letter(k, kTagOut + 2 * kTagStagger, kTagIn); },
                 [&](size_t k) { return 3 * (1 - letter(k, kTagOut + 2 * kTagStagger, kTagIn)); });
          } else {
            word(r.tag, new_ink, [](size_t) { return 1.0; }, [](size_t) { return 0.0; });
          }
        }
        if (opening) { if (had_clip) c.set_clip(old_clip); else c.reset_clip(); }
        break;
      }
      case RK::Slider: {
        text(c, r.label, r.r.x + text_col * s, ty, s, r.enabled ? p.fg : p.faint);
        Rect bar = r.parts[0];
        // the values' column: from the track's end to the row's, each value in its middle (on the grid)
        auto value_x = [&](const std::string& v) {
          const int x1 = r.r.r() - 4 * s, x0 = bar.r();
          return x0 + std::max(0, (x1 - x0 - text_w(v, s)) / 2) / div_px(s) * (int)s;
        };
        int bx = bar.x + 6 * s, bw = bar.w - 12 * s, by = (r.r.cy() / s - 1) * s;
        double f = clamp01((r.value - r.minv) / (r.maxv - r.minv));
        int fw = (int)std::lround(bw * f / s) * s;
        bool live = (hot || slider_row_ == i) && r.enabled;
        if (!r.enabled && !r.reason.empty()) {
          // unavailable: why, in dark grey, where the track would be
          // (it may run on over the values' column up to its "-": in English, French, German and
          // Russian the track alone cut it short, "not with a backgro...", with room beside it)
          const int vx = value_x(r.right);
          text(c, fit_end(r.reason, std::max(bw + 12 * s, vx - 6 * (int)s - (bx - 6 * s)), s), bx - 6 * s, ty, s, p.faint);
          text(c, r.right, vx, ty, s, p.faint);
          break;
        }
        c.fill(bx, by, bw, 2 * s, r.enabled ? p.faint : p.edge);  // track, 2 px of art
        if (r.mark > -1e8 && r.maxv > r.minv && r.enabled) {  // the usual value: a notch under the track
          const int mx = bx + (int)std::lround(bw * clamp01((r.mark - r.minv) / (r.maxv - r.minv)) / s) * (int)s;
          c.fill(mx, by + 3 * s, s, s, mix(p.faint, p.dim, 0.6));
        }
        if (r.enabled) {
          c.fill(bx, by, fw, 2 * s, live ? p.fg : p.dim);  // a bar is white or grey, never the film's colour
          int hw = 3, hh = live ? 11 : 9;                          // handle, 3 × 9 (11 while active)
          int hx = std::clamp(bx + fw - s, bx - s, bx + bw - 2 * s);
          c.fill(hx - s, by + s - (hh / 2) * s, hw * s, hh * s, live ? p.pixel : p.fg);
        }
        // the value: grey at Cue's own, white once moved from it (a number, not a state: never the
        // film's colour); every value centred in one column, so "30" stands over "padrão"
        const bool moved = r.mark > -1e8 && std::fabs(r.value - r.mark) > 0.001;
        text(c, r.right, value_x(r.right), ty, s, !r.enabled ? p.faint : moved ? p.fg : p.dim);
        break;
      }
      case RK::Fonts: {
        // the three typefaces, each in itself; the chosen one white, underlined by a row of pixels
        // (no box), the others grey; the one under the pointer brightens
        for (int k = 0; k < 3; ++k) {
          const Rect& cell = r.parts[k];
          bool sel = r.seg == k, ph = hot && ppart_ == k;
          Rgb col = sel ? p.fg : (ph ? mix(p.dim, p.fg, 0.6) : p.dim);
          int cy = cell.y + (cell.h - 12 * s) / 2;
          int tw = 0;
          if (k == 0) {
            tw = text_w(kSubFontLabel[0], s);
            text(c, kSubFontLabel[0], cell.x + (cell.w - tw) / 2, cy, s, col);
          } else if (const MaskDef* m = label_mask(kSubFontLabel[k], s)) {
            tw = m->w;
            c.mask(m, cell.x + (cell.w - m->w) / 2, cy, col);
          }
          const int uw = tw + 8 * s;
          if (sel) c.fill(cell.x + (cell.w - uw) / 2 / s * s, cell.b() - 2 * s, uw, 2 * s, p.fg);
          else if (ph) c.fill(cell.x + (cell.w - uw) / 2 / s * s, cell.b() - s, uw, s, p.faint);
        }
        break;
      }
      case RK::Segmented: {
        // one control, not loose words: a quiet track holds the cells, the chosen one is lit
        const Rgb lit = p.hover;
        if (!r.parts.empty()) c.cornered({r.parts.front().x, r.parts.front().y, r.parts.back().r() - r.parts.front().x, r.parts.front().h}, s, p.hover, 0.4);
        if (r.icons_only) {
          // the words name the choice that is on, or the one under the pointer before it is taken
          int k = hot && r.enabled && ppart_ >= 0 && ppart_ < (int)r.segs.size() ? ppart_ : r.seg;
          if (r.icon) action_icon(c, r.icon, {r.r.x + 3 * s, r.r.y, 12 * s, r.r.h}, s, !r.enabled ? p.faint : p.dim);
          if (!r.enabled && !r.reason.empty()) text(c, r.reason, r.r.x + 23 * s, ty, s, p.faint);
          else if (k >= 0 && k < (int)r.segs.size()) text(c, r.segs[k], r.r.x + 23 * s, ty, s, !r.enabled ? p.faint : k == r.seg ? p.fg : p.dim);
          for (int i = 0; i < (int)r.segs.size() && i < (int)r.parts.size(); ++i) {
            const Rect& cell = r.parts[i];
            bool sel = r.seg == i, ph = hot && r.enabled && ppart_ == i;
            if (sel && r.enabled) c.cornered(cell, s, lit);
            if (i < (int)r.seg_icons.size() && r.seg_icons[i]) action_icon(c, r.seg_icons[i], cell, s, !r.enabled ? p.faint : sel || ph ? p.fg : p.dim);
          }
          break;
        }
        for (int k = 0; k < (int)r.segs.size(); ++k) {
          const Rect& cell = r.parts[k];
          bool sel = r.seg == k, ph = hot && ppart_ == k;
          if (sel) c.cornered(cell, s, lit);
          int tw = text_w(r.segs[k], s);
          Rgb ink = sel || ph ? p.fg : p.dim;
          int ty2 = cell.y + (cell.h - 12 * s) / 2 + s;
          if (k < (int)r.seg_icons.size() && r.seg_icons[k]) {
            // the icon and the words as one group, centred in the cell
            int gx = cell.x + (cell.w - tw - 13 * (int)s) / 2 / div_px(s) * (int)s;
            action_icon(c, r.seg_icons[k], {gx, cell.y, 9 * s, cell.h}, s, ink);
            text(c, r.segs[k], gx + 13 * s, ty2, s, ink);
          } else text(c, r.segs[k], cell.x + (cell.w - tw) / 2, ty2, s, ink);
        }
        break;
      }
      case RK::SpeedBar: {
        Rgb acc = mix(p.fg, in.accent, std::clamp(in.accent_k, 0.0, 1.0) * 0.85);
        for (int k : {0, 2}) {
          bool ph = hot && ppart_ == k;
          const Rect& b = r.parts[k];
          c.cornered(b, s, p.hover, ph ? 1.0 : 0.55);
          const BitmapDef* ic = bmp(k == 0 ? "minus" : "plus");
          c.bitmap(ic, b.x + (b.w - 5 * s) / 2 / s * s, b.y + (b.h - 5 * s) / 2 / s * s, s, ph ? p.fg : p.dim);
        }
        Rect bar = r.parts[1];
        int bx = bar.x + 4 * s, bw = bar.w - 8 * s, by = (r.r.cy() / s - 1) * s;
        double f = clamp01((r.value - r.minv) / (r.maxv - r.minv));
        int fw = (int)std::lround(bw * f / s) * s;
        bool live = (hot && ppart_ == 1) || slider_row_ == i || (kb_ && pfocus_ == i);
        c.fill(bx, by, bw, 2 * s, p.faint);
        (void)acc;
        c.fill(bx, by, fw, 2 * s, live ? p.pixel : p.fg);
        // a notch at 1x, the point people come back to (the handle sticks to it)
        int n1 = bx + (int)std::lround(bw * (1.0 - r.minv) / (r.maxv - r.minv) / s) * s;
        c.fill(n1, by + 3 * s, s, s, p.faint);
        int hh = live ? 9 : 7;
        int hx = std::clamp(bx + fw - s, bx - s, bx + bw - 2 * s);
        c.fill(hx - s, by + s - (hh / 2) * s, 3 * s, hh * s, live ? p.pixel : p.fg);
        break;
      }
      case RK::Chips: {
        for (int k = 0; k < (int)r.segs.size(); ++k) {
          const Rect& cell = r.parts[k];
          bool sel = r.seg == k, ph = hot && ppart_ == k;
          c.cornered(cell, s, p.hover, sel ? 1.0 : (ph ? 0.85 : 0.4));
          int tw = text_w(r.segs[k], s);
          text(c, r.segs[k], cell.x + (cell.w - tw) / 2 / s * s, cell.y + (cell.h - 12 * s) / 2 / s * s + s, s,
               sel || ph ? p.fg : p.dim);
        }
        break;
      }
      case RK::Links: {
        for (int k = 0; k < (int)r.segs.size(); ++k) {
          const Rect& cell = r.parts[k];
          if (k == 0 && ack_now_) {  // Omni ack: the action becomes a check for 1.3 s
            c.bitmap(bmp("check"), cell.x + 4 * s, cell.y + (cell.h - 5 * s) / 2 / s * s, s, p.fg);
            text(c, tr(str::style_saved), cell.x + 14 * s, cell.y + (cell.h - 12 * s) / 2 + s, s, p.fg);
            continue;
          }
          bool on = (r.seg >> k) & 1;
          const int active = kb_ && pfocus_ == i ? contact_k_ : (hot ? ppart_ : -1);
          bool ph = active == k && on;
          if (ph) c.cornered(cell, s, p.hover);
          text(c, r.segs[k], cell.x + 4 * s, cell.y + (cell.h - 12 * s) / 2 + s, s, ph ? p.fg : (on ? p.dim : p.faint));
        }
        break;
      }
    }
  }
}

// ── Settings: each choice shown at work ─────────────────────────────
// The setting under the pointer (or the keyboard) picks the picture; it stays on the last one
// pointed at, so moving down to a switch never blanks it. A segment under the pointer (a size, a
// style) is shown before it is taken.
void PlayView::settings_demo_track(double now) {
  if (!pic_page()) return;
  if (hints_entering_) {
    panel_dirty_ = true;  // UI cadence during the short reveal, including its final frame
    if (reduce_motion() || now - hints_t0_ >= kHintsEnter) hints_entering_ = false;
  }
  int row = kb_ ? pfocus_ : phover_;
  int demo = demo_, seg = -1;
  if (row >= 0 && row < (int)rows_.size()) {
    // a section's name stands for the control under it
    int id = rows_[row].id;
    if (rows_[row].k == RK::Hint && row + 1 < (int)rows_.size()) id = rows_[row + 1].id;
    switch (id) {
      case R_AMBIENT: case R_AMBIENT_STR: demo = D_AMBIENT; break;
      case R_SMOOTH: demo = D_SMOOTH; break;
      case R_EVEN_VOLUME: demo = D_EVEN; break;
      case R_CHAPTERS_ON: demo = D_CHAPTERS; break;
      case R_UISCALE: case R_INTERFACE: demo = D_SIZE; if (rows_[row].id == R_UISCALE && !kb_) seg = ppart_; break;
      case R_MUSIC_LOOK: demo = D_LOOK; if (!kb_) seg = ppart_; break;
      case R_MUSIC_COLOR: demo = D_COLOR; if (!kb_) seg = ppart_; break;
      case R_COVER_TILT: demo = D_TILT; break;
      case R_ABOUT: demo = D_ABOUT; break;
      case R_CONTROLS_FREE: demo = D_BG; break;  // (a switch: the picture shows its state)
      case R_LANGUAGE: demo = D_LANGUAGE; break;
      case R_VIDEO_SET: demo = D_VIDEO; break;
      case R_MUSIC_SET: demo = D_MUSIC; break;
      default: break;
    }
  }
  if (demo != demo_) { demo_ = demo; demo_t0_ = now; panel_dirty_ = true; }
  if (seg != demo_seg_) { demo_seg_ = seg; panel_dirty_ = true; }
  // the moving pictures (smoothing; any picture fading in) are drawn again 30 times a second
  const bool moving = demo_ == D_SMOOTH || demo_ == D_EVEN || demo_ == D_TILT || demo_ == D_LOOK || demo_ == D_MUSIC || now - demo_t0_ < 0.2;
  if (moving && in.settings_examples && (!settings_compact_ || settings_side_)) {
    int frame = (int)std::floor(now * 30);
    if (frame != demo_frame_) { demo_frame_ = frame; panel_dirty_ = true; }
  }
}

namespace {
// a small picture in Cue's pixels: a night sky over a hill, a warm moon (art px on the grid)
void demo_picture(Canvas& c, const Rect& r, double s, double a = 1.0) {
  const Rgb sky0{24, 36, 70}, sky1{58, 70, 112}, hill{20, 30, 26}, moon{236, 186, 112};
  const int rows = std::max(1, (int)std::lround(r.h / s));
  for (int i = 0; i < rows; ++i) {
    const int y = r.y + (int)std::lround(i * s), y1 = r.y + (int)std::lround((i + 1) * s);
    c.fill(r.x, y, r.w, std::min(y1, r.b()) - y, mix(sky0, sky1, i / (double)rows), a);
  }
  // the hill: steps rising to the right
  const int cols = std::max(1, (int)std::lround(r.w / s));
  for (int i = 0; i < cols; ++i) {
    const int top = (int)std::lround(rows * (0.78 - 0.22 * std::sin(i / (double)cols * 2.4)));
    const int x = r.x + (int)std::lround(i * s), x1 = r.x + (int)std::lround((i + 1) * s);
    c.fill(x, r.y + (int)std::lround(top * s), std::min(x1, r.r()) - x, r.b() - (r.y + (int)std::lround(top * s)), hill, a);
  }
  c.fill(r.x + (int)std::lround(cols * 0.68) * s, r.y + (int)std::lround(rows * 0.2) * s, 3 * s, 3 * s, moon, a);
}
// the ambient light: rings of the picture's colours round a screen, fainter outward (cool above,
// warm below), `reach` art px at most
void demo_glow(Canvas& c, const Rect& r, double s, double reach, double a) {
  if (reach <= 0 || a <= 0) return;
  const Rgb cool{86, 112, 200}, warm{214, 150, 92};
  const int n = (int)std::ceil(reach);
  for (int i = n; i >= 1; --i) {
    const double k = 1 - (i - 0.5) / (reach + 0.5);
    if (k <= 0) continue;
    const double al = a * 0.85 * k * k;
    const int d = (int)std::lround(i * s);
    const Rect g{r.x - d, r.y - d, r.w + 2 * d, r.h + 2 * d};
    const int half = (int)std::lround(s);
    // one ring: its top half cool, its bottom half warm
    c.fill(g.x, g.y, g.w, half, cool, al);
    c.fill(g.x, g.b() - half, g.w, half, warm, al);
    c.fill(g.x, g.y + half, half, g.h / 2 - half, cool, al);
    c.fill(g.r() - half, g.y + half, half, g.h / 2 - half, cool, al);
    c.fill(g.x, g.y + g.h / 2, half, g.h - g.h / 2 - half, warm, al);
    c.fill(g.r() - half, g.y + g.h / 2, half, g.h - g.h / 2 - half, warm, al);
  }
}
// a control bar in miniature: its sheet (or none) and a row of dots for buttons, a line for time
void demo_bar(Canvas& c, int cx, int bottom, double s, double k, bool sheet, double a) {
  const Palette& p = P();
  const int w = (int)std::lround(54 * k), h = std::max(6, (int)std::lround(11 * k));
  const Rect b{cx - (int)std::lround(w * s / 2), bottom - (int)std::lround(h * s), (int)std::lround(w * s), (int)std::lround(h * s)};
  if (sheet) c.cornered(b, (int)s, p.sheet, 0.92 * a);
  const int u = std::max(1, (int)std::lround(k)) * (int)s;  // a button's dot
  const int y = b.y + (int)std::lround(b.h * 0.35) - u / 2;
  for (int i = -2; i <= 2; ++i) c.fill(b.cx() + (int)std::lround(i * 7 * k * s) - u / 2, y, u, u, i == 0 ? p.pixel : p.dim, a);
  c.fill(b.x + 3 * (int)s, b.y + (int)std::lround(b.h * 0.72), b.w - 6 * (int)s, std::max(1, (int)s / 2 * 2 / 2), p.faint, a);
  c.fill(b.x + 3 * (int)s, b.y + (int)std::lround(b.h * 0.72), (b.w - 6 * (int)s) * 2 / 5, std::max(1, (int)s / 2 * 2 / 2), p.fg, a);
}
// grey where a picture has colour (premultiplied BGRA: the channels are scaled alike)
void demo_grey(Canvas& c, const Rect& r, double k) {
  if (k <= 0) return;
  const int x0 = std::max(0, r.x), y0 = std::max(0, r.y), x1 = std::min(c.w, r.r()), y1 = std::min(c.h, r.b());
  for (int y = y0; y < y1; ++y)
    for (int x = x0; x < x1; ++x) {
      uint32_t& v = c.px[(size_t)y * c.w + x];
      const double R = (v >> 16) & 255, G = (v >> 8) & 255, B = v & 255, l = 0.2126 * R + 0.7152 * G + 0.0722 * B;
      auto m = [&](double ch) { return (uint32_t)std::lround(ch + (l - ch) * k); };
      v = (v & 0xFF000000u) | (m(R) << 16) | (m(G) << 8) | m(B);
    }
}
// music in miniature: the room's light, the cover (the little night picture) and the spectrum
// as the look has it (0 cover and wings, 1 the equalizer alone, 2 the cover alone); `turn`: the
// cover leaning about its upright axis (-1..1)
void demo_music(Canvas& c, const Rect& scr, double s, int look, double now, double turn, double a) {
  const Palette& p = P();
  const int u = (int)s;
  c.fill(scr, Rgb{8, 8, 10}, a);
  const int side = (scr.h - 6 * u) / u * u;
  const Rect cov{scr.cx() - side / 2, scr.y + 3 * u, side, side};
  // the light round the cover, in its colours
  for (int i = 6; i >= 1; --i) {
    const int d = i * 2 * u;
    // (wide and low: within the screen, so the frame never cuts it)
    c.cornered({cov.x - d, cov.y - d / 4, cov.w + 2 * d, cov.h + d / 2}, u, i % 2 ? Rgb{60, 66, 112} : Rgb{120, 86, 52}, a * 0.07 * (7 - i));
  }
  auto wings = [&](int x0, int dir) {  // dots, the bass by the cover, the highs reaching out
    for (int col = 0; col < 5; ++col) {
      const double lvl = 0.35 + 0.65 * std::fabs(std::sin(now * (3.1 + col * 0.7) + col));
      // (as tall as the cover at most, as the player's own: they used to cross the frame)
      const int rows = std::max(1, (int)std::lround((side / u / 4) * lvl * (1.0 - col * 0.14)));
      for (int r = -rows; r <= rows; ++r)
        c.fill(x0 + dir * col * 2 * u, cov.cy() + r * 2 * u, u, u, p.dim, a);
    }
  };
  if (look == 1) {  // the equalizer alone, where the cover would be
    for (int col = -5; col <= 5; ++col) {
      const double lvl = 0.25 + 0.75 * std::fabs(std::sin(now * 2.7 + col * 0.9));
      const int rows = std::max(1, (int)std::lround(side / u / 2 * lvl * (1 - std::abs(col) * 0.07)));
      for (int r = 0; r < rows; ++r) c.fill(cov.cx() + col * 2 * u, cov.b() - (r + 1) * 2 * u, u, u, p.fg, a * 0.85);
    }
    return;
  }
  if (look == 0) { wings(cov.x - 3 * u, -1); wings(cov.r() + 2 * u, 1); }
  // the cover, turned: narrower, its near edge taller than its far one
  const double t = std::clamp(turn, -1.0, 1.0) * 0.5;
  const int cw = std::max(2 * u, (int)std::lround(side * std::cos(t) / u) * u);
  Canvas art;
  art.resize(side, side);
  demo_picture(art, {0, 0, side, side}, s);
  const int x0 = cov.cx() - cw / 2;
  for (int i = 0; i < cw; i += u) {
    const double f = (i + u * 0.5) / cw - 0.5;              // -0.5 .. 0.5 across
    const int h = (int)std::lround(side * (1 + 0.22 * std::sin(t) * f * 2) / u) * u;
    const int sx = std::clamp((int)std::lround((f + 0.5) * side / u) * u, 0, side - u);
    for (int y = 0; y < h; y += u) {
      const int sy = std::clamp((int)std::lround((double)y / h * side / u) * u, 0, side - u);
      const uint32_t v = art.px[(size_t)sy * side + sx];
      c.fill(x0 + i, cov.cy() - h / 2 + y, u, u, Rgb{(uint8_t)((v >> 16) & 255), (uint8_t)((v >> 8) & 255), (uint8_t)(v & 255)}, a);
    }
  }
}
}  // namespace

void PlayView::render_preview(Canvas& destination, const Rect& target_box, double s, bool tall) {
  const Palette& p = P();
  const double now = last_now_;
  // (the interface's own rounding of its pixels: the picture's room grows with the scale itself,
  // so at 2.5x, 3.5x or 4.5x the art no longer fills its strip to the edge and loses its foot)
  auto px = [&](int n) { return (int)std::lround(n * s); };
  const double reveal = reduce_motion() ? 1.0 : ease_out((now - hints_t0_) / kHintsEnter);
  Canvas& c = hints_canvas_;
  c.resize(target_box.w,target_box.h);
  Rect box{0, (int)std::lround((1-reveal)*3*s), target_box.w, target_box.h};
  const double in_k = reduce_motion() ? 1.0 : ease_out(clamp01((now - demo_t0_) / 0.18));
  // what it does, in a few lines under the picture (worked out first: beside the rows the picture
  // takes all the height the words leave it)
  const int room = box.w - px(12);
  str::Id say = str::settings_ambient_desc;
  switch (demo_) {
    case D_AMBIENT: say = phover_ >= 0 && phover_ < (int)rows_.size() && rows_[phover_].id == R_AMBIENT_STR ? str::settings_strength_desc : str::settings_ambient_desc; break;
    case D_SMOOTH: say = str::settings_smooth_desc; break;
    case D_EVEN: say = in.even_where == 0 ? str::settings_even_volume_desc : kEvenWhereNotes[(int)even_where_of(in.even_where)]; break;
    case D_SIZE: say = str::settings_size_desc; break;
    case D_BG: say = str::settings_controls_bg_desc; break;
    case D_LOOK: say = str::settings_look_desc; break;
    case D_COLOR: say = str::settings_color_desc; break;
    case D_TILT: say = str::settings_tilt_desc; break;
    case D_CHAPTERS: say = str::settings_chapters_desc; break;
    case D_ABOUT: say = str::settings_about_desc; break;
    case D_LANGUAGE: say = str::settings_language_desc; break;
    case D_VIDEO: say = str::settings_video_desc; break;
    case D_MUSIC: say = str::settings_music_desc; break;
  }
  const size_t max_lines = tall ? 4 : 2;
  std::vector<std::string> lines = wrap_lines(tr(say), room, s);
  if (lines.size() > max_lines) { lines.resize(max_lines); lines.back() = fit_end(lines.back() + " ...", room, s); }
  const int words_h = px((int)lines.size() * 12 + 6);
  // on top: a strip 60 px of art tall; beside the rows: the whole column above the words
  const Rect stage{box.x + px(4), box.y + px(2), box.w - px(8), tall ? std::max(px(60), box.h - px(4) - words_h) : px(60)};
  c.cornered(stage, px(1), p.edge, 1.0);
  c.cornered(stage.inset(px(1)), px(1), p.screen, 1.0);
  const Rgb acc = mix(p.fg, in.accent, std::clamp(in.accent_k, 0.0, 1.0) * 0.85);
  // the pictures' own pixel: the interface's beside the rows when there is room, a size or more up
  auto unit = [&](double w_art, double h_art, double room_w, double room_h) {
    if (!tall) return s;
    const double z = std::floor(std::min(room_w / (w_art * s), room_h / (h_art * s)) * 4) / 4;
    return s * std::clamp(z, 1.0, 4.0);
  };
  // two screens: how it looks off, and on; the one in use is lit and named brighter (side by side
  // on top, one over the other beside the rows)
  auto pair = [&](str::Id left, str::Id right, int on, auto&& draw) {
    // (beside a short page, the interface's: too low for one over the other, which crossed, so
    // side by side there too, in the middle of the column)
    const bool stack = tall && stage.h / 2 >= px(25 + 9 + 14);
    const int cellw = stack ? stage.w : stage.w / 2, cellh = stack ? stage.h / 2 : stage.h;
    // (beside the rows: room around each screen for its light, which reaches 12 of its pixels)
    const double u = unit(44 + 16, 25 + 10, cellw - 4 * s, cellh - 20 * s);
    const int sw = (int)std::lround(44 * u), sh = (int)std::lround(25 * u);
    const int under = tall ? (int)std::lround(std::max(9 * s, 9 * u)) : px(9);  // the screen to its name
    for (int k = 0; k < 2; ++k) {
      const int cx = stack ? stage.cx() : stage.x + cellw * k + cellw / 2;
      const int top = stack ? stage.y + cellh * k + (cellh - sh - under - px(14)) / 2
                    : tall ? stage.y + (stage.h - sh - under - px(14)) / 2 : stage.y + px(11);
      const Rect scr{cx - sw / 2, top, sw, sh};
      draw(k, scr, (k == on ? 1.0 : 0.55) * in_k, u);
      const std::string label = tr(k == 0 ? left : right);
      const int tw = text_w(label, s);
      text(c, label, cx - tw / 2, scr.b() + under, s, k == on ? p.fg : p.dim, in_k);
      if (k == on) c.fill(cx - tw / 2, scr.b() + under + px(12), tw, px(1), acc, 0.8 * in_k);
    }
  };
  // one screen, centred
  auto single = [&](double w_art, double h_art, double& u) {
    u = unit(w_art, h_art, stage.w - 16 * s, stage.h - 16 * s);
    const int sw = (int)std::lround(w_art * u), sh = (int)std::lround(h_art * u);
    return Rect{stage.cx() - sw / 2, tall ? stage.cy() - sh / 2 : stage.y + px(6), sw, sh};
  };
  switch (demo_) {
    case D_AMBIENT: {
      const double reach = 4 + 8 * std::sqrt(std::clamp(in.ambient_strength, 0.05, 1.0));
      const double lit = clamp01(tsw_[R_AMBIENT].x);
      pair(str::settings_off, str::settings_on, in.ambient ? 1 : 0, [&](int k, const Rect& scr, double a, double u) {
        if (k == 1) demo_glow(c, scr, u, reach, a * (0.35 + 0.65 * lit));
        demo_picture(c, scr, u, a);
      });
      break;
    }
    case D_SMOOTH: {
      // a pan: a lamp post crossing the picture. Off, the film's own steps (it jumps); on, it
      // glides, a faint trail behind it
      pair(str::settings_off, str::settings_on, in.smooth_motion ? 1 : 0, [&](int k, const Rect& scr, double a, double u) {
        demo_picture(c, scr, u, a);
        const double period = 2.6, ph = std::fmod(now, period) / period;
        const double travel = scr.w - 6 * u;
        const int U = std::max(1, (int)std::lround(u));
        auto post = [&](double f, double al) {
          const int x = scr.x + (int)std::lround((u + travel * f) / u) * U;
          c.fill(x, scr.y + 5 * U, 2 * U, scr.h - 5 * U, P().fg, al);
          c.fill(x - U, scr.y + 4 * U, 4 * U, 2 * U, Rgb{236, 186, 112}, al);
        };
        if (k == 0) post(std::floor(ph * 9) / 9, a);  // a few big steps: the judder
        else { post(std::max(0.0, ph - 0.03), 0.18 * a); post(std::max(0.0, ph - 0.015), 0.35 * a); post(ph, a); }
      });
      break;
    }
    case D_EVEN: {
      // (1.5) the film's sound as a line of bars: a voice, steady, then an explosion. Off, the
      // explosion towers over the voice; on, it is held near it and the voice is where it was
      pair(str::settings_off, str::settings_on, in.even_volume ? 1 : 0, [&](int k, const Rect& scr, double a, double u) {
        c.fill(scr.x, scr.y, scr.w, scr.h, P().screen, a);
        const int U = std::max(1, (int)std::lround(u));
        const int n = std::max(8, scr.w / (2 * U) - 1);
        const int base = scr.b() - 3 * U, full = scr.h - 6 * U;
        // the sound moves past, slowly (the same for both screens)
        const double ph = std::fmod(now / 3.2, 1.0);
        for (int i = 0; i < n; ++i) {
          const double f = std::fmod((double)i / n + ph, 1.0);
          const bool bang = f > 0.55 && f < 0.75;
          const double voice = 0.28 + 0.10 * std::fabs(std::sin(i * 1.7 + 0.6)) * (1 + std::sin(f * 40));
          const double boom = 0.92 - 0.35 * std::fabs((f - 0.65) / 0.10);
          const double hv = bang ? (k == 0 ? boom : std::min(boom, 0.30 + 0.12 * (boom - 0.5) * 2)) : voice;
          const int h = std::max(U, (int)std::lround(std::clamp(hv, 0.05, 1.0) * full / U) * U);
          const Rgb col = bang ? Rgb{236, 186, 112} : P().fg;
          c.fill(scr.x + U + i * 2 * U, base - h, U, h, col, a * (bang ? 1.0 : 0.85));
        }
        // the voice's level: a faint line across
        const int vy = base - (int)std::lround(0.38 * full / U) * U;
        c.fill(scr.x + U, vy, scr.w - 2 * U, std::max(1, U / 2), P().dim, 0.5 * a);
      });
      break;
    }
    case D_SIZE: {
      // one screen, its bar at the size pointed at (or the one in use)
      static const double kk[kUiSizes] = {0.62, 0.8, 1.0, 1.2};
      const int seg = demo_seg_ >= 0 && demo_seg_ < kUiSizes ? demo_seg_ : ui_size_index(in.ui_scale);
      double u = s;
      const Rect scr = single(92, 48, u);
      demo_picture(c, scr, u, in_k);
      demo_bar(c, scr.cx(), scr.b() - (int)std::lround(4 * u), u, kk[seg], !in.controls_free, in_k);
      break;
    }
    case D_BG: {
      const int on = demo_seg_ == 0 || demo_seg_ == 1 ? demo_seg_ : (in.controls_free ? 1 : 0);
      pair(str::more_with_bg, str::more_without_bg, on, [&](int k, const Rect& scr, double a, double u) {
        demo_picture(c, scr, u, a);
        demo_bar(c, scr.cx(), scr.b() - (int)std::lround(2 * u), u, 0.95, k == 0, a);
      });
      break;
    }
    case D_VIDEO: {
      // the video page: a film on its screen, with its light as it is set (off: the screen alone)
      double u = s;
      const Rect room = single(44 + 24, 25 + 24, u);
      const int sw = (int)std::lround(44 * u), sh = (int)std::lround(25 * u);
      const Rect scr{room.cx() - sw / 2, room.cy() - sh / 2, sw, sh};
      if (in.ambient_available && in.ambient) demo_glow(c, scr, u, 4 + 8 * std::sqrt(std::clamp(in.ambient_strength, 0.05, 1.0)), in_k);
      demo_picture(c, scr, u, in_k);
      break;
    }
    case D_LOOK: case D_MUSIC: {
      // the look pointed at (before it is taken), or the one in use
      const int look = demo_seg_ >= 0 && demo_seg_ < 3 ? demo_seg_ : std::clamp(in.music_look, 0, 2);
      double u = s;
      const Rect scr = single(100, 48, u);
      demo_music(c, scr, u, look, now, 0, in_k);
      demo_grey(c, scr, in.music_mono && look != 2 ? 1.0 : 0.0);
      break;
    }
    case D_COLOR: {
      const int on = demo_seg_ == 0 || demo_seg_ == 1 ? demo_seg_ : (in.music_mono ? 1 : 0);
      pair(str::music_color, str::music_mono, on, [&](int k, const Rect& scr, double a, double u) {
        demo_music(c, scr, u, 0, now, 0, a);
        demo_grey(c, scr, k == 1 ? 1.0 : 0.0);
      });
      break;
    }
    case D_TILT: {
      pair(str::settings_off, str::settings_on, in.cover_tilt ? 1 : 0, [&](int k, const Rect& scr, double a, double u) {
        demo_music(c, scr, u, 2, now, k == 1 ? std::sin(now * 2.1) : 0.0, a);
      });
      break;
    }
    case D_CHAPTERS: {
      // two screens with their timeline: one line, or the line broken where each chapter
      // begins with the playing one's name over it
      const double lit = clamp01(tsw_[R_CHAPTERS_ON].x);
      pair(str::settings_off, str::settings_on, in.chapters_on ? 1 : 0, [&](int k, const Rect& scr, double a, double u) {
        demo_picture(c, scr, u, a);
        const int U = std::max(1, (int)std::lround(u));
        const int x0 = scr.x + 4 * U, x1 = scr.r() - 4 * U, y = scr.b() - 4 * U;
        c.fill(x0, y, x1 - x0, U, P().dim, 0.8 * a);
        const int played = x0 + (x1 - x0) * 2 / 5;
        c.fill(x0, y, played - x0, U, P().fg, a);
        if (k == 1) {
          const double al = a * (0.35 + 0.65 * lit);
          for (double f : {0.18, 0.36, 0.61, 0.83}) c.fill(x0 + (int)((x1 - x0) * f) / U * U, y, U, U, P().screen, al);  // the breaks
          c.fill(played - U, y - 2 * U, 2 * U, 3 * U, P().fg, al);  // the playhead, in its chapter
        }
      });
      break;
    }
    case D_ABOUT: {
      const int y0 = tall ? stage.cy() - px(22) : stage.y + px(14);
      text(c, "Cue", stage.cx() - text_w("Cue", 2 * s) / 2, y0, 2 * s, p.fg, in_k);
      const std::string v = "v" CUE_VERSION_SHORT;
      text(c, v, stage.cx() - text_w(v, s) / 2, y0 + px(26), s, p.dim, in_k);
      break;
    }
    case D_LANGUAGE: {
      // the language in use, written in itself, under the globe
      const std::string name = i18n::native_name(in.language < 0 ? i18n::language() : (i18n::Lang)in.language);
      const int y0 = tall ? stage.cy() - px(22) : stage.y + px(10);
      action_icon(c, "globe", {stage.cx() - px(9), y0, px(18), px(18)}, 2 * s, p.dim, in_k);
      const int tw = text_w(name, s);
      text(c, name, stage.cx() - tw / 2, y0 + px(26), s, p.fg, in_k);
      break;
    }
  }
  for (size_t i = 0; i < lines.size(); ++i)
    text(c, lines[i], stage.x + px(2), stage.b() + px(4 + 12 * (int)i), s, mix(p.dim, p.fg, 0.25), in_k);
  destination.blit(c,target_box.x,target_box.y,reveal);
}

void PlayView::open_panel(Panel pn, int btn, double now) {
  panel_hold_x_ = panel_hold_y_ = -1;
  tag_shown_.clear(); tag_t0_ = -1;  // (the sync's word: no change to show from a menu that was away)
  // (Micro and the strip have no room for the list: it does not open there, and closes when the
  // window is sized down to them)
  if (pn == Panel::Queue && card_ && (cmode_ == 2 || cmode_ == 3)) return;
  bool was = panel_ != Panel::None;
  if(panel_==Panel::Queue&&pn!=Panel::Queue)queue_view_.closed();
  cc_drag_=false;
  if(pn==Panel::CC&&panel_!=Panel::CC)cc_scroll_.snap(0);
  if(pn==Panel::Chapters&&panel_!=Panel::Chapters)cc_scroll_.snap(0);
  if(pn==Panel::Online&&panel_!=Panel::Online)cc_scroll_.snap(0);
  style_y_ = -1;  // re-place the style editor each time it opens
  // the button the menu belongs to (kept while the menu goes to a page of its own and back)
  if (!(panel_ != Panel::None && btn == panel_btn_ && pn != Panel::More)) panel_own_btn_ = btn;
  // a button that lives in "..." right now: its menu opens over "..." (where the button went)
  if (btn > B_NONE && btn < B_COUNT && btn != B_TIMELINE && btn != B_DOCKBG && !in_bar(btn) && in_bar(B_MORE)) btn = B_MORE;
  if (pn == Panel::More) more_collapsed_ = false;  // decided afresh by the menu's own layout
  // the film's mini player: its own few rows for subtitles, never the full list
  if (pn == Panel::CC && film_mini()) pn = Panel::SubMini;  // (the mini player, not any small window)
  if (pn == Panel::Queue && film_mini()) return;              // (no up next in a film's mini player)
  if (pn == Panel::Chapters && !chapters_shown(in.chapters)) return;
  if (pn == Panel::Interface && panel_ != Panel::Interface) {
    // (Settings' picture follows: the size's, unless it already shows the size or the background)
    itf_pic_ = true; demo_seg_ = -1;
    if (demo_ != D_SIZE && demo_ != D_BG) { demo_ = D_SIZE; demo_t0_ = now; }
  }
  // the video and music pages: their first row's picture (the light; the looks)
  if ((pn == Panel::VideoSet || pn == Panel::MusicSet) && panel_ != pn) {
    itf_pic_ = true; demo_seg_ = -1; demo_frame_ = -1;
    demo_ = pn == Panel::VideoSet ? (in.ambient_available ? D_AMBIENT : D_SMOOTH) : D_LOOK;
    demo_t0_ = now;
  }
  if (pn == Panel::Settings && panel_ != Panel::Settings) {
    hints_entering_ = false; hints_t0_ = -10;
    settings_restart(); demo_seg_ = -1; demo_frame_ = -1; demo_t0_ = now;
    demo_ = in.audio_only ? D_LOOK : D_AMBIENT;  // the first row's picture (over the home: the video page's, see open_settings_over_home)
  }
  lang_from_settings_ = false;  // (set again by the caller when the language list comes from Settings)
  if (pn != Panel::Settings) hints_entering_ = false;
  if (pn != panel_) panel_fit_ = 0;  // (a menu's own size first; layout_rows steps it down if it must)
  // (24/11, Biel: "quando eu abro um filme e não vejo ele trabalhando me causa a impressão de bug":
  // the subtitle menu, opened with the automatic sync on, has the app check a track it never
  // checked, there and then; the switch is seen at work. The app decides whether there is anything to do)
  if (pn == Panel::CC && panel_ != Panel::CC && in.sid > 0 && in.sub_sync_mode == 1 && in.sub_sync_phase != 1 &&
      (in.kind == SubKind::Text || in.kind == SubKind::Ass))
    act(PA::SubSyncLook);
  // (1.5) the account's page: the keyboard in its first empty field; left any way: the password wiped
  if (panel_ == Panel::Account && pn != Panel::Account) wipe_password();
  if (pn == Panel::Account && panel_ != Panel::Account) {
    login_focus_ = login_name_.empty() ? 0 : 1;
    login_all_ = false;
    login_show_ = false;
    using AS = PlayInput::AccountState;
    if (in.account_state == AS::Refused || in.account_state == AS::Offline || in.account_state == AS::Busy ||
        in.account_state == AS::Email)
      in.account_state = AS::Idle;  // (an old try's word)
  }
  panel_ = pn;
  panel_btn_ = btn;
  contact_k_ = 0;
  phover_ = -1; ppart_ = -1; slider_row_ = -1;
  build_rows();
  layout_rows();
  if (card_) {
    relayout_card_dock();  // (the card's controls make room for its list, or take it back)
    if (!card_) layout_rows();  // (the Compacto steps aside for the list's own composition: laid out again for it)
  }
  if(pn==Panel::Queue) {queue_view_.opened();ph_=queue_view_.height();}
  sw_.snap(switch_on() ? 1 : 0);
  for (auto& r : rows_)
    if (r.k == RK::Toggle && r.id < (int)tsw_.size()) { tsw_[r.id] = Spring::rd(0.3, 0.66, 0.01); tsw_[r.id].snap(r.checked ? 1 : 0); }
  pfocus_ = -1;
  if (kb_) for (int i = 0; i < (int)rows_.size(); ++i) if (selectable(rows_[i])) { pfocus_ = i; break; }
  if((pn==Panel::CC||pn==Panel::Chapters||pn==Panel::Online)&&list_panel()) {  // (the chosen version in view, 5/12)
    for(int i=cc_first_;i<cc_first_+cc_count_;++i)if(rows_[i].checked) {sub_ensure_visible(i,true);if(kb_)pfocus_=i;break;}
  }
  if (!was) { if(pvis_.v<=0) {pvis_.v=0;prise_.snap(5);} }
  else { prise_.snap(2); }               // switching CC <-> estilo: the new content rises in
  prise_.target = 0;
  content_t0_ = now;
  pvis_.target = 1;
  dock_dirty_ = true;
  activity(now);
}

// (1.5, 10/12) the list opened or closed in a wide, low song window: the composition changes (the
// column beside the cover, the list's own) but the bar kept its old place, the controls stuck over
// the cover after the list closed, or running past the window's edge while it was open. Now the bar
// glides to the new place, as it does when the window's frame changes
void PlayView::relayout_card_dock() {
  const double was_tx = px_.target, was_ty = py_.target;
  layout_dock();
  if (dragging_dock_) return;
  double tx, ty;
  place_target(tx, ty);
  if (vis_.v <= 0.01 || reduce_motion()) { px_.snap(tx); py_.snap(ty); }
  else if (std::fabs(tx - was_tx) > 0.5 || std::fabs(ty - was_ty) > 0.5) { px_.target = tx; py_.target = ty; }
  dock_dirty_ = true;
}

void PlayView::close_panel() {
  panel_hold_x_ = panel_hold_y_ = -1;
  if (panel_ == Panel::Account) wipe_password();  // (1.5)
  hints_entering_ = false;
  hints_canvas_ = Canvas{};
  if (panel_ == Panel::None) return;
  if(panel_==Panel::Queue)queue_view_.closed();
  cc_drag_=false;cc_scroll_.snap(cc_scroll_.x);
  const bool list = panel_ == Panel::Queue;
  panel_ = Panel::None;
  anchored_ = false;
  panel_btn_ = B_NONE;
  pvis_.target = 0;
  slider_row_ = -1;
  // (the card's list; and a song's small-window composition that stepped aside for the list comes back)
  if (list && (card_ || (in.audio_only && in.cover_scene))) relayout_card_dock();
  sub_hover_ = false;
  dock_dirty_ = true;
}

int PlayView::hit_panel(int x, int y, int* part) const {
  if (panel_ == Panel::None) return -1;
  Rect pr = panel_rect();
  if (!pr.contains(x, y)) return -1;
  int lx = x - pr.x, ly = y - pr.y;
  if(list_panel()&&cc_viewport_.contains(lx,ly)) {
    if(cc_scroll_max()>0&&lx>=cc_bar_.x-4*cc_scale_)return -2;
    int row=cc_first_+(int)((ly-cc_viewport_.y+cc_scroll_.x)/cc_row_h_);
    return row>=cc_first_&&row<cc_first_+cc_count_?row:-2;
  }
  for (int i = 0; i < (int)rows_.size(); ++i) {
    if(list_panel()&&rows_[i].id==list_row())continue;
    if (!rows_[i].r.contains(lx, ly)) continue;
    if (part) {
      *part = -1;
      for (int k = 0; k < (int)rows_[i].parts.size(); ++k)
        if (rows_[i].parts[k].contains(lx, ly)) *part = k;
    }
    return i;
  }
  return -2;  // inside the panel, on padding
}

// One step back to a readable subtitle: the person's own default, or Cue's when it already is
// that. Pressed again right after, it undoes the reset (nothing is lost by a slip of the hand).
// (1.5) "restaurar padrão" in the picture's panel, as the style's: first back to the default ("usar
// como padrão"), from there to the file's own; "desfazer" right after puts it back as it was. The
// handles and the film glide there
void PlayView::pic_reset(double now) {
  if (pic_undo_ok_ && in.picture == pic_undo_target_) {
    in.picture = pic_undo_;
    pic_undo_ok_ = false;
    toast(tr(str::style_undone), nullptr, now);
  } else {
    const PlayInput::Picture target = in.picture != in.picture_default ? in.picture_default : PlayInput::Picture{};
    if (in.picture == target) return;
    pic_undo_ = in.picture;
    pic_undo_target_ = target;
    in.picture = target;
    pic_undo_ok_ = true;
    toast(tr(str::picture_restored), nullptr, now);
  }
  pic_send_all();
  build_rows();
  layout_rows();
  panel_dirty_ = true;
}

void PlayView::pic_release() {
  if (slider_row_ >= 0 && slider_row_ < (int)rows_.size() && pic_row(rows_[(size_t)slider_row_].id)) {
    slider_set(slider_row_, mx_, false);
    slider_row_ = -1;
  }
  if (pic_solo_ || pic_press_) { pic_solo_ = 0; pic_press_ = 0; }
  if (in.picture_compare) { in.picture_compare = false; act(PA::PictureCompare, 0); }
  panel_dirty_ = true;
}

void PlayView::pic_send_all() {
  for (int w = 0; w < 4; ++w) act(PA::Picture, in.picture.get(w), w);
}

void PlayView::reset_style(double now) {
  resetting_ = true;
  if (undo_ok_ && in.style == undo_target_) {
    in.style = undo_style_;
    undo_ok_ = false;
    style_changed(false);
    toast(tr(str::style_undone), nullptr, now);
  } else {
    // the line's place is the person's (dragged there on purpose): a restore leaves it where it is
    SubStyle mine = in.default_style, factory;
    mine.pos = factory.pos = in.style.pos;
    SubStyle target = in.style != mine ? mine : factory;
    if (!(in.style == target)) {
      undo_style_ = in.style;
      undo_target_ = target;
      in.style = target;
      undo_ok_ = true;
      style_changed(false);
      toast(tr(str::style_restored), nullptr, now);
    }
  }
  resetting_ = false;
  build_rows();
  layout_rows();
  panel_dirty_ = true;
}

void PlayView::style_changed(bool live) {
  if (!resetting_) undo_ok_ = false;
  in.style.size = std::clamp(in.style.size, 24, 80);
  act(live ? PA::StyleLive : PA::Style);
  if (panel_ == Panel::Style) {
    int keep_f = pfocus_;
    build_rows();
    layout_rows();
    pfocus_ = std::min(keep_f, (int)rows_.size() - 1);
  }
}

void PlayView::slider_set(int row, int x, bool live) {
  Row& r = rows_[row];
  Rect pr = panel_rect();
  if (r.k == RK::VSlider && !r.parts.empty()) {
    // up is louder: the column's own track, from its bottom
    Rect t = r.parts[0];
    int top = pr.y + t.y + 4 * s_, bot = pr.y + t.b() - 4 * s_;
    double v = std::round((1.0 - clamp01((my_ - top) / (double)std::max(1, bot - top))) * kVolMax);
    if (std::fabs(v - 100) <= 3) v = 100;  // the natural level is easy to land back on
    (void)x;
    act(PA::Volume, v);
    in.volume = v;
    if (in.muted && v > 0) { act(PA::ToggleMute); in.muted = false; }
    r.value = (int)v; r.right = std::to_string((int)v) + "%";
    dock_dirty_ = panel_dirty_ = true;
    (void)live;
    return;
  }
  if (r.id == R_SPEED_BAR) {
    Rect bar = r.parts[1];
    int bx = pr.x + bar.x + 4 * s_, bw = bar.w - 8 * s_;
    double v = r.minv + clamp01((x - bx) / (double)std::max(1, bw)) * (r.maxv - r.minv);
    if (std::fabs(v - 1.0) < 0.06) v = 1.0;  // normal speed is easy to land back on
    set_speed(v);
    return;
  }
  Rect bar = r.parts[0];
  int bx = pr.x + bar.x + 6 * s_, bw = bar.w - 12 * s_;
  double f = clamp01((x - bx) / (double)std::max(1, bw));
  double v = r.minv + f * (r.maxv - r.minv);
  if (r.id == R_VOLUME) {
    v = std::round(v);
    if (std::fabs(v - 100) <= 3) v = 100;  // the natural level is easy to land back on
    act(PA::Volume, v);
    in.volume = v;
    if (in.muted && v > 0) { act(PA::ToggleMute); in.muted = false; }
    build_rows();
    layout_rows();
    dock_dirty_ = true;
    return;
  }
  // the notch holds the handle within a few px of art of it: the usual value is easy to land back on
  if (r.mark > -1e8 && r.maxv > r.minv && std::fabs(v - r.mark) / (r.maxv - r.minv) * (bw / s_) < 3.0) v = r.mark;
  if (pic_row(r.id)) {
    // (1.5) under the hand the handle and the film follow the pointer between two steps (the
    // handle glides to it first when the press lands away from it); let go, both settle on the
    // nearest step. The words beside it always say that step
    const int w = pic_which(r.id), step = (int)std::lround(v);
    in.picture.set(w, step);
    pic_undo_ok_ = false;
    if (live) {
      if (pic_knob_live_[w]) pic_knob_[w].snap(v);
      else pic_knob_[w].target = v;
      act(PA::Picture, v, w | kPictureLive);
    } else {
      pic_knob_live_[w] = false;
      pic_knob_[w].target = step;
      act(PA::Picture, step, w);
    }
    build_rows(); layout_rows(); panel_dirty_ = true;
    return;
  }
  if (r.id == R_SIZE) in.style.size = (int)std::lround(v / 2) * 2;
  if (r.id == R_TEXT) in.style.text_op = (int)std::lround(v / 5) * 5;
  if (r.id == R_BG) in.style.bg_op = (int)std::lround(v / 5) * 5;
  if (r.id == R_OUTLINE) in.style.outline = (int)std::lround(v);
  if (r.id == R_LINEGAP) in.style.line_gap = (int)std::lround(v);
  if (r.id == R_TRACK) in.style.tracking = (int)std::lround(v);
  if (r.id == R_AMBIENT_STR) {
    in.ambient_strength = std::clamp(std::round(v) / 100.0, 0.05, 1.0);
    act(PA::AmbientStrength, in.ambient_strength, live ? 1 : 0);
    build_rows();
    layout_rows();
    return;
  }
  style_changed(live);
}

void PlayView::panel_adjust(int row, int dir, double now) {
  (void)now;
  Row& r = rows_[row];
  if (!r.enabled && (r.k == RK::Toggle || r.k == RK::Segmented)) return;
  switch (r.id) {
    case R_SUB_PICK: {  // the next track (or the one before), round the list
      const int n = (int)in.subs.size();
      if (n < 2) break;
      int cur = 0;
      const int64_t shown = in.sub_selection.shown(in.sid);
      for (int i = 0; i < n; ++i) if (in.subs[i].id == shown) cur = i;
      const int to = ((cur + dir) % n + n) % n;
      act(PA::SelectSub, 0, in.subs[to].id);
      // Its name shows at once; an old observer event cannot undo the last click.
      in.sub_selection.preview(in.subs[to].id);
      build_rows(); layout_rows(); panel_dirty_ = true;
      break;
    }
    case R_SUB_SIZE: {
      const int to = std::clamp(in.mini_sub_size + dir, 0, 2);
      if (to != in.mini_sub_size) { in.mini_sub_size = to; act(PA::MiniSubSize, to); build_rows(); layout_rows(); }
      break;
    }
    case R_PIC_BRIGHT: case R_PIC_CONTRAST: case R_PIC_COLOR: case R_PIC_SHARP: {  // (1.5) one step, gliding
      if (!r.enabled) break;
      const int w = pic_which(r.id);
      const int to = std::clamp(in.picture.get(w) + dir, PictureSteps::lowest(w), PictureSteps::highest(w));
      if (to != in.picture.get(w)) {
        in.picture.set(w, to);
        pic_knob_[w].target = to;
        pic_undo_ok_ = false;
        act(PA::Picture, to, w);
        build_rows(); layout_rows(); panel_dirty_ = true;
      }
      break;
    }
    case R_SIZE: in.style.size = std::clamp(in.style.size + 2 * dir, 28, 72); style_changed(false); break;
    case R_TEXT: in.style.text_op = std::clamp(in.style.text_op + 5 * dir, 10, 100); style_changed(false); break;
    case R_BG: in.style.bg_op = std::clamp(in.style.bg_op + 5 * dir, 0, 100); style_changed(false); break;
    case R_LINEGAP: in.style.line_gap = std::clamp(in.style.line_gap + dir, kLineGapMin, kLineGapMax); style_changed(false); break;
    case R_TRACK: in.style.tracking = std::clamp(in.style.tracking + dir, -3, 10); style_changed(false); break;
    case R_OUTLINE: if (r.enabled) { in.style.outline = std::clamp(in.style.outline + dir, 0, 6); style_changed(false); } break;
    case R_FONTS: in.style.font = (in.style.font + dir + 3) % 3; style_changed(false); break;
    case R_ASS: in.style.ass_mode = dir > 0 ? 1 : 0; style_changed(false); break;
    case R_DELAY: delay_step(dir, now); break;
    case R_SUB_TOGGLE: if ((dir > 0) != r.checked) { act(PA::SubVisible, dir > 0 ? 1 : 0); sw_.target = dir > 0 ? 1 : 0; tsw_[R_SUB_TOGGLE].target = sw_.target; } break;
    case R_AMBIENT: if ((dir > 0) != r.checked) { act(PA::Ambient, dir > 0 ? 1 : 0); sw_.target = dir > 0 ? 1 : 0; tsw_[R_AMBIENT].target = sw_.target; } break;
    case R_OPEN_IN_NEW_WINDOW:
      if ((dir > 0) != r.checked) {
        in.open_in_new_window = r.checked = dir > 0;
        tsw_[R_OPEN_IN_NEW_WINDOW].target = r.checked ? 1 : 0;
        act(PA::OpenInNewWindow, r.checked ? 1 : 0);
      }
      break;
    case R_HOME_COVERS: if ((dir > 0) != r.checked) { act(PA::HomeCovers, dir > 0 ? 1 : 0); in.home_covers = r.checked = dir > 0; tsw_[R_HOME_COVERS].target = dir > 0 ? 1 : 0; layout_rows(); panel_dirty_ = true; } break;
    case R_COVER_TILT: if ((dir > 0) != r.checked) { act(PA::CoverTilt, dir > 0 ? 1 : 0); in.cover_tilt = dir > 0; sw_.target = dir > 0 ? 1 : 0; tsw_[R_COVER_TILT].target = sw_.target; } break;
    case R_MUTE: if ((dir > 0) != r.checked) { act(PA::ToggleMute); tsw_[R_MUTE].target = dir > 0 ? 1 : 0; } break;
    case R_CHAPTERS_ON: if ((dir > 0) != r.checked) { act(PA::ChaptersOn, dir > 0 ? 1 : 0); in.chapters_on = r.checked = dir > 0; tsw_[R_CHAPTERS_ON].target = dir > 0 ? 1 : 0; } break;
    case R_SMOOTH: if ((dir > 0) != r.checked) { act(PA::SmoothMotion, dir > 0 ? 1 : 0); in.smooth_motion = dir > 0; tsw_[R_SMOOTH].target = dir > 0 ? 1 : 0; } break;
    case R_ONLINE_AUTO: if ((dir > 0) != r.checked) { act(PA::OnlineAuto, dir > 0 ? 1 : 0); in.online_auto = r.checked = dir > 0; tsw_[R_ONLINE_AUTO].target = dir > 0 ? 1 : 0; } break;
    case R_EVEN_VOLUME: if ((dir > 0) != r.checked) { act(PA::EvenVolume, dir > 0 ? 1 : 0); in.even_volume = r.checked = dir > 0; tsw_[R_EVEN_VOLUME].target = dir > 0 ? 1 : 0; } break;
    case R_SUB_SYNC_AUTO: if ((dir > 0) != r.checked) { toggle_sync_mode(now); tsw_[R_SUB_SYNC_AUTO].target = in.sub_sync_mode; } break;
    case R_OVF_LOOP: toggle_loop(now); break;
    case R_VOLUME: {
      double v = std::clamp((in.muted ? 0.0 : in.volume) + 5 * dir, 0.0, kVolMax);
      act(PA::Volume, v); in.volume = v; if (in.muted && v > 0) { act(PA::ToggleMute); in.muted = false; }
      build_rows(); layout_rows(); dock_dirty_ = true;
      break;
    }
    case R_CONTROLS_FREE: if ((dir > 0) != r.checked) { hold_panel_place(); act(PA::ControlsFree, dir > 0 ? 0 : 1); r.checked = dir > 0; tsw_[R_CONTROLS_FREE].target = r.checked ? 1 : 0; } break;  // (on: with the background)
    case R_UISCALE: act(PA::UiScale, next_ui_size(in.ui_scale, dir)); break;
    case R_MUSIC_LOOK: if (int v = std::clamp(in.music_look + (dir > 0 ? 1 : -1), 0, 2); v != in.music_look) act(PA::MusicLook, v); break;
    case R_MUSIC_COLOR: if ((dir > 0) != in.music_mono) { act(PA::MusicMono, dir > 0 ? 1 : 0); in.music_mono = dir > 0; } break;
    case R_SPEED_BAR: set_speed(in.speed + 0.05 * dir); break;
    case R_SPEED_CHIPS: {
      int i = r.seg;
      if (i < 0) {  // between stops: the next one in that direction
        i = dir > 0 ? 5 : 0;
        for (int k = 0; k < 6; ++k)
          if (dir > 0 ? kSpeedChips[k] > in.speed + 0.001 : kSpeedChips[k] < in.speed - 0.001) { i = k; if (dir > 0) break; }
      } else {
        i = std::clamp(i + dir, 0, 5);
      }
      set_speed(kSpeedChips[i]);
      break;
    }
    case R_AMBIENT_STR:
      if (r.enabled) {
        in.ambient_strength = std::clamp(in.ambient_strength + 0.05 * dir, 0.05, 1.0);
        act(PA::AmbientStrength, in.ambient_strength, 0);
        build_rows();
        layout_rows();
      }
      break;
    default: break;
  }
}

// "..."'s row of the bar's buttons: each does what it does on the bar; its menus open over "..."
void PlayView::tool_click(int part, double now) {
  if (part < 0 || part >= (int)tool_ids_.size()) return;
  switch (tool_ids_[part]) {
    case B_QUEUE: activity(now); open_panel(Panel::Queue, panel_btn_, now); break;
    case B_LOOP: toggle_loop(now); build_rows(); layout_rows(); break;
    case B_CC: open_panel(Panel::CC, panel_btn_, now); break;
    case B_AUDIO: open_panel(Panel::Audio, panel_btn_, now); break;
    case B_SPEED: open_panel(Panel::Speed, panel_btn_, now); break;
    case B_FS: close_panel(); act(PA::Fullscreen); break;
    case B_MINI: close_panel(); act(PA::MiniPlayer, 1); break;
    case B_SHUFFLE: in.shuffle = !in.shuffle; act(PA::Shuffle, in.shuffle ? 1 : 0); build_rows(); layout_rows(); break;
    default: break;
  }
}

void PlayView::panel_click(int row, int part, int x, double now) {
  if (row < 0 || row >= (int)rows_.size()) return;
  Row& r = rows_[row];
  if (!r.enabled && (r.k == RK::Toggle || r.k == RK::Segmented)) return;  // (shown, dimmed: not for this look)
  switch (r.id) {
    case R_SUB_TOGGLE: act(PA::SubVisible, r.checked ? 0 : 1); sw_.target = r.checked ? 0 : 1; tsw_[R_SUB_TOGGLE].target = sw_.target; break;
    case R_SUB_TRACK: {
      const int64_t id = r.track;
      act(PA::SelectSub, 0, id);  // picking a track also turns it on
      in.sub_selection.preview(id);
      build_rows(); layout_rows(); panel_dirty_ = true;
      break;
    }
    case R_SUB_PICK: if (r.enabled) panel_adjust(row, part == 0 ? -1 : 1, now); break;
    case R_SUB_SIZE:
      if (r.enabled && part >= 0 && part < 3 && part != in.mini_sub_size) { in.mini_sub_size = part; act(PA::MiniSubSize, part); build_rows(); layout_rows(); }
      break;
    case R_ADD_SUB: act(PA::AddSubFile); close_panel(); break;
    case R_ADD_AUDIO: act(PA::AddAudioFile); close_panel(); break;
    case R_CHAPTERS: open_panel(Panel::Chapters, panel_btn_, now); break;
    case R_CHAPTER:
      if (r.track >= 0 && r.track < (int)in.chapters.size()) {
        const double t = in.chapters[(size_t)r.track].t;
        act(PA::SeekAbsExact, t);
        chap_seek_t_ = t; chap_seek_at_ = now;
        close_panel();  // (the film goes on from there, as from the timeline)
      }
      break;
    case R_STYLE: open_panel(Panel::Style, panel_btn_, now); break;
    case R_BACK:
      if (part == 0 && !r.parts.empty()) { if (r.enabled) reset_style(now); }
      else open_panel(Panel::CC, panel_btn_, now);
      break;
    case R_STYLE_RESET: reset_style(now); break;
    case R_DELAY:
      if (part == 2) delay_reset(now);  // (the little arrow before the minus, there once it moved)
      else if (part >= 0) {
        delay_step(part == 0 ? -1 : 1, now);
        // held: it repeats after a short wait (mouse_up ends it)
        hold_dir_ = part == 0 ? -1 : 1; hold_t0_ = now; hold_next_ = now + 0.4; hold_steps_ = 0;
      }
      break;

    case R_FONTS: if (part >= 0) { in.style.font = part; style_changed(false); } break;
    case R_ASS: if (part >= 0) { in.style.ass_mode = part; style_changed(false); } break;
    case R_SIZE: case R_TEXT: case R_BG: case R_OUTLINE: case R_LINEGAP: case R_TRACK: case R_AMBIENT_STR:
      if (part == 0 && r.enabled) { slider_row_ = row; slider_set(row, x, true); }
      break;
    case R_PIC_BRIGHT: case R_PIC_CONTRAST: case R_PIC_COLOR: case R_PIC_SHARP:
      // (1.5) pressed: the handle comes to the pointer, the film with it. Moved, or held a moment,
      // the rest of the panel steps aside and this row stays over the film alone, in its place
      if (part == 0 && r.enabled) {
        pic_press_ = r.id; pic_press_t_ = now; pic_press_x_ = x;
        pic_knob_live_[pic_which(r.id)] = false;
        slider_row_ = row;
        slider_set(row, x, true);
      }
      break;
    case R_PIC_LINKS:
      if (part >= 0 && part < (int)r.segs.size() && ((r.seg >> part) & 1)) {
        if (part == 1) { pic_reset(now); break; }
        in.picture_default = in.picture;
        act(PA::PictureDefault);
        ack_until_ = now + 1.3;
        build_rows(); layout_rows(); panel_dirty_ = true;
      }
      break;
    case R_LINKS:
      if (part >= 0 && part < (int)r.segs.size() && ((r.seg >> part) & 1)) {
        if (part == 1) { reset_style(now); break; }
        act(PA::StyleDefault);
        ack_until_ = now + 1.3;
      }
      break;
    case R_AUDIO_TRACK: act(PA::SelectAudio, 0, r.track); break;
    case R_AUDIO_MIX: open_panel(Panel::AudioMix, panel_btn_, now); break;
    case R_ONLINE:
      // nothing looked for this film yet: opening the page looks (Biel, 30/11: an empty page asked
      // for "buscar de novo" first)
      if (in.online_state == PlayInput::OnlineState::Idle && in.online.empty()) {
        act(PA::OnlineSearch);
        in.online_state = PlayInput::OnlineState::Searching;
      }
      open_panel(Panel::Online, panel_btn_, now);
      break;
    case R_BACK_CC: open_panel(Panel::CC, panel_btn_, now); break;
    case R_ONLINE_AUTO: act(PA::OnlineAuto, r.checked ? 0 : 1); in.online_auto = r.checked = !r.checked; tsw_[R_ONLINE_AUTO].target = in.online_auto ? 1 : 0; break;
    case R_ONLINE_PICK:
      if (r.track >= 0 && r.track < (int64_t)in.online.size() && !in.online[(size_t)r.track].chosen) {
        act(PA::OnlinePick, (double)r.track);
        for (size_t i = 0; i < in.online.size(); ++i) in.online[i].chosen = (int64_t)i == r.track;
        build_rows(); layout_rows(); panel_dirty_ = true;
      }
      break;
    case R_ONLINE_AGAIN: if (r.enabled) act(PA::OnlineSearch); break;
    case R_BACK_AUDIO: open_panel(Panel::Audio, panel_btn_, now); break;
    case R_AUDIO_MIX_ALL: {
      // a switch like the boxes above it: all on, or back to the one track heard before
      if (in.amix && in.amix_ids.size() == in.audios.size()) {
        int64_t back = in.aid > 0 ? in.aid : (in.audios.empty() ? 0 : in.audios.front().id);
        if (back > 0) act(PA::SelectAudio, 0, back);
        break;
      }
      uint64_t mask = 0;
      for (size_t i = 0; i < in.audios.size() && i < 64; ++i) mask |= 1ull << i;
      act(PA::AudioMix, 1, (int64_t)mask);
      break;
    }
    case R_AUDIO_MIX_TRACK: {
      // a set of tracks: this one in or out; one left is simply that track, none is not allowed
      uint64_t mask = 0;
      for (size_t i = 0; i < in.audios.size() && i < 64; ++i) {
        int64_t id = in.audios[i].id;
        bool was = in.amix ? std::find(in.amix_ids.begin(), in.amix_ids.end(), id) != in.amix_ids.end() : id == in.aid;
        if (was != (id == r.track)) mask |= 1ull << i;
      }
      int n = std::popcount(mask);
      if (n == 0) { toast(tr(str::audio_keep_one), "mixer", now); break; }  // silence is not a mix: say so
      if (n == 1) { for (size_t i = 0; i < in.audios.size(); ++i) if (mask >> i & 1) act(PA::SelectAudio, 0, in.audios[i].id); }
      else act(PA::AudioMix, 1, (int64_t)mask);
      break;
    }
    case R_SPEED: open_panel(Panel::Speed, panel_btn_, now); break;
    case R_BACK_MORE:
      if (panel_ == Panel::Picture && part == 0 && !r.parts.empty()) {  // (1.5) held: the original
        in.picture_compare = true;
        act(PA::PictureCompare, 1);
        panel_dirty_ = true;
        break;
      }
      if (panel_ == Panel::Settings && part == 0 && !r.parts.empty()) {  // the header's own button: the examples
        // the menu as it stands, to glide from (only when it is fully in view)
        if (!reduce_motion() && pvis_.v >= 1 && !panel_base_.px.empty() && closing_rect_.w > 0) {
          morph_old_ = panel_base_; morph_from_ = closing_rect_; morph_t0_ = now;
        }
        in.settings_examples = !in.settings_examples;
        act(PA::SettingsExamples, in.settings_examples ? 1 : 0);
        settings_restart();
        hints_t0_ = in.settings_examples && !reduce_motion() ? now : now-kHintsEnter;
        hints_entering_ = in.settings_examples && !reduce_motion();
        demo_t0_ = now-0.18; demo_frame_ = -1;  // the reveal owns this entry; don't fade twice
        build_rows(); layout_rows(); panel_dirty_ = true;
        if (settings_compact_ && !settings_side_) hints_entering_ = false;
        if (!in.settings_examples) hints_canvas_ = Canvas{};
        break;
      }
      if (anchored_) close_panel(); else open_panel(Panel::More, panel_btn_, now);  // (over the home: no "..." under it)
      break;
    case R_ABOUT: open_panel(Panel::About, panel_btn_, now); break;
    case R_REMOTE: close_panel(); act(PA::Remote); break;
    case R_LANGUAGE: { const bool from = panel_ == Panel::Settings; open_panel(Panel::Language, panel_btn_, now); lang_from_settings_ = from; build_rows(); layout_rows(); break; }
    case R_SETTINGS: open_panel(Panel::Settings, panel_btn_, now); break;
    case R_PICTURE: open_panel(Panel::Picture, panel_btn_, now); break;
    case R_BACK_SETTINGS: open_panel(Panel::Settings, panel_btn_, now); break;
    case R_LANG_OPT:
      if ((int)r.opt != in.language) { in.language = (int)r.opt; act(PA::Language, r.opt); }
      break;
    case R_LINKEDIN: act(PA::OpenLinkedIn); break;
    case R_ONLINE_CREDIT: act(PA::OpenOpenSubtitles); break;
    case R_ACCOUNT_OPEN: open_account(now); break;
    case R_ACCOUNT_OUT: act(PA::AccountLogout); break;
    case R_BACK_ONLINE: open_panel(Panel::Online, panel_btn_, now); break;
    case R_LOGIN_NAME: case R_LOGIN_PASS:
      if (r.id == R_LOGIN_PASS && part == 0) login_show_ = !login_show_;  // (the eye, 6/12)
      login_focus_ = r.id == R_LOGIN_NAME ? 0 : 1;
      login_all_ = false;
      build_rows(); layout_rows(); panel_dirty_ = true;
      break;
    case R_LOGIN_GO: if (r.enabled) try_login(); break;
    case R_LOGIN_SIGNUP: act(PA::OpenSignUp); break;
    case R_GITHUB: act(PA::OpenGitHub); break;
    case R_EMAIL: act(PA::OpenEmail); break;
    case R_CONTACTS:
      if (part == 0) act(PA::OpenLinkedIn); else if (part == 1) act(PA::OpenGitHub); else if (part == 2) act(PA::OpenEmail);
      break;
    case R_FILE_INFO: act(PA::FileInfo); open_panel(Panel::FileInfo, B_NONE, now); break;
    case R_DISMISS: close_panel(); break;
    case R_LICENSES: act(PA::OpenLicenses); break;
    case R_DONATE: act(PA::OpenDonate); break;
    case R_KEYS: open_panel(Panel::Keys, panel_btn_, now); break;
    case R_UPDATE: act(PA::Update); break;
    case R_AUDIO_ROW: open_panel(Panel::Audio, panel_btn_, now); break;
    case R_SPEED_OPT: act(PA::Speed, r.opt); in.speed = r.opt; layout_dock(); dock_dirty_ = true; close_panel(); break;
    case R_SPEED_BAR:
      if (part == 0 || part == 2) set_speed(in.speed + (part == 0 ? -0.05 : 0.05));
      else if (part == 1) { slider_row_ = row; slider_set(row, x, true); }
      break;
    case R_SPEED_CHIPS: if (part >= 0 && part < 6) set_speed(kSpeedChips[part]); break;
    case R_AMBIENT: act(PA::Ambient, r.checked ? 0 : 1); sw_.target = r.checked ? 0 : 1; tsw_[R_AMBIENT].target = sw_.target; break;
    case R_OPEN_IN_NEW_WINDOW:
      in.open_in_new_window = r.checked = !r.checked;
      tsw_[R_OPEN_IN_NEW_WINDOW].target = r.checked ? 1 : 0;
      act(PA::OpenInNewWindow, r.checked ? 1 : 0);
      break;
    case R_HOME_COVERS: act(PA::HomeCovers, r.checked ? 0 : 1); in.home_covers = r.checked = !r.checked; tsw_[R_HOME_COVERS].target = in.home_covers ? 1 : 0; layout_rows(); panel_dirty_ = true; break;
    case R_COVER_TILT: act(PA::CoverTilt, r.checked ? 0 : 1); in.cover_tilt = !r.checked; sw_.target = r.checked ? 0 : 1; tsw_[R_COVER_TILT].target = sw_.target; break;
    case R_CONTROLS_FREE: hold_panel_place(); act(PA::ControlsFree, r.checked ? 1 : 0); r.checked = !r.checked; tsw_[R_CONTROLS_FREE].target = r.checked ? 1 : 0; break;
    case R_UISCALE: if (part >= 0) act(PA::UiScale, ui_size_choice(part)); break;
    case R_MUSIC_LOOK: if (part >= 0 && part != in.music_look) act(PA::MusicLook, part); break;
    case R_MUSIC_COLOR: if (part >= 0 && (part == 1) != in.music_mono) { act(PA::MusicMono, part); in.music_mono = part == 1; } break;
    case R_FRAME: act(PA::SaveFrame, 0); close_panel(); break;
    case R_QUEUE: activity(now); open_panel(Panel::Queue,in_bar(B_QUEUE)?B_QUEUE:panel_btn_,now); break;
    case R_VOLUME: if (part == 0) { slider_row_ = row; slider_set(row, x, true); } break;
    case R_MUTE: act(PA::ToggleMute); tsw_[R_MUTE].target = r.checked ? 0 : 1; break;
    case R_OVF_CC: open_panel(Panel::CC, panel_btn_, now); break;
    case R_TOOLS: tool_click(part, now); break;
    case R_INTERFACE: open_panel(Panel::Interface, panel_btn_, now); break;
    case R_VIDEO_SET: open_panel(Panel::VideoSet, panel_btn_, now); break;
    case R_MUSIC_SET: open_panel(Panel::MusicSet, panel_btn_, now); break;
    case R_OVF_AUDIO: open_panel(Panel::Audio, panel_btn_, now); break;
    case R_OVF_LOOP: toggle_loop(now); break;
    case R_FS_ROW: act(PA::Fullscreen); close_panel(); break;
    case R_MINI: close_panel(); act(PA::MiniPlayer, in.mini_player ? 0 : 1); break;  // an action: the menu goes, the window changes
    case R_SMOOTH: act(PA::SmoothMotion, r.checked ? 0 : 1); in.smooth_motion = !r.checked; tsw_[R_SMOOTH].target = r.checked ? 0 : 1; break;
    case R_EVEN_VOLUME:
      // (1.5, 7/12) its word and arrow: where it acts, on a page of its own (back comes here)
      if (part == 0 && !r.tag.empty()) { even_from_ = panel_; open_panel(Panel::EvenVol, panel_btn_, now); break; }
      act(PA::EvenVolume, r.checked ? 0 : 1); in.even_volume = !r.checked; r.checked = in.even_volume; tsw_[R_EVEN_VOLUME].target = in.even_volume ? 1 : 0; break;
    case R_EVEN_WHERE:
      if ((int)r.opt != in.even_where) {
        in.even_where = (int)r.opt;
        act(PA::EvenWhere, r.opt);
        note_t0_ = now;  // (the footnote's words cross to the new ones)
        build_rows(); layout_rows(); panel_dirty_ = true;
      }
      break;
    case R_BACK_EVEN: open_panel(even_from_, panel_btn_, now); break;
    case R_SUB_SYNC_AUTO: toggle_sync_mode(now); tsw_[R_SUB_SYNC_AUTO].target = in.sub_sync_mode; break;
    // (17/11: the row changes with it, and chapters_on is in the panel's signature. The row kept the state of
    // when the panel opened, so a quick second click sent the same choice again and nothing moved until the
    // panel was opened afresh: the home's "show pictures" bug of 16b, here)
    case R_CHAPTERS_ON: act(PA::ChaptersOn, r.checked ? 0 : 1); in.chapters_on = r.checked = !r.checked; tsw_[R_CHAPTERS_ON].target = r.checked ? 1 : 0; break;
    case R_OPEN: act(PA::OpenFile); close_panel(); break;
    case R_CLOSE: close_on_release_ = true; close_panel(); break;  // fires on release, never with a button held
    default: break;
  }
  panel_dirty_ = true;
}

// ── subtitle position ───────────────────────────────────────────────
// The whole horizontal strip around the subtitle is a handle: easy to grab.
// Where the hand appears: the subtitle's own block with a small margin, never the whole width.
Rect PlayView::sub_band() const {
  Rect r = sub_rect();
  int px = 4 * s_, py = 3 * s_;
  return {r.x - px, r.y - py, r.w + 2 * px, r.h + 2 * py};
}

// Where libass draws each line, computed the same way it does (see sub_metrics.h):
//   line pitch = font size + line spacing; block height = n lines minus one spacing;
//   a bottom subtitle's top = (height - bottom margin - block height) * sub-pos / 100.
// (1.4.1) A line wider than the engine's breaking width (subtitle_wrap_width) is broken by the
// engine into even lines; the same here, so the hand and the lift see the lines really drawn
static std::vector<std::string> wrap_even(const std::string& line, int font, double fs, double track, double maxw) {
  if (!(maxw > 0) || sub_line_width(line, font, fs, track) <= maxw) return {line};
  std::vector<std::string> words;
  for (size_t i = 0; i < line.size();) {
    size_t j = line.find(' ', i);
    if (j == std::string::npos) j = line.size();
    if (j > i) words.push_back(line.substr(i, j - i));
    i = j + 1;
  }
  const int n = (int)words.size();
  if (n < 2 || n > 200) return {line};
  auto span = [&](int a, int b) {  // words a..b-1 as one line
    std::string t;
    for (int k = a; k < b; ++k) { if (k > a) t += ' '; t += words[k]; }
    return sub_line_width(t, font, fs, track);
  };
  int rows = 1;  // as many rows as greedy breaking needs, then the breaks evened out
  for (int a = 0, b = 1; b <= n; ++b)
    if (span(a, b) > maxw && b - 1 > a) { ++rows; a = b - 1; }
  rows = std::min(rows, n);
  // the fewest-widest split into `rows` lines (small: a subtitle has few words)
  std::vector<std::vector<double>> best(rows + 1, std::vector<double>(n + 1, 1e18));
  std::vector<std::vector<int>> cut(rows + 1, std::vector<int>(n + 1, 0));
  best[0][0] = 0;
  for (int r = 1; r <= rows; ++r)
    for (int b = r; b <= n; ++b)
      for (int a = r - 1; a < b; ++a) {
        const double v = std::max(best[r - 1][a], span(a, b));
        if (v < best[r][b]) { best[r][b] = v; cut[r][b] = a; }
      }
  std::vector<std::string> out(rows);
  for (int r = rows, b = n; r >= 1; --r) {
    const int a = cut[r][b];
    std::string t;
    for (int k = a; k < b; ++k) { if (k > a) t += ' '; t += words[k]; }
    out[r - 1] = t;
    b = a;
  }
  return out;
}

bool PlayView::sub_line_rects(double pos, std::vector<Rect>& out) const {
  out.clear();
  if (in.sub_text.empty() || (in.kind == SubKind::Ass && in.style.ass_mode == 0) || in.kind == SubKind::Bitmap)
    return false;
  double k = h_ / 720.0 * subtitle_typography_scale(w_,h_,in.preview_aspect,in.sub_ref_h,in.style.size,in.style.tracking);
  double fs = in.style.size * k;
  double em = in.style.size / 44.0;            // spacing follows the size (sub_style.cpp)
  // (1.4.1) the line spacing is a share of the letters' size (subtitle_line_gap_share)
  double gap = subtitle_line_gap_share(in.style.line_gap, in.style.font) * fs, track = in.style.tracking * em * k;
  int font = std::clamp(in.style.font, 0, 2);
  const double maxw = in.sub_ref_h > 0 ? subtitle_wrap_width(w_, h_, in.preview_aspect) : 0;
  std::vector<std::string> lines;
  for (const auto& l : in.sub_text)
    for (auto& part : wrap_even(l, font, fs, track, maxw)) lines.push_back(std::move(part));
  int n = (int)lines.size();
  double bh = n * fs + (n - 1) * gap;
  // (1.4.1) where the engine really puts the block: its foot is fixed by the position, it grows up
  // (subtitle_block_bottom; the model before put the words half a line lower than they are)
  double top = subtitle_block_bottom(h_, pos, fs) - bh;
  for (int i = 0; i < n; ++i) {
    double lw = sub_line_width(lines[i], font, fs, track);
    double y = top + i * (fs + gap);
    out.push_back({(int)std::lround(w_ / 2.0 - lw / 2.0), (int)std::lround(y), (int)std::lround(lw), (int)std::lround(fs)});
  }
  return true;
}

// Each line is its own target: the hand never shows beside a short line or in the empty
// corner of a two-line block.
bool PlayView::sub_hit(int x, int y) const {
  std::vector<Rect> rs;
  if (!sub_line_rects(lifted_pos(), rs)) return sub_band().contains(x, y);
  for (const Rect& r : rs)
    if (r.grow(3 * s_).contains(x, y)) return true;
  return false;
}

Rect PlayView::sub_rect() const { return sub_rect_at(lifted_pos()); }

Rect PlayView::sub_rect_at(double pos) const {
  std::vector<Rect> rs;
  if (sub_line_rects(pos, rs) && !rs.empty()) {
    Rect u = rs[0];
    for (auto& r : rs) {
      int x0 = std::min(u.x, r.x), y0 = std::min(u.y, r.y), x1 = std::max(u.r(), r.r()), y1 = std::max(u.b(), r.b());
      u = {x0, y0, x1 - x0, y1 - y0};
    }
    return u.grow((int)std::lround(kSubBoxPad * h_ / 720.0 * subtitle_typography_scale(w_,h_,in.preview_aspect,in.sub_ref_h,in.style.size,in.style.tracking)));  // the background box pads it a little
  }
  const double k=h_/720.0*(style_caps(in.style,in.kind).size?subtitle_typography_scale(w_,h_,in.preview_aspect,in.sub_ref_h,in.style.size,in.style.tracking):1.0);
  double fs = in.style.size * k;
  int lines = std::max(1, in.sub_lines);
  double em = in.style.size / 44.0;
  double bh = lines * fs * 1.15 + std::max(0, lines - 1) * subtitle_line_gap_share(in.style.line_gap, in.style.font) * fs + fs * 0.2;
  double bw = std::clamp(in.sub_chars * (fs * 0.5 + in.style.tracking * em * k) + fs * 0.4, fs * 3, w_ * 0.92);
  double bottom = subtitle_block_bottom(h_, pos, fs);
  return {(int)(w_ / 2 - bw / 2), (int)(bottom - bh), (int)bw, (int)bh};
}

double PlayView::snap_sub(double pos) const {
  const double snaps[3] = {kSubPosTop, kSubPosCenter, kSubPosBottom};
  for (double sn : snaps) {
    double d = pos - sn;
    if (std::fabs(d) < 3.0) return sn + d * smoothstep(0, 3.0, std::fabs(d));  // magnetic
  }
  return pos;
}

void PlayView::begin_sub_drag_for_preview(double now) {
  sub_drag_ = true;
  sub_start_pos_ = in.style.pos;
  activity(now);
  update_sub_layers();
}

// While the dock is dragged near one of its places, the place shows itself: four corners where
// it will land. What the hand sees when it lets go is where the dock stays.
void PlayView::update_ghost() {
  Layer& H = layers[L_HINT];
  bool show = dragging_dock_ && ghost_ >= 0;
  if (show) {
    const Palette& p = P();
    int s = (int)s_;
    int cw = dw_ / s * s, ch = dh_ / s * s;
    if (H.c.w != cw || H.c.h != ch || ghost_drawn_ != ghost_) {
      H.c.resize(cw, ch);
      H.c.clear_transparent();
      int L = 6 * s, x1 = cw - s, y1 = ch - s;
      Rgb col = p.fg;
      H.c.fill(0, 0, L, s, col, 0.7); H.c.fill(0, 0, s, L, col, 0.7);
      H.c.fill(x1 - L + s, 0, L, s, col, 0.7); H.c.fill(x1, 0, s, L, col, 0.7);
      H.c.fill(0, y1, L, s, col, 0.7); H.c.fill(0, y1 - L + s, s, L, col, 0.7);
      H.c.fill(x1 - L + s, y1, L, s, col, 0.7); H.c.fill(x1, y1 - L + s, s, L, col, 0.7);
      ghost_drawn_ = ghost_;
      H.dirty = true;
    }
    double ax, ay;
    anchor_pos((DockAnchor)ghost_, ax, ay);
    int nx = (int)std::lround(ax), ny = (int)std::lround(ay);
    if (nx != H.x || ny != H.y) { H.x = nx; H.y = ny; H.dirty = true; }
  }
  if (show != H.visible) H.dirty = true;
  H.visible = show;
}

void PlayView::update_sub_layers() {
  const Palette& p = P();
  double s = s_;
  bool show_guides = sub_drag_;
  const double snaps[3] = {kSubPosTop, kSubPosCenter, kSubPosBottom};
  for (int i = 0; i < 3; ++i) {
    Layer& L = layers[L_G0 + i];
    bool vis = show_guides;
    if (vis) {
      int lw = (int)(w_ * 0.56) / s * s;
      L.c.resize(lw, s);
      for (int x = 0; x < lw; x += 6 * s) L.c.fill(x, 0, 3 * s, s, p.faint, 0.55);  // only while dragging
      L.x = (w_ - lw) / 2 / s * s;
      L.y = (int)(snaps[i] / 100.0 * h_) / s * s;
    }
    if (vis != L.visible || vis) L.dirty = true;
    L.visible = vis;
  }
  // always draggable, never visually selected: the cursor (open / closed hand) is the only sign
}

// ── composition ─────────────────────────────────────────────────────
// Re-scales and marks a layer for upload only when its content, alpha or
// position really changed. A still dock costs nothing.
static bool restage(Layer& L, const Canvas& base, uint64_t gen, double alpha, int x, int y) {
  int a = (int)std::lround(std::clamp(alpha, 0.0, 1.0) * 255);
  if (L.visible && L.lgen == gen && L.lsrc == &base && L.la == a && L.lx == x && L.ly == y) return false;
  // Moving a cached layer changes its placement, not its pixels.
  const bool rebake = L.lgen != gen || L.lsrc != &base || L.la != a || L.c.px.empty();
  if (rebake) L.c.assign_scaled(base, a / 255.0);
  L.moved_only = !rebake && L.visible && !L.dirty;
  L.x = x; L.y = y;
  L.lgen = gen; L.lsrc = &base; L.la = a; L.lx = x; L.ly = y;
  L.visible = L.c.w > 0;
  L.dirty = true;
  return true;
}

static constexpr double kIrisDur = 0.36;

void PlayView::begin_cover() {
  iris_ = 1;
  iris_drawn_ = -1;
  iris_frame_ = -1;
  vis_.v = 0;
  vis_.target = 0;
}

void PlayView::start_iris(double now) {
  if (iris_ != 1) return;
  iris_ = 2;
  iris_t0_ = now;
  iris_frame_ = -1;
}

// Closing: the ellipse starts just inside the corners (the first frame already answers the key)
// and shrinks to its middle, a little faster than it opened.
static constexpr double kIrisCloseDur = 0.22, kIrisCloseExp = 1.4;
static double iris_close_k(double t) { return PlayView::kIrisCloseFrom * std::pow(1 - std::clamp(t, 0.0, 1.0), kIrisCloseExp); }

void PlayView::close_iris(double now) {
  if (iris_ == 3) return;
  // an iris still opening closes from where it is, never jumps open first
  double k = iris_ == 2 ? iris_open(now) : iris_ == 1 ? 0.0 : kIrisCloseFrom;
  double t = k >= kIrisCloseFrom ? 0.0 : 1 - std::pow(std::max(0.0, k) / kIrisCloseFrom, 1 / kIrisCloseExp);
  iris_ = 3;
  iris_t0_ = now - t * kIrisCloseDur;
  iris_frame_ = -1;
  vis_.target = 0; vis_.v = 0;
}

double PlayView::iris_open(double now) const {
  if (iris_ == 0) return -1;
  if (iris_ == 1) return 0;
  if (iris_ == 3) return reduce_motion() ? 0.0 : iris_close_k((now - iris_t0_) / kIrisCloseDur);
  double t = reduce_motion() ? 1.0 : std::clamp((now - iris_t0_) / kIrisDur, 0.0, 1.0);
  return 1 - std::pow(1 - t, 3);  // quick to open, soft landing (as the bitmap below)
}

// The picture opens through a pixel-art ellipse with the window's proportions.
// Chunky cells (3 px of art), black outside; ends a little past the corners.
void PlayView::render_iris(double k) {
  Layer& L = layers[L_IRIS];
  if (L.c.w != w_ || L.c.h != h_) L.c.resize(w_, h_);
  const uint32_t black = 0xFF000000u;
  int cell = 3 * s_;
  double cx = w_ / 2.0, cy = h_ / 2.0;
  double rx = std::max(1.5 * cell, k * cx * 1.45), ry = std::max(1.5 * cell, k * cy * 1.45);
  for (int y0 = 0; y0 < h_; y0 += cell) {
    int y1 = std::min(h_, y0 + cell);
    double yc = (y0 + cell / 2.0) - cy;
    int a = w_, b = w_;  // [a, b) is open (transparent) on this band
    if (k > 0 && std::fabs(yc) < ry) {
      double half = rx * std::sqrt(1 - (yc / ry) * (yc / ry));
      int hx = (int)std::lround(half / cell) * cell;
      a = std::max(0, (int)std::lround(cx) - hx);
      b = std::min(w_, (int)std::lround(cx) + hx);
      if (a >= b) a = b = w_;
    }
    for (int y = y0; y < y1; ++y) {
      uint32_t* row = L.c.px.data() + (size_t)y * w_;
      if (a >= b) { std::fill(row, row + w_, black); continue; }
      std::fill(row, row + a, black);
      std::fill(row + a, row + b, 0u);
      std::fill(row + b, row + w_, black);
    }
  }
  L.x = L.y = 0;
  L.visible = true;
  L.dirty = true;
}

void PlayView::compose(double now) {
  const Palette& p = P();
  double s = s_;
  {
    Layer& IL = layers[L_IRIS];
    if (in.iris_engine && iris_ != 0) {
      if (IL.visible) { IL.visible = false; IL.dirty = true; IL.c = Canvas{}; }
    } else if (iris_ == 1) { if (iris_drawn_ != 0 || IL.c.w != w_ || IL.c.h != h_ || !IL.visible) { render_iris(0); iris_drawn_ = 0; } }
    else if (iris_ == 2) {
      double t = reduce_motion() ? 1.0 : std::clamp((now - iris_t0_) / kIrisDur, 0.0, 1.0);
      double k = 1 - std::pow(1 - t, 3);  // quick to open, soft landing
      // This is a full-window bitmap: rasterizing it at every input/property
      // event (or 120 Hz tick) starves playback, especially on a large window.
      int frame = (int)std::floor(std::max(0.0, now - iris_t0_) * 60);
      if (frame != iris_frame_ || IL.c.w != w_ || IL.c.h != h_) {
        render_iris(k);
        iris_drawn_ = k;
        iris_frame_ = frame;
      }
    } else if (IL.visible) { IL.visible = false; IL.dirty = true; IL.c = Canvas{}; }
  }
  // the card's cover, drawn by Cue where the engine shows a spectrum (the spectrum-alone look): the
  // same square, flat, with its soft shadow; drawn again only for a new cover or a new place
  {
    Layer& AL = layers[L_ART];
    const bool want = card_ && in.card_art_show && in.card_art && in.card_art->ok() && card_cover_.w > 8;
    if (!want) {
      if (AL.visible) { AL.visible = false; AL.dirty = true; AL.c = Canvas{}; art_drawn_ = nullptr; }
    } else if (art_drawn_ != in.card_art.get() || art_rect_.x != card_cover_.x || art_rect_.y != card_cover_.y || art_rect_.w != card_cover_.w) {
      const double half = card_cover_.w / 2.0;
      const int reach = (int)std::ceil(half * 1.25) + 2;  // (the shadow's spread round the square)
      const double cx = card_cover_.x + half, cy = card_cover_.y + half;
      int x0 = std::max(0, (int)std::floor(cx) - reach), y0 = std::max(0, (int)std::floor(cy) - reach);
      int x1 = std::min(w_, (int)std::ceil(cx) + reach), y1 = std::min(h_, (int)std::ceil(cy) + reach);
      if (x1 - x0 > 8 && y1 - y0 > 8) {
        AL.c.resize(x1 - x0, y1 - y0);
        cover_turn_draw(*in.card_art, AL.c.px.data(), AL.c.w, AL.c.h, cx - x0, cy - y0, half, 0, 0, 0, 1.0);
        AL.x = x0; AL.y = y0; AL.visible = true; AL.dirty = true;
        art_drawn_ = in.card_art.get(); art_rect_ = card_cover_;
      }
    }
  }
  // music: the title and artist, beside the cover (wide) or under it (tall)
  Layer& ML = layers[L_MUSIC];
  Rect cr = cover_screen_rect();
  // (kept up to date while they step aside for a transition too: the composition under the cover
  // is measured on them, and a flight out of the card framed the room on the card's words, then
  // jumped to the right size as it landed)
  if ((music_vis_.v > 0 || viewport_transition_) && cr.w > 0) {
    // Compare cached fields; unchanged titles need no formatting, concatenation
    // or heap allocation at animation cadence. Preserve the framing precision.
    // (with the list open the header follows the layout as it is now, after this frame's layout:
    // set earlier in the frame, it could lag one frame behind a bar laid out again)
    if (panel_ == Panel::Queue) list_header_ = list_layout().on;
    const char framing = card_ ? 'c' : (list_header_ && list_mix() >= 0.5) ? 'H' : view().words_beside() ? 'b' : 'u';
    if (music_key_.update(in.music_title, in.music_artist,
          {w_, h_, (int64_t)std::llround(s_ * 1000000), framing, (int64_t)std::lround(view().f * 1000),
           (int64_t)(in.queue_active ? in.queue.size() : 0), (link_hot_ ? 1 : 0) | (panel_ == Panel::Queue ? 2 : 0)})) {
      std::string song = in.music_title + "\n" + in.music_artist;
      if (!music_song_.empty() && song != music_song_ && !reduce_motion()) music_vis_.v = 0;  // slides in, below
      music_song_ = song;
      render_music(); ++music_gen_;
    }
    int mx, my;
    const MusicScene& S = in.music_scene;
    const MusicView V = view();
    // a new song's words come in from the side as they fade in (and leave the same way)
    int slide = (int)std::lround((1 - ease_out(music_vis_.v)) * 10 * s);
    const bool header = !card_ && list_header_;
    if (header && list_mix() >= 0.5) {
      // the list's header: beside the thumbnail, level with it
      mx = list_lay_.words.x + slide;
      my = list_lay_.thumb.cy() - music_base_.h / 2;
    } else if (card_ && cmode_ == 4) {
      // wide and low: from the column's left, in its upper part
      mx = card_col_.x + slide;
      my = card_words_y_;
    } else if (card_ && cmode_ == 3) {
      // the strip: beside the thumbnail, from its left, level with its middle
      mx = card_col_.x + slide;
      my = card_col_.y + (card_col_.h - music_base_.h) / 2;
    } else if (card_) {
      // the card: centred in the column beside the cover, at its top (tall: under the cover); the
      // song's mini player: centred in its room over the playback, gliding with the bar
      // (layout_dock)
      mx = card_col_.x + (card_col_.w - music_base_.w) / 2 + slide;
      my = cmode_ == 0 ? card_words_at() + (int)std::lround(py_.x - py_.target) : card_words_y_;
    } else if (V.words_beside()) {
      mx = (int)std::lround(scene_words_x(S, V)) + slide;
      my = (int)std::lround(lerp(cr.cy() - music_base_.h / 2.0, (double)cr.y, list_over() ? 0.0 : std::clamp(list_k_.x, 0.0, 1.0)));
    } else {
      // under the cover, centred on it (the cover leaves the middle when the list opens beside it)
      const int m = (int)std::lround(kMargin * s);
      mx = std::clamp(cr.cx() - music_base_.w / 2, m, std::max(m, w_ - m - music_base_.w));
      my = cr.b() + (int)std::lround(V.frame == MusicFrame::Centre ? centre_words_gap() : 14 * s) + slide;
    }
    // the bar has the floor while it is up: the words step back where it would cover them
    Rect d = dock_rect();
    bool under = vis_.v > 0 && my + music_base_.h > d.y && my < d.b() && mx < d.r() && mx + music_base_.w > d.x;
    double a = ease_out(music_vis_.v) * ease_out(viewport_vis_.v) * (1 - (under ? ease_out(vis_.v) : 0.0));
    if (card_ || (list_over() && !header)) a *= 1 - list_mix();  // the list takes their place (the card)
    // the card's "..." over its words: they step back (only their top showed above the menu)
    if (card_ && panel_ != Panel::Queue && pvis_.v > 0) {
      const Rect pr = panel_rect(), wr{mx, my, music_base_.w, music_base_.h};
      if (pr.x < wr.r() && wr.x < pr.r() && pr.y < wr.b() && wr.y < pr.b()) a *= 1 - ease_out(pvis_.v);
    }
    else if (header) a *= std::fabs(2 * list_mix() - 1);           // they fade out where they were and in at the header
    if (music_base_.w > 0 && my >= 0 && my + music_base_.h <= h_ && a > 0.001) {
      restage(ML, music_base_, music_gen_, a, std::max(0, mx), my);
      music_link_ = music_link_local_.w > 0 && a > 0.5 ? Rect{std::max(0, mx) + music_link_local_.x, my + music_link_local_.y, music_link_local_.w, music_link_local_.h} : Rect{};
    } else {
      music_link_ = {};
      if (ML.visible) { ML.visible = false; ML.dirty = true; ML.lgen = 0; }
    }
  } else {
    music_link_ = {};
    if (ML.visible) { ML.visible = false; ML.dirty = true; ML.lgen = 0; }
  }

  // tall: the queue under the words (see render_fila); Micro at rest shares its layer (never both)
  if (card_ && cmode_ == 5 && fila_.w > 0 && fila_.h > 0 && in.cover_scene) {
    Layer& RL = layers[L_REST];
    fila_follow();
    const uint32_t playing = fila_playing();
    std::array<int64_t, 10> key{fila_.w, fila_.h, (int64_t)std::llround(s_ * 1000), (int64_t)in.queue_revision, (int64_t)in.queue.size(), fila_top_, fila_hot_,
                               (int64_t)playing, (int64_t)std::lround(in.dur), (int64_t)i18n::revision() * 2 + (in.paused ? 1 : 0)};
    if (key != fila_key_ || fila_base_.w != fila_.w) { fila_key_ = key; render_fila(); ++fila_gen_; }
    const double a = ease_out(viewport_vis_.v);
    if (a > 0.001) restage(RL, fila_base_, (1ull << 40) | fila_gen_, a, fila_.x, fila_.y);
    else if (RL.visible) { RL.visible = false; RL.dirty = true; RL.lgen = 0; }
  } else
  {
    Layer& RL = layers[L_REST];
    const double a = card_ && cmode_ == 2 && card_cover_.w > 0 && in.cover_scene && !viewport_transition_
                         ? (1 - ease_out(vis_.v)) * ease_out(viewport_vis_.v) : 0.0;
    if (a > 0.001) {
      const std::array<int, 6> key = micro_rest_now();
      // (as large as Micro's playback: whole pixels, about a tenth of the cover for the four bars)
      const int u = std::max(1, (int)std::lround(s)), lu = u;  // (the interface's own pixel: about a tenth of the cover for the four bars)
      const int H = 16 * u;
      if (key != rest_key_ || rest_base_.w != card_cover_.w || rest_base_.h != H) {
        rest_key_ = key;
        Canvas& c = rest_base_;
        c.resize(card_cover_.w, H);
        c.clear_transparent();
        // four bars, two pixels wide, a pixel apart, standing on one line above the cover's foot
        const int bx = 3 * u, by = H - 3 * u - lu;
        for (int i = 0; i < 4; ++i) c.fill(bx + i * 3 * u, by - key[i] * u, 2 * u, key[i] * u, Rgb{255, 255, 255});
        white_control_shadow(c, 1);
        // the line: what is left, dark; what was played, white (hard pixels: drawn after the shadow)
        c.fill(0, H - lu, c.w, lu, Rgb{0, 0, 0}, 0.45);
        if (key[4] > 0) c.fill(0, H - lu, std::min(c.w, key[4]), lu, Rgb{255, 255, 255});
        ++rest_gen_;
      }
      restage(RL, rest_base_, rest_gen_, a, card_cover_.x, card_cover_.b() - H);
    } else if (RL.visible) { RL.visible = false; RL.dirty = true; RL.lgen = 0; }
  }

  // music: "up next" drops in at the top as the song ends
  Layer& NL = layers[L_NEXT];
  if (next_vis_.v > 0 && !next_base_.px.empty()) {
    int nx = (w_ - next_base_.w) / 2;
    int ny = (int)std::lround((14 - next_drop_.x) * s);
    restage(NL, next_base_, next_gen_, ease_out(next_vis_.v) * ease_out(viewport_vis_.v), nx, std::max(0, ny));
  } else if (NL.visible) { NL.visible = false; NL.dirty = true; NL.lgen = 0; }

  // dock
  Layer& D = layers[L_DOCK];
  if (vis_.v > 0 && viewport_vis_.v > 0) {
    if (dock_dirty_) render_dock();
    Rect d = dock_rect();
    restage(D, dock_base_, dock_gen_, ease_out(vis_.v) * ease_out(viewport_vis_.v) * (1 - ease_out(edit_.x)) * (1 - ease_out(clamp01(solo_.x))), d.x, d.y);
  } else if (D.visible) { D.visible = false; D.dirty = true; D.lgen = 0; }

  // panel
  Layer& PL = layers[L_PANEL];
  if (pvis_.v > 0 && (panel_ != Panel::None || pvis_.target == 0)) {
    if (panel_ != Panel::None && panel_dirty_) render_panel();
    Rect pr = panel_rect();
    if (panel_ != Panel::None) closing_rect_ = pr;
    bool above = py_.x + dh_ / 2.0 > h_ / 2.0;
    double enter = ease_out((now - content_t0_) / tok::enter);
    const double pa = ease_out(pvis_.v) * std::max(0.0, vis_.v) * (0.35 + 0.65 * enter) * (1 - ease_out(edit_.x));
    const int rise = (int)std::lround(prise_.x * s) * (above ? 1 : -1);
    if (panel_ == Panel::Settings && morphing(now)) morph_frame(PL, pr, pa, rise, now);
    else {
      if (morph_t0_ >= 0) { morph_t0_ = -1; morph_old_ = Canvas{}; morph_canvas_ = Canvas{}; }
      restage(PL, panel_base_, panel_gen_, pa, pr.x, pr.y + rise);
    }
  } else if (PL.visible) {
    PL.visible = false; PL.dirty = true; PL.lgen = 0;
    // the menu gone: its pixels too (a menu at 4K holds about 10 MB in two copies; it is drawn
    // again when it opens)
    PL.c = Canvas{};
    if (panel_ == Panel::None) { panel_base_ = Canvas{}; cc_list_ = Canvas{}; panel_dirty_ = true; }
  }

  // toast
  Layer& T = layers[L_TOAST];
  double ta = 0, tt = now - toast_t0_;
  if (!toast_text_.empty()) {
    if (tt < 0.14) ta = tt / 0.14;
    else if (tt < 0.14 + toast_hold_) ta = 1;
    else if (tt < 0.40 + toast_hold_) ta = 1 - (tt - 0.14 - toast_hold_) / 0.26;
    if (reduce_motion() && ta > 0) ta = 1;
  }
  toast_alpha_ = ta;
  if (ta > 0) {
    if (toast_dirty_ || T.c.w == 0) {
      if (next_toast_ && !next_name_.empty()) {
        // (1.5, 8/12) sized in the pixel the window has: at 1.5 or 3.5 it took the whole part only
        // (270 x 1 and x 3), a narrower notice than designed, the name cut early and the x off its box
        auto a=[&](double v){return (int)std::lround(v*s);};
        int W=std::min(w_ - (int)(2*kMargin*s), a(270)), H=a(42);
        T.c.resize(W,H); T.c.clear_transparent(); draw_plate(T.c,0,W,H,s,p);
        int imageW=56*s,imageH=32*s,ix=5*s,iy=5*s;
        T.c.fill_pixels(ix,iy,imageW,imageH,p.bg);
        if(!next_picture_.px.empty()) {
          Canvas image; image.resize(imageW,imageH);
          for(int y=0;y<imageH;++y) for(int x=0;x<imageW;++x)
            image.px[y*imageW+x]=next_picture_.px[(y*48/imageH)*84+x*84/imageW];
          T.c.blit(image,ix,iy);
        } else if(auto icon=bmp("folder")) T.c.bitmap(icon,ix+imageW/2-5*s,iy+imageH/2-4*s,s,p.dim);
        int x=a(66), room=std::max(a(20),W-x-a(24));
        auto fit=[&](std::string text) {
          if(text_w(text,s)<=room) return text;
          while(!text.empty() && text_w(text+"...",s)>room) {
            size_t k=text.size()-1; while(k>0 && ((unsigned char)text[k]&0xc0)==0x80) --k; text.resize(k);
          }
          return text+"...";
        };
        text(T.c,fit(toast_text_),x,8*s,s,p.dim);
        text(T.c,fit(next_name_),x,23*s,s,p.fg);
        toast_btn_rect_={W-a(21),a(4),a(17),H-a(8)};
        if(toast_hot_) T.c.cornered(toast_btn_rect_,s,p.hover,1);
        // (the x in the middle of its box, on the window's pixel grid)
        if(auto cross=bmp("cross")) T.c.bitmap(cross,toast_btn_rect_.x+(int)((toast_btn_rect_.w-cross->w*s)/2/s)*s,toast_btn_rect_.y+(int)((toast_btn_rect_.h-cross->h*s)/2/s)*s,s,p.fg);
        toast_base_=T.c; toast_dirty_=false; ++toast_gen_;
      } else {
      // (29/11, Biel) resuming shows its other choice, "from the start", as a button of its own
      // beside the time (it was there only under the pointer, and nobody knew to look for it)
      const BitmapDef* ib = toast_icon_ ? bmp(toast_icon_) : nullptr;
      const std::string& shown = toast_text_;
      const BitmapDef* rb = toast_resume_ ? bmp("prev-file") : nullptr;
      const int rbw = rb ? (rb->w + 4) * s : 0;
      int iw = ib ? (ib->w + 4) * s : 0;
      int bw = toast_btn_ ? (toast_btn_label_.empty() ? 19 * s : text_w(toast_btn_label_, s) + 14 * s + rbw) : 0;  // divider + button
      // a notice with something to do keeps a line at its foot for the time it has left (as what
      // comes next does): three art px more under its words
      const bool timed = toast_btn_;
      const int lift = timed ? (int)s : 0;
      // one line; a sentence too long for the window (longer languages, narrow portrait
      // windows) wraps onto more lines instead of running off the edge
      int room = std::max((int)(40 * s), w_ - 2 * (int)(kMargin * s) - iw - 14 * (int)s - bw);
      std::vector<std::string> lines = text_w(shown, s) <= room ? std::vector<std::string>{shown}
                                                                 : wrap_lines(shown, room, s);
      // (1.5, 8/12) a word longer than the room (a file's name without spaces, "Twin.Peaks.S01E06.
      // Cooper's.Dream.1080p..."): its middle gives way, as the file's card does. It ran past both
      // edges of a vertical video's window on a notebook
      for (auto& l : lines) if (text_w(l, s) > room) l = fit_middle(l, room, s);
      int tw = 0;
      for (auto& l : lines) tw = std::max(tw, text_w(l, s));
      int W = tw + iw + 14 * s + bw, H = (17 + 12 * ((int)lines.size() - 1)) * s + (timed ? 3 * (int)s : 0);
      int x = 7 * s;
      T.c.resize(W, H);
      T.c.clear_transparent();
      draw_plate(T.c, 0, W, H, s, p);
      // its sign: done (the check) in the menus' "on" colour, their switches' (the film's own)
      const Rgb sign = toast_icon_ && std::string(toast_icon_) == "check" ? state_ink() : p.fg;
      const int body = H - (timed ? 3 * (int)s : 0);  // (the words' own height, the line under it)
      if (ib && !toast_icon_after_) { T.c.bitmap(ib, x, lift + (body - ib->h * s) / 2 / s * s, s, sign); x += iw; }
      double ft = now - flap_t0_;
      bool flap_again = false;
      if (lines.size() == 1 && ft >= 0 && ft < 1.2) {
        // a departures board: each letter shuffles through others, then drops into place,
        // one after the other from the left
        static const char* kShuffle = "aeiounrstlmdcp";
        size_t i = 0, n = 0;
        double cx = x;
        const std::string& line = lines[0];
        bool turning = false;
        while (i < line.size()) {
          size_t st = i;
          unsigned char c0 = (unsigned char)line[i];
          i += c0 < 0x80 ? 1 : c0 < 0xE0 ? 2 : c0 < 0xF0 ? 3 : 4;
          std::string ch = line.substr(st, i - st);
          int cw = text_w(ch, s);
          double settle = 0.05 + 0.035 * n++;
          if (ch != " " && ft < settle) {
            turning = true;
            int beat = (int)(ft * 30) + (int)n * 7;
            std::string fake(1, kShuffle[beat % 14]);
            text(T.c, fake, (int)cx + (cw - text_w(fake, s)) / 2, lift + 3 * s, s, p.dim);
          } else {
            int drop = (int)std::lround((1 - clamp01((ft - settle) / 0.07)) * 3) * (int)s;
            text(T.c, ch, (int)cx, lift + 3 * s - drop, s, p.fg);
          }
          cx += cw;
        }
        flap_again = true;  // the next frame turns them again
        if (!turning && ft > 0.05 + 0.035 * n + 0.08) flap_t0_ = -10;
      } else {
        for (size_t i = 0; i < lines.size(); ++i) text(T.c, lines[i], x, lift + (3 + 12 * (int)i) * s, s, p.fg);
      }
      x += tw + 4 * s;
      if (ib && toast_icon_after_) T.c.bitmap(ib, x, lift + (body - ib->h * s) / 2 / s * s, s, sign);
      if (toast_btn_) {
        int dx = W - bw;
        T.c.fill(dx, 3 * s + lift, s, body - 6 * s - lift, p.edge);
        // the button reads as a menu's line: its icon dim, its words white, the menus' hover
        // under the pointer
        toast_btn_rect_ = {dx + 2 * s, 2 * s, bw - 4 * s, body - 3 * s};
        if (toast_hot_) T.c.cornered(toast_btn_rect_, s, p.hover, 1.0);
        const Rgb icon_ink = toast_hot_ ? p.fg : p.dim;
        const BitmapDef* fb = bmp(next_toast_ ? "cross" : toast_btn_undo_ ? "reset" : "folder");
        if (!toast_btn_label_.empty()) {
          int bx = toast_btn_rect_.x + 5 * s;
          if (rb) { T.c.bitmap(rb, bx, lift + (body - rb->h * s) / 2 / s * s, s, icon_ink); bx += rbw; }
          text(T.c, toast_btn_label_, bx, lift + 3 * s, s, p.fg);
        } else if (fb)
          T.c.bitmap(fb, toast_btn_rect_.x + (toast_btn_rect_.w - fb->w * s) / 2 / s * s,
                     toast_btn_rect_.y + (toast_btn_rect_.h - fb->h * s) / 2 / s * s, s, icon_ink);
      }
      toast_base_ = T.c;
      toast_dirty_ = flap_again;  // (was reset here: the letters froze mid-turn)
      ++toast_gen_;
      }
    }
    int tx = (w_ - toast_base_.w) / 2 / s * s, ty = kMargin * s + (int)std::lround((1 - ta) * -3) * s;
    {
      // (1.5, 8/12) wide enough to reach the window's buttons (or the back arrow, on the left): under
      // them, as the menus are (in a small window a long name touched them, 1 to 3 px). By the
      // place alone, not by whether they show: a notice that jumped as they came and went would
      // be worse than one a little lower
      const Rect c = in.fullscreen ? Rect{} : chrome_rect().grow(2 * s), b = back_rect().grow(2 * s);
      const bool reach = (c.w > 0 && tx + toast_base_.w > c.x) || tx < b.r();
      if (reach) {
        const int under = (int)(std::ceil((std::max(c.b(), b.b()) + 2 * s) / s) * s);
        ty += std::max(0, under - (int)(kMargin * s));
      }
    }
    if (!reduce_motion() && tt >= 0.14 && tt < 0.22) ty += (int)s;  // (29/11) it lands: an art px past its place, then back
    toast_rect_ = {tx, ty, toast_base_.w, toast_base_.h};
    // what comes next, by itself: a 1 px line inside its foot, as "skip intro"'s, shorter by whole
    // pixels as the film's time runs out (it stands still while the film is paused; none with
    // reduced motion)
    int line = 0;
    const int room = toast_base_.w - 8 * s;
    if (next_toast_ && next_counting_ && !reduce_motion() && in.dur > 0) {
      const double left = std::max(0.0, in.dur - in.time) / std::max(0.1, in.speed);
      line = (int)std::ceil(room / (double)s * std::clamp(left / kNextCount, 0.0, 1.0)) * s;
    } else if (toast_btn_ && !next_toast_ && !reduce_motion() && toast_hold_ > 0) {
      // (29/11) the time it has left to reach for its button
      const double left = tt < 0.14 ? 1.0 : std::clamp(1 - (tt - 0.14) / toast_hold_, 0.0, 1.0);
      line = (int)std::ceil(room / (double)s * left) * s;
    }
    if (line != next_line_) { next_line_ = line; T.lgen = 0; }  // (staged again with it)
    const bool fresh = T.lgen != toast_gen_ || T.la != (int)std::lround(std::clamp(ta, 0.0, 1.0) * 255) || T.c.px.empty();
    restage(T, toast_base_, toast_gen_, ta, tx, ty);
    if (fresh && line > 0) T.c.fill(Rect{4 * s, toast_base_.h - 3 * s, line, s}, p.dim, ta);  // (inside its foot)
  } else if (T.visible) {
    T.visible = false; T.dirty = true; T.lgen = 0; toast_text_.clear();
    toast_btn_ = toast_hot_ = false;
    toast_btn_label_.clear();
    toast_btn_undo_ = toast_sync_ = toast_online_ = toast_account_ = false;
  }

  // "Skip intro": a small plate over the bar's right end (under it when the bar sits at the top),
  // at the bar's resting place, so it stays put as the controls come and go. It shows for the
  // part's first 8 s, then with the controls, and stays while the pointer is on it.
  {
    Layer& SL = layers[L_SKIP];
    double a = 0;
    // after its click: the same picture (no hover redrawn) fades out with the dark passage
    const double gone = now - skip_leave_t0_;
    const bool leaving = skip_i_ < 0 && gone >= 0 && gone < 0.2 && !reduce_motion() && skip_base_.w > 0;
    if (leaving) a = skip_leave_a_ * (1 - ease_out(gone / 0.2));
    if (skip_i_ >= 0) {
      const double since = now - skip_t0_;
      // its first 8 s, counted down by a line along its foot; then it goes
      double first = since < 0 ? 0 : since < 0.22 ? since / 0.22 : since < kSkipFirst ? 1 : since < kSkipFirst + 0.3 ? 1 - (since - kSkipFirst) / 0.3 : 0;
      if (reduce_motion()) first = since >= 0 && since < kSkipFirst ? 1 : 0;
      // after its first 8 s it comes back with the controls when the pointer moves, and leaves
      // again 4 s after the last move even if the controls stay (a paused film keeps them)
      const double idle = now - last_activity();
      const double moved = idle < 4 ? 1 : idle < 4.26 && !reduce_motion() ? 1 - (idle - 4) / 0.26 : 0;
      (void)moved;  // (it no longer comes back with the controls: once its 8 s ran out, it has gone)
      a = skip_hot_ ? std::max(first, since < kSkipFirst + 0.3 ? 1.0 : 0.0) : first;
      a *= ease_out(viewport_vis_.v) * (1 - ease_out(edit_.x)) * (1 - ease_out(pvis_.v));
    }
    skip_alpha_ = a;
    if (a > 0.001) {
      if (leaving) restage(SL, skip_base_, skip_gen_, a, skip_rect_.x, skip_rect_.y);  // (where it was)
      else {
      // its picture: one entry of Cue's own menus (the flat black panel, its stepped corners and
      // edge, a grey icon, the words in lowercase), with the same room around it
      if (skip_dirty_ || skip_base_.w == 0) {
        const str::Id id = skip_kind_ == SkipKind::Recap ? str::player_skip_recap : skip_kind_ == SkipKind::Ending ? str::player_skip_ending
                         : skip_kind_ == SkipKind::Preview ? str::player_skip_preview : str::player_skip_opening;
        const std::string label = tr(id);
        const int W = (9 + 12 + 8) * s + text_w(label, s) + 11 * s, H = 24 * s;
        skip_base_.resize(W, H);
        draw_panel(skip_base_, 0, 0, W / s, H / s, s, kPanelProfile, p.bg, kPanelFill, p.edge, 1.0);
        if (skip_hot_) skip_base_.cornered({3 * s, 3 * s, W - 6 * s, H - 6 * s}, s, p.hover, 1.0);
        const int hy = (H - 12 * s) / 2;
        // ▶▶| on the menus' 12 px icon box: the dock's forward, then the bar of "to the end"
        static const char* kSkip = "#...#....#" "##..##...#" "###.###..#" "########.#" "###.###..#" "##..##...#" "#...#....#";
        skip_base_.cells(kSkip, 10, 7, 10 * s, hy + 2 * s, s, skip_hot_ ? p.fg : p.dim);
        text(skip_base_, label, (9 + 12 + 8) * s, hy + s, s, p.fg);
        skip_dirty_ = false;
        ++skip_gen_;
      }
      const int bx = (int)std::lround(px_.target), by = (int)std::lround(py_.target);
      const bool top = by + dh_ / 2.0 < h_ / 2.0;
      const int m = (int)std::lround(kMargin * s), gap = 6 * s;
      int x = std::clamp(bx + dw_ - skip_base_.w, m, std::max(m, w_ - m - skip_base_.w));
      int y = top ? by + dh_ + gap : by - gap - skip_base_.h;
      x = x / s * s;
      // (it comes in rising 2 px as it shows, like the menus; still with reduced motion)
      if (!reduce_motion() && a < 1) y += (int)std::lround((1 - ease_out(a)) * 2) * s * (top ? -1 : 1);
      y = std::clamp(y, 0, std::max(0, h_ - skip_base_.h)) / s * s;
      skip_rect_ = {x, y, skip_base_.w, skip_base_.h};
      // the countdown: a 1 px line inside its foot, shorter by whole pixels as its first 8 s run out
      // (a still plate when motion is reduced, and none when it came back with the controls)
      const double since = now - skip_t0_;
      const int room = skip_base_.w - 8 * s;
      const int line = !reduce_motion() && since >= 0 && since < kSkipFirst
                           ? (int)std::ceil(room / s * (1 - since / kSkipFirst)) * s : 0;
      if (line != skip_line_) { skip_line_ = line; SL.lgen = 0; }  // (staged again with it)
      const bool fresh = SL.lgen != skip_gen_ || SL.la != (int)std::lround(std::clamp(a, 0.0, 1.0) * 255) || SL.c.px.empty();  // (its pixels copied again)
      restage(SL, skip_base_, skip_gen_, a, x, y);
      if (fresh && line > 0) SL.c.fill(Rect{4 * s, skip_base_.h - 4 * s, line, s}, p.dim, a);
      }
    } else {
      skip_rect_ = {};
      if (SL.visible) { SL.visible = false; SL.dirty = true; SL.lgen = 0; }
    }
  }

  // tiny centred feedback for keyboard actions and skips
  {
    Layer& FL = layers[L_FLASH];
    double ft = now - flash_t0_;
    double fa = ft < 0.07 ? ft / 0.07 : ft < 0.42 ? 1.0 : ft < 0.7 ? 1 - (ft - 0.42) / 0.28 : 0.0;
    if (reduce_motion() && fa > 0) fa = ft < 0.6 ? 1 : 0;
    if (fa > 0 && flash_kind_ > 0) {
      // the keyboard's feedback: white ink with the bar's soft shadow, no box (see flash_kind_)
      const Rgb ink{255, 255, 255};
      const int pad = (int)std::lround(4 * s);
      const double edge = std::max(kMargin * s, w_ * 0.05);
      const double mt = reduce_motion() ? 1.0 : std::clamp(ft / 0.14, 0.0, 1.0);
      if (flash_base_.w == 0 || FL.lgen != flash_gen_ || (flash_kind_ == 1 && mt != flash_mt_)) {
        Canvas& B = flash_base_;
        if (flash_kind_ == 1) {  // play/pause: the bar's glyph, morphing from the other one
          const double cell = transport_cell(s, 1.4);
          const int g = (int)std::ceil(7 * cell);
          B.resize(g + 2 * pad, g + 2 * pad); B.clear_transparent();
          draw_playpause(B, pad, pad, cell, flash_icon_ ? mt : 1 - mt, ink, 1.0);
          if (flash_mt_ >= 0 && FL.lgen == flash_gen_) ++flash_gen_;  // (a new frame of the morph: upload it)
          flash_mt_ = mt;
        } else if (flash_kind_ == 2) {  // "◀◀ 5 s" / "5 s ▶▶"
          const bool back = flash_seek_ < 0;
          const BitmapDef* b = bmp(back ? "rewind" : "forward");
          const double cell = transport_cell(s, 1.2);
          const std::string t = std::to_string(std::abs(flash_seek_)) + " s";
          const int tw = text_w(t, s), bw = b ? (int)std::ceil(b->w * cell) : 0, bh = b ? (int)std::ceil(b->h * cell) : 0;
          const int gap = (int)std::lround(5 * s), th = (int)std::lround(12 * s);
          B.resize(bw + gap + tw + 2 * pad, std::max(bh, th) + 2 * pad); B.clear_transparent();
          const int ty = pad + (std::max(bh, th) - th) / 2;
          const int by = ty + (int)std::lround((kCapTop + 3.5) * s) - bh / 2;  // the arrows on the digits' middle
          const int bx = back ? pad : pad + tw + gap, tx = back ? pad + bw + gap : pad;
          if (b) B.bitmap(b, bx, by, cell, ink);
          text(B, t, tx, ty, s, ink);
        } else {  // the volume: ten blocks of 5 x 2 art px, the level under them
          const double v = std::clamp(flash_vol_, 0.0, kVolMax);
          const std::string t = std::to_string((int)std::lround(v)) + "%";
          const int tw = text_w(t, s), mw = (int)std::lround(5 * s), W = std::max(mw, tw);
          const int H = (int)std::lround((29 + 6 - kCapTop + 12) * s);  // blocks, 6 art px of air, the number
          B.resize(W + 2 * pad, H + 2 * pad); B.clear_transparent();
          const int lit = (int)std::lround(std::min(v, 100.0) / 10);
          for (int i = 0; i < 10; ++i)
            B.fill(pad + (W - mw) / 2, pad + std::lround(i * 3 * s), mw, std::lround(2 * s), ink, 9 - i < lit ? 1.0 : 0.35);
          const Rgb boost{255, 170, 90};  // past 100%: warm, as on the bar
          text(B, t, pad + (W - tw) / 2, pad + (int)std::lround((29 + 6 - kCapTop) * s), s, v > 100 ? boost : ink);
        }
        white_control_shadow(B, 1);
      }
      const int rise = reduce_motion() ? 0 : (int)std::lround((1 - std::min(1.0, ft / 0.12)) * 2) * s;
      double fx = (w_ - flash_base_.w) / 2.0, fy = (h_ - flash_base_.h) / 2.0;
      if (flash_kind_ == 2) fx = flash_seek_ < 0 ? edge - pad : w_ - edge - flash_base_.w + pad;
      if (flash_kind_ == 3) fx = w_ - edge - flash_base_.w + pad;
      restage(FL, flash_base_, flash_gen_, ease_out(fa), (int)(fx / s) * s, (int)(fy / s) * s + rise);
    } else if (fa > 0) {
      if (flash_base_.w == 0 || FL.lgen != flash_gen_) {
        int W = flash_icon_ >= 0 ? 21 * s : text_w(flash_text_, s) + 14 * s, H = 19 * s;
        flash_base_.resize(W, H);
        flash_base_.clear_transparent();
        draw_plate(flash_base_, 0, W, H, s, p);
        if (flash_icon_ >= 0) draw_playpause(flash_base_, 7 * s, 6 * s, s, flash_icon_, p.fg, 1.0);
        else text(flash_base_, flash_text_, 7 * s, 4 * s, s, p.fg);
      }
      int rise = (int)std::lround((1 - std::min(1.0, ft / 0.12)) * 2) * s;
      restage(FL, flash_base_, flash_gen_, ease_out(fa), (w_ - flash_base_.w) / 2 / s * s,
              (h_ - flash_base_.h) / 2 / s * s + rise);
    } else if (FL.visible) { FL.visible = false; FL.dirty = true; FL.lgen = 0; }
  }

  // window controls (own buttons, Omni style), with the rest of the UI
  {
    Layer& WL = layers[L_WIN];
    chrome.s = s;
    chrome.micro = card_ && cmode_ == 2;  // (Micro: the pin and close; full screen stands where the back arrow does)
    chrome.vis.target = (vis_.target > 0 && !in.fullscreen && !sub_drag_) ? 1 : 0;
    if (chrome.vis.v > 0) {
      Rect a = chrome.area(w_);
      std::string sig = std::to_string(a.x) + "|" + std::to_string((int)(chrome.vis.v * 255)) + "|" +
                        std::to_string((int)(chrome.hov[0] * 50)) + std::to_string((int)(chrome.hov[1] * 50)) +
                        std::to_string((int)(chrome.hov[2] * 50)) + std::to_string((int)(chrome.hov[3] * 50)) +
                        (chrome.maximized ? "m" : "") + (chrome.pinned ? "p" : "") + (chrome.micro ? "u" : "");
      if (sig != chrome_sig_ || !WL.visible) {
        chrome_sig_ = sig;
        WL.c.resize(a.w, a.h);
        chrome.draw(WL.c, w_, a.x, a.y);
        WL.x = a.x; WL.y = a.y;
        WL.visible = true;
        WL.dirty = true;
      }
    } else if (WL.visible) { WL.visible = false; WL.dirty = true; chrome_sig_.clear(); }
  }

  // Back to home: icon only, with the same soft hover highlight.
  {
    Layer& BL = layers[L_BACK];
    if (back_vis_.v > 0) {
      double a = ease_out(back_vis_.v), h = ease_out(back_hov_);
      std::string sig = std::to_string((int)(a * 255)) + "|" + std::to_string((int)(h * 50)) + "|" + std::to_string(s) + (in.mini_player ? "m" : "") + (card_ && cmode_ == 2 ? "u" : "");
      if (sig != back_sig_ || !BL.visible) {
        back_sig_ = sig;
        Rect br = back_rect();
        BL.c.resize(br.w, br.h);
        if (h > 0) BL.c.cornered({0, 0, br.w, br.h}, s, p.hover, a * h);
        // the mini player's corner: back to full size (home is a step further, from the full player)
        // (Micro: full screen, as the rascunho; home is a step further, from a larger window)
        action_icon(BL.c, in.mini_player ? "expand" : card_ && cmode_ == 2 ? "fs-enter" : "back", {0, 0, br.w, br.h}, s, mix(p.dim, p.fg, h), a);
        BL.x = br.x; BL.y = br.y;
        BL.visible = true;
        BL.dirty = true;
      }
    } else if (BL.visible) { BL.visible = false; BL.dirty = true; back_sig_.clear(); }
  }

  // timeline tooltip, or the name of a button after 450 ms still (Omni)
  Layer& TP = layers[L_TIP];
  {
    // (1.5) the picture's header button, still under the pointer: what holding it does, on the
    // bar's own plate, over the button (under it when the panel touches the window's top)
    const bool on = panel_ == Panel::Picture && !kb_ && phover_ == 0 && ppart_ == 0 && !rows_.empty() && !rows_[0].parts.empty() &&
                    !in.picture_compare && !pic_solo_ && slider_row_ < 0 && pvis_.v > 0.9;
    if (!on) pic_tip_since_ = -1;
    else if (pic_tip_since_ < 0) pic_tip_since_ = now;
    if (on && now - pic_tip_since_ > tok::tip_delay) {
      const double k = ease_out((now - pic_tip_since_ - tok::tip_delay) / tok::tip_in);
      const std::string label = tr(str::picture_compare);
      const Rect pr = panel_rect(), b = rows_[0].parts[0];
      const int W = text_w(label, s) + 10 * s, H = 16 * s, cue = 4 * s;
      const int at = pr.x + b.cx();
      const int nx = std::clamp(at - W / 2, 0, std::max(0, w_ - W)) / s * s;
      const bool up = pr.y + b.y - H - cue < 0;  // (the caret points up: the plate under the button)
      int ny = up ? pr.y + b.b() + cue : pr.y + b.y - H - cue;
      ny += (int)std::lround((1 - k) * 2 * s) * (up ? -1 : 1);  // slides 2 px of art into place
      const int oy = up ? 3 * s : 0;
      const int caret = std::clamp((at - nx) / s * s, 3 * s, W - 4 * s);
      const std::string sig = "picture|" + label + "|" + std::to_string((int)(k * 20)) + "|" + std::to_string(caret) + (up ? "^" : "v");
      if (sig != tip_text_ || nx != TP.x || ny - oy != TP.y || !TP.visible) {
        tip_text_ = sig;
        TP.c.resize(W, H + 4 * s);
        TP.c.clear_transparent();
        draw_plate(TP.c, oy, W, H, s, p, caret, up);
        text(TP.c, label, 5 * s, oy + 2 * s, s, p.fg);
        TP.c.scale_alpha(k);
        TP.x = nx; TP.y = ny - oy;
        TP.visible = true;
        TP.dirty = true;
      }
      return;
    }
  }
  {
    static const str::Id names[] = {str::kCount, str::tip_volume, str::kCount, str::tip_rewind, str::kCount,
                                    str::tip_forward, str::tip_subtitles, str::tip_audio, str::kCount, str::tip_more};
    bool volbar = vol_drag_ || (hover_ == B_VOLBAR);
    bool btn = (((hover_ > B_NONE && hover_ <= B_MORE) || (hover_ == B_LOOP || hover_ == B_QUEUE || hover_ == B_NEXT || hover_ == B_PREV || hover_ == B_EXPAND || hover_ == B_MINI || hover_ == B_SHUFFLE)) && panel_btn_ != hover_ && !kb_) || volbar;
    double still = vol_drag_ ? 1e9 : now - hover_since_;
    if (btn && still > tok::tip_delay && vis_.v > 0.9) {
      std::string label = volbar ? std::to_string((int)std::lround(in.muted ? 0 : in.volume)) + "%"
                        : tr(hover_ == B_PLAY ? (in.paused ? str::tip_play : str::tip_pause)
                           : hover_ == B_NEXT ? str::queue_next
                           : hover_ == B_PREV ? str::queue_previous
                           : hover_ == B_EXPAND ? str::more_mini_exit
                           : hover_ == B_MINI ? str::more_mini_player
                           : hover_ == B_SHUFFLE ? (in.shuffle ? str::tip_shuffle_on : str::tip_shuffle)
                           : hover_ == B_QUEUE ? str::queue_title
                           : hover_ == B_LOOP ? (in.loop_all && in.queue_active && in.queue.size() > 1 ? str::tip_loop_all
                                                 : in.loop ? (in.queue_active && in.queue.size() > 1 ? str::tip_loop_one : str::tip_loop_on)
                                                 : str::tip_loop)
                           : hover_ == B_FS ? (in.fullscreen ? str::tip_exit_fullscreen : str::tip_fullscreen)
                           : hover_ == B_VOL ? (vol_folded_ ? str::tip_volume : in.muted ? str::tip_unmute : str::tip_mute)
                           : names[hover_]);
      // its key, a shade dimmer after the name (no box: a hint, not another control)
      std::string hint = volbar ? "" : hover_ == B_PLAY ? tr(str::keys_space) : hover_ == B_VOL ? "m" : hover_ == B_CC ? "c"
                       : hover_ == B_QUEUE ? "q" : hover_ == B_LOOP ? "l" : hover_ == B_FS ? "f" : hover_ == B_EXPAND ? "esc"
                       : hover_ == B_NEXT ? "n" : hover_ == B_PREV ? "p" : "";
      if (hover_ == B_MINI) hint = std::string(tr(str::keys_ctrl)) + "+m";
      double k = ease_out((still - tok::tip_delay) / tok::tip_in);
      Rect d = dock_rect(), br;
      for (auto& hb : hots_) if (hb.id == (volbar ? B_VOLBAR : hover_)) br = hb.r;
      if (volbar) {  // the value rides above the handle
        int bw = br.w - 4 * s, fw = (int)std::lround(bw * std::clamp((in.muted ? 0 : in.volume) / kVolMax, 0.0, 1.0) / s) * s;
        br = {br.x + 2 * s + fw - s, br.y, s, br.h};
      }
      // its key as the menus write theirs ("ctrl+o"): dim words after the name
      const int hint_gap = 7 * s;
      const int W = text_w(label, s) + 10 * s + (hint.empty() ? 0 : hint_gap + text_w(hint, s)), H = 16 * s;
      const int cue = 4 * s;  // the caret (3 art px) and an art px of air before what it points at
      int nx = std::clamp(d.x + br.cx() - W / 2, 0, std::max(0, w_ - W)) / s * s;
      bool top = d.y + d.h / 2 < h_ / 2;
      int ny = top ? d.b() + cue : d.y - H - cue;  // (the plate's own place)
      // a bar that fills the window (music's Micro: the controls are a veil over the whole cover)
      // has no outside for the name: it goes over the button (under it are the title and the
      // time), inside the window (it was drawn past the window's edge, where nobody saw it)
      if (ny < 0 || ny + H > h_) {
        top = d.y + br.y - H - cue < 0;
        ny = (int)(top ? std::min<double>(h_ - H, d.y + br.b() + cue) : d.y + br.y - H - cue);
      }
      ny += (int)std::lround((1 - k) * 2 * s) * (top ? -1 : 1);  // slides 2 px of art into place
      const int oy = top ? 3 * s : 0;  // (the caret over the plate when it points up)
      // (1.5, 8/12) never over an open menu or sheet: a button's name is not worth covering the
      // menu's last row (the shortcut sheet's "acertar a legenda" sat under "pausar espaço")
      if (panel_ != Panel::None && pvis_.v > 0.05) {
        const Rect pr = panel_rect(), tr_{nx, ny - oy, W, H + 4 * s};
        if (tr_.x < pr.r() && pr.x < tr_.r() && tr_.y < pr.b() && pr.y < tr_.b()) {
          if (TP.visible) { TP.visible = false; TP.dirty = true; }
          tip_text_.clear();
          return;
        }
      }
      const int caret = std::clamp((d.x + br.cx() - nx) / s * s, 3 * s, W - 4 * s);
      std::string sig = label + "|" + hint + "|" + std::to_string((int)(k * 20)) + "|" + std::to_string(caret) + (top ? "^" : "v");
      if (sig != tip_text_ || nx != TP.x || ny - oy != TP.y) {
        tip_text_ = sig;
        TP.c.resize(W, H + 4 * s);
        TP.c.clear_transparent();
        draw_plate(TP.c, oy, W, H, s, p, caret, top);
        text(TP.c, label, 5 * s, oy + 2 * s, s, p.fg);
        if (!hint.empty()) text(TP.c, hint, 5 * s + text_w(label, s) + hint_gap, oy + 2 * s, s, p.dim);
        TP.c.scale_alpha(k);
        ny -= oy;
        TP.x = nx; TP.y = ny;
        TP.visible = true;
        TP.dirty = true;
      }
      return;
    }
  }
  if (tipvis_.v > 0) {
    // the preview: fades and rises in, glides after the cursor; each picture is one decoded frame
    double k = ease_out(tipvis_.v);
    int fw, fh;
    tip_frame_size(fw, fh);
    const bool frame = fw > 0;
    const bool thumb = frame && thumb_.w > 0;
    // A slow decode may still be showing the previous request. Its label belongs to that
    // picture, never to the cursor's new time (which would promise a frame we do not have).
    if (tip_want()) {
      const double at = thumb ? thumb_t_ : scrubbing_ ? scrub_t_ : time_at(mx_);
      tip_ts_ = fmt_time(at, in.dur >= 3600);
      // the chapter under the pointer, by its number and name, above the time: where a click
      // goes (the picture comes from the nearest keyframe, which may still be in the chapter
      // before; a file with few keyframes kept the first chapter's name across the others)
      const double where = scrubbing_ ? scrub_t_ : time_at(mx_);
      const int k = chapters_shown(in.chapters) ? chapter_at(in.chapters, where) : -1;
      if (k < 0) tip_chapter_.clear();
      else {
        const std::string& name = in.chapters[k].title;
        tip_chapter_ = std::to_string(k + 1) + (name.empty() ? "" : " \xc2\xb7 " + name);
      }
    }
    int W, H;
    tip_size(W, H);
    int pad = frame ? 2 * s : 0;
    Rect dd = dock_rect();
    const int top_inset = (int)(kStrip*s_);
    const bool top = h_ - dd.b() > dd.y - top_inset;
    // (29/11) the plate's own place: a caret of 3 art px and an art px of air from what it points at
    const int cue = 4 * s;
    bool up = top;  // the caret points up (the plate under what it names)
    int ny = top ? dd.b() + cue : dd.y - H - cue;
    ny += (int)std::lround((1 - k) * 3 * s) * (top ? -1 : 1);
    // (the card's compositions whose controls lie over the cover, Micro above all: the bar is the
    // whole window, so "under" or "over" it was the window's foot, on the line and the pointer.
    // The time rides over the line instead, clear of the pointer: 15/11)
    if (card_ && (cmode_ == 1 || cmode_ == 2)) { ny = dd.y + tl_.y - H - 6 * s - (int)std::lround((1 - k) * 3 * s); up = false; }
    // (the wide strip: its bar is the window's whole height too; the time rides just under its
    // line, clear of the window's buttons above it: 28/11)
    if (card_ && cmode_ == 3) { ny = dd.y + tl_.y + 6 * s + (int)std::lround((1 - k) * 3 * s); up = true; }
    const int oy = up ? 3 * s : 0, CH = H + 4 * s;  // the canvas: the plate, its caret and its shadow
    ny = std::clamp(ny - oy, std::min(top_inset, std::max(0, h_ - CH)), std::max(0, h_ - CH));
    int nx = std::clamp((int)std::lround(tipx_.x), 0, std::max(0, w_ - W));
    // the caret on the pointer's place on the line (the mark the bar draws there), within the plate
    const int at = scrubbing_ ? dd.x + tl_.x + shown_tl_px_ : std::clamp(mx_, dd.x + tl_.x, dd.x + tl_.r());
    const int caret = std::clamp((at - nx) / s * s, 3 * s, W - 4 * s);
    std::string sig = tip_ts_ + "|" + tip_chapter_ + "|" + std::to_string(thumb_gen_) + "|" + std::to_string((int)(k * 40)) + "|" +
                      std::to_string(caret) + (up ? "^" : "v") + "|" + std::to_string(in.picture.bright) + "," + std::to_string(in.picture.contrast) +
                      "," + std::to_string(in.picture.color) + (in.picture_compare ? "o" : "");
    if (TP.visible && sig == tip_text_ && nx == TP.x && ny == TP.y && TP.c.w == W && TP.c.h == CH) return;
    if (sig != tip_text_ || TP.c.w != W || TP.c.h != CH) {
      tip_text_ = sig;
      TP.c.resize(W, CH);
      TP.c.clear_transparent();
      draw_plate(TP.c, oy, W, H, s, p, caret, up);
      if (thumb) {
        // Scale only when the picture/geometry changes, never while it simply moves.
        // Keep source pixels small; cached full-window pictures also fit the mini player.
        // A narrow portrait's time label may require a wider card. Fill its image
        // area with a small centred crop instead of adding side letterboxes.
        const int image_x = pad, image_w = W-2*pad;
        int crop_w=thumb_.w,crop_h=thumb_.h;
        if (image_w>fw) {
          const double scale=std::max((double)image_w/thumb_.w,(double)fh/thumb_.h);
          crop_w=std::clamp((int)std::lround(image_w/scale),1,thumb_.w);
          crop_h=std::clamp((int)std::lround(fh/scale),1,thumb_.h);
        }
        const int crop_x=(thumb_.w-crop_w)/2,crop_y=(thumb_.h-crop_h)/2;
        int previous_row = -1;
        for (int y = 0; y < fh; ++y) {
          const int sy = crop_y+y*crop_h/fh;
          uint32_t* dst = TP.c.px.data()+(size_t)(oy+pad+y)*W+image_x;
          if (sy == previous_row) std::copy_n(dst-W, image_w, dst);
          else {
            const uint32_t* src = thumb_.px.data()+(size_t)sy*thumb_.w+crop_x;
            int start = 0;
            for (int sx = 0; sx < crop_w; ++sx) {
              const int end = ((sx+1)*image_w+crop_w-1)/crop_w;
              std::fill(dst+start, dst+end, src[sx]);
              start = end;
            }
          }
          previous_row = sy;
        }
        // (1.5) as the film is shown: its light, contrast and colour ("imagem"; the original while
        // the panel's button is held)
        if (!in.picture.plain() && !in.picture_compare) picture_look(TP.c.px.data() + (size_t)(oy + pad) * W + image_x, W, image_w, fh, in.picture);
      }
      int lw = text_w(tip_ts_, s);
      if (!tip_chapter_.empty()) {
        // the chapter's name in the light ink, the time under it a shade dimmer
        const std::string name = fit_end(tip_chapter_, W - 10 * s, s);
        const int nw = text_w(name, s);
        text(TP.c, name, (W - nw) / 2 / s * s, oy + (frame ? H - 25 * s : 2 * s), s, p.fg);
        text(TP.c, tip_ts_, (W - lw) / 2 / s * s, oy + (frame ? H - 13 * s : 14 * s), s, p.dim);
      } else
      text(TP.c, tip_ts_, (W - lw) / 2 / s * s, oy + (frame ? H - 13 * s : (strip_tag() ? 3 : 2) * s), s, p.fg);
      if (k < 1) TP.c.scale_alpha(k);
    }
    TP.x = nx;
    TP.y = ny;
    TP.visible = true;
    TP.dirty = true;
  } else if (TP.visible) { TP.visible = false; TP.dirty = true; tip_text_.clear(); }
  if (viewport_transition_) {
    for(int i=0;i<L_COUNT;++i) if(i!=L_DOCK && layers[i].visible) {
      layers[i].visible=false; layers[i].dirty=true; layers[i].lgen=0;
    }
  }
}

bool PlayView::tip_want() const {
  return (hover_ == B_TIMELINE || scrubbing_) && panel_ == Panel::None && !viewport_transition_ &&
         vis_.v > 0.5 && in.dur > 0 && mx_ >= 0;
}

void PlayView::tip_frame_size(int& W, int& H) const {
  W = H = 0;
  if (in.audio_only || in.previews_off) return;  // (an empty card waiting for a picture that will not come)
  double aspect = in.preview_aspect > 0 ? in.preview_aspect :
      thumb_slot_h_ > 0 ? (double)thumb_slot_w_/thumb_slot_h_ : 0;
  if (!std::isfinite(aspect) || aspect <= 0) return;
  const Rect dd = dock_rect();
  const int room = std::max(dd.y-(int)(kStrip*s_), h_ - dd.b());
  const int max_w = std::min(thumb_width(), (int)(w_ - 4*s_));
  // Leave space for padding, the time footer, dock gap and entrance motion.
  const int max_h = room - (int)((chapters_shown(in.chapters) ? 36 : 24)*s_);  // (and the chapter's line)
  if (max_w < s_ || max_h < s_) return;
  const double width = std::min((double)max_w, max_h * aspect) * (aspect < 1 ? 0.95 : 1.0);
  W = std::max(1, (int)std::floor(width/s_)) * s_;
  H = std::max(1, (int)std::floor((width/aspect)/s_)) * s_;
}

void PlayView::tip_size(int& W, int& H) const {
  double s = s_;
  int fw, fh;
  tip_frame_size(fw, fh);
  const bool frame = fw > 0;
  int pad = frame ? 2 * s : 0;
  const int time_w = text_w(in.dur >= 3600 ? "0:00:00" : "00:00", s) + 10*s;
  W = frame ? std::max(fw + 2*pad, time_w) : time_w;
  H = frame ? fh + 2 * pad + 14 * s : 16 * s;
  if (!tip_chapter_.empty()) {
    // a line more for the chapter; a little wider for its name, never wider than the window
    // allows (a long name ends in "…")
    H += 12 * s;
    const int name_w = text_w(tip_chapter_, s) + 10 * s;
    W = std::max(W, std::min(name_w, std::max(W, (int)std::min<double>(180 * s, w_ - 4 * s))));
  }
  // (28/11, Biel: the wide strip's time tag a touch larger: a px of art more round its time on
  // every side, the time still in its middle; the type itself only grows in whole steps, a
  // quarter at once)
  if (strip_tag()) { W += 2 * s; H += 2 * s; }
  W = (int)std::ceil(std::ceil(W / s) * s);
  H = (int)std::ceil(std::ceil(H / s) * s);

}

// ── public behaviour ────────────────────────────────────────────────
void PlayView::begin_viewport_transition(double now, bool instant) {
  viewport_transition_=true; viewport_vis_.target=0;
  pending_click_=press_=P_NONE; second_click_=false; last_click_t_=-10;
  close_panel(); pvis_.v=0; tip_on_=false; tipvis_.v=tipvis_.target=0;
  // an open menu leaves with the controls on this very frame, not a frame later over the snap
  for (int id : {L_PANEL, L_TIP}) { Layer& L = layers[id]; if (L.visible) { L.visible = false; L.dirty = true; L.lgen = 0; } }
  prise_.snap(0); closing_rect_ = {};
  hover_=B_NONE; phover_=-1; back_hot_=false; chrome.hot=WindowChrome::None; fila_hot_=-1;
  scrubbing_=vol_drag_=dragging_dock_=drag_pending_=false; ghost_ = -1; update_ghost();
  flash_t0_=-10; activity(now);
  if(reduce_motion() || instant) viewport_vis_.v=0;
}

void PlayView::end_viewport_transition(double now) {
  viewport_transition_=false; viewport_vis_.target=1;
  double x,y;place_target(x,y);px_.snap(x);py_.snap(y);
  // back in with the dock's own entrance: up from 8 px of art on a soft spring
  if(!reduce_motion()){ rise_.snap(8); rise_.target=0; }
  last_vis_target_=1;
  dock_dirty_=panel_dirty_=true; activity(now);
}

void PlayView::reset(double now) {
  sync_signal_shown_ = false;  // (1.5: a new file, a new listening)
  begin_preview(); hover_ = B_NONE; tl_left_at_ = -1;  // (another file: never the last one's picture)
  next_notice("", now);
  close_panel();
  viewport_transition_=false; viewport_vis_.v=viewport_vis_.target=1;
  pvis_.v = 0;
  scrubbing_ = vol_drag_ = dragging_dock_ = drag_pending_ = sub_drag_ = false;
  ghost_ = -1;
  update_ghost();
  press_ = pending_click_ = P_NONE;
  win_drag_ = close_on_release_ = expand_on_release_ = fs_on_release_ = swallow_up_ = second_click_ = false;
  last_click_t_ = -10;
  morph_.snap(in.paused ? 0 : 1);
  edit_.snap(0);
  subtitle_lift_.snap(0); last_lift_ = -1;
  subtitle_dim_.snap(1); last_dim_ = 1;  // (the App starts each file at full colour too)
  style_mix_ = in.controls_free ? 1 : 0; style_motion_.snap(style_mix_); style_animating_ = false;
  layout_dock();
  activity(now);
}

// The song's words. Wide: a column beside the cover, left-aligned and centred on the cover's
// middle, the title at twice the type size when it fits. Tall: centred under the cover. Without
// an artist the title stands alone; without a title the file's own name stands in (set by the
// app). Nothing here reacts to the pointer: it is a caption, not a control.
void PlayView::render_music() {
  const Palette& p = P();
  double s = s_;
  const MusicScene& S = in.music_scene;
  const MusicView V = view();
  // the strip: who alone under the title, without the album (28/11)
  const bool strip = card_ && cmode_ == 3;
  const std::string& who = strip && !in.music_by.empty() ? in.music_by : in.music_artist;
  const bool header = !card_ && list_header_ && list_mix() >= 0.5;
  // music in a roomy window: the cover in the middle, its words under it (a headline there: the
  // title at twice the type, the artist a size up), the list's count on the bar instead
  const bool centre = !card_ && !header && V.frame == MusicFrame::Centre;
  bool beside = !card_ && (V.words_beside() || header);
  int room = std::max((int)(60 * s), header ? list_lay_.words.w : card_ ? card_col_.w
                                     : beside ? std::min(w_ - (int)(2 * kMargin * s), (int)std::lround(scene_words_w(S, V)))
                                              : w_ - (int)(2 * kMargin * s));
  // a picture grown to fill the window may push the words' column past its edge: they end there
  if (beside && !card_ && !header) room = std::max((int)(60 * s), std::min(room, w_ - (int)(kMargin * s) - (int)std::lround(scene_words_x(S, V))));
  // under the cover the words keep to the cover's width (a little past it), so a big window does
  // not get a title wider than the picture it names
  // (1.4.1) unless the title does not fit there even at the type's own size: then it takes the
  // window's width, at that size, before it is cut ("o nome da música cortando": a long title was
  // cut at the cover's width with the window's width free on both sides)
  bool long_title = false;
  if (!beside && !card_) {
    const Rect cv = cover_screen_rect();
    if (cv.w > 0) {
      const int keep = std::max((int)(60 * s), std::min(room, (int)std::lround(centre ? std::max(cv.w * 1.7, 320.0 * s) : cv.w * 1.2)));
      long_title = text_w(in.music_title, s) > keep && room > keep;
      if (!long_title) room = keep;
    }
  }
  // the album's list open beside the centred cover: the words keep to the left half, with the
  // cover (16/11: in the large sizes the title at twice the type ran on under the list)
  if (centre && music_list_beside()) room = std::max((int)(60 * s), std::min(room, w_ / 2 - (int)(2 * kMargin * s)));
  // the title as large as the column allows: twice the type, one and a half, or the type itself
  // (under the cover in a close composition and in the list's header, one and a half at most:
  // the words are a caption there, not a headline)
  double ts = s;
  // (the card too: its column is narrow, a title at twice the type stood far from its artist;
  // not the song's mini player: its column has the room, 9/12, Biel: "o nome da música minúsculo")
  const bool caption = header || (card_ && cmode_ != 5 && cmode_ != 4 && cmode_ != 0) || (!beside && !centre && !card_);
  // (1.5, Biel 10/12: "o título tá gigante, dá pra reduzir uns 5~7%?") the song's mini player: twice
  // the type less a half pixel, the smallest step down on the art grid (10% at 2.5, 8% at 3)
  const bool mini_card = card_ && cmode_ == 0 && in.mini_player && !in.fullscreen;
  auto title_px = [&](double f) { return mini_card && f == 2.0 ? std::max(px_round(s * 1.5), s * 2 - 0.5) : px_round(s * f); };
  for (double f : {2.0, 1.5}) if (!long_title && !(caption && f > 1.5) && text_w(in.music_title, title_px(f)) <= room) { ts = title_px(f); break; }
  // the artist a size up in the card and under the centred cover, when it fits
  double as = s;
  if (centre && text_w(who, px_round(s * 1.25)) <= room) as = px_round(s * 1.25);
  // the strip (28/11): the title at one and a half, the artist a step up, whatever the song (the
  // words do not change size from one song to the next: a long title is cut at its column's end),
  // as long as the column has room for a few words at that size
  if (strip && (strip_line_ || room >= (int)std::lround(100 * s))) { ts = px_round(s * 1.5); as = std::max(s, px_floor(s * 1.25)); }
  // the card: the words keep to the room above the playback (a small card: a size down, then
  // the artist at the type's size, then the title too)
  bool card_link = cmode_ == 0;  // (the small windows' cards: no list line, as the rascunho)
  double list_gap = kCardListGap;
  // (a title larger than the artist sits over its descenders' room; at the same size they keep it)
  // (tall: a headline under the cover, the artist a little apart from it)
  auto card_gap = [&](double t) { return cmode_ == 5 || cmode_ == 4 ? (int)std::lround(3 * s) : strip ? 0 : t > s ? -(int)std::lround(s) : 0; };
  if (card_) {
    auto height = [&](double t, double a, bool l) {
      const int g = card_gap(t);
      int hh = (int)std::lround(12 * t) + (who.empty() ? 0 : g + (int)std::lround(12 * a));
      if (l && in.queue_active && in.queue.size() > 1) hh += (int)std::lround(list_gap * s) + 15 * (int)s;
      return hh;
    };
    while (height(ts, as, card_link) > card_words_h_) {
      // (1.5, 10/12: the song's mini player keeps its title's size, as it had it, over 1.4.2's
      // controls: the list's line comes closer, then goes ("..." has the list too), before the title
      // steps down)
      if (cmode_ == 0 && in.mini_player && list_gap > 8) list_gap = 8;
      else if (cmode_ == 0 && in.mini_player && card_link) card_link = false;
      else if (as > s) as = s;
      else if (ts > s) ts = std::max(s, px_round(ts - s / 2));
      else if (list_gap > 8) list_gap = 8;  // (a small card: the list's line comes closer before it goes)
      else if (card_link) card_link = false;
      else break;
    }
  }
  // the list's header: the words keep to the thumbnail's height (15/11: in a narrow window at a
  // large scale the title at one and a half, the artist and the list's line stood taller than the
  // thumbnail, over and under it, the list's line on the list's first song). The title steps
  // down to the type's size, then the list's line goes (the list it names is open under it)
  if (header && list_lay_.words.h > 0) {
    auto height = [&](double t, bool l) {
      int hh = (int)std::lround(12 * t) + (in.music_artist.empty() ? 0 : (int)std::lround((t > s ? 6 : 3) * s) + (int)std::lround(12 * as));
      if (l) hh += 11 * (int)s + 12 * (int)s + 3 * (int)s;
      return hh;
    };
    if (height(ts, card_link) > list_lay_.words.h) ts = s;
    if (height(ts, card_link) > list_lay_.words.h) card_link = false;
  }
  std::string title = fit_end(in.music_title, room, ts), artist = fit_end(who, room, as);
  // the album's list, one quiet line under the artist: its icon and how many songs it holds
  // (tall compositions open it as the usual popover: there is no column beside the cover)
  const bool has_list = in.audio_only && in.cover_scene && in.queue_active && in.queue.size() > 1 && !centre && card_link;
  std::string link = has_list ? i18n::plural(str::music_tracks, (long long)in.queue.size()) : "";
  int tw = text_w(title, ts), aw = artist.empty() ? 0 : text_w(artist, as);
  // (the list's icon, then a word's space: whole pixels at half-step scales too)
  const int link_ic = (int)std::lround(9 * s), link_tx = (int)std::lround(14 * s);
  int lw = link.empty() ? 0 : link_tx + text_w(link, s);
  int wmax = std::max({tw, aw, lw, 1});
  // (the card: the artist close under its title, over the title's descenders' room, and the
  // list's line well apart: two groups, the song and its album)
  int gap = card_ ? card_gap(ts) : (int)std::lround((ts > s ? 6 : 3) * s);
  int h = (int)std::lround(12 * ts) + (artist.empty() ? 0 : gap + (int)std::lround(12 * as));
  int ly = h + (card_ ? (int)std::lround(list_gap * s) : 11 * (int)s);
  if (!link.empty()) h = ly + 12 * (int)s + 3 * (int)s;
  music_base_.resize(wmax, h);
  music_base_.clear_transparent();
  if (card_ && cmode_ == 0) { card_words_px_ = h; card_cap_px_ = (int)std::lround(kCapTop * ts); }  // (the mini player's block: layout_dock)
  const bool flush = beside || (card_ && (cmode_ == 3 || cmode_ == 4));  // (the strip and the wide and low: from the left, as the rascunho)
  text(music_base_, title, flush ? 0 : (wmax - tw) / 2, 0, ts, p.fg);
  if (!artist.empty()) text(music_base_, artist, flush ? 0 : (wmax - aw) / 2, (int)std::lround(12 * ts) + gap, as, p.dim);
  music_link_local_ = {};
  if (!link.empty()) {
    const bool open = panel_ == Panel::Queue;
    int lx = beside ? 0 : (wmax - lw) / 2;
    Rgb ink = open ? p.fg : link_hot_ ? mix(p.dim, p.fg, .75) : mix(p.faint, p.dim, .7);
    action_icon(music_base_, "queue", {lx, ly, link_ic, (int)std::lround(12 * s)}, s, ink);
    text(music_base_, link, lx + link_tx, ly + (int)s, s, ink);
    // a pixel under the words while the list is open, like the bar's lit buttons
    if (open) music_base_.fill(lx + link_tx, ly + 13 * (int)s, text_w(link, s), (int)s, ink, .5);
    music_link_local_ = {lx - 4 * (int)s, ly - 4 * (int)s, lw + 8 * (int)s, 20 * (int)s};
  }
}

// The album's list can open beside the cover (the words' column) when the composition is wide
// and there is a list: a list of songs belongs with the songs, not over the control bar.
// Music's list never pops up: beside the cover when the words are there, in the card's column,
// and in the close compositions (the cover alone, or the words under it) over the cover, which
// steps back into the dark while it is open (veil)
// music's list is always music's (beside the cover, the card's): empty too, where it ends on its
// line that adds songs ("add tracks, or drop them here"); never the films' popover over a cover
bool PlayView::music_list_ok() const {
  return in.audio_only && in.cover_scene;
}
// one line per song (the card's rows) where the two-line rows and the footer do not fit: the card,
// a strip, a small window
bool PlayView::list_compact() const {
  if (card_) return true;
  if (view().frame == MusicFrame::Centre && !list_over()) return centre_list_area().h < (120 + QueueView::kFooter) * scene_list_scale();
  // two lines a song and the footer wherever they fit (the same list everywhere); one line a song
  // where they do not (a strip, a small window)
  return scene_list_rect().h < (120 + QueueView::kFooter) * scene_list_scale();
}
double PlayView::list_veil() const {
  // (the cover steps aside into the list's header now, nothing is left under the list to dim; a
  // list over the cover without a header, too short a window, still dims it)
  if (!list_over() || list_layout().on) return 0;
  return ease_out(std::clamp(list_k_.x, 0.0, 1.0));
}
// The words' width as the wide composition centres them: with the list open beside them, the
// list's column (the composition glides to make room for it instead of the list popping over)
double PlayView::music_words_w() const {
  if (music_base_.w <= 0 || !view().words_beside()) return -1;
  // (the list beside them: it starts 20 px before the words, for its grips, and is 340 px wide, so
  // it ends 320 px after their line; the group is centred with the list's real end)
  if (panel_ == Panel::Queue && music_list_ok() && !card_) return std::max<double>(music_base_.w, std::lround(320 * s_));
  return music_base_.w;
}
MusicView PlayView::view() const {
  if (in.music_view.f > 0) return in.music_view;
  return music_view(in.music_scene, MusicFrame::Scene, w_, h_, h_);
}
double PlayView::beside_scale() const { return beside_scale_for(view()); }
double PlayView::beside_scale_for(const MusicView& V) const {
  const MusicScene& S = in.music_scene;
  // the card's list is the same list, smaller: in the words' column, a size or two down
  // (the card's list has its own one-line rows, made for its column: they keep the card's type
  // size, the size of the artist under the title, as long as about 120 px of art fit beside it)
  if (card_) return std::max(1.0, std::min(s_, px_floor(card_col_.w / 120.0)));
  double col = V.frame == MusicFrame::Centre ? w_ / 2.0 - 2 * kMargin * s_ : scene_words_w(S, V);
  // the interface's own scale when the column has room for it, else a half step smaller
  return std::min(s_, px_floor(col / 236.0));
}
double PlayView::over_scale() const {
  return std::max(1.0, std::min(s_, px_floor((w_ - 2 * kMargin * s_) / 236.0)));
}
double PlayView::scene_list_scale() const { return !card_ && list_over() ? over_scale() : beside_scale(); }
// the list beside the cover: the card's column, or the words' column of the wide composition
Rect PlayView::beside_list_rect() const { return beside_list_rect_for(view()); }
Rect PlayView::beside_list_rect_for(const MusicView& V) const {
  const MusicScene& S = in.music_scene;
  if (!in.cover_scene || w_ <= 0 || h_ <= 0) return {};
  const Rect cr{V.ox + S.x * V.f, V.oy + S.y * V.f, S.side * V.f, S.side * V.f};
  if (cr.w <= 0) return {};
  if (card_) {
    // the card: the list takes the words' column, from its top to just above the bar (the words
    // step aside while it is open), its grips in the gap beside the cover
    const double qs = beside_scale();
    const int x = card_col_.x - (int)std::lround(9 * qs), top = card_col_.y;
    const int bottom = card_list_bottom_;
    return {x, top, card_col_.r() - x - (int)std::lround(6 * s_), std::max(0, bottom - top)};
  }
  if (V.frame == MusicFrame::Centre) return centre_list_rect();
  if (!V.words_beside()) return {};
  const double qs = beside_scale_for(V);
  // the rows' covers start on the words' line (a row's cover sits 20 px in, after its grip)
  int x = (int)std::lround(scene_words_x(S, V)) - (int)std::lround(20 * qs);
  int w = std::min((int)std::lround(scene_words_w(S, V) + 20 * qs), (int)std::lround(340 * qs));
  w = std::min(w, w_ - x - (int)std::lround(8 * qs));
  int top = cr.y + music_base_.h + (int)std::lround(12 * s_);
  if (!in.fullscreen && x + w > chrome_rect().x) top = std::max(top, chrome_room());
  // (the split composition of a short window: the list may reach past the cover, to the bar or
  // the window's foot, so it holds more than a song and a half)
  int bottom = V.split() ? h_ - (int)std::lround(kMargin * s_) : cr.b();
  Rect d = dock_rect();
  if ((vis_.v > 0 || V.split()) && d.y < bottom + (int)std::lround(8 * s_) && d.r() > x && d.x < x + w) bottom = d.y - (int)std::lround(8 * s_);
  return {x, top, w, std::max(0, bottom - top)};
}
// Centre with the list open: the right half, from under the window's own buttons to above the bar
// (the room it has); the list itself is as tall as its songs, level with the cover and its words
Rect PlayView::centre_list_rect() const {
  Rect a = centre_list_area();
  if (a.w <= 0 || a.h <= 0) return a;
  const double qs = std::max(1.0, beside_scale_for(view()));
  const bool compact = a.h < (120 + QueueView::kFooter) * qs;
  const int lh = std::min(a.h, (int)std::lround(QueueView::bare_height(in.queue.size(), 12, compact) * qs));
  // the middle of the cover and its words, where they stand with the list open
  const MusicScene& S = in.music_scene;
  int top = a.y;
  {
    int bar = h_;
    const Rect d = dock_rect();
    if (d.h > 0 && d.cy() > h_ / 2) bar = d.y;
    const MusicView o = music_view(S, MusicFrame::Centre, w_, h_, bar, music_centre_below(), music_stack_above(), -1, true);
    const double g0 = o.oy + S.y * o.f, g1 = g0 + S.side * o.f + music_centre_below();
    top = (int)std::lround((g0 + g1) / 2 - lh / 2.0);
  }
  top = std::clamp(top, a.y, a.b() - lh);
  return {a.x, top, a.w, lh};
}
Rect PlayView::centre_list_area() const {
  if (w_ <= 0 || h_ <= 0) return {};
  MusicView V = view();
  V.frame = MusicFrame::Centre;  // (its own frame, also before the first framing is made)
  const double qs = std::max(1.0, beside_scale_for(V));
  const int m = (int)std::lround(kMargin * s_);
  const int x0 = w_ / 2 + m, x1 = w_ - 2 * m;
  const int w = std::min(x1 - x0, (int)std::lround(420 * qs));
  const int top = in.fullscreen ? (int)std::lround(std::max(kMargin * s_, h_ * 0.06)) : std::max(chrome_room(), (int)std::lround(h_ * 0.06));
  int bottom = h_ - m;
  const Rect d = dock_rect();
  if (d.h > 0 && d.cy() > h_ / 2) bottom = d.y - (int)std::lround(12 * s_);
  return {x0 + (x1 - x0 - w) / 2, top, w, std::max(0, bottom - top)};
}

// over the cover: a centred column from under the window's own buttons to just above the bar
Rect PlayView::over_list_rect() const {
  if (cover_screen_rect().w <= 0) return {};
  const double qs = over_scale();
  const int w = std::min(w_ - (int)std::lround(2 * kMargin * s_), (int)std::lround(380 * qs));
  const int top = in.fullscreen ? (int)std::lround(kMargin * s_) : std::max(chrome_room(), (int)std::lround(kMargin * s_));
  const Rect d = dock_rect();
  const int bottom = d.h > 0 && d.cy() > h_ / 2 ? d.y - (int)std::lround(8 * s_) : h_ - (int)std::lround(kMargin * s_);
  return {(w_ - w) / 2, top, w, std::max(0, bottom - top)};
}
// Where music's list goes: beside the words when their column holds it (two lines a song, or one
// in a strip), otherwise over the cover. Never a popup.
bool PlayView::list_over() const {
  if (card_ || !in.audio_only || !in.cover_scene) return false;
  if (in.music_view.frame == MusicFrame::Centre) {
    // the right half: two lines a song and the list's footer
    const Rect r = centre_list_area();
    const double qs = beside_scale_for(view());
    return !(qs >= 1 && r.w >= 200 * qs && r.h >= (120 + QueueView::kFooter) * qs);
  }
  // judged on the composition the window is gliding to (with the list's room), so the list does
  // not start over the cover and jump beside it when the glide lands
  const MusicView V = target_view();
  if (!V.words_beside()) return true;
  const Rect r = beside_list_rect_for(V);
  const double qs = beside_scale_for(V);
  if (qs < 1) return true;
  if (V.split()) return !(r.w >= 110 * qs && r.h >= 46 * qs);
  return !(r.w >= 200 * qs && r.h >= (120 + QueueView::kFooter) * qs);
}
Rect PlayView::scene_list_rect() const {
  if (card_ || !list_over()) return beside_list_rect();
  const ListLayout L = list_layout();
  return L.on ? L.list : over_list_rect();
}
PlayView::ListLayout PlayView::list_layout() const {
  ListLayout L;
  if (card_ || panel_ != Panel::Queue || !music_list_ok() || !list_over() || w_ <= 0 || h_ <= 0 || dh_ <= 0) return L;
  const double qs = over_scale();
  const int m = (int)std::lround(kMargin * s_);
  // the column: the list's own width (a little wider in a roomy window), centred
  const int cw = std::min(w_ - 2 * m, (int)std::lround(400 * qs));
  const int x0 = (w_ - cw) / 2;
  const int top = in.fullscreen ? m : std::max(chrome_room(), m), bottom = h_ - (int)std::lround(std::max(kMargin * s_, h_ * 0.06));
  // the thumbnail: big enough to be the cover still (about a tenth of the height), small enough to
  // leave the list the room
  // (and never shorter than the words beside it, a title and an artist at the type's size: the
  // words are drawn at the bar's scale, larger than the list's in a small window)
  const int T = std::max((int)std::lround(std::clamp((bottom - top) / s_ * 0.13, 40.0, 76.0) * qs), (int)std::lround(28 * s_));
  const int g1 = (int)std::lround(16 * qs), g2 = (int)std::lround(16 * s_);
  const int avail = bottom - top - T - g1 - g2 - dh_;
  const size_t n = in.queue.size();
  const double two = QueueView::bare_height(n, 12, false) * qs, one = QueueView::bare_height(n, 12, true) * qs;
  if (avail < 2 * QueueView::kRowCompact * qs) return L;  // too short for a header and a list: over the cover, dimmed
  const bool compact = avail < (120 + QueueView::kFooter) * qs;
  const int lh = std::max(0, std::min(avail, (int)std::lround(compact ? one : two)));
  const int total = T + g1 + lh + g2 + dh_;
  const int y0 = top + (int)std::lround(std::max(0, bottom - top - total) * 0.42);  // a little above the middle
  const int inset = (int)std::lround((compact ? 9 : 20) * qs);  // where the rows' covers start
  L.on = true;
  L.thumb = {x0 + inset, y0, T, T};
  const int wx = L.thumb.r() + (int)std::lround(14 * qs);
  L.words = {wx, y0, std::max(0, x0 + cw - wx - (int)std::lround(8 * qs)), T};
  L.list = {x0, y0 + T + g1, cw, lh};
  L.bar_y = L.list.b() + g2;
  list_lay_ = L;
  return L;
}
// the wide composition as App frames it now that the words (or the list) have their width
MusicView PlayView::target_view() const {
  const MusicView V = view();
  if (V.frame != MusicFrame::Scene || V.split() || in.music_view.f <= 0) return V;
  int top = h_;
  const Rect d = blur_cloud().controls;
  if (d.h > 0 && d.cy() > h_ / 2) top = d.y;
  MusicView t = music_view(in.music_scene, MusicFrame::Scene, w_, h_, top, -1, 0, music_words_w());
  return t.split() ? V : t;
}
bool PlayView::scene_list() const {
  if (panel_ != Panel::Queue || !music_list_ok()) return false;
  // beside the cover and in the card the list is part of the words (they must be up); over the
  // cover it needs only the scene itself
  const bool over = list_over();
  // (the words' place, not the words themselves: they step out while a song changes, and the
  // list stays where it is meanwhile; it used to become the films' popover for that moment, in the
  // card over the turning cover)
  const bool words_place = in.cover_scene && !viewport_transition_ && (card_ || list_header_ || view().frame != MusicFrame::Cover);
  if ((card_ || !over) ? !words_place : viewport_transition_) return false;
  if (over) return over_list_rect().h > 0;  // over the cover: always (one line a song in a small window)
  Rect r = scene_list_rect();
  double qs = scene_list_scale();
  // (the card: two songs, scrolled; beside the cover: two songs and the list's footer)
  const bool compact = list_compact();
  // (a short list asks only for its own height: an empty one is its line that adds songs)
  const int need = std::min(compact ? 46 : 120 + QueueView::kFooter, QueueView::bare_height(in.queue.size(), 12, compact));
  return qs >= 1 && r.w >= (compact ? 110 : 200) * qs && r.h >= need * qs;
}

// "a seguir · Next song": a small pill, the type's own size, a skip mark before the words.
static void draw_next_pill(Canvas& c, const std::string& label, double s) {
  const Palette& p = P();
  int tw = text_w(label, s), W = tw + 31 * (int)s, H = 19 * (int)s;
  c.resize(W, H);
  c.clear_transparent();
  draw_panel(c, 0, 0, W / s, H / s, s, {1}, p.tip_bg, 0.92, p.edge, 1.0);
  c.bitmap(bmp("next-file"), 9 * (int)s, (H - 5 * (int)s) / 2 / div_px(s) * (int)s, s, p.dim);
  text(c, label, 22 * (int)s, (H - 12 * (int)s) / 2 + (int)s, s, p.fg);
}

std::string PlayView::online_label(size_t i) const {
  if (i >= in.online.size()) return {};
  const auto& v = in.online[i];
  std::string label = v.label.empty() ? i18n::format(str::online_version, {{"n", std::to_string(v.number)}}) : v.label;
  // still two alike (the same group too): the word for the deaf tells them apart
  if (v.hearing) for (size_t j = 0; j < in.online.size(); ++j)
    if (j != i && in.online[j].label == v.label && !v.label.empty()) { label += " \xc2\xb7 " + std::string(tr(str::online_hearing)); break; }
  return label;
}

std::string PlayView::online_word(size_t i) const {
  if (i >= in.online.size()) return {};
  const int tag = in.online[i].tag;
  return tag == 1 ? tr(str::online_your_file) : tag == 2 ? tr(str::online_most) : tag == 3 ? tr(str::online_ai) : "";
}

void PlayView::changed(double now) {
  update_skip(now);
  // the chapters' list follows the film: the mark moves on with it, a new list replaces it, and
  // a file without chapters closes it
  if (panel_ == Panel::Chapters) {
    if (!chapters_shown(in.chapters)) close_panel();
    else if (chapter_at(in.chapters, in.time) != chapters_built_k_ || chapters_rev_built_ != in.chapters_revision) {
      build_rows(); layout_rows(); panel_dirty_ = true;
    }
  }
  if(queue_count_seen_!=in.queue.size()) {
    queue_count_seen_=in.queue.size();queue_mark_.target=in.queue.empty()?0:1;dock_dirty_=true;
  }
  // the dock re-renders only when something visible on it changed
  bool hours = in.dur >= 3600;
  if (in.controls_free != layout_free_) {
    style_motion_.to(in.controls_free ? 1 : 0, .32);
    style_animating_ = !style_motion_.settled();
    layout_free_ = in.controls_free;
    if (!style_animating_) { style_mix_ = in.controls_free ? 1 : 0; resize(w_, h_, s_); }
    dock_state_valid_ = false;
  }
  int speed_w = text_w(speed_plain(in.speed), 1);  // the speed slot hugs its words
  // (never while the speed panel is open: its button must not slide under the slider)
  bool speed_moved = speed_w != layout_speed_w_ && panel_ != Panel::Speed;
  if (hours != layout_hours_ || in.audios.size() != layout_audio_count_ || speed_moved || layout_speed_w_ < 0 || layout_queue_!=in.queue_active||layout_next_!=(in.queue_active||in.audio_only)||layout_ends_!=((in.has_prev?1:0)|(in.has_next?2:0))||
      layout_music_!=in.audio_only||layout_cc_!=(!in.audio_only||!in.subs.empty())||
      // (the small windows' compositions: laid out again when the app's frame asks for another one,
      // or the tall window's queue comes or goes; never again and again for the same one)
      cmode_!=card_mode_for()||(cmode_==5&&layout_fila_!=(in.queue_active&&in.queue.size()>1))||
      (cmode_==3&&layout_strip_spec_!=strip_spectrum())||  // (the strip: a song with a cover after one without)
      (cmode_==3&&layout_strip_words_!=in.music_title+"\n"+(!in.music_by.empty()?in.music_by:in.music_artist))||  // (and its words: the wide strip's line starts after them)
      music_compact_!=(in.audio_only&&((in.mini_player&&!in.fullscreen)||cmode_>0||(in.cover_scene&&music_frame_stacked(view().frame)&&!mini_)))||
      (in.audio_only&&layout_frame_!=(int)view().frame)||layout_scene_!=in.cover_scene||
      layout_badge_!=(in.audio_only&&!mini_&&in.queue_active&&in.queue.size()>1?(int)queue_badge_text(in.queue.size()).size():0)) {
    const double mw = in.audio_only ? 1 : 0;
    if (!music_w_init_ || vis_.v <= 0) { music_w_init_ = true; music_w_motion_.snap(mw); music_w_ = mw; }
    else if (std::fabs(music_w_motion_.target - mw) > 1e-6) music_w_motion_.to(mw, .34);
    layout_speed_w_ = speed_w;
    const double was_tx = px_.target, was_ty = py_.target;
    layout_dock();
    // the bar's width changed in place (a song's framing, a button more or less): centred stays
    // centred. (17/11: it used to keep its old left edge for a frame and glide from there, so its
    // right edge, and a menu hanging from it, jumped in and slid back out: "limpar fila" with the
    // background on. Now its place moves with its size at once, and a glide already going on keeps
    // going from where it was, relative to the new place)
    if (!dragging_dock_) {
      double tx, ty;
      place_target(tx, ty);
      if (vis_.v <= 0.01) { px_.snap(tx); py_.snap(ty); }
      else { px_.x += tx - was_tx; py_.x += ty - was_ty; px_.target = tx; py_.target = ty; }
    }
    dock_dirty_ = true;
  }
  morph_.target = in.paused ? 0 : 1;
  // Compare display values directly. Formatting and allocating strings at video
  // frame rate used to happen even when the displayed second/pixel was unchanged.
  double shown = scrubbing_ ? scrub_t_ : in.time;
  if (!std::isfinite(shown) || shown < 0) shown = 0;
  double duration = std::isfinite(in.dur) && in.dur > 0 ? in.dur : 0;
  double f = duration > 0 ? clamp01(shown / duration) : 0;
  int played = (int)std::lround(tl_.w * f / s_) * s_;
  std::array<int64_t, 18> state{(int64_t)in.chapters_revision, (int64_t)shown, played, (int64_t)duration, (int)in.volume,
      in.muted, in.fullscreen, in.sub_visible, in.sid, (int64_t)in.audios.size(),
      (int64_t)std::lround(in.speed * 100),
      (in.controls_free ? 0 : (in.accent.r >> 3) << 10 | (in.accent.g >> 3) << 5 | (in.accent.b >> 3)),
      in.controls_free ? 0 : (int)(in.accent_k * 32), hours, in.audio_only, in.controls_free, (int64_t)in.loop | (int64_t)in.loop_all << 1 | (int64_t)(in.queue.size() > 1) << 2 | (int64_t)in.shuffle << 3, in.ended};
  if (!dock_state_valid_ || state != dock_state_) {
    dock_state_ = state;
    dock_state_valid_ = true;
    ++dock_revision_;
    dock_dirty_ = true;
  }
  if (panel_ == Panel::Queue && scene_list()) {
    // music's list follows the composition (a glide, a centred group that moved): its width is
    // the room it has now, not the room it had when it opened
    const Rect r = scene_list_rect();
    if (r.w > 0 && (r.w != pw_ || r.h != list_room_h_)) { list_room_h_ = r.h; layout_rows(); }
  }
  if (panel_ != Panel::None) {
    // the panel is rebuilt only if something it shows changed (never on every tick of the clock)
    std::string ps = std::to_string(in.sid) + "|" + std::to_string(in.aid) + "|" + std::to_string(in.subs.size()) + "|" +
                     (in.amix ? "m" : "") + (undo_ok_ ? "u" : "") + [&] { std::string m; for (auto id : in.amix_ids) m += std::to_string(id) + ","; return m; }() + "|" +
                     std::to_string(in.audios.size()) + "|" + fmt_delay(in.sub_delay) + (in.sub_visible ? "v" : "") +
                     std::to_string((int)in.kind) + (in.style == in.default_style ? "d" : "") +
                     (in.controls_free ? "F" : "B") + (in.ambient ? "A" : "") + (in.home_covers ? "H" : "") + (in.audio_only ? "a" : "v") + std::to_string(in.ui_scale) + speed_label(in.speed);
    ps+="|tracks:"+std::to_string(in.tracks_revision)+"|ch:"+std::to_string(in.chapters_revision);
    ps += "|look:" + std::to_string(in.music_look) + (in.music_mono ? "m" : "c") + (in.cover_tilt ? "t" : "s") + (in.chapters_on ? "c" : "n");  // the picture menu's choices, chapters
    // what the bar handed to "..." (and their state), the mini player and smoothing
    ps += "|fold:" + std::to_string(overflow_) + (mini_ ? "M" : "") + (in.mini_player ? "P" : "") + (in.smooth_available ? "S" : "") + (in.smooth_motion ? "1" : "0") + (in.even_volume ? "E" : "e") + std::to_string(in.even_where) +
          "|on:" + std::to_string(in.online_available) + std::to_string(in.online_auto) + std::to_string((int)in.online_state) +
          [&] { std::string o; for (auto& v : in.online) o += v.label + (v.chosen ? "*" : "") + std::to_string(v.tag) + ","; return o; }() +
          (in.loop ? "L" : "") + (in.loop_all ? "A" : "") + std::to_string(in.queue.size() > 1) + (in.fullscreen ? "F" : "") +
          (in.auto_next ? "N" : "n");  // (1.5, 7/12: the phone turns auto-play on and off too; the switch in "a seguir" follows)
    if (panel_ == Panel::Volume || mini_) ps += "|vol:" + std::to_string((int)std::lround(in.volume)) + (in.muted ? "m" : "");
    if (panel_ == Panel::FileInfo) ps += "|info:" + std::to_string(in.file_info_revision);
    if(panel_==Panel::Queue)ps+="|q:"+std::to_string(in.queue_revision)+(in.paused?"p":"r")+std::to_string(in.queue_next_id);
    ps += "|up:" + in.update_label + (in.update_ready ? "!" : "") + "|" + in.update_reply;
    ps += "|lang:" + std::to_string(in.language) + ":" + std::to_string(i18n::revision());
    ps += "|sub:" + std::to_string(in.sub_selection.shown(in.sid));
    ps += "|ms:" + std::to_string(in.mini_sub_size);
    ps += "|sync:" + std::to_string(in.sub_sync_mode) + std::to_string(in.sub_sync_phase);
    // (1.5, Biel 5/12: "o login não funcionou", "a animação do entrando está bugada") the account's
    // answer was not in this list: the page stayed on "entrando…", its light stopped, and the
    // refusal was never said (typing again cleared it before it showed). Its state, its wait, the
    // name signed in, the day's limit and Caps Lock rebuild the page now
    ps += "|acc:" + std::to_string((int)in.account_state) + ":" + std::to_string(in.account_wait_s) + ":" + in.account_name +
          (in.online_limit ? "l" : "") + (in.caps_lock ? "C" : "");
    if (panel_ == Panel::SubMini && (!in.mini_player || card_ || in.fullscreen)) close_panel();
    if (panel_ == Panel::Queue && film_mini()) close_panel();  // (up next stays with the full player)  // (the mini player's own: it goes with it)
    if (panel_ == Panel::Chapters && mini_) close_panel();  // (the mini player's menu stays short: no long list over a small picture)
    if (panel_ != Panel::None && ps != panel_sig_) {
      panel_sig_ = ps;
      build_rows();
      layout_rows();
      sw_.target = switch_on() ? 1 : 0;
      for (auto& r : rows_) if (r.k == RK::Toggle && r.id < (int)tsw_.size()) tsw_[r.id].target = r.checked ? 1 : 0;
      if (pfocus_ >= (int)rows_.size()) pfocus_ = -1;
    }
  }
}

void PlayView::activity(double now) { last_activity_ = now; vis_.target = 1; still_x_ = -1; }

int PlayView::cursor_kind() const {
  if (link_hot_ && music_link_.w > 0) return 1;
  if (fila_hot_ >= 0) return 1;
  if ((panel_ == Panel::About || panel_ == Panel::Online || panel_ == Panel::Account) && phover_ >= 0 && phover_ < (int)rows_.size() && (rows_[phover_].k == RK::Credit || (rows_[phover_].k == RK::Contacts && ppart_ >= 0))) return 1;
  // (the hand that grabs: only for a file's row held or dragged; a click on auto-play, "+ arquivos",
  // the close or the scroll bar keeps the arrow. Biel, 6/12)
  if(panel_==Panel::Queue&&(queue_view_.dragging()||queue_view_.held_row()))return 3;
  if(panel_==Panel::Queue&&queue_view_.over_grip())return 2;
  if (sub_drag_ || press_ == P_SUB) return 3;
  if (sub_hover_ && panel_ == Panel::None) return 2;
  return 0;
}

void PlayView::flash(const std::string& t, double now) {
  // over the dock the result is already visible; elsewhere a quiet echo in the middle
  // (music, 17/11: no sign of any kind, Biel; the bar and the card say it. Films keep theirs)
  if (in.audio_only) return;
  flash_text_ = t;
  flash_icon_ = -1;
  flash_kind_ = 0;
  flash_t0_ = now;
  ++flash_gen_;
}

void PlayView::flash_seek(int sec, double now) {
  // (music: no sign for a jump, 16/11; the time and the line on the bar say it)
  if (in.audio_only) return;
  // (17/11: the bar's ⏪ ⏩ keep their sign under the pointer too: their icon does not say how far
  // they go, the sign does, and it adds up the clicks that follow. Play/pause shows none: see bar_press_)
  // keys that follow while the sign is up add up (5 s, 10 s...); the other way starts again
  const bool going = flash_kind_ == 2 && now - flash_t0_ < 0.6 && (flash_seek_ < 0) == (sec < 0);
  flash_seek_ = going ? flash_seek_ + sec : sec;
  flash_kind_ = 2;
  flash_t0_ = now;
  ++flash_gen_;
}

void PlayView::flash_volume(double v, double now) {
  if (in.audio_only) return;  // (music: no sign, 17/11; see flash)
  flash_vol_ = v;
  flash_kind_ = 3;
  flash_t0_ = now;
  ++flash_gen_;
}

void PlayView::flash_pause(bool paused, double now) {
  // (music, in every size: no sign for play and pause, 16/11. The song's mini player never had
  // one: its own play button says it, under the pointer. Films keep it: the picture is all there is)
  if (in.audio_only) return;
  if (bar_press_) return;  // (17/11: the bar's button under the pointer already says it)
  flash_text_.clear();
  flash_icon_ = paused ? 1 : 0;  // Feedback describes the action just performed: pause or play.
  flash_kind_ = 1;
  flash_mt_ = -1;
  flash_t0_ = now;
  ++flash_gen_;
}

void PlayView::set_thumb(const std::vector<uint32_t>& px, int w, int h, double t) {
  if (w <= 0 || h <= 0) {
    thumb_ = Canvas{}; thumb_slot_w_ = thumb_slot_h_ = 0; thumb_t_ = -1;
    tip_text_.clear(); ++thumb_gen_; return;
  }  // new file
  if (px.size() < (size_t)w * h) return;
  // Keep the small source, not a display-sized copy tied to a previous window scale.
  thumb_.w = w;
  thumb_.h = h;
  thumb_slot_w_ = thumb_.w; thumb_slot_h_ = thumb_.h;
  thumb_.px.assign(px.begin(), px.begin() + (size_t)w*h);
  thumb_t_ = t;
  ++thumb_gen_;
  tip_text_.clear();  // forces the preview tooltip to redraw
}

void PlayView::begin_preview() {
  ++preview_epoch_;
  last_preview_req_ = -100;  // re-entering the same pixel must request its cached frame too
  wait_thumb();
}

void PlayView::wait_thumb() {
  // Retain the small display allocation for the next cache hit, but none of its old pixels.
  thumb_.px.clear(); thumb_.w = thumb_.h = 0; thumb_t_ = -1;
  tip_text_.clear(); ++thumb_gen_;
}

bool PlayView::show_thumb(const std::vector<uint32_t>& px, int w, int h, double t, uint64_t epoch) {
  if (!preview_active() || epoch != preview_epoch_) return false;
  set_thumb(px, w, h, t);
  return true;
}

bool PlayView::dragging() const {
  return cc_drag_ || (panel_==Panel::Queue&&queue_view_.held()) || scrubbing_ || vol_drag_ || dragging_dock_ || drag_pending_ || sub_drag_ || slider_row_ >= 0 ||
         press_ != P_NONE || win_drag_;
}

void PlayView::handoff_window_drag(double now) {
  win_drag_ = false;
  press_ = P_NONE;
  swallow_up_ = true; // a late release from the video child is not a click to pause
  last_click_t_ = -10;
  pending_click_ = P_NONE;
  second_click_ = false;
  activity(now);
}

bool PlayView::sub_draggable() const {
  return in.sid != 0 && in.sub_visible && in.sub_shown && in.kind != SubKind::Bitmap &&
         style_caps(in.style, in.kind).position;
}

void PlayView::begin_sub_edit(double /*now*/) {
  if (sub_drag_) return;
  act(PA::SubEdit, 1);
  hover_ = B_NONE;
  tip_text_.clear();
  dock_dirty_ = true;
}

// Repeat: off, then the whole list (when there is one), then just this one, then off again.
// Without a list it is simply on and off.
void PlayView::drag_files(bool over, double now) {
  if (over) {
    if (!in.audio_only) return;
    if (panel_ != Panel::Queue) { open_panel(Panel::Queue, B_QUEUE, now); drop_opened_ = true; }
    queue_view_.set_dropping(true);
  } else {
    queue_view_.set_dropping(false);
    if (drop_opened_ && panel_ == Panel::Queue) close_panel();
    drop_opened_ = false;
  }
  panel_dirty_ = true;
  activity(now);
}

void PlayView::toggle_loop(double now) {
  const bool list = in.queue_active && in.queue.size() > 1;
  int mode = in.loop ? 2 : in.loop_all && list ? 1 : 0;
  int next = list ? (mode + 1) % 3 : (mode ? 0 : 2);
  in.loop = next == 2; in.loop_all = next == 1;
  act(PA::Loop, next);  // 0 off, 1 the list, 2 this one
  if (vis_.v < 0.5)
    flash(tr(next == 0 ? str::flash_loop_off : next == 1 ? str::flash_loop_all : list ? str::flash_loop_one : str::flash_loop_on), now);
  dock_dirty_ = true;
}

bool PlayView::pinned() const {
  // music hides its bar like a film; only a song without a picture keeps it (nothing else to see)
  // (stacked music keeps it: the bar is part of the composition, under the cover's words)
  return (in.audio_only && !in.cover_scene) || stack_ || (card_ && cmode_ != 2) || in.ended || scrubbing_ || vol_drag_ || dragging_dock_ || drag_pending_ || sub_drag_ || panel_ != Panel::None ||
         slider_row_ >= 0 || hover_ != B_NONE || kb_ || back_hot_;
}

void PlayView::toast(const std::string& t, const char* icon, double now, bool icon_after) {
  next_toast_ = false;
  next_counting_ = false;
  toast_text_ = t;
  toast_icon_ = icon;
  toast_icon_after_ = icon_after;
  toast_t0_ = now;
  toast_dirty_ = true;
  toast_btn_ = toast_hot_ = false;
  toast_btn_label_.clear();
  toast_btn_undo_ = toast_sync_ = toast_online_ = toast_account_ = false;
  toast_resume_ = false;
  toast_chapter_ = false;
  toast_hold_ = 1.1;
}

// (1.5) the sync's sign: listening (the stretches, not the whole film in the background) for 2 s
// or more, its menu closed, not the mini player
bool PlayView::sync_signal_on(double now) const {
  return in.sub_sync_phase == 1 && in.sid > 0 && !in.audio_only && !in.mini_player && panel_ != Panel::CC &&
         now - in.sub_sync_since >= kSyncSignalAfter;
}

void PlayView::sync_signal_end(double now) {
  (void)now;
  sync_signal_shown_ = false;
  dock_dirty_ = true;  // (the button back to its own colour)
}

void PlayView::open_settings_over_home(const Rect& anchor, double now, bool beside, const Rect& column) {
  anchor_ = anchor;
  anchor_beside_ = beside;
  column_ = beside ? Rect{} : column;
  activity(now);
  anchored_ = true;  // (before: Settings over the home has its own rows, its two pages first)
  open_panel(Panel::Settings, B_NONE, now);
  anchored_ = true;  // (after too: open_panel keeps it, close_panel clears it)
  demo_ = D_VIDEO;   // (nothing plays: the first row's picture, whatever played last)
  layout_rows();
}

// the home was laid out again (the window's size, the interface's size, the language): the panel
// follows the line that opened it and is measured again for the new size
void PlayView::move_over_home(const Rect& anchor, bool beside, const Rect& column) {
  if (!over_home()) return;
  anchor_ = anchor;
  anchor_beside_ = beside;
  column_ = beside ? Rect{} : column;
  // (1.4.2) decided afresh for the line where it now stands: resize() had already measured it
  // against the line of the old size, and that stale stage (or smaller pixel) stayed
  panel_fit_ = 0;
  if (panel_ == Panel::Settings) { settings_restart(); build_rows(); }
  layout_rows();
  panel_dirty_ = true;
}

void PlayView::resume_notice(double at, double now) {
  toast(fmt_time(at), "resume", now);
  toast_resume_ = true;
  toast_btn_ = true;  // "from the start", a button of its own beside the time (29/11)
  toast_btn_label_ = tr(str::player_from_start);
  toast_hold_ = 3.2;  // time to reach it (the same as the folder's)
}

// "from the start": back to 0:00 through the skip's dark passage; the notice leaves at once (its
// fade begins now, as it looked: the words are not drawn again)
void PlayView::resume_from_start(double now) {
  if (!toast_resume_) return;
  act(PA::SkipPart, 0);
  toast_resume_ = false;
  toast_hot_ = false;  // (no longer held by the pointer; its picture stays as it was)
  toast_hold_ = 0;
  toast_t0_ = now - 0.14;
}

void PlayView::announce_audio(double now) {
  std::string label;
  if (in.amix) {
    std::vector<std::string> names;
    for (auto id : in.amix_ids)
      for (auto& t : in.audios) if (t.id == id) names.push_back(track_label(t, in.audios));
    if (names.size() == 2 && text_w(names[0] + " + " + names[1], 1) < 220) label = names[0] + " + " + names[1];
    else label = i18n::format(str::audio_mixed, {{"n", std::to_string(in.amix_ids.size())}});
  } else {
    for (auto& t : in.audios) if (t.id == in.aid) label = track_label(t, in.audios);
  }
  if (label.empty()) return;
  toast(label, in.amix ? "mixer" : "sound-on", now);
  toast_hold_ = 1.4;
  flap_t0_ = reduce_motion() ? -10 : now;
}

void PlayView::set_next_details(const std::string& name) {
  next_name_=name; next_picture_=Canvas{}; toast_dirty_=true;
}
void PlayView::set_next_picture(const std::vector<uint32_t>& pixels,int w,int h) {
  if(w!=84 || h!=48 || pixels.size()!=84*48) return;
  next_picture_.resize(w,h); next_picture_.px=pixels; toast_dirty_=true;
}
void PlayView::next_notice(const std::string& label, double now, bool counting) {
  // (the mini player shows no notices about what comes next: it just goes on)
  if (label.empty() || (in.mini_player && !in.fullscreen)) { if (next_toast_) { toast_text_.clear(); toast_alpha_ = 0; toast_dirty_ = true; next_toast_ = false; next_counting_ = false; } return; }
  // (the same words again, a second later: nothing to draw anew; the line counts on its own)
  if (next_toast_ && label == toast_text_ && counting == next_counting_) return;
  double started = next_toast_ ? toast_t0_ : now;
  toast(label, "skip-forward", started);
  next_toast_ = true; toast_btn_ = true; toast_hold_ = 12;
  next_counting_ = counting;
}

// Page Up / Page Down: the next chapter, or back to the start of this one (the one before
// when this one began less than 3 s ago, as a disc player does). The jump is exact, like a
// click on the timeline, and a short note says where it went.
double PlayView::chapter_base(double now) const {
  // a press right after another counts from where that jump goes, not from where the film was
  return chap_seek_t_ >= 0 && now - chap_seek_at_ >= 0 && now - chap_seek_at_ < 2.0 ? chap_seek_t_ : in.time;
}
void PlayView::chapter_step(int dir, double now) {
  if (!chapters_shown(in.chapters) || !(in.dur > 0) || !std::isfinite(in.time)) return;
  const double t = chapter_base(now);
  const int k = chapter_at(in.chapters, t), n = (int)in.chapters.size();
  int to;
  if (dir > 0) to = k + 1;
  else to = k < 0 ? 0 : (t - in.chapters[(size_t)k].t > 3.0 ? k : std::max(0, k - 1));
  if (to < 0 || to >= n) return;  // (past the last chapter: nothing further to go to)
  const double at = std::clamp(in.chapters[(size_t)to].t, 0.0, in.dur);
  act(PA::SeekAbsExact, at);
  chap_seek_t_ = at; chap_seek_at_ = now;
  std::string note = i18n::format(str::toast_chapter, {{"n", std::to_string(to + 1)}});
  if (!in.chapters[(size_t)to].title.empty()) note += " \xc2\xb7 " + in.chapters[(size_t)to].title;
  toast(note, nullptr, now);
  toast_chapter_ = true;
}

// (1.5) the first time: a question, so the globe leads and no check mark; its button says yes
// ── (1.5) the person's own OpenSubtitles account ──
void PlayView::wipe_password() { sub_account::wipe(login_pass_); }

int PlayView::password_length() const {
  int n = 0;
  for (unsigned char c : login_pass_) n += (c & 0xC0) != 0x80;
  return n;
}

void PlayView::open_account(double now) {
  if (panel_ == Panel::None) open_panel(Panel::CC, B_CC, now);  // (from the notice: the menu opens where it lives)
  open_panel(Panel::Account, panel_btn_, now);
}

void PlayView::limit_notice(bool again, double now) {
  toast(tr(again ? str::account_again : str::online_limit), "globe", now, false);
  toast_btn_ = true;
  toast_btn_label_ = tr(str::account_go);
  toast_account_ = true;
  toast_hold_ = 6;  // (time to read it and reach for it)
}

void PlayView::type_text(const std::string& utf8, double now) {
  if (!typing() || in.account_state == PlayInput::AccountState::Working) return;  // (locked while signing in)
  std::string& f = login_focus_ == 0 ? login_name_ : login_pass_;
  const size_t cap = login_focus_ == 0 ? sub_account::kMaxName : sub_account::kMaxPassword;
  // (Ctrl+A before: what is typed replaces the field)
  if (login_all_) { if (login_focus_ == 1) wipe_password(); else f.clear(); login_all_ = false; }
  // (1.5, 8/12) the password's room taken once, empty, for the longest it may be: it never grows, so
  // no earlier copy of it is left in freed memory (nor in the string's own small buffer)
  if (login_focus_ == 1 && f.empty() && f.capacity() < sub_account::kMaxPassword) f.reserve(sub_account::kMaxPassword);
  // one line (a paste stops at its first line break), no control characters, whole characters only, capped
  for (size_t i = 0; i < utf8.size();) {
    const unsigned char c = (unsigned char)utf8[i];
    if (c == '\r' || c == '\n') break;
    size_t n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
    if (n == 0 || i + n > utf8.size()) { ++i; continue; }  // (a broken byte: skipped)
    bool whole = true;
    for (size_t k = 1; k < n; ++k) whole = whole && ((unsigned char)utf8[i + k] & 0xC0) == 0x80;
    if (!whole) { ++i; continue; }
    if ((n == 1 && (c < 0x20 || c == 0x7f)) || (n == 2 && c == 0xC2 && (unsigned char)utf8[i + 1] < 0xA0)) { i += n; continue; }
    if (f.size() + n > cap) break;
    f.append(utf8, i, n);
    i += n;
  }
  if (in.account_state == PlayInput::AccountState::Refused || in.account_state == PlayInput::AccountState::Offline ||
      in.account_state == PlayInput::AccountState::Busy || in.account_state == PlayInput::AccountState::Email)
    in.account_state = PlayInput::AccountState::Idle;  // (typing again: the last try's word goes)
  build_rows(); layout_rows(); panel_dirty_ = true;
  activity(now);
}

void PlayView::type_key(const std::string& k, bool shift, double now) {
  if (!typing()) return;
  // (locked while signing in: only Esc, which leaves the page; the answer still comes)
  if (in.account_state == PlayInput::AccountState::Working && k != "esc") return;
  std::string& f = login_focus_ == 0 ? login_name_ : login_pass_;
  if (k == "select-all") {
    login_all_ = !f.empty();
  } else if (login_all_ && (k == "back" || k == "ctrl-back" || k == "delete")) {
    if (login_focus_ == 1) wipe_password();
    else f.clear();
    login_all_ = false;
  } else if (k == "delete") {
    // (the caret is always at the end: nothing after it to erase)
  } else if (k == "back") {
    size_t n = f.size();
    while (n > 0 && ((unsigned char)f[n - 1] & 0xC0) == 0x80) --n;  // (a whole character)
    if (n > 0) --n;
    // (the password: its last character overwritten where it is, no copy of the rest)
    if (login_focus_ == 1) for (size_t k = n; k < f.size(); ++k) ((volatile char*)f.data())[k] = 0;
    f.resize(n);
  } else if (k == "ctrl-back") {
    if (login_focus_ == 1) wipe_password();
    else f.clear();
  } else if (k == "tab") {
    (void)shift;  // (two fields: forward and back are the same)
    login_focus_ = 1 - login_focus_;
  } else if (k == "enter") {
    if (login_focus_ == 0) login_focus_ = 1;
    else if (!login_name_.empty() && !login_pass_.empty() && in.account_state != PlayInput::AccountState::Working &&
             in.account_state != PlayInput::AccountState::Wait)
      try_login();
  } else if (k == "esc") {
    open_panel(Panel::Online, panel_btn_, now);  // (the password wiped on the way out)
    return;
  }
  if (k != "select-all") login_all_ = false;  // (any other key: the selection goes)
  build_rows(); layout_rows(); panel_dirty_ = true;
  activity(now);
}

void PlayView::try_login() { act(PA::AccountLogin); }

void PlayView::take_login(std::string& name, std::string& password) {
  sub_account::wipe(password);
  name = login_name_;
  sending_dots_ = password_length();  // (only how many: the dots stay while it signs in)
  // (the light starts on the word's first letter: from the left edge it took a third of a second to
  // show, and a quick answer only flashed a grey word)
  login_since_ = last_now_ - 0.25 * kShimmer;
  password.swap(login_pass_);  // (the one copy moves; the view's is empty from here on)
  wipe_password();
  in.account_state = PlayInput::AccountState::Working;
  login_focus_ = 1;
  login_all_ = false;
  if (panel_ == Panel::Account) { build_rows(); layout_rows(); panel_dirty_ = true; }
}

void PlayView::online_ask(double now) {
  toast(tr(str::online_ask), "globe", now, false);
  toast_btn_ = true;
  toast_btn_label_ = tr(str::online_ask_button);
  toast_online_ = true;
  toast_hold_ = 4;  // time to read it and reach for it (8 s stayed too long: Biel, 30/11)
}

void PlayView::toast_action(const std::string& t, const std::string& action, double now) {
  toast(t, "check", now, true);
  toast_btn_ = true;
  toast_btn_label_ = action;
  toast_btn_undo_ = action.empty();
  toast_sync_ = true;
  toast_hold_ = 6;  // time to reach for it
}

// One step of the delay (a click, an arrow key, or a held button's repeat): 0.1 s, the number
// ticking a pixel the way it moves
// Back to no delay: the arrow before the minus (or Enter on the row)
void PlayView::delay_reset(double now) {
  if (std::fabs(in.sub_delay) <= 0.0005) return;
  tick_dir_ = in.sub_delay > 0 ? -1 : 1;
  tick_t0_ = now;
  act(PA::SubDelay, -in.sub_delay);
  panel_dirty_ = true;
}

void PlayView::delay_step(int dir, double now) {
  act(PA::SubDelay, 0.1 * dir);
  tick_dir_ = dir;
  tick_t0_ = now;
  panel_dirty_ = true;
}

double PlayView::delay_grow() const {
  if (in.kind == SubKind::Bitmap || reduce_motion()) return 1;
  auto ease = [](double u) { u = std::clamp(u, 0.0, 1.0); return 1 - (1 - u) * (1 - u) * (1 - u); };
  if (in.sub_sync_mode == 1 && delay_out_t0_ >= 0) return 1 - ease((last_now_ - delay_out_t0_) / kDelayRow);
  if (delay_t0_ >= 0) return ease((last_now_ - delay_t0_) / kDelayRow);
  return 1;
}

// The sync line's word, clicked or Enter: "manual" turns to auto (and this film is lined up now),
// "auto" to manual (the automatic leaves the subtitles alone from then on)
void PlayView::toggle_sync_mode(double now) {
  // (1.5, 11/12) the row's coming and going counts from this click: the last frame's time could be
  // seconds old (a paused film draws nothing), and the row came in at no height and stayed so
  last_now_ = std::max(last_now_, now);
  // (the menu keeps hanging over the bar: the delay's row grows it upwards, the switch going up a
  // line with it. 11/12, Biel, on his PC: keeping the switch still grew the menu down over the bar)
  const int to = in.sub_sync_mode == 1 ? 0 : 1;
  act(PA::SubSyncMode, to);
  in.sub_sync_mode = to;
  if (to == 0 && in.sub_sync_phase != 1) in.sub_sync_phase = 0;
  if (to == 0) { delay_t0_ = last_now_; delay_out_t0_ = -1; }  // (the delay's row comes in)
  else { delay_out_t0_ = last_now_; delay_t0_ = -1; }        // (... or closes up and goes)
  build_rows(); layout_rows(); panel_dirty_ = true;
}

void PlayView::toast_folder(const std::string& t, double now) {
  toast(t, "check", now, true);
  toast_btn_ = true;
  toast_hold_ = 3.2;  // time to reach for the folder
}

bool PlayView::toast_hit(int x, int y, bool* on_btn) const {
  if (toast_text_.empty() || toast_alpha_ < 0.5 || !toast_rect_.contains(x, y)) return false;
  if (on_btn) {
    Rect b = toast_btn_rect_;
    b.x += toast_rect_.x; b.y += toast_rect_.y;
    *on_btn = toast_btn_ && b.grow(s_).contains(x, y);
  }
  return true;
}

// The part playing now. A part left by its own skip is not offered again until another begins.
void PlayView::update_skip(double now) {
  int i = in.audio_only || (in.mini_player && !in.fullscreen) || !(in.dur > 0) || scrubbing_ ? -1 : skip_part_at(in.skip_parts, in.time);
  if (i >= 0 && i == skip_left_) i = -1;
  else if (i != skip_left_) skip_left_ = -1;
  const SkipKind k = i >= 0 ? in.skip_parts[i].kind : SkipKind::None;
  if (i == skip_i_ && k == skip_kind_) return;
  skip_i_ = i;
  skip_kind_ = k;
  if (i >= 0) skip_t0_ = now;
  else skip_hot_ = false;
  skip_dirty_ = true;
}

std::string PlayView::offered_skip(double* to) const {
  if (skip_i_ < 0 || skip_i_ >= (int)in.skip_parts.size()) return {};
  if (to) *to = skip_target(in.skip_parts, skip_i_, in.dur);
  switch (skip_kind_) {
    case SkipKind::Recap: return "recap";
    case SkipKind::Ending: return "ending";
    case SkipKind::Preview: return "preview";
    case SkipKind::Opening: return "opening";
    default: return {};
  }
}

void PlayView::skip_now() {
  if (skip_i_ < 0) return;
  const double to = skip_target(in.skip_parts, skip_i_, in.dur);
  skip_left_ = skip_i_;
  skip_i_ = -1;
  // it leaves fading, as it looked at the click (the hover's picture is not redrawn: that and a
  // one-frame disappearance were the blink); drawn again when another part comes
  skip_leave_t0_ = last_now_;
  skip_leave_a_ = skip_alpha_;
  skip_hot_ = false;
  if (to > in.time) act(PA::SkipPart, to);
}

// Micro at rest, as it would be drawn now: the bars' heights (art px, 1..8) and the line's played
// part (px). The bars lean on the song's level, each on its own slow sway, so they move like an
// equalizer without a spectrum of their own; at rest they keep the rascunho's shape
std::array<int, 6> PlayView::micro_rest_now() const {
  static const int still[4] = {3, 7, 5, 2};
  std::array<int, 6> k{still[0], still[1], still[2], still[3], 0, card_cover_.w};
  if (in.music_level >= 0 && !in.paused && !in.ended && !reduce_motion()) {
    static const double pace[4] = {7.3, 5.1, 6.4, 8.7}, lead[4] = {0.0, 1.7, 3.9, 5.2}, reach[4] = {0.7, 1.0, 0.85, 0.6};
    const double L = std::clamp(in.music_level, 0.0, 1.0);
    for (int i = 0; i < 4; ++i) {
      const double v = L * reach[i] * (0.6 + 0.4 * std::sin(in.music_level_t * pace[i] + lead[i]));
      k[i] = std::clamp(1 + (int)std::lround(v * 7), 1, 8);
    }
  }
  const int u = std::max(1, (int)std::lround(s_));
  const double f = in.dur > 0 ? clamp01(in.time / in.dur) : 0;
  k[4] = (int)std::lround(card_cover_.w * f / u) * u;
  return k;
}
bool PlayView::micro_rest_due() const {
  if (!(card_ && cmode_ == 2) || card_cover_.w <= 0 || !in.cover_scene || viewport_transition_ || vis_.v >= 1) return false;
  return micro_rest_now() != rest_key_;
}

// ── tall: the queue under the words ─────────────────────────────────
// One quiet line a song, on no sheet: "queue · N tracks" over a rule, then the songs. The one
// playing: a play mark, its name bright, its length at the right; the others: their number and
// name, dim. A click plays a song (the playing one: pause or play); the wheel moves the list when
// it holds more than fits. (The full list, with its covers, order and removal: the list's key or
// "...", as before)
int PlayView::fila_shown() const {
  if (fila_.h <= 0) return 0;
  return std::max(0, (fila_.h - (int)std::lround(kFilaHead * s_)) / std::max(1, (int)std::lround(kFilaRow * s_)));
}
uint32_t PlayView::fila_playing() const {
  for (const auto& e : in.queue) if (e.current) return e.id;
  return 0;
}
// a new song: its row comes into view (with the one before it, when there is room)
void PlayView::fila_follow() {
  const int n = (int)in.queue.size(), shown = fila_shown();
  const int most = std::max(0, n - shown);
  const uint32_t id = fila_playing();
  if (id != fila_seen_) {
    fila_seen_ = id;
    int at = -1;
    for (int i = 0; i < n; ++i) if (in.queue[i].id == id) { at = i; break; }
    if (at >= 0 && (at < fila_top_ || at >= fila_top_ + shown)) fila_top_ = at - (shown > 2 ? 1 : 0);
  }
  fila_top_ = std::clamp(fila_top_, 0, most);
  if (fila_hot_ >= n) fila_hot_ = -1;
}
int PlayView::fila_row_at(int x, int y) const {
  if (!(card_ && cmode_ == 5) || fila_.w <= 0 || !fila_.contains(x, y)) return -1;
  const int head = (int)std::lround(kFilaHead * s_), rh = std::max(1, (int)std::lround(kFilaRow * s_));
  const int ly = y - fila_.y - head;
  if (ly < 0) return -1;
  const int row = ly / rh;
  if (row >= fila_shown()) return -1;
  const int i = fila_top_ + row;
  return i < (int)in.queue.size() ? i : -1;
}
void PlayView::render_fila() {
  const Palette& p = P();
  const double s = s_;
  Canvas& c = fila_base_;
  c.resize(fila_.w, fila_.h);
  c.clear_transparent();
  const int u = std::max(1, (int)std::lround(s));
  const int head = (int)std::lround(kFilaHead * s), rh = std::max(1, (int)std::lround(kFilaRow * s));
  const int n = (int)in.queue.size(), shown = fila_shown();
  // the heading and its rule
  const std::string title = std::string(i18n::tr(str::queue_name)) + " · " + i18n::plural(str::music_tracks, (long long)n);
  text(c, fit_end(title, c.w, s), 0, 0, s, mix(p.faint, p.dim, .7));
  c.fill(0, head - 4 * u, c.w, u, p.faint, 0.35);
  const int num_w = (int)std::lround(16 * s);  // the mark's column: the play mark, or the song's number
  const bool hours = in.dur >= 3600;
  for (int r = 0; r < shown && fila_top_ + r < n; ++r) {
    const int i = fila_top_ + r, y = head + r * rh;
    const auto& e = in.queue[i];
    const bool hot = i == fila_hot_;
    if (hot) c.cornered({-0, y + u, c.w, rh - 2 * u}, s, p.hover, 1.0);
    const int ty = y + (rh - (int)std::lround(12 * s)) / 2;
    const int inset = (int)std::lround(4 * s);
    std::string name, artist;
    if (e.current && !in.music_title.empty()) name = in.music_title;
    else { QueueView::split_artist_title(QueueView::display_name(e.name), name, artist); name = QueueView::plain_title(name); }
    std::string len = e.current && in.dur > 0 ? fmt_time(in.dur, hours) : "";
    const int lw = len.empty() ? 0 : text_w(len, s) + (int)std::lround(10 * s);
    const int room = std::max(0, c.w - inset - num_w - lw - inset);
    if (e.current) {
      // (the bar's own play mark, on whole pixels at half-step scales too)
      draw_playpause(c, inset, y + (rh - 7 * u) / 2, u, in.paused ? 1 : 0, p.fg, 1.0);
      text(c, fit_end(name, room, s), inset + num_w, ty, s, p.fg);
      if (!len.empty()) text(c, len, c.w - inset - text_w(len, s), ty, s, p.dim);
    } else {
      const Rgb ink = hot ? p.fg : p.dim;
      text(c, std::to_string(i + 1), inset, ty, s, hot ? p.dim : mix(p.faint, p.dim, .7));
      text(c, fit_end(name, room, s), inset + num_w, ty, s, ink);
    }
  }
  // more songs than fit: a thin mark at the right edge says where the list stands
  if (n > shown && shown > 0) {
    const int track = shown * rh, th = std::max(4 * u, track * shown / n);
    const int tyy = head + (int)std::lround((track - th) * (fila_top_ / (double)std::max(1, n - shown)));
    c.fill(c.w - u, tyy, u, th, p.dim, 0.6);
  }
}

// The song's mini player's words (their top, at rest): centred in their room; taller than it (the
// smallest cards), their foot comes down to 4 art px over the playback instead of kCardWordsAir
int PlayView::card_words_at() const {
  const int h = music_base_.h, room = card_words_h_;
  if (h <= room) return card_words_y_ + (room - h) / 2;
  return card_words_y_ + room + (int)std::lround((kCardWordsAir - 4) * s_) - h;
}

Rect PlayView::back_rect() const {
  // mirrors the window controls on the other side
  return {WindowChrome::kInset * s_, WindowChrome::kInset * s_ - 2 * s_, WindowChrome::kSize * s_, WindowChrome::kSize * s_};
}

bool PlayView::back_hit(int x, int y) const { return back_vis_.v > 0.2 && back_rect().grow(2 * s_).contains(x, y); }

// While the dock sits over the subtitle, the subtitle rises above it.
double PlayView::lifted_pos() const {
  if (sub_drag_) return placed_pos(in.style.pos);
  return placed_pos(in.style.pos) - subtitle_lift_.x;
}

// (1.4.1) the subtitle's size on screen, in px (the engine's font size)
double PlayView::sub_font_px() const {
  const bool styled = style_caps(in.style, in.kind).size;
  return in.style.size * h_ / 720.0 *
         (styled ? subtitle_typography_scale(w_,h_,in.preview_aspect,in.sub_ref_h,in.style.size,in.style.tracking) : 1.0);
}

// (1.4.1) the position is the picture's (subtitle_window_pos): with black bands the words stay
// in the picture, or under it when dragged there; the words Cue does not style (ASS in its own
// style, pictures) stay put
double PlayView::placed_pos(double pos) const {
  if (in.sid == 0 || in.kind == SubKind::Bitmap || (in.kind == SubKind::Ass && in.style.ass_mode == 0)) return subtitle_bandless_pos(pos);
  const double fs = sub_font_px();
  std::vector<Rect> rs;  // the rows the engine draws now (a long line broken), for a subtitle of three or more
  const int rows = sub_line_rects(in.style.pos, rs) ? (int)rs.size() : 2;
  return subtitle_window_pos(pos, w_, h_, in.preview_aspect, fs, subtitle_line_gap_share(in.style.line_gap, in.style.font) * fs, rows);
}

double PlayView::picture_pos(double wpos) const {
  if (in.sid == 0 || in.kind == SubKind::Bitmap || (in.kind == SubKind::Ass && in.style.ass_mode == 0)) return wpos;
  const double fs = sub_font_px();
  std::vector<Rect> rs;
  const int rows = sub_line_rects(in.style.pos, rs) ? (int)rs.size() : 2;
  return subtitle_picture_pos(wpos, w_, h_, in.preview_aspect, fs, subtitle_line_gap_share(in.style.line_gap, in.style.font) * fs, rows);
}

double PlayView::wanted_subtitle_lift() const {
  if (sub_drag_ || sub_settling_ || vis_.target < 1 || in.sid == 0 || in.kind == SubKind::Bitmap) return 0;
  const double pos = placed_pos(in.style.pos);  // (1.4.1) where the words stand, next to the picture or not
  Rect d = {(int)px_.target, (int)py_.target, dw_, dh_};
  if (d.y + d.h / 2 < h_ / 2) return 0;
  if(lift_cache_valid_&&lift_style_==in.style&&lift_dock_.x==d.x&&lift_dock_.y==d.y&&lift_dock_.w==d.w&&lift_dock_.h==d.h&&
     lift_w_==w_&&lift_h_==h_&&lift_scale_==s_&&lift_aspect_==in.preview_aspect&&lift_lines_==in.sub_lines&&lift_chars_==in.sub_chars&&lift_text_==in.sub_text)return lift_value_;
  lift_cache_valid_=true;lift_style_=in.style;lift_dock_=d;lift_w_=w_;lift_h_=h_;lift_scale_=s_;lift_aspect_=in.preview_aspect;
  lift_lines_=in.sub_lines;lift_chars_=in.sub_chars;lift_text_=in.sub_text;lift_value_=0;
  Rect sr = sub_rect_at(pos);
  bool overlap = !(sr.r() < d.x || d.r() < sr.x || sr.b() < d.y || d.b() < sr.y);
  if (!overlap) return 0;
  // (1.4.1) half a line of the subtitle's own letters between it and the controls (5 art px was
  // tight: the author's look, 22/11 19:10); grows with the subtitle's size
  const double ceiling=d.y-std::max(5.0*s_,0.5*sub_font_px());
  double lo=kSubPosMin,hi=pos;
  for(int i=0;i<12;++i) {
    double mid=(lo+hi)*.5;
    if(sub_rect_at(mid).b()>ceiling)hi=mid;else lo=mid;
  }
  return lift_value_=std::max(0.0,pos-lo);
}

double PlayView::wanted_subtitle_dim() const {
  // (the picture's own menu opens at the pointer and goes with a click: it never dims the line)
  if (panel_ == Panel::None || panel_ == Panel::Context || pvis_.target <= 0) return 1;
  if (in.sid == 0 || in.kind == SubKind::Bitmap) return 1;
  // between two lines nothing shows: it stays as it is (no colour writes for an empty screen)
  if (!in.sub_shown) return subtitle_dim_.target;
  if (!style_caps(in.style, in.kind).opacity) return 1;  // the file's own colours: nothing to dim
  const Rect pn = panel_rect();
  if (pn.w <= 0 || pn.h <= 0) return 1;
  // where the line will be once the bar has moved it (the dock's lift is its target)
  const Rect sr = sub_rect_at(placed_pos(in.style.pos) - (sub_drag_ ? 0 : subtitle_lift_.target));
  const bool over = sr.w > 0 && !(sr.r() < pn.x || pn.r() < sr.x || sr.b() < pn.y || pn.b() < sr.y);
  return over ? kSubDim : 1;
}

bool PlayView::step_switches(double dt) {
  const bool list = in.queue_active && in.queue.size() > 1;
  // the state each switch shows: repeat 0 off, 1 the list, 2 this one; the others off or on
  const int want[SF_COUNT] = {in.loop ? 2 : (in.loop_all && list) ? 1 : 0, in.shuffle ? 1 : 0, in.sid != 0 && in.sub_visible ? 1 : 0,
                              in.muted || in.volume <= 0 ? 1 : 0};
  bool moving = false;
  for (int k = 0; k < SF_COUNT; ++k) {
    SwitchFx& f = sfx_[k];
    const int st = want[k];
    const bool on = st > 0, one = k == SF_LOOP && in.loop;
    // (the bar out of sight, or reduced motion: it simply is what it is)
    if (f.state < 0 || vis_.v <= 0.01 || reduce_motion()) {
      f.lit.snap(on ? 1 : 0); f.dot.snap(on ? 1 : 0); f.one.snap(one ? 1 : 0); f.flash.snap(0);
      f.state = st;
      continue;
    }
    if (st != f.state) {
      f.lit.to(on ? 1 : 0, on ? 0.16 : 0.14, 1e9);
      f.dot.to(on ? 1 : 0, on ? 0.20 : 0.12, 1e9);
      f.one.to(one ? 1 : 0, one ? 0.20 : 0.12, 1e9);
      // coming on, or on to the next (repeat: the list, then this one): a moment of light, then
      // the film's colour (the sound, a state but no feature switched on, has none)
      if (st > f.state && k != SF_MUTE) { f.flash.snap(1); f.flash.to(0, 0.36, 1e9); }
      f.state = st;
    }
    moving |= f.lit.step(dt);
    moving |= f.dot.step(dt);
    moving |= f.one.step(dt);
    moving |= f.flash.step(dt);
  }
  return moving;
}

bool PlayView::tick(double now, double dt) {
  // another interface language: every cached picture of words is drawn again at once (the
  // song's captions and "N tracks", up next, menus, names of buttons), not when next touched
  if (uint32_t rev = i18n::revision(); rev != lang_rev_) {
    lang_rev_ = rev;
    music_key_.clear(); next_key_.clear(); panel_sig_.clear(); tip_text_.clear(); chrome_sig_.clear(); back_sig_.clear();
    dock_dirty_ = panel_dirty_ = toast_dirty_ = true;
  }
  bool moving = viewport_vis_.step(dt);
  // music's list with its header: on while the list is open there, and while it closes (the
  // words and the bar glide back from where the header had them)
  // (15/11: with the list open the header follows the layout at once. It used to stay latched
  // until the list closed: a window whose bar grew as the list opened (the small compositions
  // stepping aside) lost the header's room, and the words stayed in the header's place on top of
  // the list, now over the cover)
  if (list_layout().on) list_header_ = true;
  else if (panel_ == Panel::Queue || (list_k_.x <= 0.001 && list_k_.target <= 0)) list_header_ = false;
  // stacked music: the bar moves with the cover (which glides on its own), locked to it; with the
  // list's header, between its place and the header's (the list's own spring)
  if ((stack_ || list_header_) && !dragging_dock_) {
    double x, y;
    place_target(x, y);
    if (std::fabs(px_.x - x) > 0.5 || std::fabs(py_.x - y) > 0.5) { px_.snap(x); py_.snap(y); }
  }
  // the song's mini player: its block laid out again on words drawn at another height (a song, a
  // window, a size), the controls gliding there and the words riding with them (1.5, 9/12)
  if (card_ && cmode_ == 0 && (layout_card_words_ != card_words_px_ || layout_card_cap_ != card_cap_px_)) {
    layout_dock();
    if (!dragging_dock_) {
      double tx, ty;
      place_target(tx, ty);
      if (vis_.v <= 0.01) { px_.snap(tx); py_.snap(ty); }
      else { px_.target = tx; py_.target = ty; }
    }
    dock_dirty_ = true;
    moving = true;
  }
  if (!in.cover_scene && cov_hot_) pointer_left();
  moving |= cov_rx_.step(dt);
  moving |= cov_ry_.step(dt);
  if (double k = hover_step(cov_k_, cov_hot_, dt); k != cov_k_) { cov_k_ = k; moving = true; }
  // the words show beside the cover or under it; a small window keeps only the cover
  music_vis_.target = in.cover_scene && !in.music_leaving && !viewport_transition_ && cmode_ != 1 && cmode_ != 2 && (card_ || list_header_ || view().frame != MusicFrame::Cover) ? 1.0 : 0.0;  // (Compacto and Micro: no words under the cover)
  moving |= music_vis_.step(dt);
  {
    // music: what plays next appears in the last 12 seconds (and while paused there)
    bool show = next_wanted();
    if (show) {
      std::string label = i18n::format(str::music_up_next, {{"name", in.next_title}});
      std::string key = label + "@" + std::to_string(s_);
      if (key != next_key_) {
        next_key_ = key;
        label = fit_end(label, std::max((int)(60 * s_), w_ - (int)(2 * kMargin * s_) - 31 * (int)s_), s_);
        draw_next_pill(next_base_, label, s_);
        ++next_gen_;
      }
      if (next_vis_.target < 1) { next_drop_.snap(reduce_motion() ? 0 : 10); next_drop_.target = 0; }
    }
    next_vis_.target = show ? 1.0 : 0.0;
    moving |= next_vis_.step(dt);
    moving |= next_drop_.step(dt);
  }
  if(vis_.v<=0) {queue_mark_.v=queue_mark_.target;}
  else {
    bool mark=queue_mark_.v!=queue_mark_.target;
    queue_mark_.step(dt);
    if(mark) {dock_dirty_=true;moving=true;}
  }
  if(list_panel()&&!cc_scroll_.settled()) {
    cc_scroll_.step(dt);sub_scrollbar();panel_dirty_=true;moving=true;
    if(!kb_)phover_=hit_panel(mx_,my_,&ppart_);
  }
  if(panel_==Panel::Queue&&queue_view_.tick(dt)) {ph_=queue_view_.height();panel_dirty_=true;moving=true;}
  if (!music_w_motion_.settled()) {
    music_w_motion_.step(dt);
    music_w_ = std::clamp(music_w_motion_.x, 0., 1.);
    layout_dock();
    double x, y; place_target(x, y);
    if (!dragging_dock_) { px_.snap(x); py_.snap(y); }
    dock_dirty_ = true;
    if (panel_ != Panel::None) { layout_rows(); panel_dirty_ = true; }
    moving = true;
  }
  list_k_.target = scene_list() ? 1.0 : 0.0;
  if (panel_ == Panel::Queue && scene_list()) {
    // music's list: its middle follows the place it is given (QueueView glides the height; the
    // list stays centred on its middle as it does)
    const Rect r = scene_list_rect();
    const bool mid = !card_ && view().frame == MusicFrame::Centre && !list_over();
    if (mid != list_mid_) { list_mid_ = mid; list_top_on_ = false; }
    const double want = mid ? r.y + r.h / 2.0 : r.y;
    if (!list_top_on_ || pvis_.v <= 0 || reduce_motion() || card_) { list_top_.snap(want); list_top_on_ = true; }
    else list_top_.target = want;
    if (list_top_.step(dt)) { moving = true; }
  } else list_top_on_ = false;
  if (reduce_motion()) list_k_.snap(list_k_.target);
  moving |= list_k_.step(dt);
  if (style_animating_) {
    style_motion_.step(dt);
    style_mix_ = std::clamp(style_motion_.x, 0., 1.);
    layout_dock();
    double x, y; place_target(x, y);
    if (!dragging_dock_) { px_.snap(x); py_.snap(y); }
    dock_dirty_ = true;
    if (panel_ != Panel::None) { layout_rows(); panel_dirty_ = true; }
    style_animating_ = !style_motion_.settled();
    moving = true;
  }
  last_now_ = now;
  if (pending_click_ != P_NONE) {
    if (!second_click_ && now - last_click_t_ >= double_click_time_) commit_click();
    else moving = true;
  }
  rehover(now);
  {
    // hover fades: dock buttons
    int hot = kb_ ? focus_ : hover_;
    for (int id = 0; id < (int)hov_.size(); ++id) {
      double v = hover_step(hov_[id], hot == id, dt);
      if (v != hov_[id]) { hov_[id] = v; dock_dirty_ = true; moving = true; }
    }
    // panel rows
    int act_row = kb_ ? pfocus_ : phover_;
    if (phov_.size() != rows_.size()) phov_.assign(rows_.size(), 0.0);
    for (int i = 0; i < (int)phov_.size(); ++i) {
      double v = hover_step(phov_[i], act_row == i, dt);
      if (v != phov_[i]) { phov_[i] = v; panel_dirty_ = true; moving = true; }
    }
    if ((panel_ == Panel::CC || panel_ == Panel::More || panel_ == Panel::Context || panel_ == Panel::Settings) && sw_.step(dt)) { panel_dirty_ = true; moving = true; }
    if (pic_page()) {
      settings_demo_track(now);
      if (hints_entering_ || ((demo_ == D_SMOOTH || demo_ == D_EVEN || demo_ == D_TILT || demo_ == D_LOOK) && in.settings_examples && (!settings_compact_ || settings_side_))) moving = true;
    }
    for (auto& r : rows_)
      if (r.k == RK::Toggle && r.id < (int)tsw_.size() && tsw_[r.id].step(dt)) { panel_dirty_ = true; moving = true; }
    bool ack = now < ack_until_;
    if (ack != ack_now_) { ack_now_ = ack; panel_dirty_ = true; }
    if (ack) moving = true;
    if (now - content_t0_ < tok::enter) moving = true;
    if (morph_t0_ >= 0) { moving = true; if (!morphing(now)) panel_dirty_ = true; }  // (the last frame: the menu itself again)
    // tooltips need frames while they wait and fade in
    if (((hover_ > B_NONE && hover_ <= B_MORE) || (hover_ == B_LOOP || hover_ == B_QUEUE || hover_ == B_NEXT || hover_ == B_PREV)) && now - hover_since_ < tok::tip_delay + tok::tip_in + 0.05) moving = true;
  }
  moving |= chrome.tick(dt);
  {
    // magnetic hover: the hovered glyph leans toward the cursor, the rest settle back
    Rect d = dock_rect();
    for (auto& hb : hots_) {
      int id = hb.id;
      if (id <= B_NONE || id >= (int)magx_.size() || id == B_VOLBAR || id == B_TIMELINE || id == B_DOCKBG) continue;
      Spring& sx = magx_[id];
      Spring& sy = magy_[id];
      sx.omega = sy.omega = 34; sx.zeta = sy.zeta = 0.9; sx.eps = sy.eps = 0.05;
      double tx = 0, ty = 0;
      if (hover_ == id && !kb_ && !reduce_motion() && mx_ >= 0) {
        double reach = (id == B_PLAY ? 1.5 : 1.0) * s_;  // play/pause answers a touch more
        double fx = (mx_ - (d.x + hb.r.cx())) / std::max(1.0, hb.r.w / 2.0);
        double fy = (my_ - (d.y + hb.r.cy())) / std::max(1.0, hb.r.h / 2.0);
        tx = std::clamp(fx, -1.0, 1.0) * reach;
        ty = std::clamp(fy, -1.0, 1.0) * reach * 0.6;
      }
      sx.target = tx; sy.target = ty;
      if (sx.step(dt) | sy.step(dt)) { dock_dirty_ = true; moving = true; }
    }
    // the timeline wakes up as the cursor approaches, not only inside its hitbox
    double near = 0;
    if (mx_ >= 0 && vis_.target > 0 && panel_ == Panel::None) {
      int lx = mx_ - d.x, ly = my_ - d.y;
      if (lx >= tl_.x - 4 * s_ && lx <= tl_.r() + 4 * s_) {
        double dist = std::fabs(ly - (tl_.y + s_ / 2.0)) / s_;  // art px
        near = std::clamp(1.0 - (dist - 5.0) / 8.0, 0.0, 1.0);
      }
    }
    if (scrubbing_) near = 1;
    double nv = hover_step(tl_near_, near > 0.5, dt);
    if (near > 0 && near <= 0.5) nv = std::max(tl_near_ - dt / 0.16, std::min(nv, near));
    if (nv != tl_near_) { tl_near_ = nv; dock_dirty_ = true; moving = true; }
    if (now - flash_t0_ < 0.9) moving = true;
  }
  // buttons gliding to a new fold (only while the bar re-folds)
  if (step_slots(dt)) { dock_dirty_ = true; moving = true; }
  if (step_switches(dt)) { dock_dirty_ = true; moving = true; }
  {
    bool want = tip_want();
    tipvis_.target = want ? 1 : 0;
    if (want) {
      int W, H;
      tip_size(W, H);
      double tx = std::clamp(mx_ - W / 2, 0, std::max(0, w_ - W));
      if (tipvis_.v <= 0) tipx_.snap(tx); else tipx_.target = tx;
    }
    moving |= tipvis_.step(dt);
    moving |= tipx_.step(dt);
  }
  // the dock rises a few px with a soft spring when it appears, sinks a little when it leaves

  if (!pinned() && now - last_activity_ > tok::dock_idle) {
    if (vis_.target > 0) { still_x_ = mx_; still_y_ = my_; }  // remember the resting point
    vis_.target = 0;
  }
  if (pinned()) vis_.target = 1;
  if (iris_ == 2) {
    moving = true;
    if (reduce_motion() || now - iris_t0_ >= kIrisDur) { iris_ = 0; activity(now); }  // then the dock rises in
  }
  if (iris_) { vis_.target = 0; vis_.v = 0; }
  if(vis_.v<=0&&last_vis_target_<=0&&vis_.target>0)rise_.snap(5);
  // A single trajectory for both directions. Never snap during a reversal.
  rise_.target=vis_.target>0?0:5;
  last_vis_target_ = vis_.target;
  moving |= vis_.step(dt);
  moving |= rise_.step(dt);
  if (!dragging_dock_) moving |= px_.step(dt) | py_.step(dt);
  if (morph_.step(dt)) { moving = true; dock_dirty_ = true; }
  {
    // the speed's number changed (the click, the menu, [ ], the phone): it rolls, where it is seen
    const std::string sp = speed_plain(in.speed);
    if (sp != speed_shown_) {
      if (!speed_shown_.empty() && vis_.v > 0.01 && !reduce_motion()) {
        speed_roll_from_ = speed_shown_;
        speed_roll_dir_ = std::atof(sp.c_str()) >= std::atof(speed_shown_.c_str()) ? 1 : -1;
        speed_roll_t0_ = now;
      }
      speed_shown_ = sp;
    }
    if (now - speed_roll_t0_ < kSpeedRoll + 0.02) { moving = true; dock_dirty_ = true; }
  }
  edit_.target = sub_drag_ ? 1 : 0;
  // (1.5) a picture's slider pressed and moved, or held a moment: the rest steps aside (see pic_solo_)
  if (pic_press_ && !pic_solo_ && now - pic_press_t_ > 0.22) { pic_solo_ = pic_solo_last_ = pic_press_; panel_dirty_ = true; }
  solo_.target = pic_solo_ ? 1 : 0;
  if (reduce_motion()) solo_.snap(solo_.target);
  if (solo_.step(dt)) { moving = true; if (panel_ == Panel::Picture) panel_dirty_ = true; }
  if (solo_.x <= 0 && !pic_solo_) pic_solo_last_ = 0;
  {
    // each handle rests on its step (a new film, the reset, a key: it glides there) unless the hand has it
    const int held = panel_ == Panel::Picture && slider_row_ >= 0 && slider_row_ < (int)rows_.size() && pic_row(rows_[slider_row_].id)
                         ? pic_which(rows_[slider_row_].id) : -1;
    bool knob_moved = false;
    for (int w = 0; w < 4; ++w) {
      Spring& k = pic_knob_[w];
      if (panel_ != Panel::Picture) { k.snap(in.picture.get(w)); pic_knob_live_[w] = false; continue; }
      if (w != held) { k.target = in.picture.get(w); pic_knob_live_[w] = false; }
      else if (!pic_knob_live_[w] && std::fabs(k.x - k.target) < 0.08) pic_knob_live_[w] = true;  // (caught up: it follows the hand exactly)
      if (k.step(dt)) knob_moved = true;
    }
    if (knob_moved) moving = true;
    if (panel_ == Panel::Picture)
      for (auto& r : rows_)  // (the last step too: a spring that settles lands on its step and says it stopped)
        if (pic_row(r.id) && r.value != pic_knob_[pic_which(r.id)].x) { r.value = pic_knob_[pic_which(r.id)].x; panel_dirty_ = true; }
    cmp_k_.target = in.picture_compare && panel_ == Panel::Picture ? 1 : 0;
    if (panel_ != Panel::Picture) cmp_k_.snap(cmp_k_.target);
    if (cmp_k_.step(dt)) { moving = true; panel_dirty_ = true; }
    // the header button's words wait under a still pointer, then fade in (see compose)
    if (pic_tip_since_ >= 0 && now - pic_tip_since_ < tok::tip_delay + tok::tip_in + 0.05) moving = true;
    // (7/12) "volume equilibrado"'s footnote coming in
    if (panel_ == Panel::EvenVol && note_t0_ >= 0 && now - note_t0_ < 0.26) { moving = true; panel_dirty_ = true; }
  }
  moving |= edit_.step(dt);
  moving |= pvis_.step(dt);
  moving |= prise_.step(dt);
  if (sub_settling_) {
    moving = true;
    if (!sub_spring_.step(dt)) { sub_settling_ = false; in.style.pos = sub_spring_.target; act(PA::Style); }
    else { in.style.pos = sub_spring_.x; act(PA::StyleLive); }
    update_sub_layers();
  }
  if ((toast_hot_ || (toast_over_ && toast_resume_)) && now - toast_t0_ > 0.14) toast_t0_ = now - 0.14;  // stays while the cursor is on it
  bool toast_live = !toast_text_.empty() && now - toast_t0_ < toast_hold_ + 0.5;
  back_vis_.target = (vis_.target > 0 && iris_ == 0 && !sub_drag_ && !pic_solo_) ? 1 : 0;
  moving |= back_vis_.step(dt);
  {
    double v = hover_step(back_hov_, back_hot_ && back_vis_.target > 0, dt);
    if (v != back_hov_) { back_hov_ = v; moving = true; }
  }
  moving |= toast_live || dragging();  // keep frames coming while something is held
  // The subtitle settles independently after the dock fades; no target-state snap.
  // The subtitle moves with the dock: it starts on the same tick and lands with it (the
  // dock's own times), only a long way taking a little longer so it never whips. A line that
  // appears mid-motion is born at its final place, never sliding through the empty space
  // the dock just left.
  double wanted_lift = wanted_subtitle_lift();
  subtitle_lift_.to(wanted_lift, wanted_lift < subtitle_lift_.x ? tok::dock_out : tok::dock_in + .02, 140.0);
  if (in.sub_shown && !sub_was_shown_ && !subtitle_lift_.settled()) subtitle_lift_.snap(wanted_lift);
  sub_was_shown_ = in.sub_shown;
  if (subtitle_lift_.step(dt)) moving = true;
  if (in.sid != 0 && in.kind != SubKind::Bitmap && !sub_settling_) {
    double lp = lifted_pos();
    if (std::fabs(lp - last_lift_) > 0.02 || (!subtitle_lift_.settled() && last_lift_ < 0) || (subtitle_lift_.settled() && std::fabs(lp-last_lift_) > 0.0001)) { last_lift_ = lp; act(PA::SubLift, lp); }
  }
  {
    // dims a little faster than it comes back; each step is a colour write to the engine, so
    // only visible steps go out (about a dozen per fade), and the exact value when it lands
    const double want = wanted_subtitle_dim();
    subtitle_dim_.to(want, want < subtitle_dim_.x ? 0.16 : 0.24, 1e9);
    // a new line comes in already as it should be (no fade on words just appearing)
    if (in.sub_shown && !dim_was_shown_) subtitle_dim_.snap(want);
    dim_was_shown_ = in.sub_shown;
    if (subtitle_dim_.step(dt)) moving = true;
    const double dv = subtitle_dim_.settled() ? subtitle_dim_.target : std::round(subtitle_dim_.x * 16) / 16;
    if (std::fabs(dv - last_dim_) > 1e-4) { last_dim_ = dv; act(PA::SubDim, dv); }
  }
  const bool delay_moving = (delay_t0_ >= 0 && now - delay_t0_ < kDelayRow + 0.05) || (delay_out_t0_ >= 0 && now - delay_out_t0_ < kDelayRow + 0.05);
  if (panel_ == Panel::CC && delay_moving) layout_rows();  // (the menu's height follows the row)
  if (delay_out_t0_ >= 0 && now - delay_out_t0_ >= kDelayRow + 0.05) {
    delay_out_t0_ = -1;  // closed up: it leaves the rows
    if (panel_ == Panel::CC) { build_rows(); layout_rows(); panel_dirty_ = true; }
  }
  // a delay button held down: it repeats, from about 6 steps a second up to 25 (0.1 s each), while
  // the pointer stays on it; let go, or the row gone, and it stops
  if (hold_dir_) {
    int row = -1;
    for (int i = 0; i < (int)rows_.size(); ++i) if (rows_[i].id == R_DELAY) row = i;
    if (panel_ != Panel::CC || row < 0) hold_dir_ = 0;
    else if (now >= hold_next_) {
      const bool on = phover_ == row && ppart_ == (hold_dir_ < 0 ? 0 : 1);
      if (on) { delay_step(hold_dir_, now); ++hold_steps_; }
      hold_next_ = now + std::max(0.04, 0.16 * std::pow(0.88, hold_steps_));
    }
    if (hold_dir_) { panel_dirty_ = true; moving = true; }
  }
  if (panel_ == Panel::CC && tick_t0_ >= 0) {
    if (now - tick_t0_ < kTickLen + 0.02) { panel_dirty_ = true; moving = true; } else tick_t0_ = -1;
  }
  // (1.5) looking online: the light runs from when it started, while its menu or page shows it
  if (in.online_state == PlayInput::OnlineState::Searching) { if (online_since_ < 0) online_since_ = now; }
  else online_since_ = -1;
  if ((panel_ == Panel::CC || panel_ == Panel::Online) && online_working()) { panel_dirty_ = true; moving = true; }
  if (login_working()) { panel_dirty_ = true; moving = true; }  // (1.5, 5/12: "entrando…" runs its light)
  if (sync_signal_on(now)) {
    if (!sync_signal_shown_) dock_dirty_ = true;
    sync_signal_shown_ = true;
    if (vis_.v > 0 && !reduce_motion()) { dock_dirty_ = true; moving = true; }  // (the button's light, while the bar is in view)
  } else if (sync_signal_shown_ && in.sub_sync_phase == 1) {
    sync_signal_end(now);  // (the menu opened over it: the work shows there, and its answer too)
  }
  if (panel_ == Panel::CC && !reduce_motion() && (in.sub_sync_phase == 1 || (tag_t0_ >= 0 && now - tag_t0_ < 1.5) || delay_moving)) {
    // listening, or the word changing: the light or the letters move on every frame (only while
    // the menu shows them)
    panel_dirty_ = true;
    moving = true;
  }
  // (1.5) the hand resting on the timeline while it drags: the exact frame under it
  if (scrubbing_ && scrub_live_ && !in.audio_only && scrub_moved_at_ >= 0 && scrub_exact_sent_ != scrub_t_) {
    if (now - scrub_moved_at_ >= kScrubRest) { scrub_exact_sent_ = scrub_t_; act(PA::SeekScrubExact, scrub_t_); }
    else moving = true;  // (a frame more, to be here when it rests)
  }
  compose(now);
  if (pvis_.v <= 0 && panel_ == Panel::None) panel_base_.resize(0, 0);
  return moving || vis_.target != vis_.v;
}

std::vector<int> PlayView::focus_order() const {
  std::vector<int> o = layout_music_ ? std::vector<int>{B_VOL, B_SPEED, B_PREV, B_PLAY, B_NEXT, B_QUEUE, B_SHUFFLE, B_LOOP}  // left to right
                                     : std::vector<int>{B_VOL, B_SPEED, B_REW, B_PLAY, B_FWD, B_QUEUE, B_LOOP};
  if(layout_next_&&!layout_music_) {o.insert(o.begin()+5,B_NEXT);o.insert(o.begin()+2,B_PREV);}
  if (layout_cc_) o.push_back(B_CC);
  if (in.audios.size() > 1) o.push_back(B_AUDIO);
  o.push_back(B_MINI);
  o.push_back(B_FS);
  o.push_back(B_EXPAND);
  o.push_back(B_MORE);
  o.push_back(B_TIME);
  o.push_back(B_TIMELINE);
  // only what is on the bar right now (the rest lives in "..."; its keys still work)
  o.erase(std::remove_if(o.begin(), o.end(), [&](int id) { return !in_bar(id); }), o.end());
  return o;
}

void PlayView::activate(int b, double now) {
  switch (b) {
    case B_VOL:
      // folded into its icon, the volume opens above it; otherwise the icon mutes, as always
      if (vol_folded_) { if (panel_ == Panel::Volume) close_panel(); else open_panel(Panel::Volume, B_VOL, now); }
      else act(PA::ToggleMute);
      break;
    case B_REW: act(PA::SeekRel, -15); flash_seek(-15, now); break;  // (the keyboard's Enter, the phone: the sign at the edge)
    case B_FWD: act(PA::SeekRel, 15); flash_seek(15, now); break;
    case B_NEXT: if(in.queue_active&&in.has_next)act(PA::NextEpisode);break;
    case B_PREV: if(in.queue_active&&in.has_prev)act(PA::PreviousInQueue);break;
    case B_TIME: remaining_ = !remaining_; break;
    case B_QUEUE: open_panel(Panel::Queue,B_QUEUE,now); break;
    case B_LOOP: toggle_loop(now); break;
    case B_PLAY:
      if (in.ended) {  // watch again: from the start, playing
        act(PA::TogglePause, 0);
        in.paused = in.ended = false;
        morph_.target = 1;
        break;
      }
      act(PA::TogglePause, !in.paused);
      in.paused = !in.paused;            // action first: the morph starts this frame,
      morph_.target = in.paused ? 0 : 1;  // the engine confirms a moment later
      flash_pause(in.paused, now);
      break;
    // a click: the next speed of the short loop; its whole menu is the right click (16/11)
    case B_SPEED: if (panel_ == Panel::Speed) close_panel(); else set_speed(next_speed(in.speed)); break;
    case B_FS: act(PA::Fullscreen); break;
    case B_EXPAND: act(PA::MiniPlayer, 0); break;  // back to the full player
    case B_MINI: act(PA::MiniPlayer, 1); break;      // music: the song's card
    case B_SHUFFLE: in.shuffle = !in.shuffle; act(PA::Shuffle, in.shuffle ? 1 : 0); dock_state_valid_ = false; break;
    case B_CC: if (panel_ == Panel::CC || panel_ == Panel::Style || panel_ == Panel::Online) close_panel(); else open_panel(Panel::CC, B_CC, now); break;
    case B_AUDIO: if (panel_ == Panel::Audio || panel_ == Panel::AudioMix) close_panel(); else open_panel(Panel::Audio, B_AUDIO, now); break;
    case B_MORE: if (panel_ == Panel::More) close_panel(); else open_panel(Panel::More, B_MORE, now); break;
    default: break;
  }
  dock_dirty_ = true;
}

Rect PlayView::cover_screen_rect() const {
  if (!in.cover_scene || w_ <= 0 || h_ <= 0) return {};
  const MusicScene& S = in.music_scene;
  const MusicView V = view();
  return {V.ox + S.x * V.f, V.oy + S.y * V.f, S.side * V.f, S.side * V.f};
}

// The cover leans away under the pointer, like a card pressed with a finger, at most 6 degrees;
// anywhere else (or over the bar, a menu, a drag) it settles flat.
void PlayView::cover_hover(int x, int y) {
  Rect r = cover_screen_rect();
  // (the small windows, Compacto, Micro and the strip: the cover stays still; it is small, or it is
  // the surface the controls lie on)
  bool hot = in.cover_art && in.cover_tilt && !in.mini_player && !(card_ && cmode_ >= 1 && cmode_ <= 3) && r.w > 0 && r.contains(x, y) && panel_ == Panel::None && hit_dock(x, y) == B_NONE && !dragging() &&
             !viewport_transition_ && !reduce_motion();
  cov_hot_ = hot;
  if (!hot) { cov_rx_.target = cov_ry_.target = 0; return; }
  constexpr double kMaxTilt = 6.0;
  double fx = (x - r.x) / (double)r.w - 0.5, fy = (y - r.y) / (double)r.h - 0.5;
  cov_ry_.target = -2 * fx * kMaxTilt;
  cov_rx_.target = 2 * fy * kMaxTilt;
}

// The bar can come or move under a pointer that does not move: it rises in after hiding, its
// buttons slide when it re-folds, it settles after the window changes. Only a move looked again,
// so a button under a resting pointer stayed grey until the mouse twitched (16/11). Each frame,
// what is under a still pointer is looked up again, as a move would (on the frame on screen).
// Only the buttons: the timeline's preview still waits for a real move, and the bar's ground
// coming under a resting pointer does not hold the bar up by itself.
void PlayView::rehover(double now) {
  if (mx_ < 0 || kb_ || vis_.target <= 0 || viewport_transition_ || dragging() || panel_ == Panel::Queue ||
      toast_hot_ || skip_hot_ || back_hot_ || hover_ == B_TIMELINE)
    return;
  // (1.5, 12/12) the back arrow too (Biel's PC: it took two clicks with the mouse resting on it).
  // The move that brings the controls in lands on it while it is still away, so it was not hot;
  // the controls left under the still hand, and the first click only brought them back. As it
  // comes in under the pointer it is hot, and holds the controls as a hovered button does
  if (hit_panel(mx_, my_, nullptr) == -1 && !toast_hit(mx_, my_, nullptr) && !skip_hit(mx_, my_) && back_hit(mx_, my_)) {
    back_hot_ = true;
    if (hover_ != B_NONE) { hover_ = B_NONE; dock_dirty_ = true; }
    chrome.hot = WindowChrome::None;
    return;
  }
  const int pr = hit_panel(mx_, my_, nullptr);
  int b = pr == -1 ? hit_dock(mx_, my_) : B_NONE;
  if (b == B_TIMELINE) b = B_NONE;
  if (b == B_DOCKBG && hover_ == B_NONE) return;
  if (b == hover_) return;
  hover_ = b;
  hover_since_ = now;  // (its tooltip waits from here, as after a move)
  dock_dirty_ = true;
  if (b != B_NONE) chrome.hot = WindowChrome::None;
}

void PlayView::pointer_left() {
  cov_hot_ = false; cov_rx_.target = cov_ry_.target = 0;
  toast_over_ = false;  // (a notice the pointer left through the window's edge is not held by it)
  if (toast_hot_) { toast_hot_ = false; toast_dirty_ = true; }
  if (!scrubbing_) { hover_ = B_NONE; mx_ = my_ = -1; last_preview_req_ = -100; }
  // (1.5, 13/12) the list's rows too: one stayed lit (with its "x") after the pointer left the
  // window straight from it, and Delete then took that row
  if (panel_ == Panel::Queue) { queue_view_.leave(); panel_dirty_ = true; }
}

// the bar under the pointer while it is dragged; with Shift held, its centre stays on the
// window's middle (it moves only up and down, and lands centred)
void PlayView::dock_drag_to(int x, int y) {
  double rx = x - grab_x_, ry = y - grab_y_;
  rx = std::clamp(rx, 0.0, (double)std::max(0, w_ - dw_));
  ry = std::clamp(ry, 0.0, (double)std::max(0, h_ - dh_));
  if (shift_) rx = std::max(0.0, (w_ - dw_) / 2.0);  // (the anchors' own centring: the same place)
  // magnetic pull toward useful places
  double best = 1e9, bx = rx, by = ry;
  // a narrow window: left, centre and right are a few pixels apart, so the bar can only be
  // centred (a corner chosen there would throw it to the side once the window widens)
  const bool centred_only = shift_ || side_room() < 24 * s_;
  auto skip = [&](int a) { return centred_only && (a == (int)DockAnchor::BottomLeft || a == (int)DockAnchor::BottomRight); };
  for (int a = 0; a < 4; ++a) {
    if (skip(a)) continue;
    double ax, ay;
    anchor_pos((DockAnchor)a, ax, ay);
    double d = std::hypot(ax - rx, ay - ry);
    if (d < best) { best = d; bx = ax; by = ay; }
  }
  double R = kSnap * s_;
  double k = best < R ? std::pow(1 - best / R, 2) * 0.7 : 0;
  px_.snap(lerp(rx, bx, k));
  py_.snap(lerp(ry, by, k));
  int ghost = -1;
  if (best < R) for (int a = 0; a < 4; ++a) {
    if (skip(a)) continue;
    double ax, ay; anchor_pos((DockAnchor)a, ax, ay); if (ax == bx && ay == by) { ghost = a; break; }
  }
  if (ghost != ghost_) { ghost_ = ghost; ghost_drawn_ = -2; }
  update_ghost();
  if (panel_ != Panel::None) panel_dirty_ = true;
}

bool PlayView::set_shift(bool on) {
  if (on == shift_) return false;
  shift_ = on;
  if (!dragging_dock_) return false;
  dock_drag_to(mx_, my_);  // pressed (or let go) mid-drag: at once (the pointer can be past the window's edge)
  return true;
}

void PlayView::mouse_move(int x, int y, double now) {
  bool moved = x != mx_ || y != my_;
  mx_ = x; my_ = y;
  if (!moved) return;
  cover_hover(x, y);
  if (bool lh = music_link_.w > 0 && music_link_.contains(x, y); lh != link_hot_) { link_hot_ = lh; music_key_.clear(); }
  fila_hot_ = panel_ == Panel::None ? fila_row_at(x, y) : -1;  // (tall: the queue's row under the pointer)
  // a sensor twitch must not bring the dock back: it takes a real move (3 px of art)
  if (vis_.target == 0 && !dragging() && still_x_ >= 0 &&
      std::abs(x - still_x_) + std::abs(y - still_y_) < 3 * s_) {
    bool sh = panel_ == Panel::None && sub_draggable() && sub_hit(x, y);
    if (sh != sub_hover_) sub_hover_ = sh;
    return;
  }
  still_x_ = -1;
  if (kb_) { kb_ = false; focus_ = B_NONE; pfocus_ = -1; dock_dirty_ = panel_dirty_ = true; }
  activity(now);
  if(panel_==Panel::Queue) {
    // (1.5, 12/12) the list draws again where it changes: a row dragged or its scrollbar held follow the
    // pointer at once; a row's hover comes and goes in its own tick (QueueView::tick). Every move of
    // the mouse anywhere in the window drew the whole list again (most of a frame over the bar at 4K)
    Rect r=panel_rect();queue_view_.move(x-r.x,y-r.y);if(queue_view_.held()||queue_view_.dragging())panel_dirty_=true;
    if(queue_view_.held()||r.contains(x,y)) {hover_=B_NONE;chrome.hot=WindowChrome::None;return;}
  }
  if(cc_drag_) {
    if(cc_bar_.h>cc_thumb_.h)cc_scroll_.snap(std::clamp((y-panel_rect().y-cc_grab_-cc_bar_.y)*cc_scroll_max()/(cc_bar_.h-cc_thumb_.h),0.,cc_scroll_max()));
    sub_scrollbar();panel_dirty_=true;return;
  }
  if (dragging_dock_ || drag_pending_) {
    if (drag_pending_ && std::abs(x - down_x_) + std::abs(y - down_y_) > 3 * s_) { drag_pending_ = false; dragging_dock_ = true; }
    if (dragging_dock_) dock_drag_to(x, y);
    return;
  }
  if (scrubbing_) {
    if (!scrub_live_ && std::abs(x - scrub_x0_) > 3 * s_) scrub_live_ = true;
    if (scrub_live_) {
      last_now_ = std::max(last_now_, now);  // (the hand's speed is measured by it: seek_scrub)
      seek_scrub(x, false);
      if (!in.audio_only && std::fabs(scrub_t_ - last_preview_req_) > 0.0) { last_preview_req_ = scrub_t_; act(PA::Preview, scrub_t_); }
    }
    return;
  }
  if (vol_drag_) { set_volume_from(x); return; }
  if (slider_row_ >= 0) {
    // (1.5) a picture's slider moved by two art px: the rest of the panel steps aside at once
    if (pic_press_ && !pic_solo_ && std::abs(x - pic_press_x_) >= 2 * s_) { pic_solo_ = pic_solo_last_ = pic_press_; panel_dirty_ = true; }
    slider_set(slider_row_, x, true);
    return;
  }
  if (press_ == P_VIDEO && free_dock_grab_ && std::abs(x - press_x_) + std::abs(y - press_y_) > 3 * s_) {
    pending_click_ = P_NONE;
    second_click_ = false;
    press_ = P_NONE;
    free_dock_grab_ = false;
    dragging_dock_ = true;  // from here on, the same drag as the bar with a background
    mouse_move(x, y, now);
    return;
  }
  if (press_ != P_NONE && std::abs(x - press_x_) + std::abs(y - press_y_) > 4 * s_) {
    pending_click_ = P_NONE;
    second_click_ = false;
    if (press_ == P_SUB) {
      in.style.pos = picture_pos(lifted_pos());
      subtitle_lift_.snap(0);
      begin_sub_edit(now);
      sub_drag_ = true;
      sub_settling_ = false;
      sub_start_pos_ = in.style.pos;
      sub_start_y_ = press_y_;
      update_sub_layers();
    } else if (press_ == P_STRIP || press_ == P_GRIP || (press_ == P_VIDEO && mini_ && !in.fullscreen)) {
      win_drag_ = true;  // the mini player moves by the whole picture, a click still pauses
      act(PA::WinDragBegin);
    }
    press_ = P_NONE;
  }
  if (win_drag_) return;
  if (sub_drag_) {
    // (1.4.1) moved on the screen, kept as the picture's position (under it when dropped in the band)
    const double wraw = std::clamp(placed_pos(sub_start_pos_) + (y - sub_start_y_) * 100.0 / std::max(1, h_), kSubPosMin, kSubPosMax);
    in.style.pos = snap_sub(picture_pos(wraw));
    act(PA::StyleLive);
    update_sub_layers();
    return;
  }
  {
    // the toast's folder button and the back arrow sit outside the dock: they take the pointer first
    bool on_btn = false;
    bool on_toast = toast_hit(x, y, &on_btn);
    const bool toast_hot = on_btn;  // (the resume notice too: its "from the start" is its button, 29/11)
    toast_over_ = on_toast;
    if (toast_hot != toast_hot_) { toast_hot_ = toast_hot; toast_dirty_ = true; }
    const bool on_skip = !on_toast && hit_panel(x, y, nullptr) == -1 && skip_hit(x, y);
    if (skip_i_ >= 0 && on_skip != skip_hot_) { skip_hot_ = on_skip; skip_dirty_ = true; }
    back_hot_ = !on_toast && !on_skip && hit_panel(x, y, nullptr) == -1 && back_hit(x, y);
    if (on_toast || on_skip || back_hot_) {
      if (hover_ != B_NONE) { hover_ = B_NONE; dock_dirty_ = true; }
      if (phover_ != -1) { phover_ = -1; panel_dirty_ = true; }
      chrome.hot = WindowChrome::None;
      sub_hover_ = false;
      return;
    }
  }
  int part = -1;
  int pr = hit_panel(x, y, &part);
  if (pr != phover_ || part != ppart_) { phover_ = pr; ppart_ = part; panel_dirty_ = true; }
  int b = pr == -1 ? hit_dock(x, y) : B_NONE;
  if (b == B_TIMELINE && hover_ != B_TIMELINE) {
    // (the mini player: back on the line within half a second, the picture shown stays until the
    // next one comes, instead of an empty card again)
    if (mini_row_ && tl_left_at_ >= 0 && now - tl_left_at_ < kTimelineBack) { ++preview_epoch_; last_preview_req_ = -100; }
    else begin_preview();
  }
  if (hover_ == B_TIMELINE && b != B_TIMELINE) tl_left_at_ = now;
  if (b != hover_) { hover_ = b; dock_dirty_ = true; }
  hover_since_ = now;  // tooltips wait for the mouse to rest
  if (hover_ == B_TIMELINE && in.dur > 0) {
    dock_dirty_ = true;
    double t = time_at(x);
    if (!in.audio_only && std::fabs(t - last_preview_req_) > 0.0) { last_preview_req_ = t; act(PA::Preview, t); }  // music has no frames to show
  }
  chrome.hot = (pr == -1 && b == B_NONE) ? chrome.hit(x, y, w_) : WindowChrome::None;
  bool sh = pr == -1 && b == B_NONE && chrome.hot == WindowChrome::None && panel_ == Panel::None && sub_draggable() &&
            sub_hit(x, y);
  if (sh != sub_hover_) sub_hover_ = sh;  // nothing is drawn: only the cursor changes
}

void PlayView::mouse_down(int x, int y, double now) {
  if (viewport_transition_) return;
  mx_ = x; my_ = y;
  activity(now);
  int part = -1;
  swallow_up_ = false;
  press_ = P_NONE;
  second_click_ = false;
  activation_press_ = activation_click; activation_click = false;
  if (pending_click_ != P_NONE && now - last_click_t_ >= double_click_time_) commit_click();
  Press prior_click = pending_click_;
  pending_click_ = P_NONE; // controls, menus and subtitles consume the pending gesture
  {
    bool on_btn = false;
    if (!toast_hit(x, y, nullptr) && hit_panel(x, y, nullptr) == -1 && skip_hit(x, y)) {  // "skip intro"
      skip_now();
      swallow_up_ = true;
      return;
    }
    if (toast_hit(x, y, &on_btn)) {  // a click on the toast never pauses; its button opens the folder
      if (next_toast_) act(on_btn ? PA::CancelNext : PA::NextEpisode);
      else if (toast_resume_) { if (on_btn) resume_from_start(now); }
      else if (on_btn && toast_sync_) { act(PA::SubSyncUndo); toast_alpha_ = 0; toast_text_.clear(); toast_dirty_ = true; }
      else if (on_btn && toast_online_) { act(PA::OnlineAuto, 1); in.online_auto = true; toast_alpha_ = 0; toast_text_.clear(); toast_dirty_ = true; }
      else if (on_btn && toast_account_) { toast_alpha_ = 0; toast_text_.clear(); toast_dirty_ = true; open_account(now); }
      else if (on_btn) act(PA::OpenFrameFolder);
      swallow_up_ = true;
      return;
    }
  }
  if (music_link_.w > 0 && music_link_.contains(x, y)) {
    // the album's list: opens beside the cover, and the same line closes it
    if (panel_ == Panel::Queue) close_panel(); else open_panel(Panel::Queue, B_QUEUE, now);
    music_key_.clear();
    swallow_up_ = true;
    return;
  }
  if(panel_==Panel::Queue&&panel_rect().contains(x,y)) {
    Rect r=panel_rect();queue_view_.down(x-r.x,y-r.y);panel_dirty_=true;return;
  }
  if(list_panel()&&cc_scroll_max()>0) {
    Rect r=panel_rect();int lx=x-r.x,ly=y-r.y;
    if(cc_viewport_.contains(lx,ly)&&lx>=cc_bar_.x-4*cc_scale_) {
      cc_drag_=true;phover_=-1;cc_grab_=cc_thumb_.contains(lx,ly)?ly-cc_thumb_.y:cc_thumb_.h*.5;
      mouse_move(x,y+1,now);mouse_move(x,y,now);panel_dirty_=true;return;
    }
    cc_scroll_.snap(cc_scroll_.x);
  }
  int pr = hit_panel(x, y, &part);
  if (pr >= 0) { panel_click(pr, part, x, now); return; }
  if (pr == -2) return;
  int b = hit_dock(x, y);
  // music's list stays open under the playback (15/11): previous, next, play, the timeline and the
  // volume act on it, and the list follows the song that comes, as the keys always did. (1.5,
  // 11/12) shuffle and repeat too: they change the list's "next", the thing to look at as they turn
  // (1.5, 11/12) the window's own buttons (minimize, maximize, close, pin) act at the first click
  // with a layer open, as in any window: the click only closed the layer (music's list stays)
  const bool window_button = b == B_NONE && chrome.hit(x, y, w_) != WindowChrome::None;
  const bool list_stays = panel_ == Panel::Queue && music_list_ok() &&
      (b == B_PREV || b == B_NEXT || b == B_PLAY || b == B_REW || b == B_FWD || b == B_TIMELINE || b == B_VOL || b == B_VOLBAR ||
       b == B_SHUFFLE || b == B_LOOP || window_button);
  if (panel_ != Panel::None && !list_stays && !(panel_ == Panel::Style && b == B_NONE && sub_hit(x, y))) {
    // another button of the bar: the layer closes and the button acts at once (its own panel
    // button just closes it). Anything else: the click only dismisses, no pause, no seek
    bool other_button = window_button || (b != B_NONE && b != B_DOCKBG && b != B_TIMELINE && b != B_VOLBAR && b != panel_btn_);
    close_panel();
    dock_dirty_ = true;
    if (!other_button) { swallow_up_ = true; return; }
  }
  if (b == B_NONE && panel_ == Panel::Style && sub_hit(x, y) && style_caps(in.style, in.kind).position) {
    in.style.pos = picture_pos(lifted_pos());  // grab it where it is on screen, no jump
    subtitle_lift_.snap(0);
    begin_sub_edit(now);
    sub_drag_ = true;
    sub_settling_ = false;
    sub_start_pos_ = in.style.pos;
    sub_start_y_ = y;
    update_sub_layers();
    return;
  }
  if (b == B_NONE && back_hit(x, y)) {  // on release (like "fechar vídeo"): home, or from the mini player the full player
    if (in.mini_player) expand_on_release_ = true;
    else if (card_ && cmode_ == 2) fs_on_release_ = true;  // (Micro: the corner is full screen)
    else close_on_release_ = true;
    return;
  }
  if (b == B_NONE && panel_ == Panel::None) {
    // tall: a song of the queue under the words (the one playing: pause or play)
    if (const int row = fila_row_at(x, y); row >= 0) {
      if (in.queue[row].current) activate(B_PLAY, now);
      else act(PA::QueuePlay, 0, in.queue[row].id);
      swallow_up_ = true;
      return;
    }
  }
  switch (b == B_NONE ? chrome.hit(x, y, w_) : WindowChrome::None) {
    case WindowChrome::Min: act(PA::WinMin); return;
    case WindowChrome::Max: act(PA::WinMax); return;
    case WindowChrome::Close: act(PA::WinClose); return;
    case WindowChrome::Pin: act(PA::WinPin); return;
    default: break;
  }
  switch (b) {
    case B_NONE:
      // decided on release: a click pauses, a drag moves the subtitle (or the window, from the top strip)
      press_ = sub_draggable() && sub_hit(x, y) ? P_SUB : (y < kStrip * s_ && !in.fullscreen ? P_STRIP : P_VIDEO);
      press_x_ = x; press_y_ = y;
      // "without background": the bar has no surface to hold, so a drag that starts on its empty
      // places moves it (a click there is still a click on the picture)
      free_dock_grab_ = press_ == P_VIDEO && in.controls_free && !mini_ && !stack_ && !music_full_ && vis_.v > 0.5 && dock_rect().contains(x, y);
      if (free_dock_grab_) { Rect d = dock_rect(); grab_x_ = x - d.x; grab_y_ = y - d.y; down_x_ = x; down_y_ = y; }
      if (press_ != P_SUB) pending_click_ = prior_click;
      second_click_ = pending_click_ == press_ && now - last_click_t_ < double_click_time_ &&
                      std::abs(x - last_click_x_) < 6 * s_ && std::abs(y - last_click_y_) < 6 * s_;
      if (!second_click_ && pending_click_ != P_NONE) commit_click();
      break;
    case B_TIMELINE:
      if (hover_ != B_TIMELINE) begin_preview();
      hover_ = B_TIMELINE;
      scrubbing_ = true; scrub_live_ = false; scrub_x0_ = x; scrub_sent_ = -1;
      scrub_moved_at_ = scrub_exact_sent_ = -1; scrub_speed_ = 0; scrub_prev_now_ = now; scrub_prev_x_ = x;
      seek_scrub(x, false);
      if (!in.audio_only) { last_preview_req_ = scrub_t_; act(PA::Preview, scrub_t_); }
      break;
    case B_VOLBAR: vol_drag_ = true; set_volume_from(x); break;
    case B_DOCKBG: {
      // the mini player's bar stays where it belongs, but the window moves from it like from the
      // picture (it covers most of a small window: a drag there was dead, more so with the pin on,
      // which keeps the bar shown). Music's stacked bar stays put too
      if (mini_ && !in.fullscreen) { press_ = P_GRIP; press_x_ = x; press_y_ = y; pending_click_ = P_NONE; break; }
      if (stack_ || music_full_) { swallow_up_ = true; break; }
      Rect d = dock_rect();
      drag_pending_ = true;
      grab_x_ = x - d.x; grab_y_ = y - d.y;
      down_x_ = x; down_y_ = y;
      break;
    }
    default:
      // (17/11, Biel: play/pause pressed with the pointer shows no sign: the button itself answers,
      // under the eye. ⏪ ⏩ keep theirs (how far they went); the picture, the keys and the phone too)
      bar_press_ = true;
      activate(b, now);
      bar_press_ = false;
  }
  if (press_ == P_NONE || press_ == P_SUB || press_ == P_GRIP) pending_click_ = P_NONE;
  dock_dirty_ = true;
}

void PlayView::commit_click() { pending_click_ = P_NONE; }

void PlayView::mouse_up(int x, int y, double now) {
  if (hold_dir_) { hold_dir_ = 0; panel_dirty_ = true; }  // (a delay button let go: its repeat ends)
  if (viewport_transition_) return;
  activity(now);
  if (close_on_release_) { close_on_release_ = false; act(PA::CloseVideo); return; }
  if (expand_on_release_) { expand_on_release_ = false; act(PA::MiniPlayer, 0); return; }
  if (fs_on_release_) { fs_on_release_ = false; act(PA::Fullscreen); return; }
  if (swallow_up_) { swallow_up_ = false; return; }
  if(cc_drag_) {cc_drag_=false;panel_dirty_=true;return;}
  // (1.5, 12/12, Biel's video) music's list open: the release is the list's only when the press was
  // (a row, its buttons). The timeline and the volume act with the list open (15/11): their release
  // went to the list and the scrub was never let go, so the timeline took no click and its dot
  // followed the bare mouse. Now they are let go below, as with the list closed
  if(panel_==Panel::Queue&&(queue_view_.held()||!(scrubbing_||vol_drag_))) {
    Rect r=panel_rect();queue_event(queue_view_.up(x-r.x,y-r.y),now);panel_dirty_=true;return;
  }
  win_drag_ = false;
  if (press_ == P_SUB || press_ == P_GRIP) press_ = P_NONE;  // a click on the subtitle (or the mini bar's background) never pauses
  if (press_ != P_NONE) {
    // The first click already responded. A double click explicitly restores
    // the pre-gesture state, rather than cycling a possibly stale engine state.
    // Music: a click on the scene only wakes the controls; pausing a song is the bar's button,
    // the space bar or a media key (a click to come back to the window must not stop the music)
    const bool music_scene = in.audio_only && in.cover_scene;
    if (second_click_ && pending_click_ == press_) {
      pending_click_ = P_NONE;
      if (press_ == P_VIDEO && !music_scene && click_toggled_) {  // undo the first click's pause
        in.paused=click_was_paused_; act(PA::TogglePause,in.paused);
        morph_.target=in.paused?0:1; flash_t0_=-10; dock_dirty_=true;
        // (1.5, 11/12) paused, the first click had played it a moment: the picture goes back to
        // the frame it was on, not one or two further (Biel's PC)
        if (click_was_paused_ && in.dur > 0) act(PA::SeekAbsExact, click_at_);
      }
      act(press_ == P_STRIP ? PA::WinMax : PA::Fullscreen);
      last_click_t_ = -10;
    } else {
      click_was_paused_=in.paused; click_at_=in.time;
      // the click that brought an inactive window forward only wakes it; the next one pauses
      click_toggled_ = press_ == P_VIDEO && !music_scene && !activation_press_;
      if (click_toggled_) activate(B_PLAY,now);
      pending_click_ = press_;
      last_click_t_ = now; last_click_x_ = x; last_click_y_ = y;
    }
    second_click_ = false;
    press_ = P_NONE;
  }
  if (scrubbing_) { seek_scrub(scrub_live_ ? x : scrub_x0_, true); scrubbing_ = false; dock_dirty_ = true; }
  if (vol_drag_) { vol_drag_ = false; dock_dirty_ = true; }
  if (slider_row_ >= 0) { slider_set(slider_row_, x, false); slider_row_ = -1; panel_dirty_ = true; }
  if (pic_solo_ || pic_press_) { pic_solo_ = 0; pic_press_ = 0; panel_dirty_ = true; }  // (1.5) the whole panel back
  if (in.picture_compare) { in.picture_compare = false; act(PA::PictureCompare, 0); panel_dirty_ = true; }
  if (sub_drag_) {
    sub_drag_ = false;
    // settle softly on the nearest guide if close, else stay where released
    double target = in.style.pos;
    const double snaps[3] = {kSubPosTop, kSubPosCenter, kSubPosBottom};
    for (double sn : snaps) if (std::fabs(target - sn) < 3.0) target = sn;
    sub_spring_.snap(in.style.pos);
    sub_spring_.target = target;
    sub_settling_ = true;
    style_y_ = -1;  // the subtitle moved: the editor may pick a better place once
    update_sub_layers();
    act(PA::SubEdit, 0);  // colour and playback come back
    if (panel_ == Panel::None) {
      // the controls stay away until the mouse moves again, so the subtitle is seen where it stays
      vis_.v = vis_.target = 0;
      still_x_ = x; still_y_ = y;
      last_activity_ = now - 1e3;
      edit_.snap(0);
    }
  }
  drag_pending_ = false;
  free_dock_grab_ = false;
  if (dragging_dock_) {
    dragging_dock_ = false;
    update_ghost();
    if (ghost_ >= 0) place.anchor = (DockAnchor)ghost_;  // exactly what the corners showed
    else {
      double m = kMargin * s_;
      place.anchor = DockAnchor::Free;
      place.fx = shift_ || side_room() < 24 * s_ ? 0.5 : clamp01((px_.x - m) / std::max(1.0, w_ - dw_ - 2 * m));  // narrow (or Shift): centred
      place.fy = clamp01((py_.x - m) / std::max(1.0, h_ - dh_ - 2 * m));
    }
    ghost_ = -1;
    double tx, ty;
    place_target(tx, ty);
    px_.target = tx;
    py_.target = ty;
    act(PA::Placement);
  }
}

void PlayView::drop_gesture(double now) {
  close_on_release_ = expand_on_release_ = fs_on_release_ = swallow_up_ = false;
  press_ = P_NONE; second_click_ = false;
  if (scrubbing_) { scrubbing_ = scrub_live_ = false; dock_dirty_ = true; }
  if (!dragging()) return;
  if (panel_ == Panel::Queue) {  // (its own release is the list's: the list lets go of what it held)
    cancel_queue_gesture();
    vol_drag_ = dragging_dock_ = drag_pending_ = sub_drag_ = win_drag_ = false;
    slider_row_ = -1; dock_dirty_ = true;
    return;
  }
  mouse_up(std::max(0, mx_), std::max(0, my_), now);
}

void PlayView::release_lost(double now) {
  if (!dragging()) return;
  if (panel_ == Panel::Queue && queue_view_.held()) { cancel_queue_gesture(); return; }
  mouse_up(std::max(0, mx_), std::max(0, my_), now);
}

void PlayView::right_click(int x, int y, double now) {
  pending_click_ = P_NONE;
  second_click_ = false;
  mx_ = x; my_ = y;
  activity(now);
  // the speed's button: its whole menu (the click steps through the usual speeds, 16/11)
  if (vis_.v > 0.5 && hit_dock(x, y) == B_SPEED) {
    if (panel_ == Panel::Speed) close_panel(); else open_panel(Panel::Speed, B_SPEED, now);
    dock_dirty_ = true;
    return;
  }
  // the bar is a control surface: a right click on it means nothing (the menu belongs to the picture)
  const bool on_bar = vis_.v > 0.5 && dock_rect().contains(x, y);
  // the mini player is a quick look: no menu on the picture (back to full size has the corner's
  // arrow, Esc and Ctrl+M; the rest is the full player's)
  const bool no_menu = on_bar || (in.mini_player && !in.fullscreen);
  if (panel_ != Panel::None) {
    // (1.5, 12/12) a right click on the picture with a menu open opens the picture's menu at once, as
    // in Windows: it only closed the open one, and the menu came at the second click (Biel's PC, Esc
    // from "atalhos" back to "sobre o Cue", then a right click). On the menu itself, on the bar,
    // with music's list open, or over this same menu (a second right click), it still only closes
    const bool on_menu = pvis_.v > 0 && panel_rect().contains(x, y);
    const bool only_close = on_menu || no_menu || panel_ == Panel::Queue || panel_ == Panel::Context;
    close_panel();
    if (only_close) return;
  }
  if (no_menu) return;
  ctx_x_ = x;
  ctx_y_ = y;
  open_panel(Panel::Context, B_NONE, now);
}

void PlayView::wheel(double dir, double now) {
  activity(now);
  if(list_panel()&&panel_rect().contains(mx_,my_)) {
    if(!cc_drag_)cc_scroll_.target=std::clamp(cc_scroll_.target-dir*cc_row_h_*3.,0.,cc_scroll_max());
    panel_dirty_=true;return;
  }
  if(panel_==Panel::Queue&&panel_rect().contains(mx_,my_)) {queue_view_.wheel(dir);panel_dirty_=true;return;}
  // tall: over its queue, when it holds more than fits, the wheel moves the list
  if (card_ && cmode_ == 5 && panel_ == Panel::None && fila_.contains(mx_, my_) && (int)in.queue.size() > fila_shown()) {
    fila_top_ = std::clamp(fila_top_ - (dir > 0 ? 1 : -1) * 2, 0, std::max(0, (int)in.queue.size() - fila_shown()));
    fila_hot_ = fila_row_at(mx_, my_);
    return;
  }
  const double v = std::clamp(in.volume + 5 * dir, 0.0, kVolMax);
  act(PA::Volume, v);
  // with no volume line on the bar (folded, or the mini player), the level shows in the middle
  if (panel_ == Panel::Volume) { in.volume = v; build_rows(); layout_rows(); panel_dirty_ = true; return; }  // the column shows it
  if (mini_ || vol_folded_) flash_volume(v, now);
}

// (1.5) a light running through words at work, again and again (the sync's, 24/11, and now the
// look online's): each letter brighter as the light passes it
int PlayView::pass_marks_w() const {
  int w = 9 + 3 + 2;               // the eye and its air
  if (in.caps_lock) w += 7 + 4;    // Caps Lock before it
  return w;
}

void PlayView::set_caps_lock(bool on, double now) {
  if (on == in.caps_lock) return;
  in.caps_lock = on;
  if (panel_ != Panel::Account) return;
  build_rows(); layout_rows(); panel_dirty_ = true;
  changed(now);
}

void PlayView::shimmer_text(Canvas& c, const std::string& label, int x, int y, double s, double since, Rgb base) {
  const Palette& p = P();
  const double u = std::fmod(std::max(0.0, last_now_ - since), kShimmer) / kShimmer * 1.8 - 0.4;
  const int lw = std::max(1, text_w(label, s));
  size_t i = 0;
  while (i < label.size()) {
    const size_t from = i;
    next_cp(label, i);
    const std::string ch = label.substr(from, i - from);
    const int cx = x + text_w(label.substr(0, from), s);
    const double d = ((cx + text_w(ch, s) / 2.0 - x) / lw - u) / 0.22;
    text(c, ch, cx, y, s, mix(base, mix(p.fg, state_ink(), 0.6), 0.35 + 0.65 * std::exp(-d * d)));
  }
}

// (1.5) "volume equilibrado": one switch, like YouTube's "stable volume". Where it acts is the
// person's (7/12, Biel): beside the switch, the choice in a word ("smart" by default: films of 10
// minutes or more, never music) with an arrow into its page. On a file outside that choice it
// still answers. The word is always the choice's, whatever plays (Biel, 7/12: a clip said "só em
// filmes" where "smart" was; what smart does is said on its page)
void PlayView::even_row(Row* ev) {
  ev->checked = in.even_volume; ev->icon = "level";
  ev->tag = tr(kEvenWhereShort[(int)even_where_of(in.even_where)]);
}

void PlayView::seek_scrub(int x, bool final) {
  scrub_t_ = time_at(x);
  // Audio keeps playing/drawing while the hand chooses a new point. Repeated
  // decoder flushes would keep restarting the waveform; commit once on release.
  // A plain click is one exact jump on release: the quick keyframe jump on the press showed the
  // keyframe's picture for a moment and then the exact one (a frame that skipped and came back).
  // Keyframe previews start only once the hand really drags (more than 3 px), and only when the
  // point moved, so a still press or the jitter of a click never asks for one.
  if (final) act(PA::SeekAbsExact, scrub_t_);
  else if (!in.audio_only && scrub_live_ && scrub_t_ != scrub_sent_) {
    // (1.5) how fast the hand goes through the film: fast, the keyframe nearest (quick, a little
    // off); slow, the exact frame (it was all keyframes: the picture hopped between them, behind
    // or ahead of the hand). Resting, the exact one comes in tick
    const double now = last_now_;
    const double dt = now - scrub_prev_now_;
    const double px = std::abs(x - scrub_prev_x_) / std::max(1.0, (double)s_);
    if (dt > 0 && dt < 0.5) scrub_speed_ = 0.5 * scrub_speed_ + 0.5 * px / dt;
    else if (dt >= 0.5) scrub_speed_ = 0;  // (after a pause: a slow start)
    else scrub_speed_ = kScrubExactSpeed * 2;  // (the first move: as fast until it is known)
    scrub_prev_x_ = x;
    scrub_prev_now_ = now;
    scrub_moved_at_ = now;
    scrub_sent_ = scrub_t_;
    if (scrub_speed_ < kScrubExactSpeed) { scrub_exact_sent_ = scrub_t_; act(PA::SeekScrubExact, scrub_t_); }
    else act(PA::SeekAbs, scrub_t_);
  }
  dock_dirty_ = true;
}

void PlayView::set_volume_from(int x) {
  Rect d = dock_rect();
  for (auto& hb : hots_)
    if (hb.id == B_VOLBAR) {
      int bx = d.x + hb.r.x + 2 * s_, bw = hb.r.w - 4 * s_;
      double v = std::round(clamp01((x - bx) / (double)bw) * kVolMax);
      if (std::fabs(v - 100) <= 3) v = 100;  // the natural level is easy to land back on
      act(PA::Volume, v);
      in.volume = v;
      if (in.muted && v > 0) act(PA::ToggleMute);
    }
  dock_dirty_ = true;
}

void PlayView::open_panel_for_preview(int which, double now) {
  Panel pn = which == 0 ? Panel::CC : which == 1 ? Panel::Style : which == 2 ? Panel::Audio : which == 4 ? Panel::Speed : which == 5 ? Panel::About : which == 6 ? Panel::FileInfo : which == 7 ? Panel::Language : which == 8 ? Panel::Context : which == 9 ? Panel::AudioMix : which == 10 ? Panel::Queue : which == 11 ? Panel::Settings : which == 13 ? Panel::Online : which == 14 ? Panel::Account : which == 15 ? Panel::Picture : which == 16 ? Panel::EvenVol : Panel::More;  // (12, as 3: "...", as before 1.5; the online page took 12 for a while and the tests meant for "..." saw it instead)
  int btn = which == 2 ? B_AUDIO : (which == 3 || which == 7 || which == 11 || which == 15 || which == 16) ? B_MORE : which == 4 ? B_SPEED : which == 8 ? B_NONE : which == 10 ? B_QUEUE : B_CC;
  activity(now);
  open_panel(pn, btn, now);
}

// ── keyboard shortcuts ─────────────────────────────────────────────
// The sheet that ? opens (and About's link): every key Cue answers to, in four groups. Two
// columns when the window is wide enough, one otherwise; rows close up in a short window. Keys
// are small filled caps on the right of each entry, so the eye runs down a column of keys.
namespace {
struct KeyEntry { str::Id label; std::vector<const char*> caps; };
struct KeyGroup { str::Id title; std::vector<KeyEntry> entries; };
// "@ctrl" and friends are the keys' own names in the interface language (strg, maj, espace...)
const std::vector<KeyGroup>& key_groups() {
  static const std::vector<KeyGroup> g = {
      {str::keys_playback, {{str::keys_play_pause, {"@space"}},
                            {str::keys_seek, {"\xe2\x86\x90", "\xe2\x86\x92"}},
                            {str::keys_seek_long, {"@shift", "\xe2\x86\x90", "\xe2\x86\x92"}},
                            {str::keys_seek_fine, {"@ctrl", "\xe2\x86\x90", "\xe2\x86\x92"}},
                            {str::keys_frame, {",", "."}},
                            {str::keys_seek_percent, {"0-9"}},
                            {str::keys_chapters, {"@pgup", "@pgdn"}},
                            {str::keys_skip, {"@enter"}},
                            {str::keys_volume, {"\xe2\x86\x91", "\xe2\x86\x93"}},
                            {str::keys_mute, {"m"}},
                            {str::keys_speed, {"[", "]"}},
                            {str::keys_speed_reset, {"\\"}},
                            {str::keys_repeat, {"l"}}}},
      {str::keys_subtitles, {{str::keys_sub_menu, {"c"}}, {str::keys_sub_toggle, {"s"}}, {str::keys_sub_delay, {"z", "x"}}, {str::keys_sub_sync, {"a"}}}},
      {str::keys_files, {{str::keys_prev_next, {"p", "n"}},
                         {str::keys_up_next, {"q"}},
                         {str::keys_open, {"@ctrl", "o"}},
                         {str::keys_open_folder, {"@ctrl", "@shift", "o"}},
                         {str::keys_paste, {"@ctrl", "v"}}}},
      {str::keys_window, {{str::keys_fullscreen, {"f"}},
                          {str::keys_back, {"@esc"}},
                          {str::keys_pin, {"@ctrl", "t"}},
                          {str::more_mini_player, {"@ctrl", "m"}},
                          {str::keys_ui_size, {"@ctrl", "+", "-"}},
                          {str::keys_these, {"?"}}}},
  };
  return g;
}
std::string key_name(const char* cap) {
  std::string c = cap;
  if (c == "@ctrl") return tr(str::keys_ctrl);
  if (c == "@shift") return tr(str::keys_shift);
  if (c == "@esc") return tr(str::keys_esc);
  if (c == "@space") return tr(str::keys_space);
  if (c == "@pgup") return tr(str::keys_pgup);
  if (c == "@pgdn") return tr(str::keys_pgdn);
  if (c == "@enter") return tr(str::keys_enter);
  return c;
}
}  // namespace

int PlayView::key_cap_w(const std::string& cap) { return std::max(11, text_w(cap, 1) + 6); }

bool PlayView::keys_fit_now() {
  std::vector<Row> kept;
  kept.swap(rows_);
  build_keys();
  rows_.swap(kept);
  return keys_fit_;
}

void PlayView::build_keys() {
  auto& g = key_groups();
  using Half = Row::KeyHalf;
  // (1.5, 8/12) a song: only the keys a song answers (no frames, no "0-9", no skipping an opening,
  // no subtitles), not a sheet of keys that do nothing there
  auto video_only = [&](const KeyGroup& grp, const KeyEntry* e) {
    if (!in.audio_only) return false;
    if (grp.title == str::keys_subtitles) return true;
    return e && (e->label == str::keys_frame || e->label == str::keys_seek_percent || e->label == str::keys_skip);
  };
  auto lines = [&](size_t from, size_t to, bool titles = true) {
    std::vector<Half> out;
    for (size_t i = from; i < to; ++i) {
      if (video_only(g[i], nullptr)) continue;
      if (titles) out.push_back({tr(g[i].title), {}, true});
      for (auto& e : g[i].entries) {
        if (video_only(g[i], &e)) continue;
        Half h{tr(e.label), {}, false};
        for (auto* c : e.caps) h.caps.push_back(key_name(c));
        out.push_back(h);
      }
    }
    return out;
  };
  // a column is as wide as its longest entry plus its widest keys
  auto width = [&](const std::vector<Half>& col) {
    int lw = 0, kw = 0;
    for (auto& h : col) {
      if (h.section) { lw = std::max(lw, text_w(h.label, 1)); continue; }
      int k = 0;
      for (auto& c : h.caps) k += key_cap_w(c) + 2;
      lw = std::max(lw, text_w(h.label, 1));
      kw = std::max(kw, k);
    }
    return 6 + lw + 12 + kw + 4;
  };
  auto R = [&](RK k, RowId id, std::string label = "") { Row r; r.k = k; r.id = id; r.label = std::move(label); rows_.push_back(r); return &rows_.back(); };
  auto a = lines(0, 2), b = lines(2, g.size()), all = lines(0, g.size());
  int two = std::max(width(a), width(b)), one = width(all);
  // the whole sheet, never cut: two columns where the width allows, rows closing up, then a
  // smaller scale in half steps (as up next does in a small window); clear of the window's buttons
  auto tall = [&](const std::vector<Half>& col, bool compact) {
    int h = 0;
    for (auto& x : col) h += compact ? (x.section ? 13 : 11) : (x.section ? 17 : 13);
    return h;
  };
  // (1.5, 8/12) the room it has: under the window's buttons (the back arrow, in full screen) and
  // above the bar, which "?" brings up with it. It was the whole window's height: on a notebook the
  // sheet covered the bar's top in five languages, and in a half window much more
  const Rect bar = dock_rect();
  const int bottom = bar.h > 0 && bar.cy() > h_ / 2 && !in.mini_player ? bar.y - (int)std::lround(8 * s_) : h_ - (int)std::lround(8 * s_);
  const int room_h = bottom - keys_top();
  bool done = false;
  for (double sc = panel_s(); sc >= 1 && !done; sc -= 0.5) {
    for (int cols : {2, 1}) {
      int colw = cols == 2 ? two : one, W = cols * colw + (cols - 1) * 10 + 4;
      if (W * sc > w_ - 8 * sc) continue;
      for (bool compact : {false, true}) {
        int H = 8 + 18 + (cols == 2 ? std::max(tall(a, compact), tall(b, compact)) : tall(all, compact));
        if (H * sc <= room_h) {
          keys_s_ = sc; keys_cols_ = cols; keys_col_w_ = colw; keys_compact_ = compact; done = true;
          break;
        }
      }
      if (done) break;
    }
  }
  keys_fit_ = true;
  if (!done) {
    // the smallest window at the smallest size: two narrow columns (long names shortened, every
    // key kept), and without the groups' names if even that is too tall
    keys_s_ = 1; keys_cols_ = 2; keys_compact_ = true;
    keys_col_w_ = std::max(60, std::min(two, (w_ - 8 - 10 - 4) / 2));
    if (8 + 18 + std::max(tall(a, true), tall(b, true)) > room_h) {
      // (without the names the groups need not end with a column: half the keys in each, 1.4.2's
      // `a` made the first column one line too tall for Cue's smallest window)
      auto every = lines(0, g.size(), false);
      const size_t half = (every.size() + 1) / 2;
      a.assign(every.begin(), every.begin() + (long)half);
      b.assign(every.begin() + (long)half, every.end());
      // (1.5, QA) even so taller than the window (a song's strip at its lowest, 96 px at 100%):
      // it would run off the window's foot
      keys_fit_ = 8 + 18 + std::max(tall(a, true), tall(b, true)) <= h_ - keys_top();
    }
  }
  R(RK::CloseHeader, R_DISMISS, tr(str::keys_title));
  // each column flows on its own (layout_rows starts the second one at the top again)
  if (keys_cols_ == 2) {
    for (auto& h : a) { Row* r = R(RK::Keys, R_NONE); r->kh = h; r->kcol = 0; }
    for (auto& h : b) { Row* r = R(RK::Keys, R_NONE); r->kh = h; r->kcol = 1; }
  } else {
    for (auto& h : all) { Row* r = R(RK::Keys, R_NONE); r->kh = h; }
  }
}

void PlayView::key(const std::string& k, bool shift, bool ctrl, double now) {
  if (viewport_transition_ && k=="esc") return; // never close media during a pending fullscreen change
  pending_click_ = P_NONE;
  second_click_ = false;
  const int digit = k == "zero" ? 0 : k.size() == 1 && k[0] >= '0' && k[0] <= '9' ? k[0]-'0' : -1;
  if (digit >= 0) {
    // Predictable at any duration; never let a compact player, menu or drag seek by accident.
    if (!shift && !ctrl && !in.audio_only && !in.mini_player && panel_ == Panel::None &&
        !viewport_transition_ && !scrubbing_ && !vol_drag_ && !dragging_dock_ && !drag_pending_ &&
        !sub_drag_ && !win_drag_ && in.dur > 0 && std::isfinite(in.dur))
      act(PA::SeekAbsExact, in.dur * (digit / 10.0));
    return;
  }
  // the keyboard controls playback silently; only navigating the UI brings it up
  bool nav = k == "tab" || panel_ != Panel::None || (kb_ && (k == "enter" || k == "left" || k == "right"));
  if (nav) activity(now);
  if(panel_==Panel::Queue) {
    queue_event(queue_view_.key(k,shift,ctrl),now);panel_dirty_=true;
    if(k=="esc"||k=="q"||k=="tab"||k=="up"||k=="down"||k=="left"||k=="right"||k=="home"||k=="end"||k=="pageup"||k=="pagedown"||k=="enter"||k=="delete"||(ctrl&&k=="o"))return;
  }
  if (k == "?" && in.mini_player) return;  // the mini player: no sheet over a small picture
  if (k == "?") {  // the shortcut sheet, from anywhere in playback; ? again closes it
    activity(now);
    if (panel_ == Panel::Keys) close_panel();
    else if (!keys_fit_now()) toast(tr(str::keys_window_small), nullptr, now);  // (1.5, QA: never a sheet cut at the window's foot)
    else open_panel(Panel::Keys, B_NONE, now);
    return;
  }
  if (k == "esc" && panel_ == Panel::CC && in.sub_sync_phase == 1) {
    // listening: Esc on the line stops it (closing the menu does not)
    const int on = kb_ ? pfocus_ : phover_;
    if (on >= 0 && on < (int)rows_.size() && rows_[on].id == R_SUB_SYNC_AUTO) { act(PA::SubSyncCancel); return; }
  }
  if (k == "esc") {
    if (panel_ == Panel::Keys && panel_btn_ == B_MORE) open_panel(Panel::About, B_MORE, now);
    else if ((panel_ == Panel::Language && lang_from_settings_) || panel_ == Panel::About || settings_page()) open_panel(Panel::Settings, panel_btn_, now);
    else if (panel_ == Panel::Settings && anchored_) close_panel();
    else if (panel_ == Panel::Language || panel_ == Panel::Settings || panel_ == Panel::Chapters || panel_ == Panel::Picture) open_panel(Panel::More, B_MORE, now);
    else if (panel_ == Panel::EvenVol) open_panel(even_from_, panel_btn_, now);
    else if (panel_ == Panel::Style || panel_ == Panel::Online) open_panel(Panel::CC, panel_btn_, now);
    else if (panel_ == Panel::Account) open_panel(Panel::Online, panel_btn_, now);
    else if (panel_ == Panel::AudioMix) open_panel(Panel::Audio, panel_btn_, now);
    else if (panel_ == Panel::Speed && panel_btn_ == B_MORE) open_panel(Panel::More, panel_btn_, now);
    else if (panel_ != Panel::None) close_panel();
    else if (kb_) { kb_ = false; focus_ = B_NONE; dock_dirty_ = true; }
    else if (in.fullscreen) act(PA::Fullscreen);
    else if (in.mini_player) act(PA::MiniPlayer, 0);  // the mini player: back to full size first
    else act(PA::CloseVideo);  // last step back: the home
    return;
  }
  if (k == "tab") {
    if (panel_ != Panel::None) {
      kb_ = true;
      std::vector<int> sel;
      for (int i = 0; i < (int)rows_.size(); ++i) if (selectable(rows_[i])) sel.push_back(i);
      if (sel.empty()) return;
      auto it = std::find(sel.begin(), sel.end(), pfocus_);
      int i = it == sel.end() ? -1 : (int)(it - sel.begin());
      int n = (int)sel.size();
      i = i < 0 ? 0 : (i + (shift ? n - 1 : 1)) % n;
      pfocus_ = sel[i];
      if(list_panel())sub_ensure_visible(pfocus_);
      ppart_ = -1;
      panel_dirty_ = true;
      return;
    }
    kb_ = true;
    auto o = focus_order();
    auto it = std::find(o.begin(), o.end(), focus_);
    int i = it == o.end() ? -1 : (int)(it - o.begin());
    int n = (int)o.size();
    i = i < 0 ? (shift ? n - 1 : 0) : (i + (shift ? n - 1 : 1)) % n;
    focus_ = o[i];
    dock_dirty_ = true;
    return;
  }
  // panels own the arrows and Enter while open
  if (panel_ != Panel::None) {
    if (panel_ == Panel::Volume && (k == "up" || k == "down" || k == "left" || k == "right")) {
      panel_adjust(0, (k == "up" || k == "right") ? 1 : -1, now);
      panel_dirty_ = true;
      return;
    }
    // (Page Up / Page Down belong to an open menu: they scroll its list, and step no chapter)
    if(!list_panel()&&(k=="pageup"||k=="pagedown"))return;
    if(list_panel()&&cc_count_&&(k=="home"||k=="end"||k=="pageup"||k=="pagedown")) {
      int row=pfocus_>=cc_first_&&pfocus_<cc_first_+cc_count_?pfocus_:cc_first_;
      if(k=="home")row=cc_first_;
      else if(k=="end")row=cc_first_+cc_count_-1;
      else row=std::clamp(row+(k=="pageup"?-1:1)*std::max(1,cc_viewport_.h/cc_row_h_),cc_first_,cc_first_+cc_count_-1);
      pfocus_=row;kb_=true;sub_ensure_visible(row);return;
    }
    std::vector<int> sel;
    for (int i = 0; i < (int)rows_.size(); ++i) if (selectable(rows_[i])) sel.push_back(i);
    if ((k == "up" || k == "down") && !sel.empty()) {
      kb_ = true;
      auto it = std::find(sel.begin(), sel.end(), pfocus_);
      int i = it == sel.end() ? (k == "down" ? -1 : (int)sel.size()) : (int)(it - sel.begin());
      i = std::clamp(i + (k == "down" ? 1 : -1), 0, (int)sel.size() - 1);
      pfocus_ = sel[i];
      if(list_panel())sub_ensure_visible(pfocus_);
      panel_dirty_ = true;
      return;
    }
    if ((k == "left" || k == "right") && pfocus_ >= 0) {
      Row& r = rows_[pfocus_];
      if (r.k == RK::Slider || r.k == RK::Fonts || r.k == RK::Segmented || r.k == RK::Stepper || r.k == RK::SpeedBar ||
          r.k == RK::Chips) {
        panel_adjust(pfocus_, k == "right" ? 1 : -1, now);
        panel_dirty_ = true;
        return;
      }
      if (r.k == RK::Contacts || r.k == RK::Tools || r.k == RK::Links) { contact_k_ = std::clamp(contact_k_ + (k == "right" ? 1 : -1), 0, std::max(0, (int)r.segs.size() - 1)); panel_dirty_ = true; return; }
      if (r.k == RK::Header && k == "left") { panel_click(pfocus_, -1, 0, now); return; }
      if (r.k == RK::Submenu && k == "right") { panel_click(pfocus_, -1, 0, now); return; }
    }
    if (k == "enter" && pfocus_ >= 0 && rows_[pfocus_].id == R_DELAY) {
      delay_reset(now);  // (the row's arrows move the number; Enter takes it back to zero)
      return;
    }
    if (k == "enter" && pfocus_ >= 0) {
      Row& r = rows_[pfocus_];
      int part = (r.k == RK::Links && !r.parts.empty()) ? std::clamp(contact_k_, 0, (int)r.parts.size() - 1)
                 : (r.k == RK::Contacts || r.k == RK::Tools) ? contact_k_ : -1;
      if (r.k == RK::Slider || r.k == RK::Stepper || r.k == RK::Fonts || r.k == RK::Segmented || r.k == RK::SpeedBar ||
          r.k == RK::Chips) return;
      panel_click(pfocus_, part, 0, now);
      if (close_on_release_) { close_on_release_ = false; act(PA::CloseVideo); }
      return;
    }
  }
  // (the speed's whole menu from the keyboard, as its right click: Shift+Enter on it)
  if (k == "enter" && shift && kb_ && focus_ == B_SPEED) { if (panel_ == Panel::Speed) close_panel(); else open_panel(Panel::Speed, B_SPEED, now); return; }
  if (k == "enter" && kb_ && focus_ != B_NONE) { activate(focus_, now); return; }
  if (k == "enter" && skip_i_ >= 0) { skip_now(); return; }  // the part playing: past it
  if (k == "home" && toast_resume_ && toast_alpha_ > 0.05) { resume_from_start(now); return; }  // (while it shows)
  if (k == "space") {
    act(PA::TogglePause, !in.paused);
    in.ended = false;
    in.paused = !in.paused;
    morph_.target = in.paused ? 0 : 1;
    flash_pause(in.paused, now);
    return;
  }
  if (k == "left" || k == "right") {
    int dir = k == "right" ? 1 : -1;
    if (kb_ && focus_ == B_VOL) { act(PA::Volume, std::clamp(in.volume + 5 * dir, 0.0, kVolMax)); return; }
    // (1.5, a request Biel passed on 5/12: "no shortcut for tiny seek steps") Ctrl: one second
    int sec = ctrl ? 1 : shift ? 30 : 5;
    act(PA::SeekRel, dir * sec);
    flash_seek(dir * sec, now);  // (16/11: also with the bar in view; Biel: the keys' sign did not show)
    return;
  }
  // (1.5) , and . : one frame back or on, paused (as YouTube and mpv); a song has no frames
  if ((k == "," || k == ".") && !ctrl && !in.audio_only) {
    act(PA::FrameStep, k == "." ? 1 : -1);
    if (!in.paused) { in.paused = true; morph_.target = 0; }
    activity(now);
    return;
  }
  if (k == "[" || k == "]" || k == "\\") {
    // the next usual stop up or down (from any value the slider left)
    double v = 1.0;
    if (k == "]") { v = kSpeedLadder[9]; for (double st : kSpeedLadder) if (st > in.speed + 0.001) { v = st; break; } }
    if (k == "[") { v = kSpeedLadder[0]; for (double st : kSpeedLadder) if (st < in.speed - 0.001) v = st; }
    set_speed(v);
    flash(speed_label(v), now);
    return;
  }
  if (k == "up" || k == "down") {
    const double v = std::clamp(in.volume + (k == "up" ? 5 : -5), 0.0, kVolMax);
    act(PA::Volume, v);
    if (vis_.v < 0.5 || mini_ || vol_folded_) flash_volume(v, now);  // (where no volume line is in view)
    return;
  }
  if(k=="q"&&!ctrl) {activity(now);open_panel(Panel::Queue,B_QUEUE,now);return;}
  if (k == "c" && !ctrl) { activity(now); open_panel(Panel::CC, B_CC, now); return; }
  if (k == "m") { act(PA::ToggleMute); return; }
  // the next file lives on the card at the end of the video, on the phone and here: not in a menu
  if (k == "n" && !ctrl && in.has_next) { act(PA::NextEpisode); return; }
  if ((k == "pageup" || k == "pagedown") && !ctrl && !shift) { chapter_step(k == "pagedown" ? 1 : -1, now); return; }
  if ((k == "p" || k == "mediaprev") && !ctrl && in.queue_active && in.has_prev) { act(PA::PreviousInQueue); return; }
  if (k == "l") { toggle_loop(now); return; }
  if (k == "f") { act(PA::Fullscreen); return; }
  // (1.5, QA) as the menu's switch shows it: on only with a track on and shown (with "none" chosen,
  // S turned "off" what was already off, and only a second S turned them on)
  if (k == "s") { act(PA::SubVisible, in.sid != 0 && in.sub_visible ? 0 : 1); return; }
  if (k == "z") { act(PA::SubDelay, -0.1); return; }
  if (k == "x") { act(PA::SubDelay, 0.1); return; }
  if (k == "a" && !ctrl && !in.audio_only) { act(PA::SubSyncNow); return; }  // this film's subtitle, now
}

void PlayView::queue_event(QueueView::Event event,double now) {
  using A=QueueView::Action;
  switch(event.action) {
    case A::Close:close_panel();break;
    case A::Add:act(PA::QueueAdd);break;
    case A::Folder:act(PA::QueueFolder);break;
    case A::Clear:act(PA::QueueClear);break;
    case A::Play: {
      auto i=std::find_if(in.queue.begin(),in.queue.end(),[&](const auto& e){return e.id==event.id;});
      if(i!=in.queue.end()&&i->current)activate(B_PLAY,now);
      // (music's list stays open: the song changes and its row lights; Esc, the button or a click
      // elsewhere closes it. The films' popover over the picture closes: the film is what you chose)
      else {act(PA::QueuePlay,0,event.id);if(!scene_list())close_panel();}
      break;
    }
    case A::Remove:act(PA::QueueRemove,0,event.id);break;
    case A::Move:act(PA::QueueReorder,event.index,event.id);break;
    case A::AutoPlay:in.auto_next=!in.auto_next;act(PA::AutoNext,in.auto_next?1:0);break;
    case A::None:break;
  }
}
