// (1.5, 8/12) The subtitles Cue downloads, kept in Cue's own folder (src/core/sub_store.h), through
// the real engine (the Linux libmpv): told that folder as App::kept_subs_for tells it (the usual
// list set back, then the film's folder appended as one path), the engine loads the film's subtitle
// as one beside the film, with its language from its name; another film never gets it; a folder
// whose name has a ";", a "," or a ":" is still one path. And the picture's transfer the file card
// calls "HDR" (video-params/gamma).
//   g++ -std=c++20 -O2 -Isrc tools/kept_subs_engine.cpp src/core/sub_store.cpp -lmpv -o /tmp/kept_subs && /tmp/kept_subs /tmp/kept-subs
// Makes its media with ffmpeg in the folder given.
#include <mpv/client.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "../src/core/sub_store.h"

namespace fs = std::filesystem;
static int fails = 0, checks = 0;
static void check(bool ok, const std::string& what) {
  ++checks;
  if (!ok) { ++fails; std::printf("FAILED: %s\n", what.c_str()); }
}

struct Engine {
  mpv_handle* h = mpv_create();
  Engine() {
    mpv_set_option_string(h, "vo", "null");
    mpv_set_option_string(h, "ao", "null");
    mpv_set_option_string(h, "config", "no");
    mpv_set_option_string(h, "terminal", "no");
    mpv_set_option_string(h, "sub-auto", "fuzzy");
    mpv_set_option_string(h, "sub-file-paths", "subs:Subs:legendas");  // (';' on Windows: the list's own separator)
    mpv_initialize(h);
  }
  ~Engine() { mpv_terminate_destroy(h); }
  int cmd(std::initializer_list<const char*> a) {
    std::vector<const char*> v(a);
    v.push_back(nullptr);
    return mpv_command(h, v.data());
  }
  bool wait(mpv_event_id want, double seconds = 8) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    while (std::chrono::steady_clock::now() < until) {
      mpv_event* e = mpv_wait_event(h, 0.05);
      if (e->event_id == want) return true;
    }
    return false;
  }
  std::string str(const char* p) {
    char* s = mpv_get_property_string(h, p);
    std::string r = s ? s : "";
    mpv_free(s);
    return r;
  }
  // the external subtitles the film opened with: "lang|file" each
  std::vector<std::string> external_subs() {
    std::vector<std::string> out;
    const int n = std::atoi(str("track-list/count").c_str());
    for (int i = 0; i < n; ++i) {
      const std::string b = "track-list/" + std::to_string(i) + "/";
      if (str((b + "type").c_str()) != "sub" || str((b + "external").c_str()) != "yes") continue;
      out.push_back(str((b + "lang").c_str()) + "|" + str((b + "external-filename").c_str()));
    }
    return out;
  }
  // as App::kept_subs_for
  void open(const fs::path& film, const fs::path& store_root) {
    cmd({"change-list", "sub-file-paths", "set", "subs:Subs:legendas"});
    const fs::path name_dir = store_root / substore::name_key(film.string());
    if (fs::is_directory(name_dir)) {
      const fs::path dir = name_dir / substore::size_key(fs::file_size(film));
      if (fs::is_directory(dir)) cmd({"change-list", "sub-file-paths", "append", dir.c_str()});
    }
    cmd({"loadfile", film.c_str(), "replace"});
    wait(MPV_EVENT_FILE_LOADED);
  }
};

int main(int argc, char** argv) {
  const fs::path base = argc > 1 ? argv[1] : "/tmp/kept-subs";
  fs::remove_all(base);
  const fs::path films = base / "Filmes", other = base / "Downloads";
  // (Cue's folder with the characters a list could split at)
  const fs::path store = base / "AppData; Roaming, x:y" / "Cue" / substore::kFolder;
  fs::create_directories(films);
  fs::create_directories(other);
  auto ff = [](const std::string& args) {
    const std::string c = "ffmpeg -loglevel error -y " + args;
    if (std::system(c.c_str()) != 0) { std::printf("ffmpeg failed: %s\n", c.c_str()); std::exit(1); }
  };
  const fs::path film = films / "O Filme (2021).mkv", same_name = other / "O Filme (2021).mkv", second = films / "Outro.mkv";
  ff("-f lavfi -i testsrc2=size=320x180:rate=24 -t 4 -c:v libx264 -preset ultrafast '" + film.string() + "'");
  ff("-f lavfi -i testsrc2=size=320x180:rate=24 -t 6 -c:v libx264 -preset ultrafast '" + same_name.string() + "'");  // (another film, the same name)
  ff("-f lavfi -i testsrc2=size=320x180:rate=24 -t 4 -c:v libx264 -preset ultrafast '" + second.string() + "'");
  const fs::path hdr = base / "hdr.mkv";
  ff("-f lavfi -i testsrc2=size=320x180:rate=24 -t 2 -c:v libx265 -preset ultrafast -pix_fmt yuv420p10le "
     "-color_primaries bt2020 -color_trc smpte2084 -colorspace bt2020nc -x265-params log-level=error '" + hdr.string() + "'");
  check(fs::file_size(film) != fs::file_size(same_name), "the two films of the same name differ in size");

  // the subtitle as Cue writes it: the name's folder, the size's, under the film's name
  const fs::path dir = store / substore::name_key(film.string()) / substore::size_key(fs::file_size(film));
  fs::create_directories(dir);
  std::ofstream(dir / "O Filme (2021).pt-BR.srt") << "1\n00:00:00,500 --> 00:00:03,000\nolá\n";
  std::ofstream(dir / "outra coisa.srt") << "1\n00:00:00,500 --> 00:00:03,000\nnão\n";  // (not named for the film)

  Engine e;
  // first the same subtitle beside the film, as Cue wrote it before: the language the engine reads
  // from its name there (this engine's own way) is the one wanted from Cue's folder too
  std::string beside_lang;
  {
    const fs::path b = films / "O Filme (2021).pt-BR.srt";
    fs::copy_file(dir / "O Filme (2021).pt-BR.srt", b);
    e.open(film, base / "nowhere");
    auto s = e.external_subs();
    check(s.size() == 1, "beside the film: the engine loads it");
    if (!s.empty()) beside_lang = s[0].substr(0, s[0].find('|'));
    fs::remove(b);
  }
  e.open(film, store);
  auto subs = e.external_subs();
  check(subs.size() == 1, "the film opens with its kept subtitle, and only it (" + std::to_string(subs.size()) + ")");
  if (!subs.empty()) {
    check(subs[0].substr(0, subs[0].find('|')) == beside_lang, "its language as beside the film (\"" + beside_lang + "\"): " + subs[0]);
    check(subs[0].find((dir / "O Filme (2021).pt-BR.srt").string()) != std::string::npos, "from Cue's folder: " + subs[0]);
  }
  e.open(second, store);
  check(e.external_subs().empty(), "another film opens without it");
  e.open(same_name, store);
  check(e.external_subs().empty(), "a film with the same name and another size opens without it");
  e.open(film, store);
  check(e.external_subs().size() == 1, "the film again: its subtitle again");
  // (the film moved: the same name and size in another folder)
  const fs::path moved = other / "moved" / "O Filme (2021).mkv";
  fs::create_directories(moved.parent_path());
  fs::copy_file(film, moved);
  e.open(moved, store);
  check(e.external_subs().size() == 1, "the film moved to another folder finds it");
  // the file card's HDR
  e.open(hdr, store);
  e.wait(MPV_EVENT_PLAYBACK_RESTART, 5);
  const std::string gamma = e.str("video-params/gamma");
  check(gamma == "pq", "an HDR film's transfer: \"" + gamma + "\"");

  std::printf("kept_subs_engine: %d of %d checks ok\n", checks - fails, checks);
  return fails ? 1 : 0;
}
