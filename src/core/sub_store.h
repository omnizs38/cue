#pragma once
// (1.5, 8/12, Biel: "tem como implantar a legenda no arquivo pra não dar esses problemas de ficar
// criando arquivos nas pastas?", then "podem ficar guardadas sim, em alguma pasta srt, mas isso só
// pras onlines") The subtitles Cue downloads are kept in Cue's own folder, never beside the film:
// the person's folders get nothing from Cue. Only those: a subtitle the person drags in, or one that
// is already beside the film, stays where it is and is never moved.
//
// Where: <Cue's folder>\subtitles\<the film's name>\<the film's size>\Film.pt-BR.srt
//   - the name's folder: 16 hexadecimal digits of the file's name (case aside), so that the same film
//     moved to another folder (Downloads to Filmes) finds its subtitles again;
//   - the size's folder: its size in bytes, so that another film with the same name ("Episode
//     01.mkv" of two series, a "video.mp4" downloaded over another) never gets them. The size is the
//     only thing read of the film, and only when its name has a folder here.
// At the film's opening the engine is told that folder as one more place to look, as it looks
// beside the film (sub-file-paths): the subtitle comes in exactly as one beside the film would, its
// language from its name, chosen by Cue's own rules.
//
// The folder stays under kBytes and kFilms: past them, the films whose subtitles were written
// longest ago lose theirs (they are downloaded again if wanted). Only Cue's own names are touched.
#include <cstdint>
#include <string>
#include <vector>

namespace substore {

inline constexpr const char* kFolder = "subtitles";
inline constexpr uint64_t kBytes = 32ull << 20;  // 32 MB (a film's subtitle is some 30 to 100 KB)
inline constexpr size_t kFilms = 400;

// "0123456789abcdef" for "Film (2021).mkv" (the name alone: any folder before it is left out;
// letters A to Z the same as a to z)
std::string name_key(const std::string& film_path);
// "1834567890"
std::string size_key(uint64_t bytes);
bool name_key_ok(const std::string& s);  // 16 lowercase hexadecimal digits
bool size_key_ok(const std::string& s);  // 1 to 20 decimal digits

// A film's folder as found on disk: its two names, the bytes of its subtitles, when the newest was
// written (any clock: only compared)
struct Found {
  std::string name, size;
  uint64_t bytes = 0;
  int64_t written = 0;
};
// The film folders to delete: the oldest first while over kBytes or kFilms; never the one just
// written (`keep_name`, `keep_size`); never a folder not named by Cue (those are not in `found`)
std::vector<Found> to_delete(std::vector<Found> found, const std::string& keep_name, const std::string& keep_size,
                             uint64_t max_bytes = kBytes, size_t max_films = kFilms);

}  // namespace substore
