// (1.5) Subtitles found online: how Cue talks to OpenSubtitles, the portable half (sub_online.cpp
// does the requests). The service's terms for integrators (their e-mail, 1/12): name the app in
// every request ("Cue v1.5"), follow redirects, at most 5 requests a second, slower after a 429.
//
//  * redirects: followed up to kMaxRedirects, always https, only to the service's own hosts
//    (opensubtitles.com, opensubtitles.org and their subdomains); anything else stops the request.
//    The file that comes back is still taken only as text and written again by Cue (sub_fetch.h)
//  * pace: one Pacer for the whole app; every request takes a slot, at most kPerWindow in any
//    kWindowMs (a little over a second, so a clock's jitter never makes it 6)
//  * waiting: a 429 ("too many requests") is asked again after its Retry-After, or after 1, 2 and
//    4 s; one longer than kMaxWaitMs, or a fourth 429, gives up. Only 406 is the day's limit. The
//    service busy (5xx) is asked once more after 1.5 s, as before
#pragma once
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>

namespace sub_net {

// "Cue v1.5": the app's name and its short version, as the service wants it
std::string user_agent();

// ── redirects ──
inline constexpr int kMaxRedirects = 3;
bool host_is_service(const std::string& host);  // opensubtitles.com/.org or one of their subdomains
struct Url {
  std::string host;  // lowercase
  std::string path;  // "/..." with its query, never its fragment
};
// An https address on one of the service's hosts (no user, no port, nothing odd); nullopt otherwise
std::optional<Url> parse(const std::string& url);
// A redirect's Location, read against the host that sent it: an https address, "//host/path", or
// "/path" on the same host. Only to the service's hosts; never http, never another scheme
std::optional<Url> follow(const std::string& from_host, const std::string& location);
bool is_redirect(int status);  // 301, 302, 303, 307, 308
// 303 asks for a GET; the others keep the method (and a POST its body)
inline bool keeps_method(int status) { return status != 303; }

// ── pace ──
inline constexpr int kPerWindow = 5;
inline constexpr int64_t kWindowMs = 1100;
class Pacer {
 public:
  explicit Pacer(int per_window = kPerWindow, int64_t window_ms = kWindowMs) : n_(per_window), window_(window_ms) {}
  // A slot for one request at now_ms (a steady clock): how long to wait before sending it (0: now).
  // The slot is taken at once, so callers on several threads queue up and never overlap
  int64_t reserve(int64_t now_ms);

 private:
  std::mutex m_;
  std::deque<int64_t> slots_;  // the last n slots, oldest first
  int n_;
  int64_t window_;
};

// ── waiting ──
inline constexpr int kMaxTries429 = 3;       // asked again at most 3 times (1, 2 and 4 s)
inline constexpr int64_t kMaxWaitMs = 10000;  // a Retry-After longer than this: given up
// tries: how many times this request was asked again already. -1: not again
int64_t retry_wait_ms(int status, const std::string& retry_after, int tries);
// Retry-After in seconds ("3"); -1 when it is not a plain number (a date is not read)
int64_t parse_retry_after(const std::string& value);

// ── one call ──
// One request as the terms ask: each send paced (pacer), asked again while retry_wait_ms says so,
// and redirects followed while follow() allows; a redirect it does not allow, or a fourth one,
// stops it (sent, status 0). R: what send gives back, with sent, status, location and retry_after
// (std::string). send(method, url, with_body), sleep(ms), now() in ms on a steady clock.
// max_redirects 0: a redirect stops it at once (a login's password never follows one)
template <class R, class Send, class Sleep, class Now>
R run(std::string method, Url url, bool with_body, Pacer& pacer, Send&& send, Sleep&& sleep, Now&& now,
      int max_redirects = kMaxRedirects) {
  for (int hop = 0;; ++hop) {
    R r{};
    for (int tries = 0;; ++tries) {
      if (const int64_t wait = pacer.reserve(now()); wait > 0) sleep(wait);
      r = send(method, url, with_body);
      const int64_t again = r.sent ? retry_wait_ms(r.status, r.retry_after, tries) : -1;
      if (again < 0) break;
      sleep(again);
    }
    if (!r.sent || !is_redirect(r.status)) return r;
    const auto next = hop < max_redirects ? follow(url.host, r.location) : std::nullopt;
    if (!next) {
      R stop{};
      stop.sent = true;  // (status 0: a failure, never "offline")
      return stop;
    }
    if (!keeps_method(r.status)) {
      method = "GET";
      with_body = false;
    }
    url = *next;
  }
}

}  // namespace sub_net
