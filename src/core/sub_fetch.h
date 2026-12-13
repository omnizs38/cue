// (1.5) Subtitles found on their own (the author, 30/11: "procurar a legenda sozinho no idioma do
// usuário, caso não tenha no arquivo e o arquivo não esteja no idioma do usuário; achar a melhor e
// aplicar"), from OpenSubtitles.com, once the person said yes the first time. The portable half:
// when to look, the file's hash, the query, reading the answers, choosing, and taking a downloaded
// file in. The network and the files on disk are the app's (src/win).
//
// A downloaded subtitle is a suspect (Check Point, "Hacked in Translation", 2017: players taken
// over through subtitles fetched on their own): only text formats (srt, ass/ssa, vtt), confirmed by
// their content; at most kMaxBytes; valid UTF-8 (or Windows-1252 turned into it), no NUL; never a
// page, an archive or anything else; and the file's name is always Cue's, never the server's.
#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "model.h"

namespace sub_fetch {

// ── when to look ──
enum class Why {
  Look,          // no subtitle in the person's language, the sound in another: look
  NoLanguage,    // Cue has no language to look for
  SoundUnknown,  // the sound names no language: never on its own (only from the menu)
  SoundMine,     // the film is heard in the person's language already
  HasOne,        // a subtitle in the person's language is there (inside, or beside the film)
  HasUnnamed,    // a subtitle beside the film that names no language: the person put it there
  TooShort,      // (on its own only) a clip, not a film or an episode: under kMinMinutes, or its length unknown
};
// subs: every subtitle track (inside and beside); audio_lang: the playing sound's; want: Cue's
// language ("pt-BR", "en"...)
Why should_look(const std::vector<Track>& subs, const std::string& audio_lang, const std::string& want);
// On its own (the automatic; Biel, 30/11: files whose sound names no language never looked): as
// should_look, but a sound that names no language is taken as another one, unless another sound is
// marked in the person's language or the file's name says it ("Dublado", "Nacional", "DUAL", "PT-BR")
// A video under kMinMinutes (a music video, a trailer, a clip) is never looked for on its own (Biel,
// 30/11: a clip got subtitles); 10 and not 15, so an 11-minute episode (a cartoon, a short sitcom) still is
inline constexpr double kMinMinutes = 10;
Why should_look_auto(const std::vector<Track>& subs, const std::vector<Track>& audios, const std::string& audio_lang,
                     const std::string& want, const std::string& file_name, double duration_s);
bool name_says_mine(const std::string& file_name, const std::string& want);

// ── OpenSubtitles ──
// Cue's language as the service names it ("pt-br", "zh-cn", "en"): lowercase, as its queries want
std::string api_language(const std::string& want);
// The service's file hash: the size plus every 64-bit little-endian word of the first and the
// last 64 KiB. false for a file under 64 KiB or one that cannot be read
bool movie_hash(const std::filesystem::path& file, uint64_t& hash, uint64_t& size);
std::string hex16(uint64_t v);
// The search's path and query. The service wants its parameters in alphabetical order and in
// lowercase (otherwise it answers with a redirect). By hash, or (no hash match) by the file's name
std::string search_by_hash(uint64_t hash, const std::string& lang);
// What a file's name says: "The.Last.Film.2021.1080p.mkv" -> "the last film", 2021;
// "Show - S01E05 - Title.mkv" -> "show", season 1, episode 5
struct NameParts { std::string title; int year = 0, season = 0, episode = 0; };
NameParts parse_name(const std::string& file_name);
std::string query_from_name(const std::string& file_name);  // the title alone ("the last film")
// by name: the title, and the year, season and episode as the service's own fields (tested against
// it, 30/11: the year keeps other films of the same name out; spaces are "+", or it redirects)
std::string search_by_name(const std::string& file_name, const std::string& lang);

struct Candidate {
  int64_t file_id = 0;
  std::string language, release;
  bool hash_match = false, ai = false, machine = false, hearing = false, trusted = false;
  int64_t downloads = 0;
  double fps = 0;
  int year = 0, season = 0, episode = 0;  // the film or episode the service says it is for
  std::string title;                      // its film's title (a series' own for an episode)
};
// After a search by name: only what is for this film (its title and year) or this episode (the
// series' title, season, episode). A name search is loose ("mother mary" brings 700, "Mary Poppins" too)
void keep_matching(std::vector<Candidate>& c, const NameParts& name);
// The answer to a search (its "data" list); entries without a file are left out
std::vector<Candidate> parse_search(const std::string& json);
// (1.5, 6/12) it is a search's answer at all (an object with a "data" list, maybe empty): a page, a
// cut answer or nothing is the service breaking, not "none found"
bool search_answer_valid(const std::string& json);
// Best first: the exact version (hash) first; people's translations before machines'; plain before
// for the deaf; trusted uploaders; the most downloaded
void rank(std::vector<Candidate>& c);
// (1.5, B2: the author's "do what is best", 2/12) The sync heard the whole film and is still not
// sure of the version Cue put on by itself: the next version of the list to try, once a film, or -1.
// Never after the exact version (made for this very file: the doubt is the sync's, not the
// subtitle's), never the same file again, and never with the day's last download (remaining: as the
// service said it after the first; -1 when it did not say)
int second_choice(const std::vector<Candidate>& list, int chosen, int remaining, bool tried);

struct Download {
  std::string link;      // a temporary https address of the file
  int remaining = -1;    // downloads left today (-1: not said)
  std::string reset;     // when the count starts again, as the service says it
};
std::optional<Download> parse_download(const std::string& json);
// the download's address must be the service's own, exactly (https://www.opensubtitles.com/download/...)
bool link_allowed(const std::string& link);

// ── how a version is shown (the author's choice, 30/11: "fonte + etiqueta") ──
// What the release's name says of where the film came from and how it looks: "WEB · 1080p",
// "Blu-ray · 720p", "4K · HDR", "DVD". Empty when it says neither
std::string describe(const std::string& release);
// The release's group (its last "-word": "...x264-NTb" -> "NTb"), to tell two alike apart
std::string group_of(const std::string& release);
enum class Tag { None, YourFile, MostDownloaded, AI };
struct Shown {
  std::string label;  // "WEB · 1080p"; two alike: "WEB · 1080p · NTb"; nothing known: "versão 2" (the app's words)
  int number = 0;     // when the name says nothing: its place (1, 2...), for the app's "versão {n}"
  Tag tag = Tag::None;
  bool hearing = false;  // for the deaf: told apart by the app's word when two are alike
};
// One per candidate, in the ranked order: the exact version "your file", people's translation
// with the most downloads "most downloaded" (once, and only when it is not the exact one), a
// machine's "AI"; nothing else is said
std::vector<Shown> shown(const std::vector<Candidate>& ranked);

// ── a downloaded file ──
inline constexpr size_t kMaxBytes = 2u << 20;  // 2 MiB: a text subtitle is rarely over 200 KiB
struct Accepted {
  std::string text;  // UTF-8, without a BOM, written again by Cue (sub_clean.h)
  std::string ext;   // "srt" (srt and vtt) or "ass" (ass and ssa)
};
std::optional<Accepted> accept(const std::string& bytes);
bool valid_utf8(const std::string& s);

// The name beside the film: "<film's name>.<language>.<ext>" ("Filme.pt-BR.srt"), never the
// server's. Taken already: "<film's name>.<language>.cue.<ext>", then .cue2, .cue3...
// (exists says whether a name is taken)
std::filesystem::path name_beside(const std::filesystem::path& film, const std::string& want, const std::string& ext,
                                  const std::function<bool(const std::filesystem::path&)>& exists);

// ── (1.5, 12/12, Biel: "nunca baixa nem grava um executável ou qualquer coisa que não seja legenda")
// The last gate before a downloaded subtitle is written, apart from accept() (its content):
//  * the file's name alone is looked at (no folder in it): one of the four text formats as its only
//    real extension (srt, ass, ssa, vtt); no part of it an executable's or a shortcut's (".exe",
//    ".lnk", ".srt.exe" and the like); none of Windows' reserved names (CON, NUL, COM1...), before
//    its first dot too ("nul.pt-BR.srt"); no character Windows refuses or reads as a stream (":"),
//    no control character, no "..", no trailing dot or space; at most kMaxName characters
//  * its folder is exactly the one Cue chose (under its own "subtitles"), nothing above it
// Both are lexical: the app also refuses to write where a folder on the way is a link (a junction).
inline constexpr size_t kMaxName = 200;
bool store_name_ok(const std::filesystem::path& file);
bool store_place_ok(const std::filesystem::path& file, const std::filesystem::path& folder);
// The first bytes of a file that is not text: a program (MZ, ELF, "#!"), an archive or compressed
// data (zip, gzip, 7z, rar, xz, bzip2, zstd, cab), an Office or PDF document, a picture. accept()
// refuses these before anything else; nothing downloaded is ever unpacked
bool binary_magic(const std::string& bytes);

}  // namespace sub_fetch
