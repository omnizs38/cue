// (1.5, 8/12, Biel: "podem ficar guardadas sim, em alguma pasta srt, mas isso só pras onlines") The
// subtitles Cue downloads are kept in Cue's own folder (src/core/sub_store.h): the film's name's
// folder, then its size's. These checks: the names, the limits, and that the app writes there and
// tells the engine that folder, never beside the film.
#include "../src/core/sub_store.h"

#include <cassert>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

static int checks = 0;
#define CHECK(x) do { assert(x); ++checks; } while (0)

static std::string read(const char* path) {
  std::ifstream f(path, std::ios::binary);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}
static std::string function(const std::string& src, const std::string& head) {
  const size_t a = src.find(head);
  if (a == std::string::npos) return {};
  const size_t b = src.find("\n}\n", a);
  return src.substr(a, b == std::string::npos ? std::string::npos : b - a);
}

int main() {
  using namespace substore;
  // the name's key: the name alone (the folder before it left out: a film moved keeps it), A to Z
  // as a to z, 16 lowercase hexadecimal digits, a different name another key
  const std::string k = name_key("C:\\Users\\gabcc\\Downloads\\O Filme (2021).mkv");
  CHECK(name_key_ok(k));
  CHECK(name_key("D:\\Filmes\\O Filme (2021).mkv") == k);
  CHECK(name_key("D:/Filmes/o filme (2021).MKV") == k);
  CHECK(name_key("O Filme (2021).mkv") == k);
  CHECK(name_key("O Filme (2022).mkv") != k && name_key("O Filme (2021).mp4") != k);
  std::set<std::string> keys;
  for (int i = 0; i < 2000; ++i) keys.insert(name_key("Episode " + std::to_string(i) + ".mkv"));
  CHECK(keys.size() == 2000);
  CHECK(name_key("Ação.mkv") != name_key("Acao.mkv"));
  // the size's
  CHECK(size_key(1834567890) == "1834567890" && size_key(0) == "0" && size_key_ok(size_key(18446744073709551615ull)));
  CHECK(!size_key_ok("") && !size_key_ok("12a") && !size_key_ok("..") && !size_key_ok("123456789012345678901"));
  CHECK(!name_key_ok("0123456789ABCDEF") && !name_key_ok("0123456789abcde") && !name_key_ok("..\\..\\windows00"));

  // the limits: newest kept, the oldest go first; the one just written never; folders not named by
  // Cue never
  {
    std::vector<Found> f;
    for (int i = 0; i < 10; ++i) f.push_back({name_key("f" + std::to_string(i)), "100", 10, i});  // written at 0..9
    auto del = to_delete(f, f[0].name, "100", 1000, 6);  // the oldest (0) just written again: kept
    std::set<int64_t> gone;
    for (auto& d : del) gone.insert(d.written);
    CHECK(del.size() == 4 && gone == std::set<int64_t>({1, 2, 3, 4}));
    del = to_delete(f, "", "", 45, 100);  // 10 bytes each, 45 at most: the 4 newest stay
    gone.clear();
    for (auto& d : del) gone.insert(d.written);
    CHECK(del.size() == 6 && gone == std::set<int64_t>({0, 1, 2, 3, 4, 5}));
    CHECK(to_delete(f, "", "", kBytes, kFilms).empty());
    f.push_back({"not-cue", "100", 1u << 30, -1});
    f.push_back({name_key("x"), "..", 1u << 30, -1});
    del = to_delete(f, "", "", 1000, 100);
    CHECK(del.empty());  // (the foreign ones neither counted nor touched)
    // the same name, another size: another film, its own folder, counted on its own
    std::vector<Found> two = {{k, "100", 10, 5}, {k, "200", 10, 1}};
    del = to_delete(two, k, "200", 10, 100);
    CHECK(del.size() == 1 && del[0].size == "100");
  }

  // the app: written in Cue's folder, never beside the film; the engine told the film's folder there
  // at each opening (one path, appended as it is), after setting the usual ones back
  {
    const std::string online = read("src/win/sub_online.cpp");
    const std::string fetch = function(online, "void fetch_async(");
    CHECK(!fetch.empty());
    CHECK(fetch.find("name_beside(fs::path(film)") == std::string::npos);  // (not beside the film any more)
    CHECK(fetch.find("fs::path(store_dir) / widen(size)") != std::string::npos);
    CHECK(fetch.find("trim_store(") != std::string::npos);
    const std::string trim = function(online, "static void trim_store(");
    CHECK(trim.find("FILE_ATTRIBUTE_REPARSE_POINT") != std::string::npos && trim.find("remove_all") == std::string::npos);
    CHECK(trim.find("name_key_ok") != std::string::npos && trim.find("size_key_ok") != std::string::npos);
    const std::string app_online = read("src/win/app_online.cpp");
    CHECK(app_online.find("widen(substore::kFolder) / widen(substore::name_key(path_))") != std::string::npos);
    CHECK(app_online.find("L\"online\"") == std::string::npos);
    const std::string app = read("src/win/app.cpp");
    const std::string kept = function(app, "void App::kept_subs_for(const std::string& path) {");
    CHECK(kept.find("\"change-list\", \"sub-file-paths\", \"set\", kSubFilePaths") < kept.find("GetFileAttributesW(name_dir"));
    CHECK(kept.find("size_within(widen(path), 150)") != std::string::npos);
    CHECK(kept.find("\"change-list\", \"sub-file-paths\", \"append\"") != std::string::npos);
    const std::string open = function(app, "void App::open(std::string path, std::vector<std::string> subs) {");
    CHECK(open.find("kept_subs_for(path);") != std::string::npos && open.find("kept_subs_for(path);") < open.find("load_soft(path, sounding);"));
    CHECK(app.find("o(\"sub-file-paths\", kSubFilePaths);") != std::string::npos);
  }
  std::printf("sub_store_test: %d checks ok (the names, the limits, written in Cue's folder and looked in at each opening)\n", checks);
  return 0;
}
