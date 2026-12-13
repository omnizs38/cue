#pragma once
#include <string>
#include <utility>
#include <vector>

struct MediaDetails {
  std::string name, container, video_codec, audio_codec, audio_layout;
  std::string gamma;  // (1.5) the picture's transfer, as the engine says it ("pq", "hlg": HDR)
  double bytes = -1, duration = 0, fps = 0, sample_rate = 0;
  int width = 0, height = 0, channels = 0;
  // (1.5, 8/12) the file's sound tracks, played or not (-1: not known). None at all: "sem som",
  // where a track turned off is "sem faixa selecionada"
  int audio_tracks = -1;
  bool audio_only = false;
};
using InfoFields = std::vector<std::pair<std::string, std::string>>;
InfoFields media_info_fields(const MediaDetails& info);

// (1.5, 8/12, Biel: "como você melhoraria o sobre o arquivo? deixando mais bonito, mais Cue") The
// page as a card: the name (no extension: it is said below), a few words that say what kind of
// file it is at a glance ("4K", "24 fps", "HDR", "estéreo"), then one line each for the picture,
// the sound, the file and its length, each with its small sign. Words people use ("4K", "Full HD",
// "Dolby Digital", "MKV"), nothing unknown said ("indisponível" only when nothing at all is known)
struct FileCard {
  struct Line { const char* icon; std::string label, value; };
  std::string name;
  std::vector<std::string> badges;
  std::vector<Line> lines;
};
FileCard media_info_card(const MediaDetails& info);
std::string picture_class(int width, int height);  // "4K", "1440p", "Full HD", "HD", "SD" ("" unknown)
