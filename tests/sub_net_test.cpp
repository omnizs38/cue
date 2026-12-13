// (1.5) Subtitles online: how Cue talks to OpenSubtitles, as its terms for integrators ask (their
// e-mail, 1/12): the app's name, redirects followed only to the service, 5 requests a second at
// most, a 429 waited for and only 406 as the day's limit (sub_net.h).
#include "../src/core/sub_net.h"

#include <cassert>
#include <cstdio>
#include <algorithm>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "../src/core/sub_fetch.h"
#include "../src/core/version.h"

using namespace sub_net;

int main() {
  int n = 0;
  // ── the app's name: "Cue v" and the short version, nothing else ──
  {
    const std::string ua = user_agent();
    assert(ua == std::string("Cue v") + CUE_VERSION_SHORT); ++n;
    assert(ua.rfind("Cue v", 0) == 0 && ua.size() > 5); ++n;
    int dots = 0;
    for (char c : ua.substr(5)) {
      assert((c >= '0' && c <= '9') || c == '.');
      dots += c == '.';
    }
    assert(dots >= 1 && dots <= 2); ++n;  // ("1.5", "1.5.1"; never a build number or a word)
  }

  // ── the service's hosts ──
  for (const char* h : {"opensubtitles.com", "opensubtitles.org", "api.opensubtitles.com", "www.opensubtitles.com",
                        "vip-api.opensubtitles.com", "dl.opensubtitles.org", "WWW.OpenSubtitles.COM"})
    assert(host_is_service(h));
  ++n;
  for (const char* h : {"", "evilopensubtitles.com", "opensubtitles.com.evil.net", "opensubtitles.co", "opensubtitles.net",
                        "x.opensubtitles.com.", ".opensubtitles.com", "a..opensubtitles.com", "opensubtitles.com:8443",
                        "user@opensubtitles.com", "op ensubtitles.com", "-x.opensubtitles.com", "xn--opensubtitles.com"})
    assert(!host_is_service(h));
  ++n;

  // ── an address ──
  {
    auto u = parse("https://www.opensubtitles.com/download/abc/x.srt");
    assert(u && u->host == "www.opensubtitles.com" && u->path == "/download/abc/x.srt"); ++n;
    u = parse("HTTPS://API.OpenSubtitles.com?x=1#frag");
    assert(u && u->host == "api.opensubtitles.com" && u->path == "/?x=1"); ++n;  // (no path: "/"; the fragment never sent)
    u = parse("https://opensubtitles.org");
    assert(u && u->path == "/"); ++n;
    for (const char* bad : {"http://www.opensubtitles.com/x", "ftp://opensubtitles.com/x", "https://evil.com/x",
                            "https://www.opensubtitles.com:443/x", "https://a@www.opensubtitles.com/x",
                            "https://www.opensubtitles.com/a b", "https://www.opensubtitles.com/a\\b",
                            "https://www.opensubtitles.com/a/../b", "https://www.opensubtitles.com%2eevil.com/x",
                            "https://www.opensubtitles.com/\x01", "https://www.opensubtitles.com/\xc3\xa1", "https://", "",
                            "javascript:alert(1)", "https://www.opensubtitles.com.evil.com/download/x"})
      assert(!parse(bad));
    ++n;
    assert(!parse("https://www.opensubtitles.com/" + std::string(3000, 'a'))); ++n;
  }

  // ── a redirect ──
  {
    // the search, sent out of order, comes back sorted (what the service did on 30/11)
    auto u = follow("api.opensubtitles.com", "/api/v1/subtitles?languages=pt-br&moviehash=0123");
    assert(u && u->host == "api.opensubtitles.com" && u->path == "/api/v1/subtitles?languages=pt-br&moviehash=0123"); ++n;
    // to another of its hosts (the login's base_url, a file's server)
    u = follow("api.opensubtitles.com", "https://vip-api.opensubtitles.com/api/v1/download");
    assert(u && u->host == "vip-api.opensubtitles.com"); ++n;
    u = follow("www.opensubtitles.com", "//dl.opensubtitles.org/file/9.srt");
    assert(u && u->host == "dl.opensubtitles.org" && u->path == "/file/9.srt"); ++n;
    // never out of the service, never http, never a word Cue cannot place
    for (const char* bad : {"https://evil.com/x.srt", "http://www.opensubtitles.com/x", "//evil.com/x", "x.srt", "../x",
                            "data:text/plain,hi", "file:///C:/Windows/win.ini", "\\\\server\\share", "/a/../../b",
                            "https://www.opensubtitles.com.evil.com/x", "https://www.opensubtitles.com:8080/x", ""})
      assert(!follow("www.opensubtitles.com", bad));
    ++n;
    assert(!follow("evil.com", "/x")); ++n;  // (a path is read against the host that sent it: it must be theirs too)
    for (int s : {301, 302, 303, 307, 308}) assert(is_redirect(s));
    for (int s : {200, 300, 304, 305, 400, 406, 429, 500}) assert(!is_redirect(s));
    ++n;
    assert(!keeps_method(303) && keeps_method(301) && keeps_method(302) && keeps_method(307) && keeps_method(308)); ++n;
    static_assert(kMaxRedirects == 3);
    // the first link of a download is still only the one address (sub_fetch::link_allowed); a hop after it
    // may go to another of their hosts
    assert(!sub_fetch::link_allowed("https://dl.opensubtitles.org/file/9.srt") && follow("www.opensubtitles.com", "https://dl.opensubtitles.org/file/9.srt")); ++n;
  }

  // ── the pace: at most 5 in any 1.1 s ──
  {
    Pacer p;
    std::vector<int64_t> sent;
    int64_t t = 1000;
    for (int i = 0; i < 5; ++i) assert(p.reserve(t) == 0);  // five at once: now
    ++n;
    assert(p.reserve(t) == kWindowMs); ++n;   // the sixth waits for the first's window to close
    assert(p.reserve(t + 10) == kWindowMs - 10); ++n;
    // much later: free again
    t += 10 * kWindowMs;
    assert(p.reserve(t) == 0); ++n;
    // a clock that went back never sends a slot before the last
    assert(p.reserve(t - 5000) >= 5000); ++n;
  }
  {
    // a long run of requests at random moments, each sent when its slot says: never 6 in a window
    Pacer p;
    std::mt19937 rng(7);
    std::vector<int64_t> at;
    int64_t t = 0;
    for (int i = 0; i < 4000; ++i) {
      t += rng() % 400;  // (some together, some apart)
      at.push_back(t + p.reserve(t));
    }
    for (size_t i = kPerWindow; i < at.size(); ++i) assert(at[i] - at[i - kPerWindow] >= kWindowMs && at[i] >= at[i - 1]);
    ++n;
  }
  {
    // several threads at once (a search and a download): the slots never overlap
    Pacer p;
    std::vector<int64_t> at[4];
    std::vector<std::thread> ts;
    for (int k = 0; k < 4; ++k)
      ts.emplace_back([&, k] {
        for (int i = 0; i < 200; ++i) at[k].push_back(p.reserve(0));
      });
    for (auto& th : ts) th.join();
    std::vector<int64_t> all;
    for (auto& v : at) all.insert(all.end(), v.begin(), v.end());
    std::sort(all.begin(), all.end());
    for (size_t i = kPerWindow; i < all.size(); ++i) assert(all[i] - all[i - kPerWindow] >= kWindowMs);
    ++n;
  }
  {
    Pacer login(1, 1000);  // (the login: one a second)
    assert(login.reserve(0) == 0 && login.reserve(0) == 1000 && login.reserve(500) == 1500); ++n;
  }

  // ── waiting ──
  {
    // a 429 is asked again: 1, 2, 4 s, then given up
    assert(retry_wait_ms(429, "", 0) == 1000 && retry_wait_ms(429, "", 1) == 2000 && retry_wait_ms(429, "", 2) == 4000); ++n;
    assert(retry_wait_ms(429, "", 3) == -1); ++n;
    // as long as it says (a moment at least), but not past 10 s
    assert(retry_wait_ms(429, "3", 0) == 3000 && retry_wait_ms(429, " 2 ", 1) == 2000 && retry_wait_ms(429, "0", 0) == 1000); ++n;
    assert(retry_wait_ms(429, "10", 0) == 10000 && retry_wait_ms(429, "11", 0) == -1 && retry_wait_ms(429, "86400", 0) == -1); ++n;
    assert(retry_wait_ms(429, "5", 3) == -1); ++n;
    // a date, or anything else, is not read: the backoff
    assert(retry_wait_ms(429, "Wed, 21 Oct 2026 07:28:00 GMT", 1) == 2000 && retry_wait_ms(429, "-3", 0) == 1000 &&
           retry_wait_ms(429, "1.5", 0) == 1000 && retry_wait_ms(429, "99999999999999999999", 0) == 1000); ++n;
    // the service busy: once more after 1.5 s, as before
    assert(retry_wait_ms(503, "", 0) == 1500 && retry_wait_ms(500, "", 0) == 1500 && retry_wait_ms(503, "", 1) == -1); ++n;
    // the day's limit (406) and everything else: never asked again
    for (int s : {200, 301, 400, 401, 403, 404, 406, 410}) assert(retry_wait_ms(s, "1", 0) == -1);
    ++n;
    assert(parse_retry_after("12") == 12 && parse_retry_after("") == -1 && parse_retry_after("x") == -1); ++n;
  }

  // ── one call, against a pretend service ──
  {
    struct R {
      bool sent = false;
      int status = 0;
      std::string location, retry_after, body;
    };
    struct Seen {
      std::string method, host, path;
      bool body;
      int64_t at;
    };
    // the service's answers, in order; every request and every sleep is recorded
    auto drive = [](std::vector<R> answers, const std::string& method, const Url& url, bool body, std::vector<Seen>& seen,
                    int64_t& slept, Pacer& pacer) {
      int64_t clock = 0;
      size_t next = 0;
      return run<R>(
          method, url, body, pacer,
          [&](const std::string& m, const Url& u, bool b) {
            seen.push_back({m, u.host, u.path, b, clock});
            return next < answers.size() ? answers[next++] : R{true, 200, "", "", "ok"};
          },
          [&](int64_t ms) { clock += ms; slept += ms; }, [&] { return clock; });
    };
    const Url api{"api.opensubtitles.com", "/api/v1/subtitles?moviehash=1"};
    {
      // straight: one request
      std::vector<Seen> seen; int64_t slept = 0; Pacer p;
      R r = drive({{true, 200, "", "", "data"}}, "GET", api, false, seen, slept, p);
      assert(r.status == 200 && r.body == "data" && seen.size() == 1 && slept == 0); ++n;
    }
    {
      // 429, 429, then the answer: waited 3 s (its Retry-After) and 2 s (the backoff), asked again on the same address
      std::vector<Seen> seen; int64_t slept = 0; Pacer p;
      R r = drive({{true, 429, "", "3", ""}, {true, 429, "", "", ""}, {true, 200, "", "", "data"}}, "GET", api, false, seen, slept, p);
      assert(r.status == 200 && seen.size() == 3 && seen[1].at == 3000 && seen[2].at == 5000 && seen[2].path == api.path); ++n;
    }
    {
      // 429 four times: given up after 1, 2 and 4 s, the 429 comes back (the app says "offline", never the day's limit)
      std::vector<Seen> seen; int64_t slept = 0; Pacer p;
      R r = drive(std::vector<R>(6, R{true, 429, "", "", ""}), "GET", api, false, seen, slept, p);
      assert(r.status == 429 && seen.size() == 4 && slept == 7000); ++n;
    }
    {
      // 406, the day's limit: never asked again
      std::vector<Seen> seen; int64_t slept = 0; Pacer p;
      R r = drive({{true, 406, "", "", ""}}, "POST", Url{"api.opensubtitles.com", "/api/v1/download"}, true, seen, slept, p);
      assert(r.status == 406 && seen.size() == 1 && slept == 0); ++n;
    }
    {
      // the service busy: once more after 1.5 s, then as it is
      std::vector<Seen> seen; int64_t slept = 0; Pacer p;
      R r = drive({{true, 503, "", "", ""}, {true, 503, "", "", ""}}, "GET", api, false, seen, slept, p);
      assert(r.status == 503 && seen.size() == 2 && slept == 1500); ++n;
    }
    {
      // not reached (no network): not asked again
      std::vector<Seen> seen; int64_t slept = 0; Pacer p;
      R r = drive({{false, 0, "", "", ""}}, "GET", api, false, seen, slept, p);
      assert(!r.sent && seen.size() == 1); ++n;
    }
    {
      // redirects: a path on the same host, then another of theirs; a POST stays a POST with its body
      std::vector<Seen> seen; int64_t slept = 0; Pacer p;
      R r = drive({{true, 308, "/api/v1/download?x=1", "", ""}, {true, 307, "https://vip-api.opensubtitles.com/api/v1/download", "", ""},
                   {true, 200, "", "", "link"}},
                  "POST", Url{"api.opensubtitles.com", "/api/v1/download"}, true, seen, slept, p);
      assert(r.status == 200 && seen.size() == 3); ++n;
      assert(seen[1].host == "api.opensubtitles.com" && seen[1].path == "/api/v1/download?x=1" && seen[1].method == "POST" && seen[1].body); ++n;
      assert(seen[2].host == "vip-api.opensubtitles.com" && seen[2].method == "POST" && seen[2].body); ++n;
    }
    {
      // 303: a GET, without the body
      std::vector<Seen> seen; int64_t slept = 0; Pacer p;
      drive({{true, 303, "/api/v1/x", "", ""}}, "POST", api, true, seen, slept, p);
      assert(seen.size() == 2 && seen[1].method == "GET" && !seen[1].body); ++n;
    }
    {
      // three redirects followed, a fourth stops it: sent, status 0 (a failure, not "offline"), nothing more asked
      std::vector<Seen> seen; int64_t slept = 0; Pacer p;
      R r = drive(std::vector<R>(6, R{true, 302, "/api/v1/again", "", ""}), "GET", api, false, seen, slept, p);
      assert(r.sent && r.status == 0 && seen.size() == 4); ++n;
    }
    {
      // a redirect out of the service, or to http: stopped at once, nothing sent there
      for (const char* where : {"https://evil.com/x", "http://www.opensubtitles.com/x", "//evil.com/x", ""}) {
        std::vector<Seen> seen; int64_t slept = 0; Pacer p;
        R r = drive({{true, 302, where, "", ""}}, "GET", api, false, seen, slept, p);
        assert(r.sent && r.status == 0 && seen.size() == 1);
      }
      ++n;
    }
    {
      // a login: no redirect followed at all (max_redirects 0), even to the service's own hosts: the password goes nowhere else
      std::vector<Seen> seen; Pacer p;
      int64_t clock = 0;
      R r = run<R>("POST", Url{"api.opensubtitles.com", "/api/v1/login"}, true, p,
                   [&](const std::string& m, const Url& u, bool b) { seen.push_back({m, u.host, u.path, b, clock}); return R{true, 307, "https://vip-api.opensubtitles.com/api/v1/login", "", ""}; },
                   [&](int64_t ms) { clock += ms; }, [&] { return clock; }, 0);
      assert(r.sent && r.status == 0 && seen.size() == 1); ++n;
    }
    {
      // a 429 after a redirect waits there too; the redirect's own address is the one asked again
      std::vector<Seen> seen; int64_t slept = 0; Pacer p;
      R r = drive({{true, 301, "https://www.opensubtitles.com/download/a.srt", "", ""}, {true, 429, "", "1", ""}, {true, 200, "", "", "srt"}},
                  "GET", Url{"www.opensubtitles.com", "/download/b"}, false, seen, slept, p);
      assert(r.status == 200 && seen.size() == 3 && seen[2].path == "/download/a.srt" && slept == 1000); ++n;
    }
    {
      // the pace holds across calls: eight searches in a row, never 6 in a window
      std::vector<Seen> seen; int64_t slept = 0; Pacer p;
      int64_t clock = 0;
      std::vector<int64_t> at;
      for (int i = 0; i < 8; ++i)
        run<R>("GET", api, false, p, [&](const std::string&, const Url&, bool) { at.push_back(clock); return R{true, 200, "", "", ""}; },
               [&](int64_t ms) { clock += ms; }, [&] { return clock; });
      assert(at.size() == 8 && at[4] == 0 && at[5] == kWindowMs && at[7] == kWindowMs); ++n;
      (void)seen; (void)slept;
    }
  }

  std::printf("Subtitles online, talking to the service: the app's name, redirects only to the service, 5 requests a second at most, a 429 waited for (%d checks) passed\n", n);
}
