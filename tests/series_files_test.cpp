// (1.5, users' request: "seria ideal se o player carregasse sozinho o resto dos arquivos da pasta,
// já em ordem") An episode opened from a folder brings its series in order: 2 before 10, season by
// season, only videos of the same show, and the same order "a seguir" walks (next_in_series), so
// the queue never says one thing and auto-play does another.
#include "../src/core/remote_proto.h"

#include <cassert>
#include <chrono>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using remote::next_in_series;
using remote::series_files;
using V = std::vector<std::string>;

int main() {
  int n = 0;
  // in order by the episode's number, not by the name's letters: 2 before 10
  {
    const V folder = {"Show.S01E10.mkv", "Show.S01E02.mkv", "Show.S01E01.mkv", "Show.S01E03.mkv"};
    assert(series_files("Show.S01E03.mkv", folder) == (V{"Show.S01E01.mkv", "Show.S01E02.mkv", "Show.S01E03.mkv", "Show.S01E10.mkv"})); ++n;
  }
  // season by season; the ones before stay before (to go back)
  {
    const V folder = {"Show.S02E01.mkv", "Show.S01E09.mkv", "Show.S01E10.mkv", "Show.S02E02.mkv"};
    assert(series_files("Show.S01E10.mkv", folder) == (V{"Show.S01E09.mkv", "Show.S01E10.mkv", "Show.S02E01.mkv", "Show.S02E02.mkv"})); ++n;
  }
  // only this show's videos: never a film, a song, a subtitle or another show sitting there
  {
    const V folder = {"Show.S01E01.mkv", "Show.S01E02.mkv", "Other.Show.S01E01.mkv", "Some Film (2020).mkv", "song.mp3",
                      "Show.S01E02.pt-BR.srt", "Show.S01E03.mp4", "Show.S01E04.mka", "notes.txt"};
    assert(series_files("Show.S01E02.mkv", folder) == (V{"Show.S01E01.mkv", "Show.S01E02.mkv", "Show.S01E03.mp4"})); ++n;
  }
  // a name with its episode as a bare number ("[Sub] Show - 01 [1080p]"): by that number
  {
    const V folder = {"[Sub] Show - 10 [1080p].mkv", "[Sub] Show - 2 [1080p].mkv", "[Sub] Show - 1 [1080p].mkv", "[Sub] Other - 3.mkv"};
    assert(series_files("[Sub] Show - 2 [1080p].mkv", folder) ==
           (V{"[Sub] Show - 1 [1080p].mkv", "[Sub] Show - 2 [1080p].mkv", "[Sub] Show - 10 [1080p].mkv"})); ++n;
  }
  // a film (no episode, no number): alone, nothing else of the folder brought in
  {
    const V folder = {"Dune.mkv", "Arrival.mkv", "Show.S01E01.mkv"};
    assert(series_files("Dune.mkv", folder) == V{"Dune.mkv"}); ++n;
    assert(series_files("song.mp3", V{"song.mp3", "other.mp3"}).empty()); ++n;  // (music has its album queue)
  }
  // two files of one episode (720p and 1080p): one row for it, the one playing when it is one
  {
    const V folder = {"Show.S01E01.720p.mkv", "Show.S01E01.1080p.mkv", "Show.S01E02.mkv"};
    assert(series_files("Show.S01E02.mkv", folder) == (V{"Show.S01E01.720p.mkv", "Show.S01E02.mkv"})); ++n;
    assert(series_files("Show.S01E01.1080p.mkv", folder) == (V{"Show.S01E01.1080p.mkv", "Show.S01E02.mkv"})); ++n;
    assert(series_files("Show.S01E01.720p.mkv", folder) == (V{"Show.S01E01.720p.mkv", "Show.S01E02.mkv"})); ++n;
  }
  // the last one: last in the list (auto-play has nothing to start)
  {
    const V folder = {"Show.S01E01.mkv", "Show.S01E02.mkv"};
    const V s = series_files("Show.S01E02.mkv", folder);
    assert(s.back() == "Show.S01E02.mkv" && next_in_series("Show.S01E02.mkv", folder).empty()); ++n;
  }
  // a playing file not in the folder's names (renamed meanwhile): alone
  { assert(series_files("Show.S01E05.mkv", V{"Show.S01E01.mkv"}) == V{"Show.S01E05.mkv"}); ++n; }
  // a huge season: at most the limit, around the playing one, a few before it
  {
    V folder;
    for (int e = 1; e <= 2000; ++e) folder.push_back("Show.S01E" + std::to_string(e) + ".mkv");
    const V s = series_files("Show.S01E1000.mkv", folder, 512);
    assert(s.size() == 512); ++n;
    size_t at = 0;
    while (s[at] != "Show.S01E1000.mkv") ++at;
    assert(at == 512 / 5 && s[at + 1] == "Show.S01E1001.mkv"); ++n;
    const V start = series_files("Show.S01E2.mkv", folder, 512);
    assert(start.size() == 512 && start[0] == "Show.S01E1.mkv"); ++n;
    const V end = series_files("Show.S01E2000.mkv", folder, 512);
    assert(end.size() == 512 && end.back() == "Show.S01E2000.mkv"); ++n;
    // (and cheap: the folder's 4000 names at most, read on a worker; this runs on the window's thread)
    V big = folder;
    for (int i = 0; i < 2000; ++i) big.push_back("Other " + std::to_string(i) + ".jpg");
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 10; ++i) (void)series_files("Show.S01E1000.mkv", big, 512);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 10;
    std::printf("series_files: 4000 names in %.2f ms\n", ms);
    assert(ms < 40); ++n;
  }
  // the same order as "a seguir": for any folder and any episode in it, the name after it in the
  // list is next_in_series's, and the last one has none
  {
    std::mt19937 r(5);
    const char* shows[] = {"Show", "Show", "Other.Show", "[G] Anime"};
    const char* tails[] = {".mkv", ".mp4", ".720p.mkv", ".1080p.WEB.mkv", ".srt", ".mp3"};
    int compared = 0;
    for (int round = 0; round < 3000; ++round) {
      V folder;
      const int count = 1 + (int)(r() % 14);
      for (int i = 0; i < count; ++i) {
        const int kind = (int)(r() % 10);
        const std::string show = shows[r() % 4];
        char b[96];
        if (kind < 6) std::snprintf(b, sizeof b, "%s.S%02dE%02d%s", show.c_str(), 1 + (int)(r() % 3), 1 + (int)(r() % 12), tails[r() % 6]);
        else if (kind < 8) std::snprintf(b, sizeof b, "%s - %d [1080p]%s", show.c_str(), 1 + (int)(r() % 15), tails[r() % 6]);
        else if (kind < 9) std::snprintf(b, sizeof b, "%s 1x%02d%s", show.c_str(), 1 + (int)(r() % 12), tails[r() % 6]);
        else std::snprintf(b, sizeof b, "Film %c%s", 'A' + (int)(r() % 26), tails[r() % 6]);
        bool dup = false;
        for (auto& f : folder) dup = dup || f == b;
        if (!dup) folder.push_back(b);
      }
      for (const auto& cur : folder) {
        const V s = series_files(cur, folder);
        if (!remote::is_video_name(cur)) { assert(s.empty()); continue; }
        size_t at = s.size();
        for (size_t i = 0; i < s.size(); ++i) if (s[i] == cur) at = i;
        assert(at < s.size());
        const std::string next = next_in_series(cur, folder);
        if (next.empty()) assert(at + 1 == s.size() || s.size() == 1);
        else { assert(at + 1 < s.size() && s[at + 1] == next); ++compared; }
        for (const auto& f : s) assert(remote::is_video_name(f));
      }
    }
    std::printf("series_files: %d next episodes compared with \"a seguir\"\n", compared);
    assert(compared > 1000); ++n;
  }
  std::printf("series_files: an episode brings its series in order, the same order auto-play follows (%d checks) passed\n", n);
}
