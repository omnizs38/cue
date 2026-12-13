#include "../src/core/store.h"

#include <cassert>
#include <cstdio>
#include <fstream>
#ifdef _WIN32
#include <windows.h>
#include <thread>
#endif

int main() {
  auto dir = std::filesystem::temp_directory_path() / "cue-window-state";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  auto path = dir / "state.json";
  assert(!Store::saved_open_in_new_window(path));
  { std::ofstream old(path); old << R"({"schema":7,"prefs":{"volume":66}})"; }
  Store a, b;
  assert(a.load(path) && b.load(path) && !a.open_in_new_window);
  std::string a_base = a.json(), b_base = b.json();
  auto save = [&](const Store& window, std::string& base) { assert(window.save_changes(path, base, base)); };

  a.open_in_new_window = true;
  a.touch("A.mkv", 3600, 10).pos = 45;
  b.volume = 80;
  b.touch("B.mkv", 3600, 11).pos = 60;
  save(a, a_base);
  save(b, b_base);  // b opened before a changed the preference or saved A.mkv
  assert(Store::saved_open_in_new_window(path));
  Store out;
  assert(out.load(path) && out.open_in_new_window && out.volume == 80 && out.recents.size() == 2);
  assert(out.recents.front().path == "B.mkv" && out.resume_point("A.mkv") == 45 && out.resume_point("B.mkv") == 60);

  a.set_position("A.mkv", 75, 3600);
  save(a, a_base);
  save(b, b_base);  // a stale, unchanged snapshot can't reset the preference or positions
  assert(out.load(path) && out.resume_point("A.mkv") == 75 && out.resume_point("B.mkv") == 60);
  b.clear_recents(12);
  save(b, b_base);
  a.set_position("A.mkv", 90, 3600);
  save(a, a_base);
  assert(out.load(path) && out.recents.empty());  // periodic saves don't undo Clear History
  a.touch("A.mkv", 3600, 13);
  save(a, a_base);
  assert(out.load(path) && out.recents.size() == 1);  // a fresh open does

  // What the launcher sees, including the backup when the main file cannot be parsed.
  auto bak = path; bak += ".bak";
  assert(a.save(bak));
  { std::ofstream bad(path); bad << "not json"; }
  assert(Store::saved_open_in_new_window(path));
  assert(!a.save_changes(path, a_base, a_base));  // don't overwrite a file that went bad while running
  assert(out.load(path) && out.load_status == "recovered");
  a.open_in_new_window = false;
  save(a, a_base);
  assert(!Store::saved_open_in_new_window(path));

#ifdef _WIN32
  // Race two independent writers over the same file. One must merge against the other's save,
  // even though both took their snapshot before either started.
  Store left, right;
  assert(left.load(path) && right.load(path));
  auto l = left.json(), r = right.json();
  left.touch("left.mkv", 3600, 20).pos = 120;
  right.touch("right.mkv", 3600, 21).pos = 140;
  std::thread one([&] { save(left, l); });
  std::thread two([&] { save(right, r); });
  one.join(); two.join();
  assert(out.load(path) && out.resume_point("left.mkv") == 120 && out.resume_point("right.mkv") == 140);
  assert(!std::filesystem::exists(dir / "state.json.tmp"));
#endif
  std::filesystem::remove_all(dir);
  std::puts("window state: startup preference, recovery, and independent settings and media saves passed");
}
