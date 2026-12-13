#include "sub_account.h"

#include <algorithm>

#include "json.h"
#include "sub_net.h"

namespace sub_account {

static bool clean_text(const std::string& s, size_t max) {
  if (s.empty() || s.size() > max) return false;
  for (char c : s)
    if ((unsigned char)c < 0x20 || c == 0x7f) return false;  // (no control characters, no line breaks)
  return true;
}

// json_quote's escapes, written into `out`, which has the room already (nothing grows, no copy)
static void append_quoted(std::string& out, const std::string& s) {
  static const char* hex = "0123456789abcdef";
  out += '"';
  for (unsigned char c : s) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (c < 0x20) { out += "\\u00"; out += hex[c >> 4]; out += hex[c & 15]; }
        else out += (char)c;
    }
  }
  out += '"';
}

std::string login_body(const std::string& username, const std::string& password) {
  if (!clean_text(username, kMaxName) || !clean_text(password, kMaxPassword)) return {};
  // (one buffer, its room taken once for the worst case, six characters for one: the password is
  // written into it once, and no copy of it is left behind, not even one a growing buffer drops)
  std::string body;
  body.reserve(6 * (password.size() + username.size()) + 32);
  body += "{\"password\":";
  append_quoted(body, password);
  body += ",\"username\":";
  append_quoted(body, username);
  body += '}';
  return body;
}

Login login_result(bool sent, int status) {
  if (!sent || (status >= 500 && status <= 599)) return Login::Offline;
  if (status == 200) return Login::Ok;
  if (status == 400 || status == 401 || status == 403) return Login::Refused;
  if (status == 429) return Login::Busy;
  return Login::Failed;
}

static bool token_ok(const std::string& t) {
  if (t.empty() || t.size() > 4096) return false;
  for (char c : t)
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '+' ||
          c == '/' || c == '='))
      return false;
  return true;
}

// "vip-api.opensubtitles.com", "https://vip-api.opensubtitles.com/", "api.opensubtitles.com/api/v1": the host
static std::string host_of(std::string base) {
  if (base.size() > 256) return {};
  for (char& c : base)
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
  if (base.rfind("https://", 0) == 0) base = base.substr(8);
  else if (base.find("://") != std::string::npos) return {};  // (http, or anything else: not taken)
  base = base.substr(0, base.find('/'));
  return sub_net::host_is_service(base) ? base : std::string();
}

static int b64url_value(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '-' || c == '+') return 62;
  if (c == '_' || c == '/') return 63;
  return -1;
}

int64_t token_expiry(const std::string& token) {
  const size_t a = token.find('.');
  if (a == std::string::npos) return -1;
  const size_t b = token.find('.', a + 1);
  if (b == std::string::npos || b - a - 1 > 3000) return -1;
  std::string json;
  int acc = 0, bits = 0;
  for (size_t i = a + 1; i < b; ++i) {
    if (token[i] == '=') break;
    const int v = b64url_value(token[i]);
    if (v < 0) return -1;
    acc = (acc << 6) | v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      json += (char)((acc >> bits) & 0xff);
    }
  }
  JVal root;
  if (!json_parse(json, root) || root.t != JVal::Obj || root["exp"].t != JVal::Num) return -1;
  const double exp = root["exp"].n;
  if (!(exp > 0 && exp < 1e11)) return -1;  // (seconds since 1970; anything else is not read)
  return (int64_t)exp;
}

bool expired(const Session& s, int64_t now_s) { return s.expires > 0 && now_s >= s.expires - 60; }

std::optional<Session> parse_login(const std::string& json) {
  JVal root;
  if (!json_parse(json, root) || root.t != JVal::Obj) return std::nullopt;
  Session s;
  // (1.5, 8/12) moved out of the parsed answer, not copied: no copy left in it
  if (auto t = root.o.find("token"); t != root.o.end() && t->second.t == JVal::Str) s.token = std::move(t->second.s);
  if (!token_ok(s.token)) {
    wipe(s.token);
    return std::nullopt;
  }
  s.expires = token_expiry(s.token);
  if (const std::string h = host_of(root["base_url"].str()); !h.empty()) s.host = h;
  const JVal& user = root["user"];
  if (user.t == JVal::Obj) {
    if (user["allowed_downloads"].t == JVal::Num) s.allowed = user["allowed_downloads"].integer(-1);
    s.vip = user["vip"].boolean(false);
  }
  return s;
}

std::string authorization(const Session& s) { return s.valid() ? "Authorization: Bearer " + s.token : std::string(); }

std::string serialize(const Session& s) {
  if (!s.valid() || !token_ok(s.token) || !sub_net::host_is_service(s.host)) return {};
  return "v1|" + s.host + "|" + std::to_string(s.expires) + "|" + s.token;
}

std::optional<Session> deserialize(const std::string& kept) {
  if (kept.rfind("v1|", 0) != 0) return std::nullopt;
  const size_t bar1 = kept.find('|', 3);
  const size_t bar2 = bar1 == std::string::npos ? std::string::npos : kept.find('|', bar1 + 1);
  if (bar2 == std::string::npos) return std::nullopt;
  Session s;
  s.host = kept.substr(3, bar1 - 3);
  const std::string exp = kept.substr(bar1 + 1, bar2 - bar1 - 1);
  if (exp.empty() || exp.size() > 12) return std::nullopt;
  if (exp == "-1") s.expires = -1;
  else {
    int64_t v = 0;
    for (char c : exp) {
      if (c < '0' || c > '9') return std::nullopt;
      v = v * 10 + (c - '0');
    }
    s.expires = v;
  }
  s.token = kept.substr(bar2 + 1);
  if (!sub_net::host_is_service(s.host) || !token_ok(s.token)) {
    wipe(s.token);
    return std::nullopt;
  }
  return s;
}

void wipe(std::string& s) {
  volatile char* p = s.data();
  for (size_t i = 0; i < s.size(); ++i) p[i] = 0;
  s.clear();
  s.shrink_to_fit();
}

void Gate::note(Login result, int64_t now_ms) {
  if (result == Login::Ok) {
    refused_ = 0;
    until_ms_ = 0;
    return;
  }
  if (result != Login::Refused) return;  // (offline, busy: not the person's fault)
  ++refused_;
  if (refused_ < kFreeTries) return;
  int64_t wait = kFirstWaitMs;
  for (int k = kFreeTries; k < refused_ && wait < kMaxWaitMs; ++k) wait *= 2;
  until_ms_ = now_ms + std::min(wait, kMaxWaitMs);
}

}  // namespace sub_account
