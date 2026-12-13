// (1.5) Subtitles online: the person's own OpenSubtitles account, optional. The portable half
// (sub_account_win asks Windows for the name and password and keeps the session; sub_online sends
// the requests).
//
// Their terms for apps (their e-mail, 1/12): Cue may look and fetch with no account (5 downloads a
// day for each address), and offers the person's own account when those are used up, so the
// downloads count on that account instead. Never an account of Cue's inside the app.
//
// How a password is handled (Microsoft's "Handling Passwords", OWASP; docs/SECURITY.md):
//  * asked on the account's own page of the subtitle menu (the author's choice, 2/12: Windows' own
//    credential window looked like another program's). The field shows dots, or the password while
//    its eye is on (6/12; drawn from the field itself, never a copy), takes a paste but gives
//    nothing to copy or cut, keeps no undo; the player's keys wait while it has the keyboard;
//    leaving the page any way wipes it (PlayView)
//  * used at once and wiped (wipe()): the typed copy, the request's body; never logged, never kept
//  * (8/12) no copy left behind in freed memory either: the field's room is taken once and never
//    grows, the request's body is written once into a buffer sized for it, the answer that holds
//    the token is read into room taken once and the token moved out of it, never copied
//  * sent only to api.opensubtitles.com/api/v1/login, https (TLS 1.2 or newer), never through a
//    redirect, at most one a second; a refused password stops it (never sent again on its own), and
//    after a few refusals in a row Cue waits before it lets the person try again (Gate)
//  * what is kept is the session: the token and the host the service named (base_url), in Windows'
//    Credential Manager for this user on this PC; dropped on "sign out" (and the service told), when
//    the service refuses it (401), or when it has expired
//  * the token goes only with the requests that need it (a download, signing out), only to the
//    service's own hosts
#pragma once
#include <cstdint>
#include <optional>
#include <string>

namespace sub_account {

inline constexpr int64_t kLoginGapMs = 1000;  // the service: at most one login a second
inline constexpr size_t kMaxName = 100, kMaxPassword = 256;
inline constexpr const char* kDefaultHost = "api.opensubtitles.com";

// the request's body: {"password":"...","username":"..."} (empty when either is empty or too long)
std::string login_body(const std::string& username, const std::string& password);

enum class Login {
  Ok,
  Refused,  // the name or the password not taken (400, 401, 403): stop, never again on its own
  Busy,     // still asked to wait after the waits (429)
  Offline,  // not reached, or the service down (5xx)
  Failed,   // anything else (an answer Cue cannot read, a redirect)
};
Login login_result(bool sent, int status);

struct Session {
  std::string token;                 // the service's token (a JWT): letters, digits, "-_.+/="
  std::string host = kDefaultHost;   // where this account's requests go (base_url), always one of the service's
  int64_t expires = -1;              // when the token stops working (seconds since 1970, its "exp"); -1: not said
  int allowed = -1;                  // downloads a day this account has (-1: not said)
  bool vip = false;
  std::string user;                  // its name, to show ("conta: biel"); kept beside it, not in serialize()
  bool valid() const { return !token.empty(); }
};
// the login's answer; nullopt when it has no token Cue can use. A base_url that is not one of the
// service's hosts is not taken (the default host is)
std::optional<Session> parse_login(const std::string& json);
// a JWT's "exp" (seconds since 1970), read and not trusted for anything but dropping the session
// early (the service is what checks it); -1 when it has none or it cannot be read
int64_t token_expiry(const std::string& token);
// expired, or within a minute of it
bool expired(const Session& s, int64_t now_s);
// the download's header line ("Authorization: Bearer <token>"); empty with no session
std::string authorization(const Session& s);

// What the Credential Manager keeps: "v1|<host>|<expires>|<token>". read: nullopt when it is not
// ours, broken, or for a host that is not the service's
std::string serialize(const Session& s);
std::optional<Session> deserialize(const std::string& kept);

// Overwrites a secret in memory (the compiler cannot drop it) and empties it
void wipe(std::string& s);

// Refusals in a row: after kFreeTries the next try waits (30 s, then doubling, up to 5 min), so
// the account is not locked by the service and nobody can guess a password through Cue. A login
// that worked clears it. Everything here is in milliseconds of a steady clock
class Gate {
 public:
  static constexpr int kFreeTries = 3;
  static constexpr int64_t kFirstWaitMs = 30000, kMaxWaitMs = 5 * 60000;
  bool may_try(int64_t now_ms) const { return now_ms >= until_ms_; }
  int64_t wait_ms(int64_t now_ms) const { return until_ms_ > now_ms ? until_ms_ - now_ms : 0; }
  void note(Login result, int64_t now_ms);
  int refused() const { return refused_; }

 private:
  int refused_ = 0;
  int64_t until_ms_ = 0;
};

}  // namespace sub_account
