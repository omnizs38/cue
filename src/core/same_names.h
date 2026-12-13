#pragma once
// (1.5, 11/12) Two files that differ only in their extension (film.mkv and film.mp4, audio.flac
// and audio.mp3) read the same in a list that hides extensions: each of them then shows its own,
// after a dot ("film · mkv"). Only those: every other name keeps no extension.
#include <cctype>
#include <string>
#include <vector>

namespace same_names {

// the extension of a path or file name: letters and digits after its last dot, 1 to 5 of them
inline std::string extension(const std::string& path) {
  const size_t slash = path.find_last_of("\\/");
  const size_t dot = path.find_last_of('.');
  if (dot == std::string::npos || (slash != std::string::npos && dot < slash) || dot + 1 >= path.size() || path.size() - dot > 6) return {};
  std::string e;
  for (size_t i = dot + 1; i < path.size(); ++i) {
    const unsigned char c = (unsigned char)path[i];
    if (!std::isalnum(c)) return {};
    e += (char)std::tolower(c);
  }
  return e;
}

// the path without its extension, folded the way Windows compares names
inline std::string base_key(const std::string& path) {
  const std::string e = extension(path);
  std::string b = e.empty() ? path : path.substr(0, path.size() - e.size() - 1);
  for (auto& c : b) c = c == '/' ? '\\' : (char)std::tolower((unsigned char)c);
  return b;
}

inline std::string fold(const std::string& s) {
  std::string f = s;
  for (auto& c : f) c = (char)std::tolower((unsigned char)c);
  return f;
}

// names[i] is shown for paths[i]: a name shared with another entry whose path differs from it
// only in the extension gets " · ext"
inline void mark(std::vector<std::string>& names, const std::vector<std::string>& paths) {
  const size_t n = std::min(names.size(), paths.size());
  std::vector<bool> twin(n, false);
  for (size_t i = 0; i < n; ++i)
    for (size_t j = i + 1; j < n; ++j) {
      const std::string ei = extension(paths[i]), ej = extension(paths[j]);
      if (ei.empty() || ej.empty() || ei == ej) continue;
      if (fold(names[i]) != fold(names[j]) || base_key(paths[i]) != base_key(paths[j])) continue;
      twin[i] = twin[j] = true;
    }
  for (size_t i = 0; i < n; ++i)
    if (twin[i]) names[i] += " \xc2\xb7 " + extension(paths[i]);
}

}  // namespace same_names
