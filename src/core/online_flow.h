// (1.5, Biel 6/12: "funcionem sempre, falhem com uma mensagem clara, nunca travem") The steps of a
// subtitle search and of a download, apart from the network itself (win/sub_online.cpp sends the
// requests), so each way they can fail is tried here against a made-up service (online_flow_test):
//  * search: by the file's hash first; nothing exact, by the name. Each answer as the service gave
//    it: no answer at all (Offline), a wait it asked for that ran out or the service down (Busy), an
//    answer that is not a search's (Busy: the service broke, not "none found"), the day's limit
//    (Limit), the key refused (Refused)
//  * download: the link (with the person's account when there is one: a 401 then means its session
//    is gone), then the file, taken only as a subtitle
//  * a request that gets no answer within its time (the connection open, the service silent) is
//    the service's slowness (Busy), not the person's connection
//  * cancelled (another film, Cue closing): nothing more is sent. A download not asked yet is never
//    asked (it would spend one of the day's downloads for a film no longer playing)
//  * every failure is said once for cue.log: where it happened, the service's code and the
//    network's (no file names, no account)
#pragma once
#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "sub_fetch.h"

namespace online_flow {

// (Busy, 1.5: the service answered but asked to wait past the waits (429), was down (5xx), slow, or
// answered with something that is not an answer: "OpenSubtitles ocupado", not the person's connection)
enum class Status { Ok, Offline, Limit, Refused, Failed, Busy };

const char* status_name(Status s);

// One request's answer, as the network gives it
struct Reply {
  bool sent = false;      // the request reached the server and an answer came back
  int status = 0;         // the service's code (0 with sent: a redirect Cue would not follow)
  std::string body;
  std::string location, retry_after;  // (as sub_net::run reads them)
  bool too_big = false;   // more than the request allows: nothing kept
  bool timed_out = false; // (not sent) connected, but no answer in time: the service's slowness
  int error = 0;          // the network's own code when not sent (WinHTTP's), for cue.log
};

inline Status status_of(const Reply& r) {
  // (the service down, 30/11: "503 Service Unavailable"; or still asking Cue to wait after 1, 2 and 4 s)
  if (!r.sent) return r.timed_out ? Status::Busy : Status::Offline;
  if (r.status >= 500 || r.status == 429) return Status::Busy;
  if (r.status == 200) return Status::Ok;
  if (r.status == 406) return Status::Limit;  // (the day's downloads: the only limit, the service says)
  if (r.status == 401 || r.status == 403) return Status::Refused;
  return Status::Failed;
}

// What went wrong, for cue.log: "search by name: http 503 (busy)", "download, the file: no answer
// (network 12007)". Empty when nothing did
struct Failure {
  std::string where;
  Status status = Status::Ok;
  int http = 0, error = 0;
  bool timed_out = false;
  std::string text() const {
    if (where.empty()) return {};
    std::string s = where + ": ";
    if (http) s += "http " + std::to_string(http);
    else if (timed_out) s += "no answer in time";
    else if (error) s += "no answer (network " + std::to_string(error) + ")";
    else s += "no answer";
    return s + " (" + status_name(status) + ")";
  }
};
inline Failure failure_of(const char* where, const Reply& r, Status s) {
  Failure f;
  f.where = where;
  f.status = s;
  f.http = r.sent ? r.status : 0;
  f.error = r.sent ? 0 : r.error;
  f.timed_out = !r.sent && r.timed_out;
  return f;
}

// ── search ──
struct Searched {
  Status status = Status::Ok;
  std::vector<sub_fetch::Candidate> list;  // ranked, best first, at most kMaxListed
  Failure failure;
  bool cancelled = false;
};
inline constexpr size_t kMaxListed = 12;

// get(path): one GET on the api (paced, waits and redirects as sub_net::run does them).
// hash: the file's (nullopt when it could not be read). name: the file's name. cancelled(): true
// once the answer is not wanted any more
template <class Get, class Cancelled>
Searched search(std::optional<uint64_t> hash, const std::string& name, const std::string& lang, Get&& get, Cancelled&& cancelled) {
  Searched s;
  const std::string want = sub_fetch::api_language(lang);
  if (want.empty()) { s.status = Status::Failed; return s; }
  std::vector<sub_fetch::Candidate> all;
  bool exact = false;
  if (hash) {
    if (cancelled()) { s.cancelled = true; return s; }
    const Reply r = get(sub_fetch::search_by_hash(*hash, want));
    s.status = status_of(r);
    if (s.status == Status::Ok && !r.too_big && !sub_fetch::search_answer_valid(r.body)) s.status = Status::Busy;
    if (s.status == Status::Ok && r.too_big) s.status = Status::Failed;
    if (s.status != Status::Ok) s.failure = failure_of("search by hash", r, s.status);
    else {
      all = sub_fetch::parse_search(r.body);
      for (const auto& c : all) exact = exact || c.hash_match;
      if (!exact) all.clear();  // (by hash and not matching it: the name search below says more)
    }
  }
  // the name, unless the hash search already found the exact one, or the network or the service
  // will not answer (asking again at once would only wait again)
  if (!exact && s.status != Status::Offline && s.status != Status::Busy && s.status != Status::Refused) {
    const std::string path = sub_fetch::search_by_name(name, want);
    if (!path.empty()) {
      if (cancelled()) { s.cancelled = true; return s; }
      const Reply r = get(path);
      s.status = status_of(r);
      if (s.status == Status::Ok && !r.too_big && !sub_fetch::search_answer_valid(r.body)) s.status = Status::Busy;
      if (s.status == Status::Ok && r.too_big) s.status = Status::Failed;
      if (s.status != Status::Ok) s.failure = failure_of("search by name", r, s.status);
      else {
        s.failure = {};  // (the hash search's trouble, if any, no longer matters: this one answered)
        auto more = sub_fetch::parse_search(r.body);
        sub_fetch::keep_matching(more, sub_fetch::parse_name(name));
        all.insert(all.end(), more.begin(), more.end());
      }
    }
  }
  // each file once, the best first, a list a menu can hold
  std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.file_id < b.file_id; });
  all.erase(std::unique(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.file_id == b.file_id; }), all.end());
  sub_fetch::rank(all);
  if (all.size() > kMaxListed) all.resize(kMaxListed);
  s.list = std::move(all);
  return s;
}

// ── download ──
struct Fetched {
  Status status = Status::Ok;
  std::optional<sub_fetch::Accepted> subtitle;  // with Ok: the file, as Cue writes it
  int remaining = -1;                           // downloads left today, as the service said
  bool account_refused = false;                 // the person's session no longer taken (401)
  Failure failure;
  bool cancelled = false;
};

// link(body): the POST that asks for the file's link (with the account's token when there is one);
// file(url): the GET of that link (only from the service's one address: sub_fetch::link_allowed)
template <class Link, class File, class Cancelled>
Fetched download(int64_t file_id, bool with_account, Link&& link, File&& file, Cancelled&& cancelled) {
  Fetched f;
  if (cancelled()) { f.cancelled = true; return f; }  // (never spends a download for a film no longer here)
  const Reply r = link("{\"file_id\":" + std::to_string(file_id) + "}");
  f.status = status_of(r);
  f.account_refused = with_account && r.sent && r.status == 401;
  std::optional<sub_fetch::Download> d;
  if (f.status == Status::Ok) {
    d = r.too_big ? std::nullopt : sub_fetch::parse_download(r.body);
    if (!d) f.status = Status::Failed;
    else f.remaining = d->remaining;
  }
  if (f.status != Status::Ok) {
    f.failure = failure_of("download, the link", r, f.status);
    return f;
  }
  // (the download is counted by now: the file is fetched even if the film changed meanwhile, and
  // kept beside it for the next time)
  const Reply got = file(d->link);
  f.status = status_of(got);
  if (f.status == Status::Ok && !got.too_big) f.subtitle = sub_fetch::accept(got.body);
  if (f.status == Status::Ok && !f.subtitle) f.status = Status::Failed;  // (not a subtitle: nothing is written)
  if (f.status != Status::Ok) f.failure = failure_of(got.sent && got.status == 0 ? "download, the file (sent elsewhere)" : "download, the file", got, f.status);
  return f;
}

inline const char* status_name(Status s) {
  switch (s) {
    case Status::Ok: return "ok";
    case Status::Offline: return "offline";
    case Status::Limit: return "the day's limit";
    case Status::Refused: return "refused";
    case Status::Failed: return "failed";
    case Status::Busy: return "busy";
  }
  return "?";
}

// (1.5, 12/12, Biel: "ligo o auto da página online e nada acontece; só aplica quando volto o
// episódio") "auto" turned on with a film open does at once what opening the film would have done.
// The page's own look (it searches as it opens, to show the versions) had already marked the film
// as looked, so turning "auto" on there found nothing left to do. Now:
//  * not looked yet: the look as the film opening does it (its own rules and its wait after opening);
//  * a look under way: its best is put on when it answers (no second look);
//  * a look answered with versions: the best is put on now (no second look);
//  * nothing when a subtitle is already chosen: one of the service's on or on its way, or one the
//    person chose by hand in this opening (none included); nor when the film should not look on its
//    own (a subtitle in the person's language, a clip, the sound in their language);
//  * turned off: nothing already put on is taken off; a look under way only stops putting its best on
enum class AutoNow { Nothing, Look, WhenFound, PickBest };
struct AutoState {
  bool looked = false;       // this film was looked for already (on its own, or by the page)
  bool searching = false;    // a look is under way
  bool found_any = false;    // the last look answered with versions
  bool online_on = false;    // a version of the service is on, or on its way
  bool hand_choice = false;  // the person chose a subtitle (or none) by hand in this opening
  bool should_look = false;  // the film's own rules say it would look on its own (sub_fetch::should_look_auto)
};
inline AutoNow auto_turned_on(const AutoState& s) {
  if (s.online_on || s.hand_choice) return AutoNow::Nothing;
  if (!s.looked) return AutoNow::Look;
  if (!s.should_look) return AutoNow::Nothing;
  if (s.searching) return AutoNow::WhenFound;
  return s.found_any ? AutoNow::PickBest : AutoNow::Nothing;
}

}  // namespace online_flow
