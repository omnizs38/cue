// (1.5, performance pass) What the online subtitles cost, outside the network: the service's answer
// read (a usual page of 50 versions, and the largest Cue takes), the versions ranked and named, a
// downloaded subtitle taken (sub_fetch::accept: checked, converted, written again by sub_clean) at
// a usual size and at the 2 MiB cap, in srt and in ass, and the file's hash (64 KiB at each end).
// CPU time on this machine; no Windows, network or disk cache effects. Link with the portable
// objects of tools/test.sh:
//   g++ -std=c++20 -O2 tools/benchmark_online.cpp build/tests/obj/*.o -o build/bench-online
//   build/bench-online [rounds]
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../src/core/sub_clean.h"
#include "../src/core/sub_fetch.h"

using clk = std::chrono::steady_clock;

static std::string version(int i) {
  char b[1400];
  std::snprintf(b, sizeof b,
                R"({"id":"%d","type":"subtitle","attributes":{"subtitle_id":"%d","language":"pt-BR","download_count":%d,"new_download_count":%d,)"
                R"("hearing_impaired":%s,"hd":true,"fps":23.976,"votes":%d,"ratings":%d.0,"from_trusted":%s,"foreign_parts_only":false,)"
                R"("upload_date":"2024-03-%02dT12:00:00Z","ai_translated":%s,"nb_cd":1,"slug":"dune-part-two-%d","machine_translated":false,)"
                R"("release":"Dune.Part.Two.2024.%s.%s.x265-GRP%d","comments":"sincronizada e revisada para a versao %d","legacy_subtitle_id":%d,)"
                R"("legacy_uploader_id":%d,"uploader":{"uploader_id":%d,"name":"uploader%d","rank":"trusted"},)"
                R"("feature_details":{"feature_id":1234567,"feature_type":"Movie","year":2024,"title":"Dune: Part Two","movie_name":"2024 - Dune: Part Two",)"
                R"("imdb_id":15239678,"tmdb_id":693134},"url":"https://www.opensubtitles.com/pt-BR/subtitles/legacy/%d",)"
                R"("related_links":[{"label":"All subtitles for Dune: Part Two","url":"https://www.opensubtitles.com/pt-BR/movies/2024-dune-part-two","img_url":"https://s9.opensubtitles.com/features/x.jpg"}],)"
                R"("files":[{"file_id":%d,"cd_number":1,"file_name":"Dune.Part.Two.2024.srt"}],"moviehash_match":%s}})",
                i, 9000000 + i, 100000 / (i + 1), i * 3, i % 7 == 0 ? "true" : "false", i % 5, i % 10, i % 3 ? "true" : "false",
                1 + i % 28, i % 11 == 0 ? "true" : "false", i, i % 2 ? "1080p" : "2160p", i % 3 ? "WEB-DL" : "BluRay", i, i,
                8000000 + i, 400 + i, 400 + i, i, 8000000 + i, 7000000 + i, i == 4 ? "true" : "false");
  return b;
}
static std::string answer(int n) {
  std::string s = R"({"total_pages":1,"total_count":)" + std::to_string(n) + R"(,"per_page":)" + std::to_string(n) + R"(,"page":1,"data":[)";
  for (int i = 0; i < n; ++i) s += (i ? "," : "") + version(i);
  return s + "]}";
}
static std::string srt(size_t bytes) {
  std::string s;
  char b[300];
  for (int i = 1; s.size() < bytes; ++i) {
    const int a = i * 2400, e = a + 2000;
    std::snprintf(b, sizeof b, "%d\r\n%02d:%02d:%02d,%03d --> %02d:%02d:%02d,%03d\r\n<i>Eu nunca disse que seria fácil, Paul.</i>\r\nMas os Fremen vão te seguir até o fim.\r\n\r\n",
                  i, a / 3600000, a / 60000 % 60, a / 1000 % 60, a % 1000, e / 3600000, e / 60000 % 60, e / 1000 % 60, e % 1000);
    s += b;
  }
  return s;
}
static std::string ass(size_t bytes) {
  std::string s = "[Script Info]\nScriptType: v4.00+\nPlayResX: 1920\nPlayResY: 1080\n\n[V4+ Styles]\n"
                  "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
                  "Style: Default,Arial,62,&H00FFFFFF,&H000000FF,&H00000000,&H64000000,0,0,0,0,100,100,0,0,1,3,1,2,40,40,50,1\n\n"
                  "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";
  char b[400];
  for (int i = 1; s.size() < bytes; ++i) {
    const int a = i * 240, e = a + 200;  // centiseconds
    std::snprintf(b, sizeof b, "Dialogue: 0,%d:%02d:%02d.%02d,%d:%02d:%02d.%02d,Default,,0,0,0,,{\\an8\\fad(120,120)\\c&H00FFFF&}Eu nunca disse que seria fácil.\\N{\\i1}Mas eles vão te seguir.{\\i0}\n",
                  a / 360000, a / 6000 % 60, a / 100 % 60, a % 100, e / 360000, e / 6000 % 60, e / 100 % 60, e % 100);
    s += b;
  }
  return s;
}

template <class F>
static void time_it(const char* what, int rounds, F&& f) {
  f();  // (warm)
  const auto t0 = clk::now();
  for (int i = 0; i < rounds; ++i) f();
  const double ms = std::chrono::duration<double, std::milli>(clk::now() - t0).count() / rounds;
  std::printf("  %-52s %9.3f ms\n", what, ms);
}

int main(int argc, char** argv) {
  const int rounds = argc > 1 ? std::max(1, std::atoi(argv[1])) : 20;
  std::printf("subtitles online, %d rounds each (CPU time per call)\n", rounds);
  const std::string page = answer(50);
  std::string big = answer(1);
  for (int n = 50; big.size() < (3u << 20); n += 50) big = answer(n);  // (under the 4 MiB the app takes)
  size_t kept = 0;
  time_it(("read a page of 50 versions (" + std::to_string(page.size() / 1024) + " KiB)").c_str(), rounds,
          [&] { kept = sub_fetch::parse_search(page).size(); });
  std::printf("      (%zu versions read)\n", kept);
  time_it(("read the largest answer (" + std::to_string(big.size() / 1024) + " KiB)").c_str(), std::max(1, rounds / 4),
          [&] { kept = sub_fetch::parse_search(big).size(); });
  std::printf("      (%zu versions read)\n", kept);
  auto list = sub_fetch::parse_search(page);
  time_it("rank and name 50 versions", rounds, [&] {
    auto c = list;
    sub_fetch::rank(c);
    if (c.size() > 12) c.resize(12);
    (void)sub_fetch::shown(c);
  });
  for (const auto& [name, text] : std::vector<std::pair<std::string, std::string>>{
           {"srt, a film (120 KiB)", srt(120 << 10)},
           {"srt at the cap (2 MiB)", srt((2 << 20) - 4096)},
           {"ass, a film (300 KiB)", ass(300 << 10)},
           {"ass at the cap (2 MiB)", ass((2 << 20) - 4096)}}) {
    bool ok = false;
    time_it(("take a downloaded " + name).c_str(), std::max(1, rounds / 2), [&] { ok = sub_fetch::accept(text).has_value(); });
    if (!ok) std::printf("      (NOT taken)\n");
  }
  // the hash: 64 KiB at each end of a large file (a sparse one here: the reads are the cost)
  const auto file = std::filesystem::temp_directory_path() / "cue-bench-hash.mkv";
  {
    std::ofstream o(file, std::ios::binary);
    o.seekp((std::streamoff)4 << 30);
    o.put('x');
  }
  uint64_t h = 0, size = 0;
  time_it("hash a 4 GB film (two 64 KiB reads)", rounds, [&] { sub_fetch::movie_hash(file, h, size); });
  std::filesystem::remove(file);
  return 0;
}
