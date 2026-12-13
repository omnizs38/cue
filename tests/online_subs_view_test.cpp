// (1.5) The subtitle menu's "online" (the author's choice A, 30/11): one short row, its page with
// "automático", the versions found ("WEB · 1080p" and a word only where it matters), "buscar de
// novo"; the first time's notice "legenda em português? | buscar". Nothing of it without the app's say.
#define private public
#include "../src/ui/play.h"
#undef private
#include "../src/core/i18n.h"
#include <cassert>
#include <cstdio>
#include <string>
#include <string_view>

using OS = PlayInput::OnlineState;

static PlayView make(bool available, bool on) {
  PlayView p;
  p.in.dur = 100; p.in.online_available = available; p.in.online_auto = on;
  Track e{1, "sub", "eng", "", "subrip"};
  p.in.subs = {e}; p.in.sid = 1; p.in.kind = SubKind::Text; p.in.sub_visible = true;
  p.resize(1280, 720, 2);
  return p;
}
static int row_of(const PlayView& p, PlayView::RowId id) {
  for (int i = 0; i < (int)p.rows_.size(); ++i) if (p.rows_[i].id == id) return i;
  return -1;
}

int main() {
  i18n::set_language(i18n::Lang::PtBR);
  int n = 0;
  assert(!PlayInput{}.online_available && !PlayInput{}.online_auto && PlayInput{}.online.empty()); ++n;
  // not available (no key in this build, a film on the network): no row at all
  {
    PlayView p = make(false, false); double t = 1; p.reset(t);
    p.open_panel_for_preview(0, t);
    assert(row_of(p, PlayView::R_ONLINE) < 0); ++n;
  }
  // available: right after "carregar legenda", "online", with "auto" when on
  for (bool on : {false, true}) {
    PlayView p = make(true, on); double t = 1; p.reset(t);
    p.open_panel_for_preview(0, t);
    const int r = row_of(p, PlayView::R_ONLINE), add = row_of(p, PlayView::R_ADD_SUB);
    assert(r == add + 1 && p.rows_[r].k == PlayView::RK::Submenu && p.rows_[r].label == "online" && std::string_view(p.rows_[r].icon ? p.rows_[r].icon : "") == "globe"); ++n;
    assert(p.rows_[r].right == (on ? "auto" : "")); ++n;
    // a click opens its page, and (nothing looked for this film yet) looks: no empty page (Biel, 30/11)
    p.take_actions();
    p.panel_click(r, -1, 0, t);
    assert(p.panel_ == PlayView::Panel::Online); ++n;
    auto acts = p.take_actions();
    assert(acts.size() == 1 && acts[0].a == PA::OnlineSearch && p.in.online_state == OS::Searching); ++n;
    assert(row_of(p, PlayView::R_ONLINE_AGAIN) >= 0 && !p.rows_[row_of(p, PlayView::R_ONLINE_AGAIN)].enabled); ++n;
    p.key("esc", false, false, t);
    assert(p.panel_ == PlayView::Panel::CC); ++n;
    // opened again with an answer there: no new look (only "buscar de novo" does)
    p.in.online_state = OS::None;
    p.take_actions();
    p.panel_click(row_of(p, PlayView::R_ONLINE), -1, 0, t);
    assert(p.panel_ == PlayView::Panel::Online && p.take_actions().empty()); ++n;
  }
  // the page: the switch, the versions with their words, "buscar de novo"
  {
    PlayView p = make(true, true); double t = 1; p.reset(t);
    const std::string dot = " \xc2\xb7 ";
    p.in.online_state = OS::Found;
    p.in.online = {{"WEB" + dot + "1080p", 0, 1, false, true}, {"Blu-ray" + dot + "1080p", 0, 2, false, false},
                   {"4K" + dot + "HDR", 0, 0, false, false}, {"WEB" + dot + "1080p" + dot + "FLUX", 0, 3, false, false},
                   {"", 5, 0, false, false}};
    p.open_panel_for_preview(13, t);
    assert(p.rows_[0].k == PlayView::RK::Header && p.rows_[0].id == PlayView::R_BACK_CC); ++n;
    const int a = row_of(p, PlayView::R_ONLINE_AUTO);
    assert(a == 1 && p.rows_[a].k == PlayView::RK::Toggle && p.rows_[a].checked && p.rows_[a].label == "automático"); ++n;
    int first = row_of(p, PlayView::R_ONLINE_PICK);
    assert(first > a); ++n;
    assert(p.rows_[first].label == "WEB" + dot + "1080p" && p.rows_[first].right == "seu arquivo" && p.rows_[first].checked); ++n;
    assert(p.rows_[first + 1].right == "mais baixada" && p.rows_[first + 2].right.empty() && p.rows_[first + 3].right == "por IA"); ++n;
    assert(p.rows_[first + 4].label == "versão 5"); ++n;  // a name that says nothing
    const int again = row_of(p, PlayView::R_ONLINE_AGAIN);
    assert(again == (int)p.rows_.size() - 3 && row_of(p, PlayView::R_ACCOUNT_OPEN) == again + 1 && p.rows_[again].enabled && p.rows_[again].label == "buscar de novo"); ++n;
    // (1.5, the service's terms, 1/12; Biel chose "A", the foot) the credit, last: the words grey, the name a link
    const int credit = row_of(p, PlayView::R_ONLINE_CREDIT);
    assert(credit == (int)p.rows_.size() - 1 && p.rows_[credit].k == PlayView::RK::Credit && p.rows_[credit].label == "OpenSubtitles.com" &&
           p.selectable(p.rows_[credit])); ++n;
    assert(i18n::format(str::online_credit, {{"name", "OpenSubtitles.com"}}) == "legendas do OpenSubtitles.com"); ++n;
    {
      // the whole line fits the page (the page is as wide as it needs), in every language
      for (int l = 0; l < i18n::kLangCount; ++l) {
        i18n::set_language((i18n::Lang)l);
        p.build_rows(); p.layout_rows();
        const int c = row_of(p, PlayView::R_ONLINE_CREDIT);
        const auto& r = p.rows_[c];
        assert(c >= 0 && r.r.x + 26 * p.s_ + text_w(i18n::format(str::online_credit, {{"name", "OpenSubtitles.com"}}), p.s_) <= r.r.r());
      }
      i18n::set_language(i18n::Lang::PtBR);
      p.build_rows(); p.layout_rows();
      ++n;
    }
    // its click: the service's site (the app opens it); the pointer a hand over it
    {
      const int c = row_of(p, PlayView::R_ONLINE_CREDIT);
      p.take_actions();
      p.panel_click(c, -1, 0, t);
      auto acts = p.take_actions();
      assert(acts.size() == 1 && acts[0].a == PA::OpenOpenSubtitles && p.panel_ == PlayView::Panel::Online); ++n;
      p.phover_ = c;
      assert(p.cursor_kind() == 1); ++n;
      p.phover_ = again;
      assert(p.cursor_kind() == 0); ++n;
      p.phover_ = -1;
    }
    // picking another: one action, the tick moves; the one already chosen does nothing
    p.take_actions();
    p.panel_click(first + 2, -1, 0, t);
    auto acts = p.take_actions();
    assert(acts.size() == 1 && acts[0].a == PA::OnlinePick && acts[0].v == 2 && p.in.online[2].chosen && !p.in.online[0].chosen); ++n;
    first = row_of(p, PlayView::R_ONLINE_PICK);
    assert(p.rows_[first + 2].checked && !p.rows_[first].checked); ++n;
    p.panel_click(first + 2, -1, 0, t);
    assert(p.take_actions().empty()); ++n;
    // the switch, both ways; "buscar de novo"
    p.panel_click(row_of(p, PlayView::R_ONLINE_AUTO), -1, 0, t);
    acts = p.take_actions();
    assert(acts.size() == 1 && acts[0].a == PA::OnlineAuto && acts[0].v == 0 && !p.in.online_auto); ++n;
    p.panel_click(row_of(p, PlayView::R_ONLINE_AGAIN), -1, 0, t);
    acts = p.take_actions();
    assert(acts.size() == 1 && acts[0].a == PA::OnlineSearch); ++n;
  }
  // the states: looking, nothing found, today's limit, no connection
  {
    struct S { OS s; const char* word; };
    for (S s : {S{OS::Searching, "procurando…"}, S{OS::None, "nenhuma encontrada"}, S{OS::Limit, "limite de hoje atingido"}, S{OS::Offline, "sem conexão"}}) {
      PlayView p = make(true, true); double t = 1; p.reset(t);
      p.in.online_state = s.s;
      p.open_panel_for_preview(13, t);
      bool said = false;
      for (auto& r : p.rows_) said = said || (r.k == PlayView::RK::Hint && r.label == s.word);
      assert(said); ++n;
      assert(p.rows_[row_of(p, PlayView::R_ONLINE_AGAIN)].enabled == (s.s != OS::Searching)); ++n;  // (not twice at once)
    }
  }
  // the first time's notice: a question, the globe first, no check mark; its button says yes
  {
    PlayView p = make(true, false); double t = 1; p.reset(t);
    p.online_ask(t);
    assert(p.toast_text_ == "legenda em português?" && p.toast_btn_ && p.toast_btn_label_ == "buscar" && p.toast_online_); ++n;
    assert(std::string(p.toast_icon_) == "globe" && !p.toast_icon_after_); ++n;
    p.take_actions();
    for (int i = 0; i < 30; ++i) { t += 1 / 60.0; p.tick(t, 1 / 60.0); }
    // its button, wherever the notice was drawn
    bool clicked = false;
    for (int y = 0; y < 200 && !clicked; y += 2)
      for (int x = 0; x < 1280 && !clicked; x += 4) {
        bool on_btn = false;
        if (p.toast_hit(x, y, &on_btn) && on_btn) { p.mouse_down(x, y, t); clicked = true; }
      }
    assert(clicked); ++n;
    auto acts = p.take_actions();
    bool yes = false;
    for (auto& a : acts) yes = yes || (a.a == PA::OnlineAuto && a.v == 1);
    assert(yes && p.in.online_auto); ++n;
  }
  // (1.5) looking: the words at work keep moving while the page (or the subtitle menu) shows them,
  // and stop when the answer is in
  {
    PlayView p = make(true, true); double t = 1; p.reset(t);
    p.in.online_state = OS::Searching;
    p.open_panel_for_preview(13, t);
    for (int i = 0; i < 30; ++i) { t += 1 / 60.0; p.tick(t, 1 / 60.0); }
    assert(row_of(p, PlayView::R_ONLINE_LOOKING) >= 0 && p.online_since_ > 0); ++n;
    t += 1 / 60.0;
    assert(p.tick(t, 1 / 60.0)); ++n;  // (still drawing)
    p.in.online_state = OS::Found;
    for (int i = 0; i < 120; ++i) { t += 1 / 60.0; p.tick(t, 1 / 60.0); }
    assert(p.online_since_ < 0); ++n;
  }
  // (1.5) "OpenSubtitles ocupado": the page says so when the service asks to wait past the waits
  {
    PlayView p = make(true, true); double t = 1; p.reset(t);
    p.in.online_state = OS::Busy;
    p.open_panel_for_preview(13, t);
    bool said = false;
    for (const auto& r : p.rows_) said = said || r.label == "OpenSubtitles ocupado";
    assert(said && i18n::format(str::online_busy, {}) == "OpenSubtitles ocupado"); ++n;
  }
  // (2/12, the author: OpenSubtitles asks for the credit where subtitles are chosen and in the
  // Store's listing, not in About) About has no credit to them
  {
    PlayView p = make(true, true); double t = 1; p.reset(t);
    p.open_panel_for_preview(5, t);
    assert(p.panel_ == PlayView::Panel::About && row_of(p, PlayView::R_ONLINE_CREDIT) < 0 && row_of(p, PlayView::R_LINKEDIN) >= 0); ++n;
  }
  // (1.5, Biel 5/12: "o painel de legendas online na tela wide fica menor do que os outros") nine
  // versions on a wide window: five in view, the rest scrolls, the menu's pixels as big as the others'
  {
    PlayView p; p.in.dur = 100; p.in.online_available = true; p.in.online_auto = true;
    Track e{1, "sub", "eng", "", "subrip"};
    p.in.subs = {e}; p.in.sid = 1; p.in.kind = SubKind::Text; p.in.sub_visible = true;
    p.in.w = 2560; p.in.h = 1080; p.set_base_scale(3); p.resize(2560, 1080, 3);
    double t = 1; p.reset(t);
    p.in.online_state = OS::Found;
    for (int k = 0; k < 9; ++k) { PlayInput::OnlineVersion v; v.label = "WEB " + std::to_string(k); v.number = k + 1; v.chosen = k == 7; p.in.online.push_back(v); }
    p.open_panel_for_preview(13, t);
    assert(p.list_panel() && p.cc_count_ == 9 && p.cc_scale_ == 3); ++n;
    assert(p.cc_viewport_.h == PlayView::kOnlineRows * p.cc_row_h_ && p.cc_scroll_max() > 0); ++n;
    // the switch above the list, fixed, as the title; "buscar de novo" and the credit under it
    const int a = row_of(p, PlayView::R_ONLINE_AUTO), again = row_of(p, PlayView::R_ONLINE_AGAIN);
    assert(p.rows_[a].r.b() <= p.cc_viewport_.y && p.rows_[again].r.y >= p.cc_viewport_.b()); ++n;
    // the chosen one (the 8th) in view on opening
    const int chosen = p.cc_first_ + 7;
    assert(p.rows_[chosen].checked && 7 * p.cc_row_h_ >= p.cc_scroll_.x && 8 * p.cc_row_h_ <= p.cc_scroll_.x + p.cc_viewport_.h); ++n;
    // the wheel scrolls back to the top; a click lands on the row under it
    const Rect pr = p.panel_rect();
    p.mx_ = pr.x + pr.w / 2; p.my_ = pr.y + p.cc_viewport_.y + 2;
    for (int i = 0; i < 4; ++i) p.wheel(1, t);
    for (int i = 0; i < 120; ++i) { t += 1 / 60.0; p.tick(t, 1 / 60.0); }
    assert(p.cc_scroll_.x < 0.5); ++n;
    assert(p.hit_panel(pr.x + pr.w / 3, pr.y + p.cc_viewport_.y + p.cc_row_h_ + p.cc_row_h_ / 2, nullptr) == p.cc_first_ + 1); ++n;
    assert(p.hit_panel(pr.x + pr.w / 3, p.rows_[a].r.y + pr.y + p.rows_[a].r.h / 2, nullptr) == a); ++n;
    // four rows shorter than with all nine in view
    double all = p.cc_viewport_.y + 9 * p.cc_row_h_;
    for (int i = p.cc_first_ + p.cc_count_; i < (int)p.rows_.size(); ++i) all += p.rows_[i].r.h;
    assert(p.ph_ <= all - 4 * p.cc_row_h_ + 6 * 3); ++n;
  }
  std::printf("Online subtitles' menu: a short row only where the app can look, its page (automático, versions with a word only where it matters, the states, \"ocupado\", buscar de novo, the credit to OpenSubtitles.com, only there), Esc back, the first notice's yes (%d checks) passed\n", n);
}
