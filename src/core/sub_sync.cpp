#include "sub_sync.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>

#include "sub_fft.h"
extern "C" {
#include "../../third_party/libfvad/include/fvad.h"
}

namespace subsync {

// ── parsing ──────────────────────────────────────────────────────────
namespace {

std::vector<std::string> split_lines(const std::string& s) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at <= s.size()) {
    size_t e = s.find('\n', at);
    if (e == std::string::npos) e = s.size();
    std::string line = s.substr(at, e - at);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    out.push_back(line);
    if (e == s.size()) break;
    at = e + 1;
  }
  return out;
}

std::string trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && (unsigned char)s[a] <= ' ') ++a;
  while (b > a && (unsigned char)s[b - 1] <= ' ') --b;
  return s.substr(a, b - a);
}

// "01:02:03,456", "01:02:03.456", "02:03.456" (WebVTT), "1:02:03.45" (ASS). -1: not a time.
double parse_time(const std::string& s) {
  int parts[3] = {0, 0, 0}, n = 0;
  size_t i = 0;
  while (i < s.size() && n < 3) {
    if (!std::isdigit((unsigned char)s[i])) return -1;
    long v = 0;
    int digits = 0;
    while (i < s.size() && std::isdigit((unsigned char)s[i]) && digits < 6) v = v * 10 + (s[i++] - '0'), ++digits;
    parts[n++] = (int)v;
    if (i < s.size() && s[i] == ':') { ++i; continue; }
    break;
  }
  if (n < 2) return -1;
  double frac = 0;
  if (i < s.size() && (s[i] == ',' || s[i] == '.')) {
    ++i;
    double scale = 0.1;
    while (i < s.size() && std::isdigit((unsigned char)s[i])) frac += (s[i++] - '0') * scale, scale /= 10;
  }
  const double secs = n == 3 ? parts[0] * 3600.0 + parts[1] * 60.0 + parts[2] : parts[0] * 60.0 + parts[1];
  return secs + frac;
}

// "a --> b" (or "a -> b", which some files use): false when the line is not a timing line
bool parse_timing(const std::string& line, double& a, double& b) {
  size_t arrow = line.find("-->");
  size_t alen = 3;
  if (arrow == std::string::npos) { arrow = line.find("->"); alen = 2; }
  if (arrow == std::string::npos) return false;
  const std::string left = trim(line.substr(0, arrow));
  std::string right = trim(line.substr(arrow + alen));
  const size_t sp = right.find_first_of(" \t");  // WebVTT settings after the end time
  if (sp != std::string::npos) right = right.substr(0, sp);
  a = parse_time(left);
  b = parse_time(right);
  return a >= 0 && b >= 0;
}

bool parse_srt_vtt(const std::string& text, Subtitle& out) {
  const auto lines = split_lines(text);
  for (size_t i = 0; i < lines.size(); ++i) {
    double a, b;
    if (!parse_timing(lines[i], a, b)) continue;
    Cue c;
    c.start = a;
    c.end = b;
    c.raw_index = out.cues.size();
    size_t j = i + 1;
    while (j < lines.size() && !trim(lines[j]).empty()) {
      double x, y;
      if (parse_timing(lines[j], x, y)) break;  // (a missing blank line)
      if (!c.text.empty()) c.text += "\n";
      c.text += lines[j];
      ++j;
    }
    // (a lone number before the next timing line is the next cue's index, not text)
    if (j < lines.size() && !c.text.empty()) {
      const size_t nl = c.text.rfind('\n');
      const std::string last = nl == std::string::npos ? c.text : c.text.substr(nl + 1);
      double x, y;
      if (j < lines.size() && parse_timing(lines[j], x, y) && !last.empty() &&
          std::all_of(last.begin(), last.end(), [](char ch) { return std::isdigit((unsigned char)ch); }))
        c.text = nl == std::string::npos ? std::string() : c.text.substr(0, nl);
    }
    if (b > a) out.cues.push_back(c);
    i = j - 1;
  }
  return !out.cues.empty();
}

std::vector<std::string> split_fields(const std::string& s, size_t count) {
  std::vector<std::string> f;
  size_t at = 0;
  while (f.size() + 1 < count) {
    const size_t c = s.find(',', at);
    if (c == std::string::npos) break;
    f.push_back(s.substr(at, c - at));
    at = c + 1;
  }
  f.push_back(s.substr(at));
  return f;
}

struct AssLayout { size_t count = 10, start = 1, end = 2, style = 3, text = 9; };

AssLayout ass_layout(const std::vector<std::string>& lines) {
  AssLayout l;
  bool events = false;
  for (auto& raw : lines) {
    const std::string line = trim(raw);
    if (line.size() > 2 && line[0] == '[') events = line == "[Events]";
    if (!events || line.rfind("Format:", 0) != 0) continue;
    auto names = split_fields(line.substr(7), 64);
    // (1.5) a Format line names its own fields: one it leaves out is not there (a file with
    // "Format: Start, End, Text" read the 4th field of a 3-field line)
    l = AssLayout{};
    l.count = names.size();
    l.start = l.end = l.style = l.text = std::string::npos;
    for (size_t i = 0; i < names.size(); ++i) {
      const std::string n = trim(names[i]);
      if (n == "Start") l.start = i;
      else if (n == "End") l.end = i;
      else if (n == "Style") l.style = i;
      else if (n == "Text") l.text = i;
    }
  }
  return l;
}

bool parse_ass(const std::string& text, Subtitle& out) {
  const auto lines = split_lines(text);
  const AssLayout l = ass_layout(lines);
  for (size_t i = 0; i < lines.size(); ++i) {
    if (lines[i].rfind("Dialogue:", 0) != 0) continue;
    auto f = split_fields(lines[i].substr(9), l.count);
    if (f.size() < l.count || l.start >= f.size() || l.end >= f.size() || l.text >= f.size()) continue;
    Cue c;
    c.start = parse_time(trim(f[l.start]));
    c.end = parse_time(trim(f[l.end]));
    c.text = f[l.text];
    if (l.style < f.size()) c.style = trim(f[l.style]);
    c.raw_index = i;
    if (c.start >= 0 && c.end > c.start) out.cues.push_back(c);
  }
  return !out.cues.empty();
}

std::string lower_ascii(std::string s) {
  for (auto& ch : s) ch = (char)std::tolower((unsigned char)ch);
  return s;
}

// The words a viewer would hear: ASS {tags}, <tags>, \N line breaks out.
std::string plain_text(const std::string& s) {
  std::string out;
  int brace = 0, angle = 0;
  for (size_t i = 0; i < s.size(); ++i) {
    const char ch = s[i];
    if (ch == '{') { ++brace; continue; }
    if (ch == '}' && brace) { --brace; continue; }
    if (ch == '<') { ++angle; continue; }
    if (ch == '>' && angle) { --angle; continue; }
    if (brace || angle) continue;
    if (ch == '\\' && i + 1 < s.size() && (s[i + 1] == 'N' || s[i + 1] == 'n' || s[i + 1] == 'h')) { out += ' '; ++i; continue; }
    out += ch;
  }
  return out;
}

}  // namespace

bool parse_subtitle(const std::string& bytes, Subtitle& out) {
  out = Subtitle{};
  std::string text = bytes;
  if (text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF)
    text = text.substr(3);
  out.raw = text;
  bool ok;
  if (text.find("[Events]") != std::string::npos || text.find("\nDialogue:") != std::string::npos) {
    out.format = SubFormat::Ass;
    ok = parse_ass(text, out);
  } else {
    out.format = text.rfind("WEBVTT", 0) == 0 ? SubFormat::Vtt : SubFormat::Srt;
    ok = parse_srt_vtt(text, out);
  }
  std::stable_sort(out.cues.begin(), out.cues.end(), [](const Cue& a, const Cue& b) { return a.start < b.start; });
  mark_non_speech(out);
  return ok;
}

// What a viewer hears as someone talking. Not speech (and so left out of the lining up):
//  * a line only of sound descriptions: [laughs], (sighs), *whispers*, the full-width （笑） 【音楽】
//    ［拍手］ of CJK subtitles; a line that also has words ("[whispers] I know") is speech
//  * music: a note anywhere (♪ ♫ ♬ ♩) or '#', as SDH writes songs
//  * credits and notices: the subtitle's makers, sites and ads ("legendas por", "sync by", "www.",
//    "Downloaded from YTS.MX", "Advertise your product or brand here", "Translated by", "© 2019",
//    "Tradução e revisão", "字幕", "subtítulos"), any web address (yts.mx, @someone), a release's
//    name (1080p, x264, WEB-DL)
//  * ASS signs, songs and effects: a style named for them (Sign, Song, OP, ED, Karaoke, Title, Note,
//    Credit...), a line placed by hand (\pos, \move), karaoke timing (\k) or a drawing (\p): in anime
//    and fansubs they are most of the lines on screen when nobody talks
//  * too short to be heard (under 0.1 s) or too long for one breath (over 12 s: a sign, a caption)
void mark_non_speech(Subtitle& sub) {
  // (24/11, Biel: "downloaded from", the translators' thanks and the like. Whole phrases where a
  // word alone is also said in films: "legendary" has "legenda", "download" and "thanks" are talk,
  // and Tears of Steel's robot says its memory is "synced" / "sincronizada")
  static const char* credits[] = {
      // the makers
      "subtit", "legendas", "legenda por", "legenda:", "legendad", "legendag", "synced by", "synced and corrected", "synced & corrected", "sync by", "sync and", "sync &",
      "resync", "re-sync", "sincronizado por", "sincronizada por", "sincroniza\xc3\xa7\xc3\xa3o", "sincronizaci", "sincronia:", "sincron\xc3\xad" "a:", "synchro par", "synchro :", "synchro:", "synchronized by", "traduc", "tradu\xc3\xa7", "traduzido por", "tradutor:", "tradutora:",
      "translated by", "translation by", "translation:", "translator:", "transcribed by", "transcript by",
      "ripped by", "corrected by", "corrections by", "correction by", "revised by", "revis\xc3\xa3o", "revisado por",
      "fixed by", "edited by", "timing by", "timed by", "proofread", "proof-read", "encoded by", "encode by",
      "uploaded by", "brought to you by", "captioned by", "captions by", "caption by", "captioning", "closed caption",
      "subs by", "subbed by", "fansub", "subber", "special thanks", "agradecimentos especiais", "thanks for watching",
      "obrigado por assistir", "obrigada por assistir", "gracias por ver", "please rate", "rate this subtitle",
      "all rights reserved", "\xc2\xa9",
      // other languages' "subtitles", "translation", "proofreading", "timing"
      "subt\xc3\xad", "sous-titr", "untertitel", "bersetzung", "sottotitol", "ondertitel", "napisy", "tekstet av",
      "tekstning", "undertekst", "altyaz", "\xc3\xa7" "eviri:", "\xd1\x83\xd0\xb1\xd1\x82\xd0\xb8\xd1\x82\xd1\x80",  // субтитр
      "\xe5\xad\x97\xe5\xb9\x95", "\xe6\xa0\xa1\xe5\xaf\xb9", "\xe6\x97\xb6\xe9\x97\xb4\xe8\xbd\xb4",  // 字幕 校对 时间轴
      "\xe7\xbf\xbb\xe8\xaf\x91\xef\xbc\x9a", "\xec\x9e\x90\xeb\xa7\x89",  // 翻译： 자막
      "\xd8\xaa\xd8\xb1\xd8\xac\xd9\x85\xd8\xa9", "\xd7\xaa\xd7\xa8\xd7\x92\xd7\x95\xd7\x9d",  // ترجمة תרגום
      // sites, ads, the release
      "www.", "http", "downloaded from", "download from", "download at", "free download", "advertise your product",
      "become vip", "vip member", "support us and", "remove all ads", "osdb", "opensubtitles", "addic7ed", "subscene",
      "podnapisi", "subdl", "subsource", "titlovi", "legendas.tv", "legendei", "napiprojekt", "web-dl", "webrip",
      "bluray", "blu-ray", "brrip", "bdrip", "hdrip", "dvdrip", "x264", "x265", "h264", "h.264", "hevc"};
  // short names that are words of their own only ("YTS" yes, "yts" inside another word no)
  static const char* words[] = {"yts", "yify", "rarbg", "eztv", "ettv", "torrent", "torrents", "720p", "1080p", "2160p", "4k uhd"};
  // a web address: name.tld, as these notices write them (yts.mx, subdl.com, legendas.tv)
  static const char* tlds[] = {"com", "org", "net", "info", "mx", "to", "tv", "io", "me", "br", "ag", "lt", "ws",
                               "cc", "co", "uk", "ru", "pl", "nl", "de", "fr", "es", "it", "in", "xyz", "site",
                               "app", "link", "vip", "club", "online", "am", "lol", "se", "gr", "ro", "tk", "ml"};
  auto alnum = [](char ch) { return std::isalnum((unsigned char)ch) != 0; };
  auto has_word = [&](const std::string& low, const char* w) {
    const size_t n = std::strlen(w);
    for (size_t at = low.find(w); at != std::string::npos; at = low.find(w, at + 1))
      if ((at == 0 || !alnum(low[at - 1])) && (at + n >= low.size() || !alnum(low[at + n]))) return true;
    return false;
  };
  auto has_address = [&](const std::string& low, const std::string& plain) {
    for (size_t dot = low.find('.'); dot != std::string::npos; dot = low.find('.', dot + 1)) {
      // a name right before the dot, letters right after it, nothing more of a word after them
      if (dot == 0 || !alnum(low[dot - 1])) continue;
      size_t e = dot + 1;
      while (e < low.size() && std::isalpha((unsigned char)low[e])) ++e;
      if (e == dot + 1 || (e < low.size() && alnum(low[e]))) continue;
      // "okay.So", "done.It's": a sentence that lost its space (a capital after a small letter)
      if (std::isupper((unsigned char)plain[dot + 1]) && std::islower((unsigned char)plain[dot - 1])) continue;
      const std::string tld = low.substr(dot + 1, e - dot - 1);
      for (const char* t : tlds) if (tld == t) return true;
    }
    // @someone (a team's or a translator's handle): an @ that starts a name, not an e-mail's middle
    for (size_t at = low.find('@'); at != std::string::npos; at = low.find('@', at + 1))
      if ((at == 0 || !alnum(low[at - 1])) && at + 1 < low.size() && (alnum(low[at + 1]) || low[at + 1] == '_')) return true;
    return false;
  };
  static const char* sign_styles[] = {"sign", "song", "op", "ed", "karaoke", "kara", "title", "note", "credit",
                                      "insert", "lyrics", "screen", "logo", "staff", "tl note", "eyecatch"};
  // brackets that hold sounds: ASCII, full-width (U+FF08/FF09, U+FF3B/FF3D) and the lenticular ones
  // (U+3010/3011), as UTF-8
  static const struct { const char* open; const char* close; } pairs[] = {
      {"[", "]"}, {"(", ")"}, {"*", "*"}, {"\xef\xbc\x88", "\xef\xbc\x89"}, {"\xef\xbc\xbb", "\xef\xbc\xbd"},
      {"\xe3\x80\x90", "\xe3\x80\x91"}};
  for (auto& c : sub.cues) {
    const std::string plain = plain_text(c.text);
    const std::string low = lower_ascii(plain);
    // sung or played: a music note (U+266A/266B/266C/2669) or '#' anywhere
    const bool music = low.find("\xe2\x99\xaa") != std::string::npos || low.find("\xe2\x99\xab") != std::string::npos ||
                       low.find("\xe2\x99\xac") != std::string::npos || low.find("\xe2\x99\xa9") != std::string::npos ||
                       low.find('#') != std::string::npos;
    // what is left outside the brackets
    std::string left;
    {
      std::vector<const char*> open;  // the closing marks awaited
      for (size_t i = 0; i < plain.size();) {
        bool mark = false;
        if (!open.empty() && plain.compare(i, std::strlen(open.back()), open.back()) == 0) {
          i += std::strlen(open.back());
          open.pop_back();
          continue;
        }
        for (const auto& pr : pairs)
          if (plain.compare(i, std::strlen(pr.open), pr.open) == 0 && open.size() < 8) {
            open.push_back(pr.close);
            i += std::strlen(pr.open);
            mark = true;
            break;
          }
        if (mark) continue;
        if (open.empty()) left += plain[i];
        ++i;
      }
    }
    bool letters = false;
    for (unsigned char ch : left) if (std::isalpha(ch) || ch >= 0x80) { letters = true; break; }
    bool credit = false;
    for (const char* w : credits) if (low.find(w) != std::string::npos) { credit = true; break; }
    for (const char* w : words) if (!credit && has_word(low, w)) credit = true;
    if (!credit && has_address(low, plain)) credit = true;
    // ASS: a sign, a song, an effect
    bool sign = false;
    if (!c.style.empty()) {
      const std::string st = lower_ascii(c.style);
      for (const char* w : sign_styles) {
        const size_t at = st.find(w);
        if (at == std::string::npos) continue;
        // a whole word of the style's name ("OP", "Sign - top"), not inside another ("Opening" yes
        // through "op", "Deep" no: a word starts there)
        const size_t n = std::strlen(w);
        const bool starts = at == 0 || !std::isalpha((unsigned char)st[at - 1]);
        const bool ends = at + n >= st.size() || !std::isalpha((unsigned char)st[at + n]) || n >= 4;
        if (starts && ends) { sign = true; break; }
      }
    }
    if (c.text.find("\\pos(") != std::string::npos || c.text.find("\\move(") != std::string::npos ||
        c.text.find("\\p1") != std::string::npos || c.text.find("\\k") != std::string::npos ||
        c.text.find("\\K") != std::string::npos)
      sign = true;
    const double len = c.end - c.start;
    c.speech = letters && !music && !credit && !sign && len >= 0.1 && len <= 12.0;
  }
}

size_t speech_cues(const Subtitle& sub) {
  size_t n = 0;
  for (auto& c : sub.cues) n += c.speech;
  return n;
}

// ── signals ──────────────────────────────────────────────────────────
std::vector<uint8_t> detect_speech(const int16_t* pcm, size_t n, int mode) {
  std::vector<uint8_t> out(n / kFrame, 0);
  for (int m = mode < 0 ? 0 : mode; m <= (mode < 0 ? 3 : mode); ++m) {
    Fvad* v = fvad_new();
    if (!v) return out;
    fvad_set_sample_rate(v, kRate);
    fvad_set_mode(v, std::clamp(m, 0, 3));
    for (size_t i = 0; i < out.size(); ++i) out[i] += fvad_process(v, pcm + i * kFrame, kFrame) == 1;
    fvad_free(v);
  }
  return out;
}

std::vector<float> speech_evidence(const std::vector<uint8_t>& speech) {
  const size_t n = speech.size(), half = kLocalFrames / 2;
  std::vector<float> out(n);
  if (!n) return out;
  uint8_t top = 1;
  for (auto v : speech) top = std::max(top, v);
  std::vector<double> sum(n + 1, 0);
  for (size_t i = 0; i < n; ++i) sum[i + 1] = sum[i] + speech[i];
  for (size_t i = 0; i < n; ++i) {
    const size_t a = i > half ? i - half : 0, b = std::min(n, i + half + 1);
    out[i] = (float)((speech[i] - (sum[b] - sum[a]) / (double)(b - a)) / top);
  }
  return out;
}

std::vector<uint8_t> line_frames(const Subtitle& sub, double ratio, size_t frames) {
  std::vector<uint8_t> out(frames, 0);
  for (auto& c : sub.cues) {
    if (!c.speech) continue;
    const long a = std::lround(c.start * ratio * kFps), b = std::lround(c.end * ratio * kFps);
    for (long f = std::max(0L, a); f < b && f < (long)frames; ++f) out[(size_t)f] = 1;
  }
  return out;
}

void shuffle_rhythm(Subtitle& sub, int seed) {
  if (seed <= 0 || sub.cues.size() < 2) return;
  std::vector<double> lens, gaps;
  for (size_t i = 0; i < sub.cues.size(); ++i) {
    lens.push_back(sub.cues[i].end - sub.cues[i].start);
    if (i + 1 < sub.cues.size()) gaps.push_back(std::max(0.0, sub.cues[i + 1].start - sub.cues[i].end));
  }
  uint32_t x = (uint32_t)seed * 2654435761u + 1;
  auto rnd = [&](size_t n) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (size_t)(x % n); };
  for (size_t i = lens.size(); i > 1; --i) std::swap(lens[i - 1], lens[rnd(i)]);
  for (size_t i = gaps.size(); i > 1; --i) std::swap(gaps[i - 1], gaps[rnd(i)]);
  double t = sub.cues[0].start;
  for (size_t i = 0; i < sub.cues.size(); ++i) {
    sub.cues[i].start = t;
    sub.cues[i].end = t + lens[i];
    t += lens[i] + (i < gaps.size() ? gaps[i] : 0);
  }
}

SpeechListener::SpeechListener(int mode) {
  Fvad* v = fvad_new();
  if (v) {
    fvad_set_sample_rate(v, kRate);
    fvad_set_mode(v, std::clamp(mode, 0, 3));
  }
  vad_ = v;
}

SpeechListener::~SpeechListener() {
  if (vad_) fvad_free(static_cast<Fvad*>(vad_));
}

void SpeechListener::feed(const int16_t* pcm, size_t n) {
  Fvad* v = static_cast<Fvad*>(vad_);
  auto one = [&](const int16_t* f) { frames_.push_back(v && fvad_process(v, f, kFrame) == 1 ? 1 : 0); };
  if (carried_) {  // (the half frame the last piece ended on)
    const size_t k = std::min(n, (size_t)kFrame - carried_);
    std::memcpy(carry_ + carried_, pcm, k * sizeof(int16_t));
    carried_ += k;
    pcm += k;
    n -= k;
    if (carried_ < (size_t)kFrame) return;
    one(carry_);
    carried_ = 0;
  }
  for (; n >= (size_t)kFrame; pcm += kFrame, n -= kFrame) one(pcm);
  std::memcpy(carry_, pcm, n * sizeof(int16_t));
  carried_ = n;
}

// ── alignment ────────────────────────────────────────────────────────
namespace {

const Fft& fft_of(size_t n) {
  static std::map<size_t, std::unique_ptr<Fft>> cache;
  auto& p = cache[n];
  if (!p) p = std::make_unique<Fft>(n);
  return *p;
}

}  // namespace

void summarize(Curve& c, int separation) {
  const int n = (int)c.score.size();
  if (!n) return;
  int bi = 0;
  for (int i = 1; i < n; ++i) if (c.score[i] > c.score[bi]) bi = i;
  c.best = bi - c.range;
  c.best_score = c.score[bi];
  double sum = 0, sq = 0;
  int m = 0;
  c.second = -1e30f;
  for (int i = 0; i < n; ++i) {
    if (std::abs(i - bi) <= separation) continue;
    sum += c.score[i];
    sq += (double)c.score[i] * c.score[i];
    ++m;
    c.second = std::max(c.second, c.score[i]);
  }
  c.mean = m ? (float)(sum / m) : c.best_score;
  c.spread = m ? (float)std::sqrt(std::max(0.0, sq / m - (sum / m) * (sum / m))) : 0;
  if (c.second < -1e29f) c.second = c.mean;
}

Curve score_curve(const std::vector<float>& speech, size_t t0, const std::vector<uint8_t>& lines, int range) {
  Curve c;
  c.range = range;
  const size_t L = speech.size(), R = (size_t)range, U = L + 2 * R;
  const size_t N = next_pow2(U);
  // W (the speech heard, +1/-1) in the real part, U (the lines that could sit under it: subtitle
  // frames t0 - R .. t0 + L + R, +1/-1, nothing outside the subtitle's span) in the imaginary
  std::vector<cfloat> z(N, cfloat(0, 0));
  for (size_t i = 0; i < L; ++i) z[i].real(speech[i]);
  for (size_t j = 0; j < U; ++j) {
    const long f = (long)t0 - (long)R + (long)j;
    const bool on = f >= 0 && f < (long)lines.size() && lines[(size_t)f];
    z[j].imag(on ? 1.f : -1.f);
  }
  const Fft& fft = fft_of(N);
  fft.run(z, false);
  // the two spectra out of one transform, then conj(W) * U
  std::vector<cfloat> p(N);
  for (size_t k = 0; k < N; ++k) {
    const cfloat a = z[k], b = std::conj(z[(N - k) % N]);
    const cfloat w = (a + b) * 0.5f;
    const cfloat u = (a - b) * cfloat(0, -0.5f);
    p[k] = std::conj(w) * u;
  }
  fft.run(p, true);
  // corr[k] = sum_i W[i] U[i + k]; subtitle frame = film frame - b, so k = R - b
  c.score.resize(2 * R + 1);
  const float scale = 1.0f / (float)N;
  for (size_t k = 0; k <= 2 * R; ++k) c.score[2 * R - k] = p[k].real() * scale;
  summarize(c);
  return c;
}

void add_curve(Curve& into, const Curve& c) {
  if (into.score.empty()) { into = c; return; }
  for (size_t i = 0; i < into.score.size() && i < c.score.size(); ++i) into.score[i] += c.score[i];
  summarize(into);
}

const std::vector<double>& known_ratios() {
  static const std::vector<double> r = {1.0,         25.0 / 23.976, 23.976 / 25.0, 24.0 / 23.976,
                                        23.976 / 24.0, 25.0 / 24.0, 24.0 / 25.0};
  return r;
}

std::string ratio_name(double a) {
  struct N { double v; const char* name; };
  static const N names[] = {{1.0, "1"}, {25.0 / 23.976, "25/23.976"}, {23.976 / 25.0, "23.976/25"},
                            {24.0 / 23.976, "24/23.976"}, {23.976 / 24.0, "23.976/24"}, {25.0 / 24.0, "25/24"},
                            {24.0 / 25.0, "24/25"}};
  for (auto& n : names) if (std::fabs(n.v - a) < 1e-9) return n.name;
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.6f", a);
  return buf;
}

Fit fit_parts(std::vector<Part>& parts, const Subtitle& sub, double film_seconds, double range,
              bool try_ratios) {
  Fit best;
  best.score = -1e30f;
  std::vector<Fit::Tried> tried;
  const int R = (int)std::lround(range * kFps);
  const size_t frames = (size_t)((film_seconds + range) * kFps) + 1;
  std::vector<double> ratios = try_ratios ? known_ratios() : std::vector<double>{1.0};
  for (auto& p : parts) if (p.evidence.size() != p.speech.size()) p.evidence = speech_evidence(p.speech);
  for (double a : ratios) {
    const auto lines = line_frames(sub, a, frames);
    Curve total;
    std::vector<Curve> each;
    for (auto& p : parts) {
      if (p.speech.empty()) continue;
      each.push_back(score_curve(p.evidence, (size_t)std::lround(p.start * kFps), lines, R));
      add_curve(total, each.back());
    }
    if (total.score.empty()) continue;
    tried.push_back({a, total.best / (double)kFps, total.best_score, total.z(), total.runner_up()});
    if (total.best_score <= best.score) continue;
    Fit f;
    f.ratio = a;
    f.delay = total.best / (double)kFps;
    f.z = total.z();
    f.runner_up = total.runner_up();
    f.score = total.best_score;
    double heard = 0, inside = 0, line_frames_n = 0, line_speech = 0;
    for (auto& p : parts) {
      const long t0 = std::lround(p.start * kFps);
      for (size_t i = 0; i < p.speech.size(); ++i) {
        const long g = t0 + (long)i - total.best;
        const bool on = g >= 0 && g < (long)lines.size() && lines[(size_t)g];
        const bool sp = p.evidence[i] > 0;  // (more speech here than around)
        heard += sp;
        inside += sp && on;
        line_frames_n += on;
        line_speech += on && sp;
      }
    }
    f.speech_in_lines = heard > 0 ? inside / heard : 0;
    f.lines_on_speech = line_frames_n > 0 ? line_speech / line_frames_n : 0;
    double lo = 1e30, hi = -1e30;
    for (auto& c : each) {
      f.part_delay.push_back(c.best / (double)kFps);
      f.part_z.push_back(c.z());
      if (c.z() >= 5) { lo = std::min(lo, c.best / (double)kFps); hi = std::max(hi, c.best / (double)kFps); }
    }
    f.spread = hi >= lo ? hi - lo : 0;
    best = f;
  }
  best.tried = tried;
  return best;
}

int rhythm_edges(const Subtitle& sub, double s, double len) {
  const double e = s + len;
  int edges = 0;
  bool open = false;
  double run_end = 0;
  for (auto& c : sub.cues) {
    if (!c.speech || c.end <= s || c.start >= e) continue;
    const double a = std::max(c.start, s), b = std::min(c.end, e);
    if (open && a - run_end < kRhythmGap) { run_end = std::max(run_end, b); continue; }
    if (open && run_end < e - 1e-9) ++edges;  // the previous run stops inside the window
    if (a > s + 1e-9) ++edges;                // this run starts inside the window
    open = true;
    run_end = b;
  }
  if (open && run_end < e - 1e-9) ++edges;
  return edges;
}

std::vector<double> pick_parts(const Subtitle& sub, double film_seconds, int k, double len, double from, double to,
                               bool rhythm) {
  std::vector<double> out;
  to = std::min(to, film_seconds - len);
  from = std::max(0.0, from);
  if (k <= 0 || to < from) { if (k > 0) out.push_back(std::max(0.0, std::min(from, film_seconds - len))); return out; }
  // line time in every window starting on a 5 s grid
  const double step = 5;
  std::vector<double> starts, weight;
  for (double s = from; s <= to + 1e-9; s += step) {
    double w = 0;
    for (auto& c : sub.cues) if (c.speech) w += std::max(0.0, std::min(c.end, s + len) - std::max(c.start, s));
    // rhythm: the edges first, line time only to break ties (always less than len < 1000 s)
    if (rhythm) w = rhythm_edges(sub, s, len) * 1000.0 + w;
    starts.push_back(s);
    weight.push_back(w);
  }
  // the densest first, never closer than `len` to one already taken
  std::vector<size_t> order(starts.size());
  for (size_t i = 0; i < order.size(); ++i) order[i] = i;
  std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return weight[a] > weight[b]; });
  for (size_t i : order) {
    if ((int)out.size() >= k) break;
    bool clear = true;
    for (double s : out) clear = clear && std::fabs(s - starts[i]) >= len;
    if (clear) out.push_back(starts[i]);
  }
  std::sort(out.begin(), out.end());
  return out;
}

// ── cuts ─────────────────────────────────────────────────────────────
Cuts find_cuts(std::vector<Part>& parts, const Subtitle& sub, double ratio, double base_delay,
               double film_seconds, double range, float penalty, float min_z) {
  Cuts out;
  const int R = (int)std::lround(range * kFps);
  const size_t frames = (size_t)((film_seconds + range) * kFps) + 1;
  const auto lines = line_frames(sub, ratio, frames);
  for (auto& p : parts) if (p.evidence.size() != p.speech.size()) p.evidence = speech_evidence(p.speech);
  std::vector<std::pair<long, long>> heard;  // film frame spans listened to
  for (auto& p : parts) heard.push_back({std::lround(p.start * kFps), std::lround(p.start * kFps) + (long)p.speech.size()});
  auto speech_at = [&](long f) -> float {
    for (size_t k = 0; k < parts.size(); ++k)
      if (f >= heard[k].first && f < heard[k].second) return parts[k].evidence[(size_t)(f - heard[k].first)];
    return 0;
  };
  std::vector<size_t> idx;
  for (size_t i = 0; i < sub.cues.size(); ++i) if (sub.cues[i].speech) idx.push_back(i);
  // The curve of a group of consecutive speech lines [g0, g1) looked for in the sound heard: inside
  // the group's span +1 in a line and -1 between its lines; outside it nothing is claimed.
  auto group_curve = [&](size_t g0, size_t g1, int dec) {
    // dec: frames per step (10: 100 ms steps, for the search; 1: the final 10 ms)
    const long s0 = (std::lround(sub.cues[idx[g0]].start * ratio * kFps) - 50) / dec;
    const long s1 = (std::lround(sub.cues[idx[g1 - 1]].end * ratio * kFps) + 50) / dec + 1;
    const long Rd = R / dec;
    const size_t Lc = (size_t)(s1 - s0), U = Lc + 2 * (size_t)Rd, N = next_pow2(U);
    std::vector<cfloat> z(N, cfloat(0, 0));
    for (size_t j = 0; j < Lc; ++j) z[j].real(-1.f);
    for (size_t q = g0; q < g1; ++q) {
      const double a0 = sub.cues[idx[q]].start * ratio * kFps / dec - s0, a1 = sub.cues[idx[q]].end * ratio * kFps / dec - s0;
      for (long f = std::max(0L, (long)std::floor(a0)); f < (long)std::ceil(a1) && f < (long)Lc; ++f) {
        const double cover = std::min(a1, f + 1.0) - std::max(a0, (double)f);  // (a step partly in the line)
        z[(size_t)f].real((float)std::clamp(-1.0 + 2.0 * cover, -1.0, 1.0));
      }
    }
    for (size_t j = 0; j < U; ++j) {
      float e = 0;
      for (int k = 0; k < dec; ++k) e += speech_at((s0 - Rd + (long)j) * dec + k);
      z[j].imag(e / dec);
    }
    const Fft& fft = fft_of(N);
    fft.run(z, false);
    std::vector<cfloat> pr(N);
    for (size_t k = 0; k < N; ++k) {
      const cfloat x = z[k], y = std::conj(z[(N - k) % N]);
      pr[k] = std::conj((x + y) * 0.5f) * ((x - y) * cfloat(0, -0.5f));
    }
    fft.run(pr, true);
    Curve c;  // corr[k] = sum_j W[j] U[j + k]: film step = subtitle step + b, so b = k - R
    c.range = (int)Rd;
    c.score.resize(2 * (size_t)Rd + 1);
    for (size_t k = 0; k <= 2 * (size_t)Rd; ++k) c.score[k] = pr[k].real() / (float)N * dec;
    summarize(c, kSeparation / dec);
    c.best *= dec;  // (in frames again)
    return c;
  };
  // 1. candidate delays by splitting: the lines in two groups at the split that explains the sound
  //    best (each group with its own delay), kept when it beats one delay by more than the price of
  //    a cut and the new group's delay is a clear peak; then each side again (at most 3 deep).
  constexpr size_t kMinGroup = 6;
  out.candidates.push_back(base_delay);
  auto add = [&](double d) {
    for (double x : out.candidates) if (std::fabs(x - d) < 0.3) return;
    if (out.candidates.size() < 12) out.candidates.push_back(d);
  };
  std::function<void(size_t, size_t, int)> split = [&](size_t g0, size_t g1, int depth) {
    if (depth > 3 || g1 - g0 < 2 * kMinGroup) return;
    const Curve all = group_curve(g0, g1, 10);
    const size_t n = g1 - g0, step = std::max<size_t>(1, n / 24);
    float gain = -1e30f;
    size_t at = 0;
    Curve left, right;
    for (size_t k = g0 + kMinGroup; k + kMinGroup <= g1; k += step) {
      Curve l = group_curve(g0, k, 10), r = group_curve(k, g1, 10);
      const float g = l.best_score + r.best_score - all.best_score;
      if (g > gain) { gain = g; at = k; left = std::move(l); right = std::move(r); }
    }
    if (std::getenv("SUBSYNC_DEBUG"))
      std::fprintf(stderr, "lines %zu-%zu: one %+.2f | split at %zu gain %.0f: %+.2f (z %.1f ru %.2f) / %+.2f (z %.1f ru %.2f)\n", g0, g1 - 1,
                   all.best / (double)kFps, at, gain, left.best / (double)kFps, left.z(), left.runner_up(), right.best / (double)kFps, right.z(), right.runner_up());
    if (!at || gain < 2 * penalty || std::abs(left.best - right.best) < 30) return;  // (two delays always fit a little better: twice the price)
    if (left.z() < min_z || right.z() < min_z || left.runner_up() > 0.8f || right.runner_up() > 0.8f) return;
    // the two delays to 10 ms
    add(group_curve(g0, at, 1).best / (double)kFps);
    add(group_curve(at, g1, 1).best / (double)kFps);
    split(g0, at, depth + 1);
    split(at, g1, depth + 1);
  };
  if (!idx.empty()) split(0, idx.size(), 0);
  // 2. what each speech line says of each candidate: the frames it covers that were heard,
  //    the evidence of each (frames not heard say nothing)
  const size_t C = out.candidates.size(), L = idx.size();
  if (!L || !C) return out;
  std::vector<std::vector<float>> score(L, std::vector<float>(C, 0));
  for (size_t i = 0; i < L; ++i) {
    const Cue& q = sub.cues[idx[i]];
    const long a = std::lround(q.start * ratio * kFps), b = std::lround(q.end * ratio * kFps);
    for (size_t c = 0; c < C; ++c) {
      const long d = std::lround(out.candidates[c] * kFps);
      float s = 0;
      for (long f = a; f < b; ++f) s += speech_at(f + d);
      score[i][c] = s;
    }
  }
  // 3. one candidate per line, `penalty` for every change (dynamic programming over the lines)
  std::vector<std::vector<float>> dp(L, std::vector<float>(C));
  std::vector<std::vector<int>> from(L, std::vector<int>(C, -1));
  // (the candidates are already a split's: a line-level change costs a quarter of a split)
  const float line_penalty = penalty / 4;
  for (size_t c = 0; c < C; ++c) dp[0][c] = score[0][c] - (c == 0 ? 0 : line_penalty);  // (starting off the base costs one change)
  for (size_t i = 1; i < L; ++i) {
    size_t arg = 0;
    for (size_t c = 1; c < C; ++c) if (dp[i - 1][c] > dp[i - 1][arg]) arg = c;
    for (size_t c = 0; c < C; ++c) {
      const float stay = dp[i - 1][c], jump = dp[i - 1][arg] - line_penalty;
      if (stay >= jump) { dp[i][c] = stay + score[i][c]; from[i][c] = (int)c; }
      else { dp[i][c] = jump + score[i][c]; from[i][c] = (int)arg; }
    }
  }
  size_t c = 0;
  for (size_t k = 1; k < C; ++k) if (dp[L - 1][k] > dp[L - 1][c]) c = k;
  std::vector<size_t> pick(L);
  for (size_t i = L; i-- > 0;) { pick[i] = c; if (i) c = (size_t)from[i][c]; }
  // a stretch of fewer than kMinLines lines is not believed: those lines go with the stretch before
  // (or after, at the start)
  constexpr size_t kMinLines = 3;
  for (bool changed = true; changed;) {
    changed = false;
    for (size_t i = 0; i < L;) {
      size_t j = i;
      while (j < L && pick[j] == pick[i]) ++j;
      if (j - i < kMinLines && (i > 0 || j < L)) {
        const size_t to = i > 0 ? pick[i - 1] : pick[j];
        for (size_t k = i; k < j; ++k) pick[k] = to;
        changed = true;
      }
      i = j;
    }
  }
  for (size_t i = 0; i < L; ++i) {
    if (out.stretches.empty() || out.candidates[pick[i]] != out.stretches.back().delay) {
      Stretch s;
      s.first = s.last = i;
      s.delay = out.candidates[pick[i]];
      s.film_from = sub.cues[idx[i]].start * ratio + s.delay;
      out.stretches.push_back(s);
    } else {
      out.stretches.back().last = i;
    }
  }
  return out;
}

// ── the corrected copy ───────────────────────────────────────────────
namespace {

std::string srt_time(double t) {
  if (t < 0) t = 0;
  const long ms = std::lround(t * 1000);
  char b[32];
  std::snprintf(b, sizeof b, "%02ld:%02ld:%02ld,%03ld", ms / 3600000, ms / 60000 % 60, ms / 1000 % 60, ms % 1000);
  return b;
}
std::string vtt_time(double t) { std::string s = srt_time(t); s[8] = '.'; return s; }
std::string ass_time(double t) {
  if (t < 0) t = 0;
  const long cs = std::lround(t * 100);
  char b[32];
  std::snprintf(b, sizeof b, "%ld:%02ld:%02ld.%02ld", cs / 360000, cs / 6000 % 60, cs / 100 % 60, cs % 100);
  return b;
}

}  // namespace

namespace {
// each line's delay: its stretch's (a line that is not speech goes with the speech line before it)
std::vector<double> line_delays(const Subtitle& sub, const Cuts& cuts, double delay) {
  std::vector<double> d(sub.cues.size(), cuts.stretches.empty() ? delay : cuts.stretches.front().delay);
  size_t speech_i = 0, s = 0;
  for (size_t i = 0; i < sub.cues.size(); ++i) {
    if (sub.cues[i].speech) {
      while (s + 1 < cuts.stretches.size() && speech_i > cuts.stretches[s].last) ++s;
      ++speech_i;
    }
    if (!cuts.stretches.empty()) d[i] = cuts.stretches[s].delay;
  }
  return d;
}
}  // namespace

Subtitle at_film_times(const Subtitle& sub, double ratio, const Cuts& cuts, double delay) {
  Subtitle f = sub;
  const auto d = line_delays(sub, cuts, delay);
  for (size_t i = 0; i < f.cues.size(); ++i) {
    f.cues[i].start = sub.cues[i].start * ratio + d[i];
    f.cues[i].end = sub.cues[i].end * ratio + d[i];
  }
  return f;
}

std::string corrected_copy(const Subtitle& sub, double ratio, const Cuts& cuts) {
  const Subtitle f = at_film_times(sub, ratio, cuts, 0);
  std::vector<double> a, b;
  for (auto& c : f.cues) { a.push_back(c.start); b.push_back(c.end); }
  return retimed_copy(sub, a, b);
}

std::string retimed_copy(const Subtitle& sub, const std::vector<double>& start, const std::vector<double>& end) {
  auto at = [&](const std::vector<double>& v, size_t i, double def) { return i < v.size() ? v[i] : def; };
  std::string out;
  if (sub.format == SubFormat::Ass) {
    auto lines = split_lines(sub.raw);
    const AssLayout l = ass_layout(lines);
    for (size_t i = 0; i < sub.cues.size(); ++i) {
      const Cue& c = sub.cues[i];
      if (c.raw_index >= lines.size() || lines[c.raw_index].rfind("Dialogue:", 0) != 0) continue;
      auto f = split_fields(lines[c.raw_index].substr(9), l.count);
      if (f.size() < l.count || l.start >= f.size() || l.end >= f.size()) continue;
      f[l.start] = ass_time(at(start, i, c.start));
      f[l.end] = ass_time(at(end, i, c.end));
      std::string line = "Dialogue:";
      for (size_t k = 0; k < f.size(); ++k) line += (k ? "," : "") + f[k];
      lines[c.raw_index] = line;
    }
    for (auto& line : lines) out += line + "\r\n";
    return out;
  }
  if (sub.format == SubFormat::Vtt) out = "WEBVTT\r\n\r\n";
  for (size_t i = 0; i < sub.cues.size(); ++i) {
    const Cue& c = sub.cues[i];
    const double a = at(start, i, c.start), b = at(end, i, c.end);
    if (sub.format == SubFormat::Vtt) out += vtt_time(a) + " --> " + vtt_time(b) + "\r\n";
    else out += std::to_string(i + 1) + "\r\n" + srt_time(a) + " --> " + srt_time(b) + "\r\n";
    std::string t = c.text;
    for (size_t p = 0; (p = t.find('\n', p)) != std::string::npos; p += 2) t.replace(p, 1, "\r\n");
    out += t + "\r\n\r\n";
  }
  return out;
}

}  // namespace subsync
