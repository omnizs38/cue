// (1.5) Subtitles online: the person's own OpenSubtitles account, optional (sub_account.h): the
// login's request and answer, a refused password that stops it, what is kept (sealed, never the
// password), and the download's header.
#include "../src/core/sub_account.h"

#include <cassert>
#include <cstdio>
#include <random>
#include <string>

#include "../src/core/json.h"
#include "../src/core/sub_net.h"

using namespace sub_account;

int main() {
  int n = 0;
  // ── the request ──
  {
    const std::string b = login_body("biel", "s3nh\"a\\x");
    JVal v;
    assert(json_parse(b, v) && v["username"].str() == "biel" && v["password"].str() == "s3nh\"a\\x"); ++n;
    assert(b.find("\"password\"") < b.find("\"username\"")); ++n;  // (the service wants its fields sorted)
    assert(login_body("", "x").empty() && login_body("x", "").empty()); ++n;
    assert(login_body("a\nb", "x").empty() && login_body("x", "a\rb").empty() && login_body("x", std::string(1, '\0')).empty()); ++n;
    assert(login_body(std::string(kMaxName + 1, 'a'), "x").empty() && login_body("x", std::string(kMaxPassword + 1, 'a')).empty()); ++n;
    assert(!login_body("joão", "pão de açúcar").empty()); ++n;  // (any letters)
    // (1.5, 8/12) written once into room taken for it, the same body json_quote wrote (random names
    // and passwords: quotes, backslashes, any letters), and it never grew
    std::mt19937 rng(8);
    const char* pieces[] = {"a", "Z", "9", "\"", "\\", "/", " ", "é", "ç", "ü", "€", "{", "}", ":", ",", "😀"};
    for (int k = 0; k < 2000; ++k) {
      std::string name, pw;
      for (int c = (int)(rng() % 20) + 1; c-- > 0;) name += pieces[rng() % 16];
      for (int c = (int)(rng() % 60) + 1; c-- > 0;) pw += pieces[rng() % 16];
      if (name.size() > kMaxName || pw.size() > kMaxPassword) continue;
      const std::string b = login_body(name, pw);
      assert(b == "{\"password\":" + json_quote(pw) + ",\"username\":" + json_quote(name) + "}");
      assert(b.capacity() >= 6 * (pw.size() + name.size()) + 32);  // (the room it was given: never grown past)
    }
    ++n;
  }
  // (1.5, 8/12) a string in an answer gets its room once, as it is read (a token of 900 characters
  // took 960 through six copies as it grew, each left in freed memory)
  {
    const std::string tok(900, 'k');
    JVal v;
    assert(json_parse("{\"token\":\"" + tok + "\",\"e\":\"a\\u00e9\\\"b\"}", v) && v["token"].str() == tok && v["e"].str() == "a\xc3\xa9\"b"); ++n;
    assert(v.o["token"].s.capacity() < 960); ++n;
    // and the login's answer: the token moved out of it, the same token
    const auto s = parse_login("{\"token\":\"" + tok + "\"}");
    assert(s && s->token == tok); ++n;
  }
  // ── its answer: a refused password stops; nothing else is a refusal ──
  {
    assert(login_result(true, 200) == Login::Ok); ++n;
    assert(login_result(true, 401) == Login::Refused && login_result(true, 400) == Login::Refused && login_result(true, 403) == Login::Refused); ++n;
    assert(login_result(true, 429) == Login::Busy); ++n;
    assert(login_result(false, 0) == Login::Offline && login_result(true, 503) == Login::Offline); ++n;
    assert(login_result(true, 404) == Login::Failed && login_result(true, 0) == Login::Failed); ++n;
    // (a refused login is never asked again by run(): 401 has no wait)
    assert(sub_net::retry_wait_ms(401, "1", 0) == -1 && sub_net::retry_wait_ms(400, "", 0) == -1); ++n;
    // one a second
    sub_net::Pacer login(1, kLoginGapMs);
    assert(login.reserve(0) == 0 && login.reserve(10) == 990); ++n;
  }
  // ── the session ──
  {
    auto s = parse_login(R"({"user":{"allowed_downloads":20,"level":"Sub leecher","user_id":1,"ext_installed":false,"vip":false},)"
                         R"("base_url":"vip-api.opensubtitles.com","token":"eyJ0eXAi.eyJzdWIi.c2lnbmF0dXJl","status":200})");
    assert(s && s->token == "eyJ0eXAi.eyJzdWIi.c2lnbmF0dXJl" && s->host == "vip-api.opensubtitles.com" && s->allowed == 20 && !s->vip); ++n;
    assert(authorization(*s) == "Authorization: Bearer eyJ0eXAi.eyJzdWIi.c2lnbmF0dXJl"); ++n;
    // base_url as a full address, or none: the host, or the default
    s = parse_login(R"({"token":"abc","base_url":"https://API.opensubtitles.com/api/v1"})");
    assert(s && s->host == "api.opensubtitles.com"); ++n;
    s = parse_login(R"({"token":"abc"})");
    assert(s && s->host == kDefaultHost && s->allowed == -1); ++n;
    // a base_url that is not theirs is never where the token goes
    for (const char* bad : {"evil.com", "http://vip-api.opensubtitles.com", "https://opensubtitles.com.evil.net/", "ftp://api.opensubtitles.com",
                            "vip-api.opensubtitles.com:8443", "user@vip-api.opensubtitles.com"}) {
      s = parse_login(std::string(R"({"token":"abc","base_url":)") + json_quote(bad) + "}");
      assert(s && s->host == kDefaultHost);
    }
    ++n;
    // no token Cue can send in a header: no session
    for (const char* bad : {R"({"token":""})", R"({"token":"a b"})", R"({"token":"a\r\nX-Evil: 1"})", R"({"token":5})", R"({})", "[]", "not json"})
      assert(!parse_login(bad));
    assert(!parse_login(std::string(R"({"token":")") + std::string(5000, 'a') + "\"}")); ++n;
    assert(authorization(Session{}).empty()); ++n;
  }
  // ── what is kept (Windows' Credential Manager): the token, its host and when it ends; never the password ──
  {
    Session s;
    s.token = "eyJ0eXAi.eyJzdWIi.c2lnbmF0dXJl";
    s.host = "vip-api.opensubtitles.com";
    s.expires = 1796300000;
    const std::string k = serialize(s);
    assert(k == "v1|vip-api.opensubtitles.com|1796300000|eyJ0eXAi.eyJzdWIi.c2lnbmF0dXJl"); ++n;
    auto r = deserialize(k);
    assert(r && r->token == s.token && r->host == s.host && r->expires == s.expires); ++n;
    s.expires = -1;
    r = deserialize(serialize(s));
    assert(r && r->expires == -1); ++n;
    for (const char* bad : {"", "garbage", "v2|api.opensubtitles.com|-1|abc", "v1|evil.com|-1|abc", "v1|api.opensubtitles.com|-1|a b",
                            "v1|api.opensubtitles.com|-1", "v1|api.opensubtitles.com|x|abc", "v1|api.opensubtitles.com||abc",
                            "v1|api.opensubtitles.com|-2|abc", "v1|api.opensubtitles.com|9999999999999|abc"})
      assert(!deserialize(bad));
    ++n;
    Session bad = s;
    bad.host = "evil.com";
    assert(serialize(bad).empty() && serialize(Session{}).empty()); ++n;
    bad = s;
    bad.token = "a\r\nX: 1";
    assert(serialize(bad).empty()); ++n;
    // (Credential Manager's blob is at most 2560 bytes: a session that long is not kept, only used while Cue is open)
    assert(serialize(s).size() < 2560); ++n;
  }
  // ── when the session ends: the token's own "exp", read only to drop it early ──
  {
    // {"alg":"HS256","typ":"JWT"} . {"sub":"1","exp":1796300000} . signature
    const std::string jwt = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJzdWIiOiIxIiwiZXhwIjoxNzk2MzAwMDAwfQ.c2ln";
    assert(token_expiry(jwt) == 1796300000); ++n;
    auto s = parse_login(std::string(R"({"token":")") + jwt + "\"}");
    assert(s && s->expires == 1796300000); ++n;
    assert(!expired(*s, 1796300000 - 3600) && expired(*s, 1796300000 - 30) && expired(*s, 1796300000 + 5)); ++n;  // (a minute early)
    assert(!expired(Session{}, 0)); ++n;  // (no "exp": the service says when, with a 401)
    for (const char* t : {"abc", "a.b", "a.!!.c", "eyJhbGciOiJIUzI1NiJ9.eyJleHAiOiJ0b21vcnJvdyJ9.c2ln", "eyJhbGciOiJIUzI1NiJ9.e30.c2ln", ""})
      assert(token_expiry(t) == -1);
    ++n;
  }
  // ── wiping: the bytes are gone, not only the length ──
  {
    std::string secret = "s3nha-muito-longa-para-sair-do-buffer-pequeno";
    const char* p = secret.data();
    const size_t len = secret.size();
    std::string copy(p, len);
    wipe(secret);
    assert(secret.empty()); ++n;
    (void)copy;
    std::string small = "abc";
    wipe(small);
    assert(small.empty()); ++n;
  }
  // ── refusals in a row: three free tries, then a wait that grows ──
  {
    Gate g;
    int64_t t = 0;
    assert(g.may_try(t)); ++n;
    g.note(Login::Refused, t);
    g.note(Login::Refused, t);
    assert(g.may_try(t) && g.refused() == 2); ++n;
    g.note(Login::Refused, t);  // the third
    assert(!g.may_try(t) && g.wait_ms(t) == Gate::kFirstWaitMs && g.may_try(t + Gate::kFirstWaitMs)); ++n;
    t += Gate::kFirstWaitMs;
    g.note(Login::Refused, t);
    assert(g.wait_ms(t) == 2 * Gate::kFirstWaitMs); ++n;
    for (int k = 0; k < 10; ++k) g.note(Login::Refused, t);
    assert(g.wait_ms(t) == Gate::kMaxWaitMs); ++n;  // (never more than 5 minutes)
    g.note(Login::Offline, t + 1);
    g.note(Login::Busy, t + 1);
    assert(g.refused() == 14); ++n;  // (the network, or the service busy: not the person's fault)
    g.note(Login::Ok, t + 1);
    assert(g.may_try(t + 1) && g.refused() == 0); ++n;
  }
  // ── broken answers: never a crash, never a token that could break a header ──
  {
    std::mt19937 rng(5);
    const std::string base = R"({"user":{"allowed_downloads":20,"vip":true},"base_url":"vip-api.opensubtitles.com","token":"abc.def-ghi","status":200})";
    for (int i = 0; i < 20000; ++i) {
      std::string m = base;
      for (int k = 0, e = 1 + (int)(rng() % 4); k < e && !m.empty(); ++k) {
        const size_t at = rng() % m.size();
        switch (rng() % 3) {
          case 0: m[at] = (char)(rng() % 256); break;
          case 1: m.erase(at, 1 + rng() % 4); break;
          default: m.insert(at, 1, (char)(rng() % 256)); break;
        }
      }
      if (auto s = parse_login(m)) {
        for (char c : s->token) assert((unsigned char)c > 0x20 && (unsigned char)c < 0x7f);
        assert(sub_net::host_is_service(s->host));
      }
    }
    ++n;
  }
  std::printf("Subtitles online, the person's own account: the login's request, a refused password stops it, the session's token, host and end only (never the password), refusals that wait, broken answers (%d checks) passed\n", n);
}
