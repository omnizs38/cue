// (1.5) Pull request #29 (omnizs38), as taken into 1.5:
//  * the phone's picture cache forgets the least recently used, not the oldest made;
//  * whether a folder looks like a series is read once a session, not on every listing;
//  * a release whose installer has no sha256 opens its page, as one without the author's signature
//    (1.5 asks for both): the download could never be checked;
//  * build.bat builds and ships libfvad, as the Makefile; test.sh gives each test a time limit.
#include "../src/core/remote_cache.h"
#include "../src/core/release.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

static std::string source(const char* path) {
  std::ifstream f(path);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}

int main() {
  int n = 0;
  {  // least recently used goes first
    ThumbCache c;
    for (size_t i = 0; i < ThumbCache::kMax; ++i) c.put("p" + std::to_string(i), "img");
    std::string out;
    assert(c.get("p0", out) && out == "img");  // the oldest made, asked for again
    c.put("new", "img");                        // one over the limit
    assert(c.get("p0", out));                   // kept: it was just used
    assert(!c.get("p1", out));                  // the least recently used went
    assert(c.items.size() == ThumbCache::kMax && c.order.size() == ThumbCache::kMax);
    c.put("p0", "other");                       // a new picture for a known path: no second entry
    assert(c.order.size() == ThumbCache::kMax && c.get("p0", out) && out == "other");
    c.clear();
    assert(!c.get("p0", out) && c.order.empty()); ++n;
  }
  {  // a folder read once
    SeriesCache c;
    bool v = false;
    assert(!c.get("c:\\series", v));
    c.put("c:\\series", true);
    c.put("c:\\films", false);
    assert(c.get("c:\\series", v) && v && c.get("c:\\films", v) && !v);
    for (size_t i = 0; i < SeriesCache::kMax + 10; ++i) c.put("d" + std::to_string(i), true);
    assert(c.items.size() == SeriesCache::kMax);  // bounded
    c.put("c:\\series", false);                    // a known folder still updates when full
    assert(c.get("c:\\series", v) && !v);
    c.clear();
    assert(!c.get("c:\\series", v)); ++n;
  }
  {  // a release without a usable sha256 is still parsed (shown), with no digest to check
    ReleaseInfo r;
    assert(parse_release(R"({"tag_name":"1.6","assets":[{"name":"Cue-1.6-Setup.exe","browser_download_url":"https://x/y","size":10}]})", r));
    assert(r.sha256.empty());
    assert(parse_release(R"({"tag_name":"1.6","assets":[{"name":"Cue-1.6-Setup.exe","browser_download_url":"https://x/y","size":10,"digest":"md5:0123456789abcdef0123456789abcdef"}]})", r));
    assert(r.sha256.empty()); ++n;
    const std::string app = source("src/win/app.cpp");
    assert(app.find("if (!upd_rel_.asset_url.empty() && (upd_rel_.sig_url.empty() || upd_rel_.sha256.empty())) { update_page(); return; }") != std::string::npos); ++n;
    assert(source("src/win/updater.cpp").find("has no sha256 for its installer: its page, not installed") != std::string::npos); ++n;
  }
  {  // the server uses both; the build routes and the test runner
    const std::string server = source("src/win/remote_server.cpp");
    assert(server.find("#include \"../core/remote_cache.h\"") != std::string::npos && server.find("struct ThumbCache {") == std::string::npos);
    assert(server.find("!series.get(lower_path(e.path), e.series)") != std::string::npos && server.find("d_->series->clear();") != std::string::npos); ++n;
    const std::string bat = source("build.bat");
    assert(bat.find("third_party\\libfvad\\src") != std::string::npos && bat.find("build\\obj\\fvad\\*.obj") != std::string::npos &&
           bat.find("libfvad-LICENSE.txt") != std::string::npos && bat.find("libfvad-PATENTS.txt") != std::string::npos); ++n;
    assert(source("tools/test.sh").find("timeout -k 30 600 \"$executable\"") != std::string::npos); ++n;
  }
  std::printf("Pull request #29: the phone's caches (least recently used, a folder read once), an update with no sha256 opens its page, build.bat with libfvad, a time limit per test (%d checks) passed\n", n);
}
