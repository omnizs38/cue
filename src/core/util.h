#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "model.h"

// "1:24:12", "31:09", "08:42"
std::string fmt_time(double sec, bool force_hours = false);
std::string fmt_delay(double sec);  // "+0.3s", "-1.2s", "0.0s"
std::string file_name(std::string_view path);
std::string file_stem(std::string_view path);  // the name without its extension: "03 Song"
std::string ext_lower(std::string_view path);
bool is_subtitle_path(std::string_view path);
// (1.5, 13/12) a file that is surely not a film or a song, told by its extension alone (no disk
// read): text, documents, programs and scripts, archives, pictures. Ctrl+O, "+ arquivos" and a
// drop refuse it with a word instead of listing it (an .md went into the list, and playing it
// skipped to the folder's songs). Anything not named here still goes to the engine, which can
// play many files under unusual names.
bool surely_not_media_path(std::string_view path);
// (1.5, 12/12) a menu line as a window's title: the same words without the "…" that says a window
// opens ("escolher pasta…" opens a window called "escolher pasta")
inline std::string window_title_of(std::string label) {
  for (std::string_view dots : {std::string_view("\xE2\x80\xA6"), std::string_view("...")})
    if (label.size() >= dots.size() && label.compare(label.size() - dots.size(), dots.size(), dots) == 0) { label.resize(label.size() - dots.size()); break; }
  while (!label.empty() && label.back() == ' ') label.pop_back();
  return label;
}

// Human, non-technical track names: "Português", "English", "faixa 2"
std::string track_label(const Track& t, const std::vector<Track>& same_type);
// Builds subtitle labels once per list, including duplicate disambiguation.
std::vector<std::string> track_labels(const std::vector<Track>& tracks);
SubKind sub_kind(const std::string& codec);
