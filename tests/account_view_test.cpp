// (1.5) The person's own OpenSubtitles account in the subtitle menu (the author's choice A, 2/12):
// the day's limit offers it ("limite de hoje atingido | entrar", "entrar com sua conta"); its page
// has two fields drawn by Cue. The field's rules (sub_account.h, docs/SECURITY.md "1.5"): dots only,
// a paste taken but nothing to copy, one line, no control characters, capped; the keys stay with
// the field; the password moves out on "entrar" and is wiped when the page is left any way; no row
// ever holds a character of it.
#define private public
#include "../src/ui/play.h"
#undef private
#include "../src/core/i18n.h"
#include "../src/core/sub_account.h"
#include <cassert>
#include <cstdio>
#include <string>

using AS = PlayInput::AccountState;
using Pn = PlayView::Panel;

static PlayView make() {
  PlayView p;
  p.in.dur = 100; p.in.online_available = true;
  Track e{1, "sub", "eng", "", "subrip"};
  p.in.subs = {e}; p.in.sid = 1; p.in.kind = SubKind::Text; p.in.sub_visible = true;
  p.in.online_state = PlayInput::OnlineState::Found;
  p.in.online = {{"WEB \xc2\xb7 1080p", 0, 1, false, false}, {"Blu-ray \xc2\xb7 1080p", 0, 2, false, false}};
  p.resize(1280, 720, 2);
  return p;
}
static int row_of(const PlayView& p, PlayView::RowId id) {
  for (int i = 0; i < (int)p.rows_.size(); ++i) if (p.rows_[i].id == id) return i;
  return -1;
}
// no row of the page holds any piece of the password
static bool rows_clean(const PlayView& p, const std::string& secret) {
  for (const auto& r : p.rows_)
    for (const std::string* s : {&r.label, &r.right})
      if (secret.size() >= 3 && s->find(secret.substr(0, 3)) != std::string::npos) return false;
  return true;
}

int main() {
  i18n::set_language(i18n::Lang::PtBR);
  int n = 0;
  double t = 1;
  // ── the online page: "entrar com sua conta" always there (2/12, the author: it was hidden until
  // the day's limit); the limit, once reached, said above it ──
  {
    PlayView p = make(); p.reset(t);
    p.open_panel_for_preview(13, t);
    {
      const int open = row_of(p, PlayView::R_ACCOUNT_OPEN);
      assert(open >= 0 && row_of(p, PlayView::R_ACCOUNT_OUT) < 0 && p.rows_[open - 1].k != PlayView::RK::Hint);
      assert(open == row_of(p, PlayView::R_ONLINE_CREDIT) - 1);
    }
    ++n;
    p.in.online_limit = true;
    p.build_rows(); p.layout_rows();
    const int open = row_of(p, PlayView::R_ACCOUNT_OPEN), credit = row_of(p, PlayView::R_ONLINE_CREDIT);
    assert(open >= 0 && p.rows_[open].k == PlayView::RK::Submenu && p.rows_[open].label == "entrar com sua conta"); ++n;
    assert(p.rows_[open - 1].k == PlayView::RK::Hint && p.rows_[open - 1].label == "limite de hoje atingido"); ++n;
    assert(credit == (int)p.rows_.size() - 1); ++n;  // (the credit stays last)
    p.panel_click(open, -1, 0, t);
    assert(p.panel_ == Pn::Account && p.typing() && p.login_focus_ == 0); ++n;
  }
  // ── signed in: its name, and "sair" as a door at the end (6/12) ──
  {
    PlayView p = make(); p.reset(t);
    p.in.account_name = "biel";
    p.in.online_limit = true;  // (signed in: the offer is not shown)
    p.open_panel_for_preview(13, t);
    const int out = row_of(p, PlayView::R_ACCOUNT_OUT);
    assert(out >= 0 && p.rows_[out].label == "biel" && p.rows_[out].right.empty() && std::string(p.rows_[out].icon) == "user" && row_of(p, PlayView::R_ACCOUNT_OPEN) < 0); ++n;
    assert(std::string(p.rows_[out].icon ? p.rows_[out].icon : "") == "user"); ++n;  // (Biel, 5/12: no "conta:")
    p.take_actions();
    p.panel_click(out, -1, 0, t);
    auto acts = p.take_actions();
    assert(acts.size() == 1 && acts[0].a == PA::AccountLogout); ++n;
  }
  // ── the notice: "limite de hoje atingido | entrar"; its button opens the page ──
  {
    PlayView p = make(); p.reset(t);
    p.limit_notice(false, t);
    assert(p.toast_text_ == "limite de hoje atingido" && p.toast_btn_ && p.toast_btn_label_ == "entrar" && p.toast_account_); ++n;
    p.limit_notice(true, t);
    assert(p.toast_text_ == "entre de novo na sua conta" && p.toast_account_); ++n;
    p.open_account(t);
    assert(p.panel_ == Pn::Account && p.typing()); ++n;
  }
  // ── the page: header, two fields, "entrar" (off until both are filled), the link to make an account ──
  {
    PlayView p = make(); p.reset(t);
    p.open_panel_for_preview(14, t);
    assert(p.panel_ == Pn::Account && p.typing()); ++n;
    assert(p.rows_[0].k == PlayView::RK::Header && p.rows_[0].label == "conta do OpenSubtitles"); ++n;
    const int nm = row_of(p, PlayView::R_LOGIN_NAME), pw = row_of(p, PlayView::R_LOGIN_PASS), go = row_of(p, PlayView::R_LOGIN_GO);
    assert(nm == 1 && pw == 2 && p.rows_[nm].right == "nome de usuário" && p.rows_[pw].right == "senha" && p.rows_[nm].checked && !p.rows_[pw].checked); ++n;
    assert(std::string(p.rows_[nm].icon ? p.rows_[nm].icon : "") == "user" && std::string(p.rows_[pw].icon ? p.rows_[pw].icon : "") == "lock" &&
           bmp("user") && bmp("lock")); ++n;  // (Biel, 2/12: an icon beside each field)
    assert(p.rows_[row_of(p, PlayView::R_LOGIN_SIGNUP)].label == "criar uma conta"); ++n;  // (only that: Biel, 2/12)
    assert(go >= 0 && !p.rows_[go].enabled && row_of(p, PlayView::R_LOGIN_SIGNUP) == (int)p.rows_.size() - 1); ++n;
    p.take_actions();
    p.panel_click(row_of(p, PlayView::R_LOGIN_SIGNUP), -1, 0, t);
    auto acts = p.take_actions();
    assert(acts.size() == 1 && acts[0].a == PA::OpenSignUp); ++n;

    // typing: the name, then Enter moves to the password
    p.type_text("biel", t);
    assert(p.login_name_ == "biel" && p.rows_[nm].label == "biel"); ++n;
    p.type_key("enter", false, t);
    assert(p.login_focus_ == 1 && p.take_actions().empty()); ++n;
    // the password: counted as dots, never in a row
    const std::string secret = "s3nh@Forte";
    p.type_text(secret, t);
    assert(p.login_pass_ == secret && p.password_length() == 10 && p.rows_[row_of(p, PlayView::R_LOGIN_PASS)].track == 10); ++n;
    assert(rows_clean(p, secret) && p.rows_[row_of(p, PlayView::R_LOGIN_PASS)].label.empty()); ++n;
    assert(p.rows_[row_of(p, PlayView::R_LOGIN_GO)].enabled); ++n;
    // (1.5, 8/12) the password's room taken once, as it began: it never grows (no earlier copy left
    // in freed memory, nor in the string's small buffer)
    const char* room = p.login_pass_.data();
    assert(p.login_pass_.capacity() >= sub_account::kMaxPassword); ++n;
    // Backspace: one whole character, even an accented one, overwritten where it was
    p.type_text("ç", t);
    assert(p.password_length() == 11 && p.login_pass_.size() == secret.size() + 2); ++n;
    p.type_key("back", false, t);
    assert(p.login_pass_ == secret && p.login_pass_.data()[secret.size() + 1] == 0); ++n;
    // the longest password the field takes, a character at a time: still the same room
    {
      const std::string keep = p.login_pass_;
      for (int k = 0; k < 400; ++k) p.type_text(k % 7 ? "x" : "é", t);
      assert(p.login_pass_.data() == room && p.login_pass_.size() <= sub_account::kMaxPassword); ++n;
      while (p.login_pass_.size() > keep.size()) p.type_key("back", false, t);
      assert(p.login_pass_ == keep && p.login_pass_.data() == room); ++n;
    }
    // Tab: the other field
    p.type_key("tab", false, t);
    assert(p.login_focus_ == 0); ++n;
    p.type_key("tab", true, t);
    assert(p.login_focus_ == 1); ++n;
    // Enter in the password: "entrar"; the app takes both, the view keeps no copy of the password
    p.take_actions();
    p.type_key("enter", false, t);
    acts = p.take_actions();
    assert(acts.size() == 1 && acts[0].a == PA::AccountLogin); ++n;
    std::string name, password = "old";
    p.take_login(name, password);
    assert(name == "biel" && password == secret && p.login_pass_.empty() && p.password_length() == 0); ++n;
    assert(p.in.account_state == AS::Working && !p.rows_[row_of(p, PlayView::R_LOGIN_GO)].enabled); ++n;
    // working: Enter does nothing more
    p.type_text("x", t);
    p.take_actions();
    p.type_key("enter", false, t);
    assert(p.take_actions().empty()); ++n;
    sub_account::wipe(password);
    assert(password.empty()); ++n;
  }
  // ── what the last try said ──
  {
    PlayView p = make(); p.reset(t);
    p.open_panel_for_preview(14, t);
    auto hint = [&] { for (auto& r : p.rows_) if (r.k == PlayView::RK::Hint) return r.label; return std::string(); };
    p.in.account_state = AS::Refused; p.build_rows();
    assert(hint() == "nome ou senha não conferem"); ++n;
    p.in.account_state = AS::Offline; p.build_rows();
    assert(hint() == "sem conexão"); ++n;
    p.in.account_state = AS::Working; p.build_rows();
    assert(hint().empty() && p.rows_[row_of(p, PlayView::R_LOGIN_GO)].label == "entrando…"); ++n;  // (in the button's place, 5/12)
    p.in.account_state = AS::Wait; p.in.account_wait_s = 30; p.build_rows();
    assert(hint() == "tente de novo em 30 s"); ++n;
    p.type_text("biel", t); p.type_key("tab", false, t); p.type_text("x", t);
    assert(!p.rows_[row_of(p, PlayView::R_LOGIN_GO)].enabled); ++n;  // (waiting: "entrar" off)
    p.take_actions();
    p.type_key("enter", false, t);
    assert(p.take_actions().empty()); ++n;
    // typing again clears a refusal's word
    p.in.account_state = AS::Refused;
    p.type_text("y", t);
    assert(p.in.account_state == AS::Idle); ++n;
  }
  // ── the field's rules: one line, no control characters, capped, whole characters ──
  {
    PlayView p = make(); p.reset(t);
    p.open_panel_for_preview(14, t);
    p.type_text("bi\x01" "el\x7f", t);
    assert(p.login_name_ == "biel"); ++n;
    p.type_key("ctrl-back", false, t);
    assert(p.login_name_.empty()); ++n;
    p.type_text("primeira\r\nsegunda", t);  // (a paste: its first line)
    assert(p.login_name_ == "primeira"); ++n;
    p.type_key("ctrl-back", false, t);
    p.type_text(std::string(500, 'a'), t);
    assert(p.login_name_.size() == sub_account::kMaxName); ++n;
    p.type_key("tab", false, t);
    p.type_text(std::string(600, 'b'), t);
    assert(p.login_pass_.size() == sub_account::kMaxPassword); ++n;
    p.type_key("ctrl-back", false, t);
    assert(p.login_pass_.empty()); ++n;
    p.type_text("\xc3", t);  // (half a character: nothing)
    p.type_text("\xe2\x82", t);
    assert(p.login_pass_.empty()); ++n;
    p.type_text("\xc2\x85", t);  // (a control character in two bytes: nothing)
    assert(p.login_pass_.empty()); ++n;
    p.type_text("日本", t);
    assert(p.password_length() == 2); ++n;
    // a name longer than its box still draws (its end)
    p.type_key("tab", false, t);
    for (int k = 0; k < 20; ++k) { t += 1 / 60.0; p.tick(t, 1 / 60.0); p.take_actions(); }
    ++n;
  }
  // ── leaving the page any way wipes the password ──
  {
    PlayView p = make(); p.reset(t);
    // Esc: back to the versions
    p.open_panel_for_preview(14, t);
    p.type_text("biel", t); p.type_key("tab", false, t); p.type_text("segredo", t);
    p.type_key("esc", false, t);
    assert(p.panel_ == Pn::Online && p.login_pass_.empty() && !p.typing() && p.login_name_ == "biel"); ++n;  // (the name stays, to try again)
    // the header's back
    p.open_account(t);
    assert(p.login_focus_ == 1); ++n;  // (the name there already: the password's field)
    p.type_text("segredo", t);
    p.panel_click(0, -1, 0, t);
    assert(p.panel_ == Pn::Online && p.login_pass_.empty()); ++n;
    // the menu closed
    p.open_account(t); p.type_text("segredo", t);
    p.close_panel();
    assert(p.login_pass_.empty() && !p.typing()); ++n;
    // another film
    p.open_account(t); p.type_text("segredo", t);
    p.reset(t);
    assert(p.login_pass_.empty()); ++n;
    // another menu
    p.open_account(t); p.type_text("segredo", t);
    p.open_panel(Pn::Audio, PlayView::B_CC, t);
    assert(p.login_pass_.empty()); ++n;
  }
  // ── keys and text outside the page reach nothing ──
  {
    PlayView p = make(); p.reset(t);
    p.open_panel_for_preview(13, t);
    assert(!p.typing()); ++n;
    p.type_text("x", t); p.type_key("back", false, t);
    assert(p.login_name_.empty() && p.login_pass_.empty()); ++n;
  }
  // ── (Biel, 5/12) signing in shows it: the fields stay as sent, greyed and locked, until the answer;
  // refused, the password empties for a new try; Caps Lock said under the password ──
  {
    PlayView p = make(); p.reset(t);
    p.open_panel_for_preview(14, t);
    auto hint = [&] { for (auto& r : p.rows_) if (r.k == PlayView::RK::Hint) return r.label; return std::string(); };
    // Caps Lock on: a mark inside the password's field (6/12), no row of its own
    p.in.caps_lock = true; p.build_rows();
    const int pw0 = row_of(p, PlayView::R_LOGIN_PASS);
    assert(p.rows_[pw0 + 1].k != PlayView::RK::Hint && hint().empty() && p.pass_marks_w() == 9 + 3 + 2 + 7 + 4); ++n;
    p.in.caps_lock = false; p.build_rows();
    assert(hint().empty()); ++n;
    // (Biel, 5/12: "só aparece depois de digitar uma tecla") the key alone rebuilds the page
    p.set_caps_lock(true, t);
    assert(hint().empty() && p.in.caps_lock && p.panel_dirty_); ++n;
    p.set_caps_lock(false, t);
    assert(hint().empty()); ++n;
    const size_t rows_idle = p.rows_.size();
    p.type_text("biel", t); p.type_key("tab", false, t); p.type_text("segredo1", t);
    std::string name, password;
    p.take_login(name, password);
    p.build_rows(); p.layout_rows();
    const int nm = row_of(p, PlayView::R_LOGIN_NAME), pw = row_of(p, PlayView::R_LOGIN_PASS);
    // the dots of what was sent stay (only their number: the view has no copy of the password)
    assert(p.login_pass_.empty() && p.rows_[pw].track == 8 && rows_clean(p, "segredo1")); ++n;
    assert(!p.rows_[nm].enabled && !p.rows_[pw].enabled && !p.rows_[nm].checked && !p.rows_[pw].checked); ++n;
    // (Biel, 5/12: "a animação do entrando está bugada") "entrando…" in the button's place: no row
    // comes, the page keeps its height; its light starts on the word
    const int go = row_of(p, PlayView::R_LOGIN_GO);
    assert(p.rows_[nm].label == "biel" && hint().empty() && p.rows_[go].label == "entrando…" && !p.rows_[go].enabled); ++n;
    assert(p.rows_.size() == rows_idle && p.login_working() && p.login_since_ < p.last_now_); ++n;
    // locked: nothing typed, pasted or erased reaches the fields; Caps Lock not said meanwhile
    p.type_text("x", t); p.type_key("back", false, t); p.type_key("ctrl-back", false, t); p.type_key("tab", false, t);
    assert(p.login_pass_.empty() && p.login_name_ == "biel" && p.login_focus_ == 1); ++n;
    // Caps Lock still said (greyed with the fields): the page doesn't move
    p.set_caps_lock(true, t);
    assert(p.rows_.size() == rows_idle && p.rows_[row_of(p, PlayView::R_LOGIN_GO)].label == "entrando…"); ++n;
    p.set_caps_lock(false, t);
    // drawn: the locked fields too (no crash, every frame)
    for (int k = 0; k < 10; ++k) { t += 1 / 60.0; p.tick(t, 1 / 60.0); p.take_actions(); }
    // refused: the dots go, the password's field has the keyboard again, the word is said
    p.in.account_state = AS::Refused; p.build_rows();
    assert(p.rows_[row_of(p, PlayView::R_LOGIN_PASS)].track == 0 && p.rows_[row_of(p, PlayView::R_LOGIN_PASS)].enabled &&
           p.rows_[row_of(p, PlayView::R_LOGIN_PASS)].checked && hint() == "nome ou senha não conferem"); ++n;
    p.type_text("segredo2", t);
    assert(p.password_length() == 8 && p.in.account_state == AS::Idle); ++n;
    // (Biel, 5/12) the answer as the app gives it: the state changed, then changed(); the page
    // follows at once (it stayed on "entrando…", its light stopped, the refusal never said)
    p.take_login(name, password);
    p.build_rows(); p.layout_rows();
    assert(p.rows_[row_of(p, PlayView::R_LOGIN_GO)].label == "entrando…"); ++n;
    p.in.account_state = AS::Refused; p.changed(t);
    assert(hint() == "nome ou senha não conferem" && p.rows_[row_of(p, PlayView::R_LOGIN_PASS)].enabled &&
           p.rows_[row_of(p, PlayView::R_LOGIN_GO)].label == "entrar" && !p.login_working()); ++n;
    p.in.account_state = AS::Wait; p.in.account_wait_s = 30; p.changed(t);
    assert(hint() == "tente de novo em 30 s"); ++n;
    p.in.account_wait_s = 29; p.changed(t);
    assert(hint() == "tente de novo em 29 s"); ++n;
    p.in.account_state = AS::Idle; p.changed(t);
    assert(hint().empty()); ++n;
    // Caps Lock told by the app through the state too
    p.in.caps_lock = true; p.changed(t);
    assert(hint().empty() && p.pass_marks_w() > 14); ++n;
    p.in.caps_lock = false; p.changed(t);
    p.type_text("segredo2", t);
    // Esc while signing in still leaves (the answer comes all the same)
    p.take_login(name, password);
    p.type_key("esc", false, t);
    assert(p.panel_ == Pn::Online); ++n;
    sub_account::wipe(password);
  }
  // ── (Biel, 5/12) Ctrl+A selects the field whole: backspace, delete or a letter replaces it; the
  // page keeps its width whatever it says, its message wrapping; an e-mail said while typed ──
  {
    i18n::set_language(i18n::Lang::PtBR);
    PlayView p = make(); p.reset(t);
    p.open_panel_for_preview(14, t);
    p.type_text("biel", t); p.type_key("tab", false, t); p.type_text("segredo1", t);
    p.type_key("select-all", false, t);
    assert(p.login_all_ && p.password_length() == 8); ++n;
    for (int k = 0; k < 5; ++k) { t += 1 / 60.0; p.tick(t, 1 / 60.0); }  // (drawn selected)
    p.type_key("back", false, t);
    assert(!p.login_all_ && p.password_length() == 0 && p.login_name_ == "biel"); ++n;
    p.type_text("abc", t); p.type_key("select-all", false, t); p.type_key("delete", false, t);
    assert(p.password_length() == 0); ++n;
    p.type_text("abc", t); p.type_key("select-all", false, t); p.type_text("x", t);
    assert(p.password_length() == 1 && !p.login_all_); ++n;
    p.type_key("select-all", false, t); p.type_key("tab", false, t);  // (another key: the selection goes)
    assert(!p.login_all_ && p.login_focus_ == 0 && p.password_length() == 1); ++n;
    p.type_key("select-all", false, t); p.type_text("novo", t);
    assert(p.login_name_ == "novo"); ++n;
    p.type_key("delete", false, t);
    assert(p.login_name_ == "novo"); ++n;  // (nothing after the caret)
    // an empty field: nothing to select
    p.type_key("ctrl-back", false, t); p.type_key("select-all", false, t);
    assert(p.login_name_.empty() && !p.login_all_); ++n;
    // the e-mail: said as it is typed, before anything is sent
    p.type_text("gab@exemplo.com", t);
    auto msg = [&] { for (auto& r : p.rows_) if (r.id == PlayView::R_LOGIN_MSG) return r.label; return std::string(); };
    assert(msg() == "use o nome de usuário, não o e-mail"); ++n;
    // the same width with every word it can say, in every language; long ones in two lines
    for (int l = 0; l < i18n::kLangCount; ++l) {
      i18n::set_language((i18n::Lang)l);
      PlayView q = make(); q.reset(t);
      q.open_panel_for_preview(14, t);
      const int w0 = q.pw_;
      for (AS st : {AS::Refused, AS::Offline, AS::Busy, AS::Email, AS::Wait}) {
        q.in.account_state = st; q.in.account_wait_s = 300; q.changed(t);
        assert(q.pw_ == w0);
        for (auto& r : q.rows_) if (r.id == PlayView::R_LOGIN_MSG) {
          assert(!r.segs.empty() && r.segs.size() <= 2);
          for (auto& line : r.segs) assert(r.r.x + 23 * q.s_ + text_w(line, q.s_) <= r.r.r());
        }
      }
    }
    i18n::set_language(i18n::Lang::PtBR);
  }
  // ── (Biel, 6/12) Caps Lock and the eye inside the password's field: the mark drawn only there, in the
  // field's right end; the eye's cell shows and hides the password (hidden again when the page opens) ──
  {
    i18n::set_language(i18n::Lang::PtBR);
    PlayView p = make(); p.reset(t);
    p.open_panel_for_preview(14, t);
    p.type_text("biel", t); p.type_key("tab", false, t); p.type_text("segredo1", t);
    auto shot = [&](PlayView& v) {
      for (int k = 0; k < 30; ++k) { t += 1 / 60.0; v.tick(t, 1 / 60.0); v.take_actions(); }
      Canvas c; c.resize(v.w_, v.h_);
      for (auto& L : v.layers) if (L.visible) c.blit(L.c, L.x, L.y);
      return c;
    };
    const Canvas off = shot(p);
    p.set_caps_lock(true, t);
    const Canvas on = shot(p);
    const Rect pr = p.panel_rect();
    const Rect fr = p.rows_[row_of(p, PlayView::R_LOGIN_PASS)].r;
    const int fx0 = pr.x + fr.x, fy0 = pr.y + fr.y;
    int inside = 0, outside = 0, minx = 1 << 30;
    for (int y = 0; y < off.h; ++y) for (int x = 0; x < off.w; ++x)
      if (off.px[y * off.w + x] != on.px[y * off.w + x]) {
        if (x >= fx0 + fr.w / 2 && x < fx0 + fr.w && y >= fy0 && y < fy0 + fr.h) { ++inside; minx = std::min(minx, x); } else ++outside;
      }
    assert(inside > 0 && outside == 0); ++n;  // (the mark in the field's right half, nothing else moved)
    // the eye's cell: shows the password, focus to it; the panel's rows never hold it
    const int pw = row_of(p, PlayView::R_LOGIN_PASS);
    assert(p.rows_[pw].parts.size() == 1 && !p.login_show_); ++n;
    p.panel_click(pw, 0, 0, t);
    assert(p.login_show_ && p.login_focus_ == 1); ++n;
    for (auto& r : p.rows_) assert(r.label.find("segredo1") == std::string::npos && r.right.find("segredo1") == std::string::npos);
    ++n;
    const Canvas shown = shot(p);
    int diff = 0;
    for (size_t i = 0; i < shown.px.size(); ++i) diff += shown.px[i] != on.px[i];
    assert(diff > 0); ++n;
    p.panel_click(pw, 0, 0, t);
    assert(!p.login_show_); ++n;
    p.panel_click(pw, -1, 0, t);  // (the field elsewhere: only the keyboard to it)
    assert(!p.login_show_); ++n;
    p.panel_click(pw, 0, 0, t);
    p.close_panel(); p.open_panel_for_preview(14, t);
    assert(!p.login_show_); ++n;  // (hidden again on opening)
  }
  // ── every language: the page fits its rows' words ──
  for (int l = 0; l < i18n::kLangCount; ++l) {
    i18n::set_language((i18n::Lang)l);
    PlayView p = make(); p.reset(t);
    p.open_panel_for_preview(14, t);
    for (int k = 0; k < 20; ++k) { t += 1 / 60.0; p.tick(t, 1 / 60.0); p.take_actions(); }
    for (auto& r : p.rows_) assert(!r.label.empty() || r.k == PlayView::RK::Field || r.k == PlayView::RK::Separator);
  }
  ++n;
  // (1.5) an e-mail address as the name: sent like any name (a username may hold "@"); refused, the
  // app says "use o nome de usuário" (AccountState::Email), and typing again clears the word
  {
    i18n::set_language(i18n::Lang::PtBR);
    PlayView p = make();
    double t = 1;
    p.reset(t);
    p.open_panel_for_preview(14, t);
    p.type_text("biel@exemplo.com", t);
    p.type_key("enter", false, t);
    p.type_text("s3nha", t);
    p.take_actions();
    p.type_key("enter", false, t);
    auto acts = p.take_actions();
    assert(acts.size() == 1 && acts[0].a == PA::AccountLogin); ++n;
    p.in.account_state = AS::Email;
    p.build_rows();
    bool said = false;
    for (const auto& r : p.rows_) said = said || r.label == "use o nome de usu\xc3\xa1rio, n\xc3\xa3o o e-mail";
    assert(said); ++n;
    p.type_text("x", t);
    assert(p.in.account_state == AS::Idle); ++n;
    // OpenSubtitles busy (429 past the waits): its own word, cleared by typing
    p.in.account_state = AS::Busy;
    p.build_rows();
    said = false;
    for (const auto& r : p.rows_) said = said || r.label == "OpenSubtitles ocupado";
    assert(said); ++n;
    p.type_text("x", t);
    assert(p.in.account_state == AS::Idle); ++n;
  }
  std::printf("The OpenSubtitles account in the subtitle menu: the limit's offer, the page, the fields' rules (dots, no copy, one line, capped), the password moved out and wiped on leaving, an e-mail answered with the username hint (%d checks) passed\n", n);
}
