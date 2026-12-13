// (1.5, Biel 6/12) Subtitles online against a made-up OpenSubtitles: every way a search or a
// download can go wrong ends in a clear state (sem conexão, ocupado, limite, nenhuma), sends
// nothing it should not, and says where it failed for cue.log. The real pacing and waiting
// (sub_net::run) runs under it, on a made-up clock.
#include "../src/core/online_flow.h"
#include "../src/core/sub_net.h"
#include "source_root.h"

#include <cassert>
#include <cstdio>
#include <deque>
#include <fstream>
#include <functional>
#include <random>
#include <sstream>

using online_flow::Reply;
using online_flow::Status;

namespace {

Reply answer(int status, std::string body = {}, std::string retry_after = {}) {
  Reply r;
  r.sent = true;
  r.status = status;
  r.body = std::move(body);
  r.retry_after = std::move(retry_after);
  return r;
}
Reply offline(int error = 12007) {
  Reply r;
  r.error = error;
  return r;
}
Reply slow() {
  Reply r;
  r.error = 12002;
  r.timed_out = true;
  return r;
}
Reply redirect(const std::string& to) {
  Reply r = answer(302);
  r.location = to;
  return r;
}

const std::string kExact = R"({"total_count":2,"data":[
  {"attributes":{"language":"pt-BR","download_count":50,"release":"Show.S01E05.1080p.WEB","moviehash_match":true,"feature_details":{"season_number":1,"episode_number":5,"parent_title":"Show"},"files":[{"file_id":22}]}},
  {"attributes":{"language":"pt-BR","download_count":900,"release":"Show.S01E05.720p","moviehash_match":false,"feature_details":{"season_number":1,"episode_number":5,"parent_title":"Show"},"files":[{"file_id":11}]}}]})";
const std::string kNotExact = R"({"total_count":1,"data":[
  {"attributes":{"language":"pt-BR","download_count":900,"release":"x","moviehash_match":false,"feature_details":{"season_number":1,"episode_number":5,"parent_title":"Show"},"files":[{"file_id":11}]}}]})";
const std::string kByName = R"({"total_count":3,"data":[
  {"attributes":{"language":"pt-BR","download_count":10,"release":"Show.S01E05.WEB","feature_details":{"season_number":1,"episode_number":5,"parent_title":"Show"},"files":[{"file_id":31}]}},
  {"attributes":{"language":"pt-BR","download_count":99,"release":"Show.S01E05.BluRay","feature_details":{"season_number":1,"episode_number":5,"parent_title":"Show"},"files":[{"file_id":32}]}},
  {"attributes":{"language":"pt-BR","download_count":5000,"release":"Show.S01E06","feature_details":{"season_number":1,"episode_number":6,"parent_title":"Show"},"files":[{"file_id":33}]}}]})";
const std::string kNone = R"({"total_count":0,"data":[]})";
const std::string kLink = R"({"link":"https://www.opensubtitles.com/download/abc/x.srt","remaining":4,"reset_time_utc":"2026-12-07T00:00:00Z"})";
const std::string kLinkLast = R"({"link":"https://www.opensubtitles.com/download/abc/x.srt","remaining":0})";
const std::string kSrt = "1\r\n00:00:01,000 --> 00:00:02,000\r\nolá\r\n\r\n2\r\n00:00:03,000 --> 00:00:04,000\r\ntchau\r\n";

// The made-up service: each request takes the next answer in line (a request with none left is a
// test's mistake). The clock moves only when the code sleeps.
struct Service {
  std::deque<Reply> answers;
  std::vector<std::string> asked;  // "GET /path", "POST /api/v1/download", ...
  int64_t clock = 0;
  std::vector<int64_t> slept;
  sub_net::Pacer pacer;
  Reply next(const std::string& what) {
    asked.push_back(what);
    assert(!answers.empty());
    Reply r = answers.front();
    answers.pop_front();
    return r;
  }
  // one request as sub_online's call() makes it: paced, asked again, redirects followed
  Reply call(const std::string& method, const std::string& host, const std::string& path, bool body) {
    return sub_net::run<Reply>(
        method, sub_net::Url{host, path}, body, pacer,
        [&](const std::string& m, const sub_net::Url& u, bool) { return next(m + " " + u.host + u.path); },
        [&](int64_t ms) { slept.push_back(ms); clock += ms; }, [&] { return clock; });
  }
  online_flow::Searched search(std::optional<uint64_t> hash, const std::string& name = "Show.S01E05.1080p.mkv",
                               std::function<bool()> cancelled = [] { return false; }) {
    return online_flow::search(hash, name, "pt-BR", [&](const std::string& p) { return call("GET", "api.opensubtitles.com", p, false); },
                               cancelled);
  }
  online_flow::Fetched download(bool account = false, std::function<bool()> cancelled = [] { return false; }) {
    return online_flow::download(
        22, account, [&](const std::string&) { return call("POST", "api.opensubtitles.com", "/api/v1/download", true); },
        [&](const std::string& link) {
          const auto u = sub_fetch::link_allowed(link) ? sub_net::parse(link) : std::nullopt;
          if (!u) { Reply stop; stop.sent = true; return stop; }
          return call("GET", u->host, u->path, false);
        },
        cancelled);
  }
};

bool starts(const std::string& s, const std::string& with) { return s.rfind(with, 0) == 0; }

}  // namespace

int main(int, char** argv) {
  int n = 0;
  const uint64_t hash = 0x8e245d9679d31e12ull;

  // ── search ──
  // the exact version by the hash: no name search after it
  {
    Service s;
    s.answers = {answer(200, kExact)};
    auto r = s.search(hash);
    assert(r.status == Status::Ok && r.list.size() == 2 && r.list[0].file_id == 22 && r.failure.text().empty()); ++n;
    assert(s.asked.size() == 1 && starts(s.asked[0], "GET api.opensubtitles.com/api/v1/subtitles?")); ++n;
  }
  // by the hash, nothing exact: by the name, only this episode's
  {
    Service s;
    s.answers = {answer(200, kNotExact), answer(200, kByName)};
    auto r = s.search(hash);
    assert(r.status == Status::Ok && r.list.size() == 2 && r.list[0].file_id == 32 && s.asked.size() == 2); ++n;
  }
  // the hash could not be read (a file that went, a disk asleep): by the name alone
  {
    Service s;
    s.answers = {answer(200, kByName)};
    auto r = s.search(std::nullopt);
    assert(r.status == Status::Ok && r.list.size() == 2 && s.asked.size() == 1); ++n;
  }
  // a film with no subtitle at all: "nenhuma encontrada" (Ok, an empty list), not a failure
  {
    Service s;
    s.answers = {answer(200, kNone), answer(200, kNone)};
    auto r = s.search(hash);
    assert(r.status == Status::Ok && r.list.empty() && r.failure.text().empty()); ++n;
  }
  // no internet: "sem conexão" at once, the name not asked (it would wait again for nothing)
  {
    Service s;
    s.answers = {offline(12007)};
    auto r = s.search(hash);
    assert(r.status == Status::Offline && s.asked.size() == 1); ++n;
    assert(r.failure.text() == "search by hash: no answer (network 12007) (offline)"); ++n;
  }
  // the internet gone in the middle (after the hash search answered): "sem conexão", nothing listed
  {
    Service s;
    s.answers = {answer(200, kNotExact), offline(12030)};
    auto r = s.search(hash);
    assert(r.status == Status::Offline && r.list.empty() && r.failure.where == "search by name" && r.failure.error == 12030); ++n;
  }
  // the service slow (connected, no answer in time): "ocupado", never "sem conexão"
  {
    Service s;
    s.answers = {slow()};
    auto r = s.search(hash);
    assert(r.status == Status::Busy && s.asked.size() == 1 && r.failure.text() == "search by hash: no answer in time (busy)"); ++n;
  }
  // busy (429): asked again after its Retry-After; answered the second time
  {
    Service s;
    s.answers = {answer(429, "", "2"), answer(200, kExact)};
    auto r = s.search(hash);
    assert(r.status == Status::Ok && r.list.size() == 2 && s.slept.size() == 1 && s.slept[0] == 2000); ++n;
  }
  // busy every time: after 1, 2 and 4 s it gives up, "ocupado", and the name is not asked
  {
    Service s;
    s.answers = {answer(429), answer(429), answer(429), answer(429)};
    auto r = s.search(hash);
    assert(r.status == Status::Busy && s.asked.size() == 4 && r.failure.http == 429); ++n;
    int64_t waited = 0;
    for (int64_t ms : s.slept) waited += ms;
    assert(waited == 1000 + 2000 + 4000); ++n;
  }
  // a wait longer than 10 s asked for: not waited, "ocupado"
  {
    Service s;
    s.answers = {answer(429, "", "3600")};
    auto r = s.search(hash);
    assert(r.status == Status::Busy && s.asked.size() == 1 && s.slept.empty()); ++n;
  }
  // the service down (503) once: asked again after 1.5 s; down twice: "ocupado"
  {
    Service s;
    s.answers = {answer(503), answer(200, kExact)};
    assert(s.search(hash).status == Status::Ok && s.slept == std::vector<int64_t>{1500}); ++n;
    Service t;
    t.answers = {answer(502), answer(504)};
    auto r = t.search(hash);
    assert(r.status == Status::Busy && t.asked.size() == 2 && r.failure.http == 504); ++n;
  }
  // an answer that is not a search's (a page, cut in half, empty): the service broke, "ocupado"
  for (const std::string& bad : {std::string("<html><body>Bad gateway</body></html>"), std::string("{\"data\":[{\"attri"), std::string(),
                                std::string("{\"error\":\"x\"}"), std::string("[]"), std::string("{\"data\":{}}")}) {
    Service s;
    s.answers = {answer(200, bad)};
    auto r = s.search(hash);
    assert(r.status == Status::Busy && r.list.empty() && s.asked.size() == 1 && r.failure.http == 200); ++n;
  }
  // the key refused: "nenhuma" on the page (refused), the name not asked
  {
    Service s;
    s.answers = {answer(403)};
    auto r = s.search(hash);
    assert(r.status == Status::Refused && s.asked.size() == 1); ++n;
  }
  // a bad request for the hash (the service's 400): the name still asked
  {
    Service s;
    s.answers = {answer(400), answer(200, kByName)};
    auto r = s.search(hash);
    assert(r.status == Status::Ok && r.list.size() == 2 && r.failure.text().empty()); ++n;
  }
  // a redirect to somewhere else: stopped, nothing sent there (the name still asked, of the service)
  {
    Service s;
    s.answers = {redirect("https://evil.example.com/x"), redirect("http://api.opensubtitles.com/y")};
    auto r = s.search(hash);
    assert(r.status == Status::Failed && s.asked.size() == 2 && r.failure.where == "search by name"); ++n;
    for (auto& a : s.asked) assert(a.find("evil") == std::string::npos && a.find("/y") == std::string::npos);
    ++n;
  }
  // another film, or Cue closing, after the hash search: the name is never asked
  {
    Service s;
    s.answers = {answer(200, kNotExact)};
    bool gone = false;
    auto r = s.search(hash, "Show.S01E05.1080p.mkv", [&] { const bool was = gone; gone = true; return was; });
    assert(r.cancelled && s.asked.size() == 1); ++n;
    Service t;
    auto q = t.search(hash, "Show.S01E05.1080p.mkv", [] { return true; });
    assert(q.cancelled && t.asked.empty()); ++n;
  }
  // a list a menu can hold
  {
    std::string many = R"({"data":[)";
    for (int i = 1; i <= 40; ++i)
      many += std::string(i > 1 ? "," : "") + R"({"attributes":{"moviehash_match":true,"download_count":)" + std::to_string(i) +
              R"(,"files":[{"file_id":)" + std::to_string(i) + "}]}}";
    many += "]}";
    Service s;
    s.answers = {answer(200, many)};
    auto r = s.search(hash);
    assert(r.status == Status::Ok && r.list.size() == online_flow::kMaxListed && r.list[0].file_id == 40); ++n;
  }

  // ── download ──
  // the link, then the file: written as a subtitle, the day's count kept
  {
    Service s;
    s.answers = {answer(200, kLink), answer(200, kSrt)};
    auto d = s.download();
    assert(d.status == Status::Ok && d.subtitle && d.subtitle->ext == "srt" && d.remaining == 4 && d.failure.text().empty()); ++n;
    assert(s.asked.size() == 2 && s.asked[0] == "POST api.opensubtitles.com/api/v1/download" &&
           starts(s.asked[1], "GET www.opensubtitles.com/download/")); ++n;
  }
  // the last of the day, then the limit: "limite de hoje atingido" (406), nothing else asked
  {
    Service s;
    s.answers = {answer(200, kLinkLast), answer(200, kSrt), answer(406, R"({"message":"limit"})")};
    auto d = s.download();
    assert(d.status == Status::Ok && d.remaining == 0); ++n;
    auto e = s.download();
    assert(e.status == Status::Limit && !e.subtitle && s.asked.size() == 3 && e.failure.where == "download, the link"); ++n;
  }
  // with the person's account, its session gone (401): said, so the app forgets it and asks again
  {
    Service s;
    s.answers = {answer(401)};
    auto d = s.download(true);
    assert(d.status == Status::Refused && d.account_refused); ++n;
    Service t;
    t.answers = {answer(401)};
    assert(!t.download(false).account_refused); ++n;  // (without an account: the key's, not a session)
  }
  // the internet gone before the link, or between the link and the file: "sem conexão"
  {
    Service s;
    s.answers = {offline()};
    assert(s.download().status == Status::Offline && s.asked.size() == 1); ++n;
    Service t;
    t.answers = {answer(200, kLink), offline(12030)};
    auto d = t.download();
    assert(d.status == Status::Offline && !d.subtitle && d.failure.where == "download, the file"); ++n;
  }
  // the file slow to come (connected, nothing in time): "ocupado"
  {
    Service s;
    s.answers = {answer(200, kLink), slow()};
    assert(s.download().status == Status::Busy); ++n;
  }
  // a link from anywhere but the service's one address: never fetched
  {
    Service s;
    s.answers = {answer(200, R"({"link":"https://dl.example.com/download/x.srt","remaining":3})")};
    auto d = s.download();
    assert(d.status == Status::Failed && s.asked.size() == 1); ++n;
  }
  // a link answer that is not one (a page, empty, cut): failed, the file not asked
  for (const std::string& bad : {std::string("<html>"), std::string(), std::string("{\"link\":")}) {
    Service s;
    s.answers = {answer(200, bad)};
    auto d = s.download();
    assert(d.status == Status::Failed && s.asked.size() == 1); ++n;
  }
  // the file gone (404), a page instead of a subtitle, too big: failed, nothing written
  {
    Service s;
    s.answers = {answer(200, kLink), answer(404)};
    assert(s.download().status == Status::Failed); ++n;
    Service t;
    t.answers = {answer(200, kLink), answer(200, "<!DOCTYPE html><html>log in</html>")};
    auto d = t.download();
    assert(d.status == Status::Failed && !d.subtitle); ++n;
    Service u;
    Reply big = answer(200);
    big.too_big = true;
    u.answers = {answer(200, kLink), big};
    assert(u.download().status == Status::Failed); ++n;
  }
  // the file's address sending it elsewhere: stopped there, said so
  {
    Service s;
    s.answers = {answer(200, kLink), redirect("https://evil.example.com/x.srt")};
    auto d = s.download();
    assert(d.status == Status::Failed && s.asked.size() == 2 && d.failure.where == "download, the file (sent elsewhere)"); ++n;
  }
  // the file's address moved to another of the service's servers: followed
  {
    Service s;
    s.answers = {answer(200, kLink), redirect("https://dl.opensubtitles.org/x.srt"), answer(200, kSrt)};
    auto d = s.download();
    assert(d.status == Status::Ok && s.asked.size() == 3 && s.asked[2] == "GET dl.opensubtitles.org/x.srt"); ++n;
  }
  // another film, or Cue closing, before the link is asked: nothing sent, no download spent
  {
    Service s;
    auto d = s.download(false, [] { return true; });
    assert(d.cancelled && s.asked.empty()); ++n;
  }

  // ── anything at all: never stuck, never a crash, never a list without "ok" ──
  {
    std::mt19937 rng(11);
    const std::vector<std::string> bodies = {kExact, kNotExact, kByName, kNone, kLink, kLinkLast, kSrt, "", "<html>", "{\"data\":[", "{}"};
    for (int round = 0; round < 3000; ++round) {
      Service s;
      for (int i = 0; i < 24; ++i) {
        Reply r;
        switch (rng() % 7) {
          case 0: r = offline(); break;
          case 1: r = slow(); break;
          case 2: r = answer(429, "", std::to_string(rng() % 20)); break;
          case 3: r = answer(500 + (int)(rng() % 5)); break;
          case 4: r = answer((int)(rng() % 600)); break;
          case 5: r = redirect(rng() % 2 ? "https://api.opensubtitles.com/x" : "http://x"); break;
          default: r = answer(200, bodies[rng() % bodies.size()]); break;
        }
        s.answers.push_back(r);
      }
      auto r = s.search(rng() % 2 ? std::optional<uint64_t>(hash) : std::nullopt);
      assert(r.list.size() <= online_flow::kMaxListed);
      assert((r.status == Status::Ok) == r.failure.text().empty());
      if (r.status != Status::Ok) assert(r.list.empty());
      auto d = s.download(rng() % 2);
      assert((d.status == Status::Ok) == (bool)d.subtitle);
      assert((d.status == Status::Ok) == d.failure.text().empty());
      assert(s.asked.size() <= 24);
    }
    ++n;
  }

  // ── the Windows side uses this, and says every failure in cue.log ──
  {
    const auto root = source_root(argv[0]);
    auto read = [&](const char* p) {
      std::ifstream f(root / p, std::ios::binary);
      std::stringstream b;
      b << f.rdbuf();
      return b.str();
    };
    const std::string online = read("src/win/sub_online.cpp"), app = read("src/win/app_online.cpp"), main = read("src/win/app.cpp");
    assert(online.find("online_flow::search(") != std::string::npos && online.find("online_flow::download(") != std::string::npos); ++n;
    assert(online.find("ERROR_WINHTTP_TIMEOUT") != std::string::npos && online.find("kApiDeadlineMs") != std::string::npos); ++n;
    assert(app.find("log(\"subtitles online: search failed, ") != std::string::npos &&
           app.find("log(\"subtitles online: version \" + std::to_string(g->index + 1) + \" not fetched, ") != std::string::npos); ++n;
    assert(app.find("sub_online::want(gen)") != std::string::npos && main.find("sub_online::want(~0ull)") != std::string::npos); ++n;
    // (no name of a film, a user, a password or a token in those lines)
    for (const char* line : {"search failed", "not fetched"}) {
      const size_t at = app.find(line), end = app.find(';', at);
      const std::string said = app.substr(at, end - at);
      for (const char* never : {"path_", "film_", "password", "token", "session", "user"}) assert(said.find(never) == std::string::npos);
    }
    ++n;
  }
  std::printf("online_flow: searches and downloads against a made-up service end clear in every failure (%d checks) passed\n", n);
}
