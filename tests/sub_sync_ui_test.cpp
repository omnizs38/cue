// The subtitle's sync in the CC panel (1.4.2, look B): the word beside the number is a button (a
// click, or Enter on the line, switches it), the `a` key, Esc on the line while it listens, the
// notice's "desfazer", "acertar pela próxima fala", the keys sheet, and each track's own timing
// kept in state.json.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#define private public
#include "../src/ui/play.h"
#include "../src/core/store.h"
#undef private
#include "../src/core/i18n.h"

static int count(const std::vector<PlayAction>& v, PA a) { return (int)std::count_if(v.begin(), v.end(), [&](const PlayAction& x) { return x.a == a; }); }
static const PlayAction* find(const std::vector<PlayAction>& v, PA a) {
  for (auto& x : v) if (x.a == a) return &x;
  return nullptr;
}

static void film(PlayView& p, int mode, int phase) {
  p.in.dur = 5400; p.in.time = 600; p.in.volume = 70;
  Track a{1, "sub", "por", "", "subrip"}, b{2, "sub", "eng", "English", "subrip"};
  a.selected = true; a.external = true; a.external_file = "C:\\filmes\\a.srt";
  p.in.subs = {a, b}; p.in.sid = 1; p.in.kind = SubKind::Text;
  p.in.sub_sync_mode = mode; p.in.sub_sync_phase = phase;
}

static int delay_row(const PlayView& p) {
  for (int i = 0; i < (int)p.rows_.size(); ++i) if (p.rows_[i].id == PlayView::R_DELAY) return i;
  return -1;
}

// the middle of a row's part, in window coordinates
static void part_at(const PlayView& p, int row, int part, int& x, int& y) {
  const Rect pr = p.panel_rect();
  const Rect r = p.rows_[(size_t)row].parts[(size_t)part];
  int sy = 0;
  if (p.list_panel() && row >= p.cc_first_ && row < p.cc_first_ + p.cc_count_) sy = p.cc_viewport_.y - (int)p.cc_scroll_.x;
  x = pr.x + r.x + r.w / 2;
  y = pr.y + r.y + sy + r.h / 2;
}

int main() {
  i18n::set_language(i18n::Lang::PtBR);
  int checks = 0;
  // the switch "sincronia automática" (per film's subtitle): on, nothing else; off, the delay's row
  // comes in under it (its height growing with it), by click or by keyboard, at 4 scales
  auto row_of = [](const PlayView& p, int id) { for (int i = 0; i < (int)p.rows_.size(); ++i) if (p.rows_[i].id == id) return i; return -1; };
  for (double scale : {1.0, 1.25, 2.0, 3.5}) {
    PlayView p;
    film(p, 1, 0);
    p.resize(1920, 1080, scale);
    double now = 1;
    p.reset(now); p.changed(now);
    p.open_panel(PlayView::Panel::CC, PlayView::B_CC, now);
    for (int i = 0; i < 40; ++i) { now += 1 / 60.0; p.tick(now, 1 / 60.0); }
    p.take_actions();
    int t = row_of(p, PlayView::R_SUB_SYNC_AUTO);
    assert(t >= 0 && p.rows_[(size_t)t].k == PlayView::RK::Toggle && p.rows_[(size_t)t].checked && row_of(p, PlayView::R_DELAY) < 0);
    const int h_on = p.panel_rect().h;
    // a click on the row turns it off: the delay's row comes in, the menu grows with it, smoothly
    const Rect pr = p.panel_rect();
    int sy = p.list_panel() && t >= p.cc_first_ && t < p.cc_first_ + p.cc_count_ ? p.cc_viewport_.y - (int)p.cc_scroll_.x : 0;
    const int cx = pr.x + p.rows_[(size_t)t].r.r() - 10, cy = pr.y + p.rows_[(size_t)t].r.cy() + sy;
    p.mouse_move(cx, cy, now); p.mouse_down(cx, cy, now); p.mouse_up(cx, cy, now);
    auto acts = p.take_actions();
    const PlayAction* m = find(acts, PA::SubSyncMode);
    assert(m && m->v < 0.5 && p.in.sub_sync_mode == 0 && row_of(p, PlayView::R_DELAY) > row_of(p, PlayView::R_SUB_SYNC_AUTO));
    now += 0.1; p.tick(now, 0.1);
    const int h_mid = p.panel_rect().h;
    for (int i = 0; i < 30; ++i) { now += 1 / 60.0; p.tick(now, 1 / 60.0); }
    const int h_off = p.panel_rect().h;
    assert(h_on < h_mid && h_mid < h_off && std::abs(h_off - h_on - (int)std::lround(18 * p.cc_scale_)) <= 2);
    // its minus still steps the delay
    const int d = row_of(p, PlayView::R_DELAY);
    const Rect pr2 = p.panel_rect();
    const Rect mn = p.rows_[(size_t)d].parts[0];
    p.mouse_move(pr2.x + mn.cx(), pr2.y + mn.cy(), now); p.mouse_down(pr2.x + mn.cx(), pr2.y + mn.cy(), now); p.mouse_up(pr2.x + mn.cx(), pr2.y + mn.cy(), now);
    acts = p.take_actions();
    assert(count(acts, PA::SubDelay) == 1 && find(acts, PA::SubDelay)->v < 0);
    // by keyboard: Enter on the switch's row turns it back on; the delay's row closes up and goes
    p.kb_ = true; p.pfocus_ = row_of(p, PlayView::R_SUB_SYNC_AUTO);
    p.key("enter", false, false, now);
    acts = p.take_actions();
    m = find(acts, PA::SubSyncMode);
    assert(m && m->v > 0.5 && p.in.sub_sync_mode == 1);
    for (int i = 0; i < 40; ++i) { now += 1 / 60.0; p.tick(now, 1 / 60.0); }
    assert(row_of(p, PlayView::R_DELAY) < 0 && std::abs(p.panel_rect().h - h_on) <= 1);
    checks += 4;
  }
  // a subtitle in pictures (PGS): nothing to line up, only the delay
  {
    PlayView p;
    film(p, 1, 0);
    p.in.kind = SubKind::Bitmap;
    p.resize(1920, 1080, 1.25);
    double now = 1;
    p.reset(now); p.changed(now);
    p.open_panel(PlayView::Panel::CC, PlayView::B_CC, now);
    for (int i = 0; i < 20; ++i) { now += 1 / 60.0; p.tick(now, 1 / 60.0); }
    assert(row_of(p, PlayView::R_SUB_SYNC_AUTO) < 0 && row_of(p, PlayView::R_DELAY) >= 0);
    ++checks;
  }

  // listening: a light runs through the switch's words (the menu drawn again as it moves; with
  // "reduzir movimento", still: "sincronia automática…"); Esc on the row stops it, Esc elsewhere
  // closes the menu as always
  {
    PlayView p;
    film(p, 1, 1);
    p.resize(1920, 1080, 1.25);
    double now = 10;
    p.in.sub_sync_since = now;
    p.reset(now); p.changed(now);
    p.open_panel(PlayView::Panel::CC, PlayView::B_CC, now);
    for (int i = 0; i < 60; ++i) { now += 1 / 60.0; p.tick(now, 1 / 60.0); }
    const int t = row_of(p, PlayView::R_SUB_SYNC_AUTO);
    assert(t >= 0 && p.rows_[(size_t)t].label == tr(str::cc_sync_auto_row));
    auto picture = [&] { uint64_t h = 1469598103934665603ull; for (auto& L : p.layers) if (L.visible) for (uint32_t v : L.c.px) h = (h ^ v) * 1099511628211ull; return h; };
    const uint64_t first = picture();
    for (int i = 0; i < 24; ++i) { now += 1 / 60.0; p.tick(now, 1 / 60.0); }
    assert(picture() != first);  // (the light moved through the words)
    p.take_actions();
    p.kb_ = true; p.pfocus_ = t;
    p.key("esc", false, false, now);
    auto acts = p.take_actions();
    assert(count(acts, PA::SubSyncCancel) == 1 && p.panel_ == PlayView::Panel::CC);
    p.pfocus_ = 0;
    p.key("esc", false, false, now);
    acts = p.take_actions();
    assert(count(acts, PA::SubSyncCancel) == 0 && p.panel_ != PlayView::Panel::CC);
    reduce_motion() = true;
    PlayView q;
    film(q, 1, 1);
    q.resize(1920, 1080, 1.25);
    q.reset(1); q.changed(1);
    q.open_panel(PlayView::Panel::CC, PlayView::B_CC, 1);
    assert(q.rows_[(size_t)row_of(q, PlayView::R_SUB_SYNC_AUTO)].label == tr(str::cc_sync_auto_row) + std::string("\xe2\x80\xa6"));
    reduce_motion() = false;
    checks += 3;
  }

  // the `a` key: this film's subtitle now (not over music); it is on the keys sheet
  {
    PlayView p;
    film(p, 0, 0);
    p.resize(1920, 1080, 1.25);
    p.reset(1);
    p.take_actions();
    p.key("a", false, false, 2);
    assert(count(p.take_actions(), PA::SubSyncNow) == 1);
    p.key("a", false, true, 2);
    assert(p.take_actions().empty());
    p.in.audio_only = true;
    p.key("a", false, false, 2);
    assert(p.take_actions().empty());
    p.in.audio_only = false;
    p.open_panel(PlayView::Panel::Keys, PlayView::B_NONE, 2);
    bool listed = false;
    for (const auto& r : p.rows_)
      if (r.k == PlayView::RK::Keys && r.kh.label == tr(str::keys_sub_sync) && r.kh.caps.size() == 1 && r.kh.caps[0] == "a") listed = true;
    assert(listed);
    checks += 2;
  }

  // the notice: "desfazer" after a divider undoes the sync; a click on its words does nothing
  {
    PlayView p;
    film(p, 1, 2);
    p.resize(1920, 1080, 1.25);
    double now = 1;
    p.reset(now); p.changed(now);
    p.toast_action(i18n::format(str::toast_sub_synced, {{"delay", "-2.4s"}}), tr(str::toast_undo), now);
    for (int i = 0; i < 30; ++i) { now += 1 / 60.0; p.tick(now, 1 / 60.0); }
    p.take_actions();
    const Rect b = p.toast_btn_rect_;
    const int bx = p.toast_rect_.x + b.x + b.w / 2, by = p.toast_rect_.y + b.y + b.h / 2;
    assert(p.toast_rect_.w > 0 && b.w > text_w(tr(str::toast_undo), 1.25));
    p.mouse_move(p.toast_rect_.x + 4, by, now);
    p.mouse_down(p.toast_rect_.x + 4, by, now); p.mouse_up(p.toast_rect_.x + 4, by, now);
    assert(count(p.take_actions(), PA::SubSyncUndo) == 0);
    p.mouse_move(bx, by, now);
    p.mouse_down(bx, by, now); p.mouse_up(bx, by, now);
    auto acts = p.take_actions();
    assert(count(acts, PA::SubSyncUndo) == 1 && count(acts, PA::OpenFrameFolder) == 0 && count(acts, PA::TogglePause) == 0);
    // the frame's own notice keeps its folder
    p.toast_folder("saved", now);
    for (int i = 0; i < 30; ++i) { now += 1 / 60.0; p.tick(now, 1 / 60.0); }
    p.take_actions();
    const Rect f = p.toast_btn_rect_;
    const int fx = p.toast_rect_.x + f.x + f.w / 2, fy = p.toast_rect_.y + f.y + f.h / 2;
    p.mouse_move(fx, fy, now); p.mouse_down(fx, fy, now); p.mouse_up(fx, fy, now);
    acts = p.take_actions();
    assert(count(acts, PA::OpenFrameFolder) == 1 && count(acts, PA::SubSyncUndo) == 0);
    checks += 2;
  }

  // each track's own timing, written and read back; the file's old delay and the option kept
  {
    SettingsStore s;
    s.sub_sync_auto = false;
    RecentItem& r = s.touch("C:\\filmes\\f.mkv", 5400, 1);
    r.sub_delay = 0.4;
    r.syncs.push_back({"file:c:/filmes/f.srt", -2.4, 25 / 23.976, SyncHow::Auto, "C:\\cue\\copy.srt"});
    r.syncs.push_back({"id:3:eng", 0.3, 1, SyncHow::Manual, ""});
    r.syncs.push_back({"id:4:por", 0, 1, SyncHow::Checked, ""});
    const std::string j = s.json();
    SettingsStore t;
    assert(t.parse(j));
    const RecentItem* q = t.find("C:\\filmes\\f.mkv");
    assert(q && !t.sub_sync_auto && std::fabs(q->sub_delay - 0.4) < 1e-9 && q->syncs.size() == 3);
    assert(q->syncs[0].track == "file:c:/filmes/f.srt" && std::fabs(q->syncs[0].delay + 2.4) < 1e-9 &&
           std::fabs(q->syncs[0].speed - 25 / 23.976) < 1e-6 && q->syncs[0].how == SyncHow::Auto && q->syncs[0].copy == "C:\\cue\\copy.srt");
    assert(q->syncs[1].how == SyncHow::Manual && std::fabs(q->syncs[1].delay - 0.3) < 1e-9 && q->syncs[1].copy.empty());
    assert(q->syncs[2].how == SyncHow::Checked);
    // a state.json from 1.4.1 (one delay per file, no option): automatic, the old delay kept
    SettingsStore old;
    assert(old.parse("{\"schema\": 6, \"prefs\": {}, \"session\": {}, \"media\": [{\"pos\": 0, \"dur\": 10, \"last\": 1, \"path\": \"C:\\\\a.mkv\", \"delay\": -1.5}]}"));
    assert(old.sub_sync_auto && old.recents.size() == 1 && std::fabs(old.recents[0].sub_delay + 1.5) < 1e-9 && old.recents[0].syncs.empty());
    // bounded: broken values clamped, duplicates and too many dropped
    SettingsStore bad;
    std::string many = "{\"schema\": 6, \"prefs\": {\"sub_sync\": \"manual\"}, \"session\": {}, \"media\": [{\"pos\": 0, \"dur\": 10, \"last\": 1, \"path\": \"C:\\\\b.mkv\", \"syncs\": [";
    for (int i = 0; i < 40; ++i) many += std::string(i ? "," : "") + "{\"t\": \"id:" + std::to_string(i % 30) + ":x\", \"d\": 1e9, \"s\": -4, \"m\": 9}";
    many += "]}]}";
    assert(bad.parse(many));
    assert(!bad.sub_sync_auto && bad.recents[0].syncs.size() == kTrackSyncs);
    for (auto& e : bad.recents[0].syncs) assert(e.delay == 600 && e.speed == 0.5 && e.how == SyncHow::Checked);
    checks += 3;
  }
  // at work (24/11): opening the menu with the automatic on asks for a look (not in manual, not
  // while it already listens, not for pictures); while it listens the switch breathes in the film's
  // colour, and nothing lights up on the bar (only the menu shows it)
  {
    auto opened = [&](int mode, int phase, SubKind kind) {
      PlayView p; film(p, mode, phase); p.in.kind = kind;
      p.resize(1920, 1080, 2); double now = 1; p.reset(now); p.changed(now); p.take_actions();
      p.open_panel(PlayView::Panel::CC, PlayView::B_CC, now);
      return count(p.take_actions(), PA::SubSyncLook);
    };
    assert(opened(1, 0, SubKind::Text) == 1 && opened(0, 0, SubKind::Text) == 0 && opened(1, 1, SubKind::Text) == 0 &&
           opened(1, 0, SubKind::Bitmap) == 0);
    PlayView p; film(p, 1, 0);
    p.in.accent = {240, 140, 60}; p.in.accent_k = 1;
    p.resize(1920, 1080, 2); double now = 1; p.reset(now); p.changed(now);
    auto step = [&](double secs) { for (int i = 0; i < (int)(secs * 60); ++i) { now += 1 / 60.0; p.activity(now); p.tick(now, 1 / 60.0); } };
    step(0.5);
    auto bar = [&] {  // the bar's picture, as a sum
      p.compose(now);
      uint64_t sum = 0;
      for (auto& L : p.layers) if (L.visible) for (uint32_t v : L.c.px) sum = sum * 31 + v;
      return sum;
    };
    const uint64_t quiet = bar();
    p.in.sub_sync_phase = 1; p.in.sub_sync_since = now; p.changed(now);
    step(0.4);
    assert(bar() == quiet);  // (the bar as it was)
    p.open_panel(PlayView::Panel::CC, PlayView::B_CC, now);
    step(0.2);
    const int row = row_of(p, PlayView::R_SUB_SYNC_AUTO);
    assert(row >= 0);
    auto panel_sum = [&] { p.compose(now); uint64_t sum = 0; for (uint32_t v : p.panel_base_.px) sum = sum * 31 + v; return sum; };
    const uint64_t a = panel_sum();
    step(PlayView::kShimmer / 2);
    assert(panel_sum() != a);  // (moving: the light and the breath)
    checks += 7;
  }
  // manual: back to zero by a small arrow before the minus (there once the delay moved), and − / +
  // held down repeat, faster and faster, until let go (24/11)
  {
    PlayView p; film(p, 0, 0);
    p.in.sub_delay = 0;
    p.resize(1920, 1080, 2); double now = 1; p.reset(now); p.changed(now);
    auto step = [&](double secs) { for (int i = 0; i < (int)(secs * 60); ++i) { now += 1 / 60.0; p.tick(now, 1 / 60.0); } };
    p.open_panel(PlayView::Panel::CC, PlayView::B_CC, now);
    step(0.5);
    assert(delay_row(p) == (int)p.rows_.size() - 1 && p.rows_.back().parts.size() == 2);  // (no arrow at zero, no row under it)
    p.in.sub_delay = 1.3; p.changed(now); step(0.1);
    assert(p.rows_[(size_t)delay_row(p)].parts.size() == 3);
    p.take_actions();
    p.panel_click(delay_row(p), 2, 0, now);
    auto acts = p.take_actions();
    const PlayAction* a = find(acts, PA::SubDelay);
    assert(a && std::fabs(a->v + 1.3) < 1e-9);
    p.in.sub_delay = 0; p.changed(now); step(0.1);
    assert(p.rows_[(size_t)delay_row(p)].parts.size() == 2);
    // Enter on the row: back to zero too
    p.in.sub_delay = -0.4; p.changed(now); step(0.1);
    p.pfocus_ = delay_row(p); p.key("enter", false, false, now);
    a = nullptr; acts = p.take_actions(); a = find(acts, PA::SubDelay);
    assert(a && std::fabs(a->v - 0.4) < 1e-9);
    p.in.sub_delay = 0; p.changed(now); step(0.1);
    // held: the first step at once, then a short wait, then faster and faster
    int x = 0, y = 0;
    part_at(p, delay_row(p), 1, x, y);
    p.mouse_move(x, y, now);
    p.mouse_down(x, y, now);
    assert(count(p.take_actions(), PA::SubDelay) == 1);
    step(0.3);
    assert(count(p.take_actions(), PA::SubDelay) == 0);  // (a click is a click)
    step(0.5);
    const int first = count(p.take_actions(), PA::SubDelay);
    step(0.5);
    const int later = count(p.take_actions(), PA::SubDelay);
    assert(first >= 2 && later > first);
    p.mouse_up(x, y, now);
    step(0.5);
    assert(count(p.take_actions(), PA::SubDelay) == 0);
    checks += 9;
  }
  // (1.5, 11/12, Biel's PC) the menu grows upwards over the bar as the delay's row comes and goes,
  // never down over the bar (keeping the switch still under the pointer covered the bar's buttons)
  for (double scale : {1.0, 2.0}) {
    PlayView p;
    film(p, 1, 0);
    p.resize(1280, 720, scale);
    double now = 1;
    p.reset(now); p.changed(now);
    p.open_panel(PlayView::Panel::CC, PlayView::B_CC, now);
    for (int i = 0; i < 40; ++i) { now += 1 / 60.0; p.tick(now, 1 / 60.0); }
    p.take_actions();
    const int bottom = p.panel_rect().b();
    for (int round = 0; round < 3; ++round) {
      const int t = row_of(p, PlayView::R_SUB_SYNC_AUTO);
      const Rect pr = p.panel_rect();
      const int cx = pr.x + p.rows_[(size_t)t].r.r() - 10, cy = pr.y + p.rows_[(size_t)t].r.cy();
      p.mouse_move(cx, cy, now); p.mouse_down(cx, cy, now); p.mouse_up(cx, cy, now);
      for (int i = 0; i < 40; ++i) { now += 1 / 60.0; p.tick(now, 1 / 60.0); }
      auto acts = p.take_actions();
      assert(count(acts, PA::SubSyncMode) == 1 && p.panel_ == PlayView::Panel::CC);
      assert(p.in.sub_sync_mode == (round % 2 == 0 ? 0 : 1) && (row_of(p, PlayView::R_DELAY) >= 0) == (round % 2 == 0));
      assert(std::abs(p.panel_rect().b() - bottom) <= 1 && p.panel_rect().b() <= p.dock_rect().y);
      checks += 3;
    }
  }
  // (1.5, 11/12, Biel's PC) the film paused, nothing drawn for seconds: turned off, the delay's row
  // still comes in whole (its time counted from the last frame: it came in at no height and stayed)
  {
    PlayView p;
    film(p, 1, 0);
    p.in.paused = true;
    p.resize(1700, 956, 1.75);
    double now = 1;
    p.reset(now); p.changed(now);
    p.open_panel(PlayView::Panel::CC, PlayView::B_CC, now);
    for (int i = 0; i < 40; ++i) { now += 1 / 60.0; p.tick(now, 1 / 60.0); }
    p.take_actions();
    const int h_on = p.panel_rect().h;
    const int t = row_of(p, PlayView::R_SUB_SYNC_AUTO);
    const Rect pr = p.panel_rect();
    const int cx = pr.x + p.rows_[(size_t)t].r.r() - 10, cy = pr.y + p.rows_[(size_t)t].r.cy();
    now += 6;  // (idle: no frames)
    p.mouse_move(cx, cy, now); p.mouse_down(cx, cy, now); p.mouse_up(cx, cy, now);
    bool kept_moving = true;
    for (int i = 0; i < 30; ++i) { now += 1 / 60.0; kept_moving &= p.tick(now, 1 / 60.0) || i > 20; }
    assert(p.in.sub_sync_mode == 0 && row_of(p, PlayView::R_DELAY) >= 0 && kept_moving);
    assert(std::abs(p.panel_rect().h - h_on - (int)std::lround(18 * p.cc_scale_)) <= 2);
    checks += 2;
  }
  std::printf("Subtitle sync: the switch per film at 4 scales (click and Enter), the delay's row coming and going with the menu's height, "
              "pictures with the delay alone, listening (the light in the words, still with reduce motion) and Esc on the row, the a key and its place on the keys sheet, the notice's undo, "
              "each track's own timing in state.json, the menu asking for a look and the switch at work in the film's colour, the bar left alone, the delay's reset and its held buttons (%d checks) passed\n", checks);
}
