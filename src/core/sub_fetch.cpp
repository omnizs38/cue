#include "sub_fetch.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <fstream>
#include <string_view>

#include "json.h"
#include "sub_clean.h"
#include "track_lang.h"

namespace sub_fetch {

static std::string lower(std::string s) {
  for (char& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}

static Why subs_reason(const std::vector<Track>& subs, const std::string& want);
// (1.5, 9/12) the language Cue read in a track (its title, its file's name, its words), else its tag
static const std::string& seen(const Track& t) { return t.lang_seen.empty() ? t.lang : t.lang_seen; }

Why should_look(const std::vector<Track>& subs, const std::string& audio_lang, const std::string& want) {
  if (want.empty()) return Why::NoLanguage;
  const std::string heard = track_lang::base(audio_lang);
  if (heard.empty() || heard == "und" || heard == "mul" || heard == "zxx" || heard == "mis") return Why::SoundUnknown;
  // (1.5, 9/12: Portugal's Portuguese is another language to someone in Brazil, Biel's choice)
  if (track_lang::mine_rank(audio_lang, want) > 0) return Why::SoundMine;
  return subs_reason(subs, want);
}

// the subtitles alone: one in the person's language there, one beside the film naming none, or nothing
static Why subs_reason(const std::vector<Track>& subs, const std::string& want) {
  bool unnamed = false;
  for (const Track& t : subs) {
    if (t.forced) continue;  // (signs and a line in another tongue are not a subtitle to follow the film by)
    // any spelling of the language counts (a Portuguese track without its region is readable too;
    // Portugal's is not the person's in Brazil: 9/12)
    if (!seen(t).empty() && track_lang::mine_rank(seen(t), want) > 0) return Why::HasOne;
    const std::string b = track_lang::base(seen(t));
    if (t.external && (b.empty() || b == "und")) unnamed = true;
  }
  return unnamed ? Why::HasUnnamed : Why::Look;
}

bool name_says_mine(const std::string& file_name, const std::string& want) {
  const std::string mine = track_lang::base(want);
  if (mine.empty()) return false;
  std::vector<std::string> w;
  std::string cur;
  for (char c : lower(file_name)) {
    if (std::isalnum((unsigned char)c) || (unsigned char)c >= 0x80) cur += c;
    else if (!cur.empty()) { w.push_back(cur); cur.clear(); }
  }
  if (!cur.empty()) w.push_back(cur);
  // the release words that say the sound is the person's (a dub, a local film, two sounds with theirs)
  static const struct { const char* lang; const char* words[8]; } said[] = {
    {"pt", {"dublado", "dublada", "dublados", "nacional", "dual", "ptbr", "portugues", "português"}},
    {"es", {"latino", "castellano", "espanol", "español", "dual", "spanish", nullptr, nullptr}},
    {"fr", {"vf", "vff", "vfq", "truefrench", "french", "multi", nullptr, nullptr}},
    {"de", {"german", "deutsch", "dl", nullptr, nullptr, nullptr, nullptr, nullptr}},
    {"it", {"ita", "italian", "italiano", nullptr, nullptr, nullptr, nullptr, nullptr}},
    {"ru", {"rus", "russian", "dub", nullptr, nullptr, nullptr, nullptr, nullptr}},
    {"ja", {"jpn", "japanese", nullptr, nullptr, nullptr, nullptr, nullptr, nullptr}},
    {"zh", {"chs", "cht", "chinese", "mandarin", "cantonese", nullptr, nullptr, nullptr}},
  };
  for (const auto& s : said)
    if (mine == s.lang)
      for (const char* x : s.words)
        if (x) for (const auto& t : w) if (t == x) return true;
  // "pt-br", "pt_br" (never a lone "pt": "Pt.1" is a part)
  static const char* tags[] = {"pt-br", "pt-pt", "es-la", "es-es", "es-mx", "fr-fr", "fr-ca", "de-de", "it-it",
                               "ja-jp", "zh-cn", "zh-tw", "ru-ru", "en-us", "en-gb"};
  for (size_t i = 0; i + 1 < w.size(); ++i)
    if (w[i] == mine)
      for (const char* t : tags) if (w[i] + "-" + w[i + 1] == t) return true;
  return false;
}

Why should_look_auto(const std::vector<Track>& subs, const std::vector<Track>& audios, const std::string& audio_lang,
                     const std::string& want, const std::string& file_name, double duration_s) {
  if (!(duration_s >= kMinMinutes * 60)) return Why::TooShort;  // (NaN, unknown, a clip)
  const Why w = should_look(subs, audio_lang, want);
  if (w != Why::SoundUnknown) return w;
  // the sound names no language (most files): taken as another one, unless something says it is the
  // person's (another sound marked in their language, or the file's name: "Dublado", "Nacional", "DUAL")
  for (const Track& t : audios)
    if (!t.commentary && track_lang::mine_rank(seen(t), want) > 0) return Why::SoundMine;
  if (name_says_mine(file_name, want)) return Why::SoundMine;
  return subs_reason(subs, want);
}

std::string api_language(const std::string& want) {
  const std::string low = lower(want);
  const std::string b = track_lang::base(want);
  if (b.empty()) return {};
  if (b == "pt") return low == "pt-pt" ? "pt-pt" : "pt-br";  // (Cue's Portuguese is Brazil's)
  if (b == "zh") return (low == "zh-hant" || low == "zh-tw" || low == "zh-hk" || low == "cht") ? "zh-tw" : "zh-cn";
  std::string out;
  for (char c : b) if (std::isalpha((unsigned char)c)) out += c;
  return out.size() >= 2 && out.size() <= 3 ? out : std::string();
}

bool movie_hash(const std::filesystem::path& file, uint64_t& hash, uint64_t& size) {
  constexpr uint64_t kChunk = 64 * 1024;
  std::error_code ec;
  size = std::filesystem::file_size(file, ec);
  if (ec || size < kChunk) return false;
  std::ifstream f(file, std::ios::binary);
  if (!f) return false;
  hash = size;
  unsigned char buf[kChunk];
  for (int part = 0; part < 2; ++part) {
    f.seekg(part ? (std::streamoff)(size - kChunk) : 0);
    if (!f.read(reinterpret_cast<char*>(buf), kChunk)) return false;
    for (size_t i = 0; i < kChunk; i += 8) {
      uint64_t w = 0;
      for (int b = 7; b >= 0; --b) w = (w << 8) | buf[i + b];
      hash += w;  // (mod 2^64)
    }
  }
  return true;
}

std::string hex16(uint64_t v) {
  char b[17];
  std::snprintf(b, sizeof b, "%016llx", (unsigned long long)v);
  return b;
}

static std::string url_encode(const std::string& s) {
  std::string out;
  for (unsigned char c : s) {
    if (std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~') out += (char)c;
    else { char b[4]; std::snprintf(b, sizeof b, "%%%02X", c); out += b; }
  }
  return out;
}

static std::string query_value(const std::string& s) {
  std::string out;
  for (unsigned char c : s) {
    if (c == ' ') out += '+';
    else if (std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~') out += (char)c;
    else { char b[4]; std::snprintf(b, sizeof b, "%%%02X", c); out += b; }
  }
  return out;
}

std::string search_by_hash(uint64_t hash, const std::string& lang) {
  return "/api/v1/subtitles?languages=" + url_encode(lower(lang)) + "&moviehash=" + hex16(hash);
}

NameParts parse_name(const std::string& file_name) {
  NameParts out;
  std::string n = std::filesystem::path(file_name).stem().string();
  for (char& c : n) if (c == '.' || c == '_' || c == '[' || c == ']' || c == '(' || c == ')') c = ' ';
  std::vector<std::string> words;
  for (size_t i = 0; i < n.size();) {
    while (i < n.size() && n[i] == ' ') ++i;
    size_t e = n.find(' ', i);
    if (e == std::string::npos) e = n.size();
    if (e > i) words.push_back(lower(n.substr(i, e - i)));
    i = e;
  }
  // the title stops where the release's labels, the year or the episode begin
  static const char* kLabels[] = {"2160p", "1080p", "1080i", "720p", "480p", "4k", "uhd", "hdr", "hdr10", "dv", "bluray",
                                  "blu-ray", "bdrip", "brrip", "webrip", "web-dl", "webdl", "web", "hdtv", "dvdrip", "x264",
                                  "x265", "h264", "h265", "hevc", "avc", "aac", "ac3", "dts", "remux", "proper", "repack",
                                  "dublado", "dual", "legendado", "nf", "amzn", "dsnp", "hmax", "atvp"};
  std::vector<std::string> title;
  for (size_t k = 0; k < words.size(); ++k) {
    const std::string& w = words[k];
    bool label = false;
    for (const char* l : kLabels) label = label || w == l;
    if (label) break;
    // S01E05, s1e5 (and 1x05)
    int s = 0, e = 0;
    if ((std::sscanf(w.c_str(), "s%de%d", &s, &e) == 2 || std::sscanf(w.c_str(), "%dx%d", &s, &e) == 2) && s > 0 && e > 0 && s < 100 &&
        w.find_first_not_of("se0123456789x") == std::string::npos) {
      out.season = s; out.episode = e;
      break;
    }
    // a year after the title begins ("1917" alone is a title)
    const bool year = w.size() == 4 && std::all_of(w.begin(), w.end(), ::isdigit) && (w[0] == '1' || w[0] == '2') && !title.empty();
    if (year) { out.year = std::atoi(w.c_str()); break; }
    if (w == "-") continue;
    title.push_back(w);
  }
  while (!title.empty() && title.back() == "-") title.pop_back();
  for (const auto& w : title) out.title += (out.title.empty() ? "" : " ") + w;
  return out;
}

std::string query_from_name(const std::string& file_name) { return parse_name(file_name).title; }

std::string search_by_name(const std::string& file_name, const std::string& lang) {
  const NameParts p = parse_name(file_name);
  if (p.title.empty()) return {};
  // (in alphabetical order, as the service wants)
  std::string q = "/api/v1/subtitles?";
  if (p.episode > 0) q += "episode_number=" + std::to_string(p.episode) + "&";
  q += "languages=" + query_value(lower(lang)) + "&query=" + query_value(p.title);
  if (p.season > 0) q += "&season_number=" + std::to_string(p.season);
  if (p.year > 0 && p.season == 0) q += "&year=" + std::to_string(p.year);
  return q;
}

// a title as words to compare: lowercase letters and digits, "the" and "a" dropped at its start
static std::string title_key(const std::string& t) {
  std::string out, word;
  std::vector<std::string> w;
  for (char c : t) {
    if (std::isalnum((unsigned char)c) || (unsigned char)c >= 0x80) word += (char)std::tolower((unsigned char)c);
    else if (c == '\'') continue;  // ("rupaul's" and "rupauls" are one)
    else if (!word.empty()) { w.push_back(word); word.clear(); }
  }
  if (!word.empty()) w.push_back(word);
  if (!w.empty() && (w[0] == "the" || w[0] == "a")) w.erase(w.begin());
  for (const auto& x : w) out += (out.empty() ? "" : " ") + x;
  return out;
}

void keep_matching(std::vector<Candidate>& c, const NameParts& name) {
  const std::string want = title_key(name.title);
  c.erase(std::remove_if(c.begin(), c.end(), [&](const Candidate& x) {
            if (!want.empty() && !x.title.empty() && title_key(x.title) != want) return true;
            if (name.season > 0 && (x.season != name.season || x.episode != name.episode)) return true;
            if (name.year > 0 && name.season == 0 && x.year > 0 && x.year != name.year) return true;
            return false;
          }), c.end());
}

bool search_answer_valid(const std::string& json) {
  JVal root;
  return json_parse(json, root) && root.t == JVal::Obj && root["data"].t == JVal::Arr;
}

std::vector<Candidate> parse_search(const std::string& json) {
  std::vector<Candidate> out;
  JVal root;
  if (!json_parse(json, root) || root.t != JVal::Obj) return out;
  const JVal& data = root["data"];
  if (data.t != JVal::Arr) return out;
  for (const JVal& item : data.a) {
    const JVal& a = item["attributes"];
    if (a.t != JVal::Obj) continue;
    const JVal& files = a["files"];
    if (files.t != JVal::Arr || files.a.size() != 1) continue;  // (none, or a film in parts: one file only)
    Candidate c;
    c.file_id = files.a[0]["file_id"].integer<int64_t>(0);
    if (c.file_id <= 0) continue;
    c.language = a["language"].str();
    c.release = a["release"].str();
    c.hash_match = a["moviehash_match"].boolean(false) || a["movie_hash_match"].boolean(false);
    c.ai = a["ai_translated"].boolean(false);
    c.machine = a["machine_translated"].boolean(false);
    c.hearing = a["hearing_impaired"].boolean(false);
    c.trusted = a["from_trusted"].boolean(false);
    c.downloads = std::max<int64_t>(0, a["download_count"].integer<int64_t>(0));
    c.fps = a["fps"].num(0);
    const JVal& f = a["feature_details"];
    c.year = f["year"].integer(0);
    c.season = f["season_number"].integer(0);
    c.episode = f["episode_number"].integer(0);
    c.title = f["parent_title"].str(f["title"].str());
    if (c.title.size() > 200) c.title.resize(200);
    out.push_back(std::move(c));
  }
  return out;
}

int second_choice(const std::vector<Candidate>& list, int chosen, int remaining, bool tried) {
  if (tried || chosen < 0 || chosen >= (int)list.size() || list[chosen].hash_match) return -1;
  if (remaining == 0 || remaining == 1) return -1;  // (-1: not said; 2 or more: one for this, one left)
  for (int i = chosen + 1; i < (int)list.size(); ++i)
    if (list[i].file_id != list[chosen].file_id && list[i].file_id > 0) return i;
  return -1;
}

void rank(std::vector<Candidate>& c) {
  std::stable_sort(c.begin(), c.end(), [](const Candidate& a, const Candidate& b) {
    if (a.hash_match != b.hash_match) return a.hash_match;
    const bool am = a.ai || a.machine, bm = b.ai || b.machine;
    if (am != bm) return !am;
    if (a.hearing != b.hearing) return !a.hearing;
    if (a.trusted != b.trusted) return a.trusted;
    if (a.downloads != b.downloads) return a.downloads > b.downloads;
    return a.file_id < b.file_id;
  });
}

static std::vector<std::string> release_words(const std::string& release) {
  std::vector<std::string> w;
  std::string cur;
  for (char c : release) {
    if (std::isalnum((unsigned char)c) || c == '+') cur += (char)std::tolower((unsigned char)c);
    else if (!cur.empty()) { w.push_back(cur); cur.clear(); }
  }
  if (!cur.empty()) w.push_back(cur);
  return w;
}

std::string describe(const std::string& release) {
  const auto w = release_words(release);
  auto has = [&](std::initializer_list<const char*> any) {
    for (const auto& x : w) for (const char* a : any) if (x == a) return true;
    return false;
  };
  // (two words written apart: "WEB DL", "Blu Ray")
  auto pair = [&](const char* a, const char* b) {
    for (size_t i = 0; i + 1 < w.size(); ++i) if (w[i] == a && w[i + 1] == b) return true;
    return false;
  };
  std::string source;
  if (has({"bluray", "bdrip", "brrip", "bdremux", "bd", "bdmv", "remux"}) || pair("blu", "ray")) source = "Blu-ray";
  else if (has({"webdl", "webrip", "web", "amzn", "nf", "dsnp", "hmax", "atvp", "itunes"})) source = "WEB";
  else if (has({"dvdrip", "dvd", "dvdscr", "dvd5", "dvd9"})) source = "DVD";
  else if (has({"hdtv", "pdtv", "tvrip", "sdtv"})) source = "TV";
  std::string res;
  if (has({"2160p", "4k", "uhd"})) res = "4K";
  else if (has({"1080p", "1080i"})) res = "1080p";
  else if (has({"720p"})) res = "720p";
  else if (has({"576p", "480p"})) res = "SD";
  const bool hdr = has({"hdr", "hdr10", "hdr10+", "dv", "dovi"}) || pair("dolby", "vision");
  std::vector<std::string> parts;
  if (res == "4K") {
    parts = {"4K"};
    if (hdr) parts.push_back("HDR");
    else if (!source.empty()) parts.push_back(source);
  } else {
    if (!source.empty()) parts.push_back(source);
    if (!res.empty()) parts.push_back(res);
  }
  std::string out;
  for (const auto& p : parts) out += (out.empty() ? "" : " \xc2\xb7 ") + p;
  return out;
}

std::string group_of(const std::string& release) {
  std::string r = release;
  for (const char* ext : {".srt", ".ass", ".ssa", ".vtt", ".sub", ".mkv", ".mp4", ".avi"})
    if (lower(r).ends_with(ext)) { r.resize(r.size() - std::strlen(ext)); break; }
  const size_t dash = r.find_last_of('-');
  if (dash == std::string::npos || dash + 1 >= r.size()) return {};
  std::string g = r.substr(dash + 1);
  if (g.size() > 16 || g.find_first_of(" .[]()") != std::string::npos) return {};
  for (char c : g) if (!std::isalnum((unsigned char)c)) return {};
  const std::string low = lower(g);
  // (a label is not a group: "WEB-DL", "Blu-ray", "x264-1080p"...)
  for (const char* label : {"dl", "ray", "rip", "1080p", "720p", "2160p", "hdr", "sdh"}) if (low == label) return {};
  return g;
}

std::vector<Shown> shown(const std::vector<Candidate>& ranked) {
  std::vector<Shown> out(ranked.size());
  int most = -1;
  for (size_t i = 0; i < ranked.size(); ++i) {
    const Candidate& c = ranked[i];
    out[i].label = describe(c.release);
    out[i].hearing = c.hearing;
    if (c.hash_match && !(c.ai || c.machine)) out[i].tag = Tag::YourFile;
    else if (c.ai || c.machine) out[i].tag = Tag::AI;
    else if (most < 0 || c.downloads > ranked[most].downloads) most = (int)i;
  }
  // "most downloaded" only when it says something: more than one of people's own, and not the first
  int people = 0;
  for (const auto& s : out) people += s.tag == Tag::None;
  if (most > 0 && people > 1 && ranked[most].downloads > 0) out[most].tag = Tag::MostDownloaded;
  // two alike: the first keeps its name, the later ones say their group (the app may add its word
  // for the deaf where that still leaves two alike)
  std::vector<std::string> base(out.size());
  for (size_t i = 0; i < out.size(); ++i) base[i] = out[i].label;
  for (size_t i = 0; i < out.size(); ++i) {
    if (base[i].empty()) continue;
    bool twin = false;
    for (size_t j = 0; j < i; ++j) twin = twin || base[j] == base[i];
    if (!twin) continue;
    const std::string g = group_of(ranked[i].release);
    if (!g.empty()) out[i].label += " \xc2\xb7 " + g;
  }
  for (size_t i = 0; i < out.size(); ++i) if (out[i].label.empty()) out[i].number = (int)i + 1;
  return out;
}

std::optional<Download> parse_download(const std::string& json) {
  JVal root;
  if (!json_parse(json, root) || root.t != JVal::Obj) return std::nullopt;
  Download d;
  d.link = root["link"].str();
  if (!link_allowed(d.link)) return std::nullopt;
  d.remaining = root["remaining"].t == JVal::Num ? root["remaining"].integer(-1) : -1;
  d.reset = root["reset_time_utc"].str(root["reset_time"].str());
  if (d.reset.size() > 64) d.reset.resize(64);
  return d;
}

bool link_allowed(const std::string& link) {
  if (link.size() > 2048 || link.rfind("https://", 0) != 0) return false;
  const size_t start = 8;
  size_t end = link.find_first_of("/?#", start);
  if (end == std::string::npos) end = link.size();
  const std::string host = lower(link.substr(start, end - start));
  if (host.empty() || host.find_first_of("@:\\% ") != std::string::npos) return false;  // (no user, no port, nothing odd)
  for (char c : link) if ((unsigned char)c <= 0x20 || (unsigned char)c >= 0x7f) return false;
  // (1.5, Biel 30/11: "endereços exatos") the one address the service gives its files from, as it
  // answered on 30/11, and only its download path; anything else, even another of its own hosts, is not
  // taken (a change on their side stops the downloads, never sends one elsewhere)
  if (host != "www.opensubtitles.com") return false;
  const std::string path = link.substr(end);
  return path.rfind("/download/", 0) == 0 && path.find("..") == std::string::npos && path.find('\\') == std::string::npos;
}

bool valid_utf8(const std::string& s) {
  size_t i = 0;
  while (i < s.size()) {
    const unsigned char c = (unsigned char)s[i];
    if (c < 0x80) { ++i; continue; }
    const int n = (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
    if (n < 0 || i + (size_t)n >= s.size()) return false;  // (its n bytes after it must be there)
    uint32_t cp = n == 1 ? (c & 0x1F) : n == 2 ? (c & 0x0F) : (c & 0x07);
    for (int k = 1; k <= n; ++k) {
      const unsigned char d = (unsigned char)s[i + k];
      if ((d >> 6) != 2) return false;
      cp = (cp << 6) | (d & 0x3F);
    }
    // no overlong forms, no surrogates, nothing past U+10FFFF
    if ((n == 1 && cp < 0x80) || (n == 2 && cp < 0x800) || (n == 3 && cp < 0x10000) || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
      return false;
    i += n + 1;
  }
  return true;
}

static void put_utf8(std::string& out, uint32_t cp) {
  if (cp < 0x80) out += (char)cp;
  else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
  else if (cp < 0x10000) { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
  else { out += (char)(0xF0 | (cp >> 18)); out += (char)(0x80 | ((cp >> 12) & 0x3F)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
}

// Windows-1252 (what an older subtitle in a Latin language usually is) to UTF-8
static std::string from_1252(const std::string& s) {
  static const uint16_t k80[32] = {0x20AC, 0xFFFD, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
                                   0x2039, 0x0152, 0xFFFD, 0x017D, 0xFFFD, 0xFFFD, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
                                   0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0xFFFD, 0x017E, 0x0178};
  std::string out;
  out.reserve(s.size() + s.size() / 8);
  for (unsigned char c : s) put_utf8(out, c >= 0x80 && c < 0xA0 ? k80[c - 0x80] : c);
  return out;
}

static std::optional<std::string> from_utf16(const std::string& s, bool big) {
  if (s.size() % 2) return std::nullopt;
  std::string out;
  for (size_t i = 0; i + 1 < s.size(); i += 2) {
    uint32_t u = big ? ((unsigned char)s[i] << 8 | (unsigned char)s[i + 1]) : ((unsigned char)s[i + 1] << 8 | (unsigned char)s[i]);
    if (u >= 0xD800 && u <= 0xDBFF) {
      if (i + 3 >= s.size()) return std::nullopt;
      i += 2;
      uint32_t lo = big ? ((unsigned char)s[i] << 8 | (unsigned char)s[i + 1]) : ((unsigned char)s[i + 1] << 8 | (unsigned char)s[i]);
      if (lo < 0xDC00 || lo > 0xDFFF) return std::nullopt;
      u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
    } else if (u >= 0xDC00 && u <= 0xDFFF) {
      return std::nullopt;
    }
    if (u == 0) return std::nullopt;
    put_utf8(out, u);
  }
  return out;
}

// "00:01:02,345 --> 00:01:04,000" (srt, with a comma) or with a dot (vtt; its hours optional)
static bool timing_line(const std::string& line, bool vtt) {
  size_t arrow = line.find("-->");
  if (arrow == std::string::npos || arrow == 0) return false;
  auto stamp = [&](size_t from, size_t to) {
    std::string t;
    for (size_t i = from; i < to; ++i) if (line[i] != ' ' && line[i] != '\t') t += line[i];
    // h:mm:ss,mmm (srt) or [h:]mm:ss.mmm (vtt)
    size_t sep = t.find_last_of(vtt ? "." : ",.");
    if (sep == std::string::npos || sep + 4 != t.size()) return false;
    for (size_t i = sep + 1; i < t.size(); ++i) if (!std::isdigit((unsigned char)t[i])) return false;
    int colons = 0;
    for (size_t i = 0; i < sep; ++i) {
      if (t[i] == ':') ++colons;
      else if (!std::isdigit((unsigned char)t[i])) return false;
    }
    return colons == 2 || (vtt && colons == 1);
  };
  size_t end = line.find_first_of(" \t", arrow + 4);
  // (vtt: settings after the second time, "align:start" and such)
  return stamp(0, arrow) && stamp(arrow + 3, vtt && end != std::string::npos ? end : line.size());
}

bool binary_magic(const std::string& b) {
  auto starts = [&](const char* m, size_t n) { return b.size() >= n && std::memcmp(b.data(), m, n) == 0; };
  return starts("MZ", 2) || starts("\x7f" "ELF", 4) || starts("#!", 2) ||                    // programs, scripts
         starts("PK\x03\x04", 4) || starts("PK\x05\x06", 4) || starts("PK\x07\x08", 4) ||  // zip (empty, spanned)
         starts("\x1f\x8b", 2) || starts("7z\xbc\xaf\x27\x1c", 6) || starts("Rar!", 4) ||
         starts("\xfd" "7zXZ", 5) || starts("BZh", 3) || starts("\x28\xb5\x2f\xfd", 4) || starts("MSCF", 4) ||
         starts("\xd0\xcf\x11\xe0", 4) || starts("%PDF", 4) || starts("{\\rtf", 5) ||  // Office, PDF, RTF
         starts("\x89PNG", 4) || starts("\xff\xd8\xff", 3) || starts("GIF8", 4);
}

std::optional<Accepted> accept(const std::string& raw) {
  if (raw.empty() || raw.size() > kMaxBytes) return std::nullopt;
  if (binary_magic(raw)) return std::nullopt;  // (1.5, 12/12: a program or an archive, whatever its name says)
  std::string s;
  if (raw.size() >= 2 && (unsigned char)raw[0] == 0xFF && (unsigned char)raw[1] == 0xFE) {
    auto u = from_utf16(raw.substr(2), false);
    if (!u) return std::nullopt;
    s = std::move(*u);
  } else if (raw.size() >= 2 && (unsigned char)raw[0] == 0xFE && (unsigned char)raw[1] == 0xFF) {
    auto u = from_utf16(raw.substr(2), true);
    if (!u) return std::nullopt;
    s = std::move(*u);
  } else {
    s = raw.size() >= 3 && raw.compare(0, 3, "\xEF\xBB\xBF") == 0 ? raw.substr(3) : raw;
    if (s.find('\0') != std::string::npos) return std::nullopt;  // (a binary file)
    if (!valid_utf8(s)) s = from_1252(s);
  }
  if (s.size() > kMaxBytes * 2) return std::nullopt;
  // a page or an archive where a subtitle should be: never
  const std::string head = lower(s.substr(0, 4096));
  for (const char* bad : {"<html", "<!doctype", "<?xml", "<script", "<body"})
    if (head.find(bad) != std::string::npos) return std::nullopt;
  if (head.rfind("pk\x03\x04", 0) == 0 || head.rfind("\x1f\x8b", 0) == 0 || head.rfind("rar!", 0) == 0) return std::nullopt;
  Accepted a;
  size_t lead = 0;
  while (lead < s.size() && (s[lead] == ' ' || s[lead] == '\r' || s[lead] == '\n' || s[lead] == '\t')) ++lead;
  if (s.compare(lead, 6, "WEBVTT") == 0) a.ext = "vtt";
  else if (head.find("[script info]") != std::string::npos) a.ext = head.find("v4.00+") != std::string::npos || head.find("[v4+ styles]") != std::string::npos ? "ass" : "ssa";
  else a.ext = "srt";
  if (a.ext == "srt" || a.ext == "vtt") {
    // at least one line of timing in the first lines: the file is what it says
    bool timed = false;
    size_t i = 0, lines = 0;
    while (i < s.size() && lines < 400 && !timed) {
      size_t e = s.find('\n', i);
      if (e == std::string::npos) e = s.size();
      std::string line = s.substr(i, e - i);
      if (!line.empty() && line.back() == '\r') line.pop_back();
      timed = timing_line(line, a.ext == "vtt");
      i = e + 1;
      ++lines;
    }
    if (!timed) return std::nullopt;
  } else if (head.find("[events]") == std::string::npos && s.find("[Events]") == std::string::npos) {
    return std::nullopt;  // (ass/ssa: its lines live under [Events])
  }
  // (1.5) never the file as it came: Cue writes it again with only what a subtitle needs (sub_clean.h)
  auto clean = sub_clean::rebuild(s, a.ext);
  if (!clean) return std::nullopt;
  a.text = std::move(clean->text);
  a.ext = std::move(clean->ext);
  return a;
}

std::filesystem::path name_beside(const std::filesystem::path& film, const std::string& want, const std::string& ext,
                                  const std::function<bool(const std::filesystem::path&)>& exists) {
  std::string tag;
  for (char c : want) if (std::isalnum((unsigned char)c) || c == '-') tag += c;
  if (tag.empty() || tag.size() > 12) tag = "sub";
  std::string e;
  for (char c : ext) if (std::isalnum((unsigned char)c)) e += (char)std::tolower((unsigned char)c);
  if (e != "srt" && e != "ass" && e != "ssa" && e != "vtt") e = "srt";
  const std::filesystem::path dir = film.parent_path();
  const auto stem = film.stem().native();
  using S = std::filesystem::path::string_type;
  auto make = [&](const std::string& extra) {
    S name = stem;
    for (const std::string& part : {std::string("."), tag, extra.empty() ? std::string() : "." + extra, "." + e})
      name += S(part.begin(), part.end());
    return dir / name;
  };
  std::filesystem::path p = make("");
  if (!exists(p)) return p;
  for (int k = 1; k < 100; ++k) {
    p = make(k == 1 ? "cue" : "cue" + std::to_string(k));
    if (!exists(p)) return p;
  }
  return {};
}

bool store_name_ok(const std::filesystem::path& file) {
  if (file.has_root_name() && !file.has_root_directory()) return false;  // drive-relative on Windows ("a:stream.srt")
  for (const auto& part : file) if (part == L".." || part == L".") return false;
  const std::wstring w = file.filename().wstring();
  if (w.empty() || w.size() > kMaxName || file.filename() != file.lexically_normal().filename()) return false;
  for (wchar_t c : w)
    if (c < 0x20 || c == 0x7f || std::wstring_view(L"<>:\"/\\|?*").find(c) != std::wstring_view::npos) return false;
  if (w == L"." || w == L".." || w.find(L"..") != std::wstring::npos || w.back() == L'.' || w.back() == L' ' || w.front() == L' ')
    return false;
  // its parts between dots, lowercased (ASCII is all that matters here)
  std::vector<std::string> parts(1);
  for (wchar_t c : w) {
    if (c == L'.') parts.emplace_back();
    else parts.back() += c < 0x80 ? (char)std::tolower((int)c) : '_';
  }
  if (parts.size() < 2) return false;
  const std::string& ext = parts.back();
  if (ext != "srt" && ext != "ass" && ext != "ssa" && ext != "vtt") return false;
  // Windows' devices: the name before its first dot (trailing spaces aside), "COM\u00b9" included
  std::string base = parts.front();
  while (!base.empty() && base.back() == ' ') base.pop_back();
  for (const char* dev : {"con", "prn", "aux", "nul", "conin$", "conout$", "clock$"})
    if (base == dev) return false;
  if (base.size() == 4 && (base.rfind("com", 0) == 0 || base.rfind("lpt", 0) == 0) && std::isdigit((unsigned char)base[3])) return false;
  {  // (COM¹, LPT² and so on: Windows reads the superscript digits as devices too)
    const size_t dot = w.find(L'.');
    std::wstring b = w.substr(0, dot);
    for (auto& c : b) c = c < 0x80 ? (wchar_t)std::towlower(c) : c;
    if (b.size() == 4 && (b.rfind(L"com", 0) == 0 || b.rfind(L"lpt", 0) == 0) && (b[3] == 0xb9 || b[3] == 0xb2 || b[3] == 0xb3)) return false;
  }
  // no part a program's, a script's or a shortcut's ("Film.exe.pt-BR.srt", "x.srt.exe" never gets here)
  for (size_t i = 1; i + 1 < parts.size(); ++i)
    for (const char* bad : {"exe", "com", "bat", "cmd", "scr", "pif", "lnk", "url", "msi", "msp", "ps1", "psm1", "vbs", "vbe",
                            "js", "jse", "wsf", "wsh", "hta", "dll", "cpl", "reg", "jar", "appx", "msix", "application"})
      if (parts[i] == bad) return false;
  return true;
}

bool store_place_ok(const std::filesystem::path& file, const std::filesystem::path& folder) {
  if (folder.empty() || !folder.is_absolute() || !file.is_absolute()) return false;
  const auto f = file.lexically_normal(), d = folder.lexically_normal();
  for (const auto& part : file) if (part == "..") return false;
  auto same = [](std::filesystem::path a, std::filesystem::path b) {
    std::wstring x = a.wstring(), y = b.wstring();
    while (!x.empty() && (x.back() == L'/' || x.back() == L'\\')) x.pop_back();
    while (!y.empty() && (y.back() == L'/' || y.back() == L'\\')) y.pop_back();
    for (auto& c : x) c = c < 0x80 ? (wchar_t)std::towlower(c) : c;
    for (auto& c : y) c = c < 0x80 ? (wchar_t)std::towlower(c) : c;
    return x == y;
  };
  return same(f.parent_path(), d) && store_name_ok(f);
}

}  // namespace sub_fetch
