// (1.5) Subtitles online, the person's own account: the rules for the password and the session
// that the Windows code must keep (sub_account.h, docs/SECURITY.md), checked in its source, since
// these tests do not run Windows. A change that breaks one of them fails here, not in someone's PC.
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

static std::string read(const char* p) {
  std::ifstream f(p);
  std::stringstream b;
  b << f.rdbuf();
  return b.str();
}
static bool has(const std::string& s, const char* what) { return s.find(what) != std::string::npos; }

int main() {
  int n = 0;
  const std::string online = read("src/win/sub_online.cpp"), win = read("src/win/sub_account_win.cpp"),
                    core = read("src/core/sub_account.cpp"), play = read("src/ui/play.cpp"), app = read("src/win/app.cpp"),
                    app_online = read("src/win/app_online.cpp");
  assert(!online.empty() && !win.empty() && !core.empty() && !play.empty() && !app.empty() && !app_online.empty()); ++n;

  // never in a log, a trace or the debugger's output: nothing in these files writes one at all
  for (const std::string* s : {&online, &win, &core})
    for (const char* w : {"log(", "trace(", "OutputDebugString", "printf", "std::cerr", "std::cout", "crash_report"}) assert(!has(*s, w));
  ++n;

  // the app's own lines about the account say what happened, never a name, a password or a token
  {
    size_t at = 0;
    while ((at = app_online.find("trace(", at)) != std::string::npos) {
      const std::string line = app_online.substr(at, app_online.find('\n', at) - at);
      for (const char* w : {"password", "token", "name", ".user", "body"}) assert(line.find(w) == std::string::npos);
      ++at;
    }
  }
  ++n;

  // asked on the account's page (the author's choice, 2/12): the password's row never holds it (only
  // how many, as dots); leaving the page any way wipes it; "entrar" moves it out
  assert(has(play, "R(RK::Field, R_LOGIN_PASS, std::string())") && has(play, "pw->track = sending ? sending_dots_ : password_length();")); ++n;
  // (5/12) while signing in the field keeps only how many dots were sent: a number, taken before the
  // password moves out, never the password
  assert(has(play, "sending_dots_ = password_length();  // (only how many")); ++n;
  assert(has(play, "if (panel_ == Panel::Account && pn != Panel::Account) wipe_password();") &&
         has(play, "if (panel_ == Panel::Account) wipe_password();  // (1.5)")); ++n;
  assert(has(play, "password.swap(login_pass_);")); ++n;
  // the keys go to the field before any of the player's shortcuts; nothing to copy or cut
  assert(app.find("m == WM_KEYDOWN && mode_ == Mode::Play && play_.typing()") < app.find("std::string k = vk_name(w);")); ++n;
  assert(app.find("if (mode_ == Mode::Play && play_.typing()) {") < app.find("if (w == L'?') { key(\"?\", false, false); return 0; }")); ++n;
  assert(!has(app, "case WM_COPY:") && !has(app, "case WM_CUT:") && !has(play, "CF_UNICODETEXT") && !has(play, "SetClipboardData")); ++n;
  assert(!has(win, "SetClipboardData") && has(win, "CF_UNICODETEXT")); ++n;  // (the clipboard only read: a paste in)
  assert(!has(win, "CredUIPromptForWindowsCredentials")); ++n;  // (Windows' own window: not used)

  // the session in the Credential Manager for this PC only (never roaming); never the password
  assert(has(win, "CredWriteW") && has(win, "CRED_PERSIST_LOCAL_MACHINE") && !has(win, "CRED_PERSIST_ENTERPRISE")); ++n;
  assert(has(win, "sub_account::serialize(s)") && !has(win, "password.c_str()) ") && !has(win, "CredentialBlob = (LPBYTE)password")); ++n;

  // https only, the certificate always checked, TLS 1.2 or newer
  for (const char* w : {"SECURITY_FLAG_IGNORE", "WINHTTP_OPTION_SECURITY_FLAGS", "INTERNET_DEFAULT_HTTP_PORT"}) assert(!has(online, w));
  assert(has(online, "WINHTTP_FLAG_SECURE)") && has(online, "WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2")); ++n;

  // the login: to the api's own address, never through a redirect (max_redirects 0), one a second, wiped once sent
  assert(has(online, "\"/api/v1/login\"}, true, body, 64 * 1024, {}, 0)")); ++n;
  assert(has(online, "Pacer(1, sub_account::kLoginGapMs)")); ++n;  // (1.5, 6/12: one for the app, never destroyed)
  assert(has(online, "sub_account::wipe(body)") && has(online, "sub_account::wipe(*pw)")); ++n;

  // the token only where it is needed, and only to the host the call starts at
  assert(has(online, "u.host == url.host ? auth : std::string()")); ++n;
  assert(!has(online, "fetch_file(d->link, auth")); ++n;  // (the file itself never carries it)
  // (1.5, 6/12: online_flow.h) the file's request is made by a lambda that holds nothing: no token
  assert(has(online, "[](const std::string& link) { return fetch_file(link); }")); ++n;

  // (1.5, 8/12) no copy left behind in freed memory: the login's body passed as it is (never copied
  // for the request), the headers written into room taken once, the answer read into room taken once
  // and wiped when dropped, the read buffer wiped, the token moved out of the parsed answer
  assert(has(online, "with_body ? body : kNoBody") && !has(online, "with_body ? body : std::string()")); ++n;
  assert(has(online, "h.reserve(256 + auth.size());") && has(online, "for (unsigned char c : auth) h += (wchar_t)c;") &&
         !has(online, "widen(auth)")); ++n;
  assert(has(online, "if (max_bytes <= 64 * 1024) r.body.reserve(max_bytes);") && has(online, "SecureZeroMemory(buf.data(), buf.size());") &&
         !has(online, "r.body.clear();")); ++n;
  assert(has(online, "l->session = std::move(*s);") && !has(online, "l->session = *s;")); ++n;
  assert(has(core, "s.token = std::move(t->second.s);") && !has(core, "json_quote(password)")); ++n;
  // the field's backspace overwrites in place; the shown password is a view of the field, never a copy
  assert(!has(play, "std::string rest = f.substr(0, n);") && has(play, "auto tail = [&](const std::string& t) -> std::string_view {")); ++n;

  std::printf("The account's secrets in the code: never logged, never in a menu row, wiped on leaving the page, keys to the field first, nothing to copy, this PC only, TLS 1.2+, the login never redirected (%d checks) passed\n", n);
}
