#include "sub_clean.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace sub_clean {

namespace {

constexpr int64_t kMaxMs = 100LL * 3600 * 1000;  // 100 hours: the end of any film
constexpr size_t kMaxEventBytes = 2000;          // one ass line, its tags included
constexpr size_t kMaxBlocks = 64;                // tag blocks in one ass line
constexpr size_t kMaxStyles = 500;

std::string lower(std::string s) {
  for (char& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}

std::string trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) --b;
  return s.substr(a, b - a);
}

std::vector<std::string> lines_of(const std::string& s) {
  std::vector<std::string> out;
  size_t i = 0;
  while (i <= s.size()) {
    size_t e = s.find_first_of("\r\n", i);
    if (e == std::string::npos) e = s.size();
    out.push_back(s.substr(i, e - i));
    if (e >= s.size()) break;
    i = e + ((s[e] == '\r' && e + 1 < s.size() && s[e + 1] == '\n') ? 2 : 1);
  }
  return out;
}

// cut at most n bytes, never in the middle of a character
std::string cut_utf8(const std::string& s, size_t n) {
  if (s.size() <= n) return s;
  while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) --n;
  return s.substr(0, n);
}

// the text without control characters (a tab is a space)
std::string printable(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (unsigned char c : s) {
    if (c == '\t') out += ' ';
    else if (c >= 0x20 && c != 0x7F) out += (char)c;
  }
  return out;
}

// a name (a style, a font, a speaker): printable, without the characters the format uses
std::string safe_name(const std::string& s, const char* fallback) {
  std::string out;
  for (unsigned char c : printable(s))
    if (c != ',' && c != '\\' && c != '{' && c != '}' && c != '(' && c != ')') out += (char)c;
  out = cut_utf8(trim(out), 64);
  return out.empty() ? fallback : out;
}

// a number as written in a subtitle ("12", "-3.5", ".5"), whatever the locale; false if none
bool number(const std::string& s, double& v) {
  size_t i = 0;
  while (i < s.size() && s[i] == ' ') ++i;
  bool neg = false;
  if (i < s.size() && (s[i] == '-' || s[i] == '+')) neg = s[i++] == '-';
  double x = 0;
  bool any = false;
  while (i < s.size() && std::isdigit((unsigned char)s[i])) { x = x * 10 + (s[i++] - '0'); any = true; if (x > 1e9) x = 1e9; }
  if (i < s.size() && s[i] == '.') {
    ++i;
    double f = 0.1;
    while (i < s.size() && std::isdigit((unsigned char)s[i])) { x += (s[i++] - '0') * f; f /= 10; any = true; }
  }
  v = neg ? -x : x;
  return any;
}

std::string num(double v, double lo, double hi) {
  v = std::clamp(v, lo, hi);
  char b[32];
  std::snprintf(b, sizeof b, "%.3f", v);
  std::string s = b;
  // (the dot itself, whatever the locale's: snprintf may write a comma)
  for (char& c : s) if (c == ',') c = '.';
  while (!s.empty() && s.back() == '0') s.pop_back();
  if (!s.empty() && s.back() == '.') s.pop_back();
  return s == "-0" ? "0" : s;
}

std::string integer(int64_t v, int64_t lo, int64_t hi) { return std::to_string(std::clamp(v, lo, hi)); }

int64_t to_int(const std::string& s, int64_t fallback) {
  double v;
  return number(s, v) ? (int64_t)v : fallback;
}

// a colour: "&H00FFFFFF&", "&HFFFFFF", "H123", or a decimal number (ssa's styles)
bool colour(const std::string& raw, uint32_t& v) {
  std::string s = trim(raw);
  while (!s.empty() && s.back() == '&') s.pop_back();
  if (!s.empty() && s[0] == '&') s.erase(0, 1);
  bool hex = false;
  if (!s.empty() && (s[0] == 'H' || s[0] == 'h')) { s.erase(0, 1); hex = true; }
  if (s.empty() || s.size() > 10) return false;
  uint64_t x = 0;
  for (char c : s) {
    int d = std::isdigit((unsigned char)c) ? c - '0' : (hex && std::isxdigit((unsigned char)c)) ? std::tolower((unsigned char)c) - 'a' + 10 : -1;
    if (d < 0) return false;
    x = x * (hex ? 16 : 10) + (uint64_t)d;
  }
  v = (uint32_t)(x & 0xFFFFFFFFu);
  return true;
}

std::string hexes(uint32_t v, int digits) {
  char b[16];
  std::snprintf(b, sizeof b, "%0*X", digits, v);
  return b;
}

// ssa's place numbers (1-3 below, 5-7 above, 9-11 in the middle) as the keypad's
int keypad(int legacy) {
  switch (legacy) {
    case 1: case 2: case 3: return legacy;
    case 5: case 6: case 7: return legacy + 2;
    case 9: case 10: case 11: return legacy - 5;
    default: return 2;
  }
}

// ── times ──
// srt "01:02:03,456", vtt "[01:]02:03.456", ass "1:02:03.45"; ms, or -1
int64_t parse_time(std::string t) {
  t = trim(t);
  std::vector<int64_t> parts;
  int64_t cur = 0, frac = 0, frac_div = 1;
  bool digits = false, in_frac = false;
  for (char c : t) {
    if (std::isdigit((unsigned char)c)) {
      if (in_frac) { if (frac_div < 1000) { frac = frac * 10 + (c - '0'); frac_div *= 10; } }
      else { cur = cur * 10 + (c - '0'); if (cur > 1000000) return -1; }
      digits = true;
    } else if (c == ':' && !in_frac) {
      if (!digits) return -1;
      parts.push_back(cur); cur = 0; digits = false;
    } else if ((c == ',' || c == '.') && !in_frac) {
      if (!digits) return -1;
      in_frac = true;
    } else {
      return -1;
    }
  }
  if (!in_frac && !digits) return -1;
  parts.push_back(cur);
  if (parts.size() < 2 || parts.size() > 3) return -1;
  int64_t h = parts.size() == 3 ? parts[0] : 0, m = parts[parts.size() - 2], s = parts.back();
  if (m > 59 || s > 59) return -1;
  int64_t ms = ((h * 60 + m) * 60 + s) * 1000 + (frac_div > 1 ? frac * 1000 / frac_div : 0);
  return ms > kMaxMs ? -1 : ms;
}

std::string srt_time(int64_t ms) {
  char b[32];
  std::snprintf(b, sizeof b, "%02d:%02d:%02d,%03d", (int)(ms / 3600000), (int)(ms / 60000 % 60), (int)(ms / 1000 % 60), (int)(ms % 1000));
  return b;
}

std::string ass_time(int64_t ms) {
  char b[32];
  std::snprintf(b, sizeof b, "%d:%02d:%02d.%02d", (int)(ms / 3600000), (int)(ms / 60000 % 60), (int)(ms / 1000 % 60), (int)(ms % 1000 / 10));
  return b;
}

// ── srt and vtt ──

// one line of text: <i> <b> <u> and a colour kept, {\an8} kept, every other tag gone
std::string srt_line(const std::string& raw) {
  const std::string s = printable(raw);
  std::string out;
  for (size_t i = 0; i < s.size();) {
    const char c = s[i];
    if (c == '<') {
      const size_t e = s.find('>', i);
      if (e == std::string::npos || e - i > 80) { ++i; continue; }  // (a lone "<": left out, never half a tag)
      std::string tag = lower(trim(s.substr(i + 1, e - i - 1)));
      i = e + 1;
      if (tag == "i" || tag == "b" || tag == "u" || tag == "/i" || tag == "/b" || tag == "/u" || tag == "/font") { out += "<" + tag + ">"; continue; }
      if (tag.rfind("font", 0) == 0) {
        const size_t at = tag.find("color");
        if (at == std::string::npos) continue;
        size_t q = tag.find_first_not_of(" =\"'", at + 5);
        std::string v;
        while (q < tag.size() && (std::isalnum((unsigned char)tag[q]) || tag[q] == '#') && v.size() < 20) v += tag[q++];
        const bool ok = !v.empty() && (v[0] == '#' ? (v.size() == 4 || v.size() == 7) &&
                                                         std::all_of(v.begin() + 1, v.end(), [](char x) { return std::isxdigit((unsigned char)x); })
                                                   : std::all_of(v.begin(), v.end(), [](char x) { return std::isalpha((unsigned char)x); }));
        if (ok) out += "<font color=\"" + v + "\">";
      }
      continue;  // (vtt's <c.x>, <v Name>, <00:01.000>, anything else: its words stay, the tag goes)
    }
    if (c == '{') {
      const size_t e = s.find('}', i);
      if (e != std::string::npos && e - i <= 40) {
        const std::string tag = s.substr(i + 1, e - i - 1);
        if (tag.size() == 4 && tag.compare(0, 3, "\\an") == 0 && tag[3] >= '1' && tag[3] <= '9') out += "{" + tag + "}";
        i = e + 1;
      } else {
        ++i;
      }
      continue;
    }
    if (c == '}') { ++i; continue; }
    out += c;
    ++i;
  }
  // (an arrow in the words would read as a timing)
  for (size_t at; (at = out.find("-->")) != std::string::npos;) out.erase(at, 1);
  // (cut, then its end trimmed again: the same when read again). A tag the cut left in half at the
  // end ("<i>mundo<", "{\\an") goes whole: every "<" and "{" kept above opens a whole tag, so one
  // with no end after it is the cut's
  std::string cut = cut_utf8(trim(out), kMaxLineChars);
  if (cut.size() < trim(out).size()) {
    const size_t lt = cut.rfind('<'), gt = cut.rfind('>');
    if (lt != std::string::npos && (gt == std::string::npos || gt < lt)) cut.resize(lt);
    const size_t lb = cut.rfind('{'), rb = cut.rfind('}');
    if (lb != std::string::npos && (rb == std::string::npos || rb < lb)) cut.resize(lb);
  }
  return trim(cut);
}

std::optional<Clean> rebuild_srt(const std::string& text, bool vtt) {
  // (control characters out first: a "-\x10->" in a line of words is never a timing later)
  auto lines = lines_of(text);
  for (auto& l : lines) l = printable(l);
  std::string out;
  size_t count = 0;
  for (size_t i = 0; i < lines.size() && count < kMaxCues;) {
    const std::string& l = lines[i];
    const size_t arrow = l.find("-->");
    if (arrow == std::string::npos) { ++i; continue; }  // (numbers, vtt's header, NOTE and STYLE blocks)
    std::string right = l.substr(arrow + 3);
    if (vtt) {
      const size_t sp = right.find_first_not_of(" \t");
      const size_t end = sp == std::string::npos ? std::string::npos : right.find_first_of(" \t", sp);
      right = sp == std::string::npos ? "" : right.substr(sp, end == std::string::npos ? std::string::npos : end - sp);
    }
    const int64_t a = parse_time(l.substr(0, arrow)), b = parse_time(right);
    ++i;
    std::vector<std::string> words;
    while (i < lines.size() && !trim(lines[i]).empty() && lines[i].find("-->") == std::string::npos) {
      if (words.size() < kMaxLines) {
        std::string w = srt_line(lines[i]);
        if (!w.empty()) words.push_back(std::move(w));
      }
      ++i;
    }
    if (a < 0 || b <= a || words.empty()) continue;
    // (a line made only of tags says nothing)
    bool says = false;
    for (const auto& w : words) {
      bool tag = false;
      for (char c : w) {
        if (c == '<' || c == '{') tag = true;
        else if (c == '>' || c == '}') tag = false;
        else if (!tag && c != ' ') says = true;
      }
    }
    if (!says) continue;
    out += std::to_string(++count) + "\n" + srt_time(a) + " --> " + srt_time(b) + "\n";
    for (const auto& w : words) out += w + "\n";
    out += "\n";
  }
  if (count == 0) return std::nullopt;
  return Clean{out, "srt"};
}

// ── ass and ssa ──

// the tags Cue keeps, the longest names first (so \fscx is never read as \fs)
const char* const kTags[] = {"xbord", "ybord", "xshad", "yshad", "alpha", "iclip", "fscx", "fscy", "bord", "shad", "blur", "clip", "move",
                             "fade", "fsp", "frx", "fry", "frz", "fax", "fay", "pos", "org", "fad", "pbo", "1c", "2c", "3c", "4c", "1a",
                             "2a", "3a", "4a", "an", "be", "fs", "fn", "fr", "kf", "ko", "c", "a", "k", "K", "q", "r", "t", "i", "b",
                             "u", "s", "p"};

// the numbers inside "(...)"; none when one of them is not a number (a shape, a word)
std::vector<double> numbers_in(const std::string& arg) {
  if (arg.size() < 2 || arg.front() != '(' || arg.back() != ')') return {};
  const std::string in = arg.substr(1, arg.size() - 2);
  std::vector<double> v;
  size_t i = 0;
  while (i <= in.size() && v.size() < 8) {
    size_t e = in.find(',', i);
    if (e == std::string::npos) e = in.size();
    const std::string part = trim(in.substr(i, e - i));
    double x;
    // (the whole part a number: "12.5", never "m 0 0 l 10")
    if (!number(part, x) || part.find_first_not_of("0123456789.-+ ") != std::string::npos) return {};
    v.push_back(x);
    i = e + 1;
  }
  return v;
}

// one block of tags, kept as far as Cue knows them; drawing: the line draws a shape (left out)
std::string clean_block(const std::string& block, bool& drawing) {
  std::string out;
  size_t i = block.find('\\');
  while (i != std::string::npos && i < block.size()) {
    ++i;  // past the backslash
    const char* name = nullptr;
    for (const char* t : kTags) {
      const size_t n = std::char_traits<char>::length(t);
      if (block.compare(i, n, t) == 0) { name = t; break; }
    }
    // its argument: a "(...)" (to its closing one) or up to the next backslash
    size_t start = i + (name ? std::char_traits<char>::length(name) : 0);
    size_t end;
    std::string arg;
    if (start < block.size() && block[start] == '(') {
      int depth = 0;
      end = start;
      for (; end < block.size(); ++end) {
        if (block[end] == '(') ++depth;
        else if (block[end] == ')' && --depth == 0) { ++end; break; }
      }
      arg = block.substr(start, end - start);
    } else {
      end = block.find('\\', start);
      if (end == std::string::npos) end = block.size();
      arg = trim(block.substr(start, end - start));
    }
    i = block.find('\\', end);
    if (!name) continue;  // (a tag Cue does not know: gone, with its argument)
    const std::string t = name;
    double v = 0;
    const bool has = number(arg, v);
    if (t == "p") { if (has && v > 0) drawing = true; continue; }
    if (t == "t" || t == "pbo") continue;
    if (t == "i" || t == "u" || t == "s") { out += "\\" + t + (has ? (v != 0 ? "1" : "0") : ""); continue; }
    if (t == "b") { out += "\\b" + (has ? (v == 0 || v == 1 ? integer((int64_t)v, 0, 1) : integer((int64_t)v, 100, 900)) : ""); continue; }
    if (t == "bord" || t == "xbord" || t == "ybord" || t == "blur") { if (has) out += "\\" + t + num(v, 0, 20); continue; }
    if (t == "shad") { if (has) out += "\\shad" + num(v, 0, 20); continue; }
    if (t == "xshad" || t == "yshad") { if (has) out += "\\" + t + num(v, -20, 20); continue; }
    if (t == "be") { if (has) out += "\\be" + integer((int64_t)v, 0, 20); continue; }
    if (t == "fs") { if (has) out += "\\fs" + num(v, 1, 300); continue; }
    if (t == "fscx" || t == "fscy") { if (has) out += "\\" + t + num(v, 0, 1000); continue; }
    if (t == "fsp") { if (has) out += "\\fsp" + num(v, -100, 100); continue; }
    if (t == "fr" || t == "frx" || t == "fry" || t == "frz") { if (has) out += "\\" + t + num(v, -3600, 3600); continue; }
    if (t == "fax" || t == "fay") { if (has) out += "\\" + t + num(v, -2, 2); continue; }
    if (t == "fn") { const std::string f = safe_name(arg, ""); if (!f.empty()) out += "\\fn" + f; continue; }
    if (t == "c" || t == "1c" || t == "2c" || t == "3c" || t == "4c") {
      uint32_t c;
      if (colour(arg, c)) out += "\\" + t + "&H" + hexes(c & 0xFFFFFF, 6) + "&";
      continue;
    }
    if (t == "alpha" || t == "1a" || t == "2a" || t == "3a" || t == "4a") {
      uint32_t c;
      if (colour(arg, c)) out += "\\" + t + "&H" + hexes(c & 0xFF, 2) + "&";
      continue;
    }
    if (t == "an") { if (has && v >= 1 && v <= 9) out += "\\an" + integer((int64_t)v, 1, 9); continue; }
    if (t == "a") { if (has) out += "\\an" + std::to_string(keypad((int)v)); continue; }
    if (t == "k" || t == "kf" || t == "ko" || t == "K") { if (has) out += "\\" + t + integer((int64_t)v, 0, 360000); continue; }
    if (t == "q") { if (has) out += "\\q" + integer((int64_t)v, 0, 3); continue; }
    if (t == "r") { const std::string s = safe_name(arg, ""); out += "\\r" + s; continue; }
    // the ones with their numbers in "(...)"
    const std::vector<double> n = numbers_in(arg);
    auto list = [&](size_t from, size_t to, double lo, double hi) {
      std::string s;
      for (size_t k = from; k < to; ++k) s += (k > from ? "," : "") + num(n[k], lo, hi);
      return s;
    };
    const double P = 100000;  // (a place far out of any screen is still a place)
    if ((t == "pos" || t == "org") && n.size() == 2) out += "\\" + t + "(" + list(0, 2, -P, P) + ")";
    else if (t == "move" && (n.size() == 4 || n.size() == 6))
      out += "\\move(" + list(0, 4, -P, P) + (n.size() == 6 ? "," + list(4, 6, 0, (double)kMaxMs) : "") + ")";
    else if (t == "fad" && n.size() == 2) out += "\\fad(" + list(0, 2, 0, 60000) + ")";
    else if (t == "fade" && n.size() == 7) out += "\\fade(" + list(0, 3, 0, 255) + "," + list(3, 7, 0, (double)kMaxMs) + ")";
    else if ((t == "clip" || t == "iclip") && n.size() == 4) out += "\\" + t + "(" + list(0, 4, -P, P) + ")";
    // (a clip drawn as a shape, a transform, anything else: gone)
  }
  return out;
}

// one line's text: its blocks of tags cleaned, its words kept; nothing when it draws a shape or says nothing
std::optional<std::string> clean_text(const std::string& raw) {
  const std::string s = printable(raw);
  std::string out;
  size_t blocks = 0;
  bool drawing = false, says = false;
  for (size_t i = 0; i < s.size() && out.size() < kMaxEventBytes;) {
    if (s[i] == '{') {
      const size_t e = s.find('}', i);
      if (e == std::string::npos) { ++i; continue; }  // (a "{" never closed: left out)
      if (blocks < kMaxBlocks) {
        const std::string b = clean_block(s.substr(i + 1, e - i - 1), drawing);
        if (!b.empty() && out.size() + b.size() + 2 <= kMaxEventBytes) { out += "{" + b + "}"; ++blocks; }
      }
      i = e + 1;
      continue;
    }
    if (s[i] == '}') { ++i; continue; }
    // \N, \n, \h stay as they are (a new line, a hard space)
    if (s[i] == '\\' && i + 1 < s.size() && (s[i + 1] == 'N' || s[i + 1] == 'n' || s[i + 1] == 'h')) {
      out += s.substr(i, 2);
      i += 2;
      continue;
    }
    if (s[i] != ' ') says = true;
    out += s[i++];
  }
  if (drawing || !says) return std::nullopt;
  out = cut_utf8(out, kMaxEventBytes);
  while (!out.empty() && out.back() == ' ') out.pop_back();  // (spaces at the end mean nothing, and a line is read trimmed)
  return out;
}

// "Format: Name, Fontname, ..." as its names, lowercase
std::vector<std::string> format_of(const std::string& rest) {
  std::vector<std::string> f;
  size_t i = 0;
  while (i <= rest.size() && f.size() < 40) {
    size_t e = rest.find(',', i);
    if (e == std::string::npos) e = rest.size();
    f.push_back(lower(trim(rest.substr(i, e - i))));
    i = e + 1;
  }
  return f;
}

// a line's values by the format's names (the last one takes the rest: a text may hold commas)
std::vector<std::string> values_of(const std::string& rest, size_t count) {
  std::vector<std::string> v;
  size_t i = 0;
  while (v.size() + 1 < count) {
    const size_t e = rest.find(',', i);
    if (e == std::string::npos) break;
    v.push_back(rest.substr(i, e - i));
    i = e + 1;
  }
  v.push_back(i <= rest.size() ? rest.substr(i) : std::string());
  return v;
}

std::optional<Clean> rebuild_ass(const std::string& text) {
  const auto lines = lines_of(text);
  std::string section;
  bool v4 = false;  // ssa's styles (its place numbers and colours its own way)
  std::vector<std::string> style_fmt, event_fmt;
  std::string info, styles, events;
  size_t n_styles = 0, n_events = 0;
  for (const std::string& raw : lines) {
    const std::string l = trim(raw);
    if (l.empty() || l[0] == ';' || l.rfind("!:", 0) == 0) continue;  // (comments)
    if (l.front() == '[' && l.back() == ']') {
      section = lower(l);
      if (section == "[v4 styles]") v4 = true;
      if (section == "[v4+ styles]" || section == "[v4 styles+]") v4 = false;
      continue;
    }
    const size_t colon = l.find(':');
    if (colon == std::string::npos) continue;
    const std::string key = lower(trim(l.substr(0, colon))), rest = trim(l.substr(colon + 1));
    if (section == "[script info]") {
      double v;
      if ((key == "playresx" || key == "playresy") && number(rest, v)) info += (key == "playresx" ? "PlayResX: " : "PlayResY: ") + integer((int64_t)v, 1, 8192) + "\n";
      else if (key == "wrapstyle" && number(rest, v)) info += "WrapStyle: " + integer((int64_t)v, 0, 3) + "\n";
      else if (key == "scaledborderandshadow") info += std::string("ScaledBorderAndShadow: ") + (lower(rest) == "yes" ? "yes" : "no") + "\n";
      else if (key == "ycbcr matrix") {
        for (const char* m : {"None", "TV.601", "PC.601", "TV.709", "PC.709", "TV.FCC", "PC.FCC", "TV.240M", "PC.240M"})
          if (lower(rest) == lower(m)) info += std::string("YCbCr Matrix: ") + m + "\n";
      }
      continue;  // (its title, its authors, the editor's notes: not needed to show it)
    }
    if (section == "[v4+ styles]" || section == "[v4 styles]" || section == "[v4 styles+]") {
      if (key == "format") { style_fmt = format_of(rest); continue; }
      if (key != "style" || n_styles >= kMaxStyles) continue;
      std::vector<std::string> f = style_fmt;
      if (f.empty())
        f = v4 ? format_of("Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, TertiaryColour, BackColour, Bold, Italic, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, AlphaLevel, Encoding")
               : format_of("Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding");
      const std::vector<std::string> val = values_of(rest, f.size());
      auto get = [&](const char* name) -> std::string {
        for (size_t k = 0; k < f.size() && k < val.size(); ++k) if (f[k] == name) return trim(val[k]);
        return {};
      };
      auto col = [&](const char* name, const char* alt, uint32_t fallback) {
        uint32_t c;
        std::string s = get(name);
        if (s.empty() && alt) s = get(alt);
        return "&H" + hexes(colour(s, c) ? c : fallback, 8);
      };
      auto flag = [&](const char* name) { return to_int(get(name), 0) != 0 ? std::string("-1") : std::string("0"); };
      auto n = [&](const char* name, double fallback, double lo, double hi) {
        double v;
        return num(number(get(name), v) ? v : fallback, lo, hi);
      };
      int align = (int)to_int(get("alignment"), 2);
      align = v4 ? keypad(align) : std::clamp(align, 1, 9);
      const int64_t bs = to_int(get("borderstyle"), 1);
      styles += "Style: " + safe_name(get("name"), "Default") + "," + safe_name(get("fontname"), "Arial") + "," + n("fontsize", 20, 1, 300) + "," +
                col("primarycolour", nullptr, 0x00FFFFFF) + "," + col("secondarycolour", nullptr, 0x000000FF) + "," +
                col("outlinecolour", "tertiarycolour", 0) + "," + col("backcolour", nullptr, 0) + "," + flag("bold") + "," + flag("italic") +
                "," + flag("underline") + "," + flag("strikeout") + "," + n("scalex", 100, 1, 1000) + "," + n("scaley", 100, 1, 1000) + "," +
                n("spacing", 0, -100, 100) + "," + n("angle", 0, -360, 360) + "," + (bs == 3 ? "3" : "1") + "," + n("outline", 2, 0, 20) +
                "," + n("shadow", 2, 0, 20) + "," + std::to_string(align) + "," + n("marginl", 10, 0, 4000) + "," + n("marginr", 10, 0, 4000) +
                "," + n("marginv", 10, 0, 4000) + "," + integer(to_int(get("encoding"), 1), 0, 255) + "\n";
      ++n_styles;
      continue;
    }
    if (section == "[events]") {
      if (key == "format") { event_fmt = format_of(rest); continue; }
      if (key != "dialogue" || n_events >= kMaxCues) continue;  // (comments, pictures, sounds, commands: never)
      std::vector<std::string> f = event_fmt;
      if (f.empty()) f = format_of("Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text");
      if (f.empty() || f.back() != "text") continue;  // (its text must be last, or nothing can be told apart)
      const std::vector<std::string> val = values_of(rest, f.size());
      if (val.size() != f.size()) continue;
      auto get = [&](const char* name) -> std::string {
        for (size_t k = 0; k < f.size(); ++k) if (f[k] == name) return val[k];
        return {};
      };
      const int64_t a = parse_time(get("start")), b = parse_time(get("end"));
      if (a < 0 || b <= a) continue;
      const auto words = clean_text(get("text"));
      if (!words) continue;
      double v;
      auto margin = [&](const char* name) { return number(get(name), v) ? integer((int64_t)v, 0, 4000) : std::string("0"); };
      events += "Dialogue: " + integer(to_int(get("layer"), 0), 0, 100) + "," + ass_time(a) + "," + ass_time(b) + "," +
                safe_name(get("style"), "Default") + "," + safe_name(get("name"), "") + "," + margin("marginl") + "," + margin("marginr") +
                "," + margin("marginv") + ",," + *words + "\n";
      ++n_events;
    }
    // ([Fonts], [Graphics], anything else: left out)
  }
  if (n_events == 0) return std::nullopt;
  if (n_styles == 0) styles = "Style: Default,Arial,20,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,2,2,10,10,10,1\n";
  std::string out = "[Script Info]\nScriptType: v4.00+\n" + info + "\n[V4+ Styles]\n" +
                    "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, "
                    "StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n" +
                    styles + "\n[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n" + events;
  return Clean{out, "ass"};
}

}  // namespace

std::optional<Clean> rebuild(const std::string& text, const std::string& ext) {
  if (ext == "srt") return rebuild_srt(text, false);
  if (ext == "vtt") return rebuild_srt(text, true);
  if (ext == "ass" || ext == "ssa") return rebuild_ass(text);
  return std::nullopt;
}

}  // namespace sub_clean
