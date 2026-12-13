// (1.5, QA) Which Cue wrote a cue.log line: the .exe's own name and its folder's name, never the
// whole path and never the person's name ("Cue-1.5-teste-39.exe in TESTAR", "Cue.exe in Cue").
// Several Cues side by side (a test build beside the installed one) wrote the same "start 1.5", and
// the log could not tell which one was opened. Portable: the paths come in as UTF-8.
#pragma once
#include <string>

namespace log_where {

inline std::string last_part(std::string p) {
  while (!p.empty() && (p.back() == '\\' || p.back() == '/')) p.pop_back();
  const size_t cut = p.find_last_of("\\/");
  return cut == std::string::npos ? p : p.substr(cut + 1);
}
inline std::string parent(std::string p) {
  while (!p.empty() && (p.back() == '\\' || p.back() == '/')) p.pop_back();
  const size_t cut = p.find_last_of("\\/");
  return cut == std::string::npos ? std::string() : p.substr(0, cut);
}
inline bool same_folder(std::string a, std::string b) {
  for (std::string* s : {&a, &b}) {
    for (char& c : *s) { if (c == '/') c = '\\'; if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); }
    while (!s->empty() && s->back() == '\\') s->pop_back();
  }
  return !a.empty() && a == b;
}

// `exe`: the running .exe's full path; `profile`: the person's own folder (%USERPROFILE%), whose
// name is their account's: a Cue started from there says "the user's folder" instead
inline std::string exe_where(const std::string& exe, const std::string& profile) {
  const std::string name = last_part(exe);
  const std::string dir = parent(exe);
  std::string folder = last_part(dir);
  if (same_folder(dir, profile) || (!profile.empty() && folder == last_part(profile))) folder = "the user's folder";
  else if (dir.size() <= 3 && dir.size() >= 2 && dir[1] == ':') folder = "the drive's root";  // ("C:")
  if (name.empty()) return "Cue";
  return folder.empty() ? name : name + " in " + folder;
}

}  // namespace log_where
