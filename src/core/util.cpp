#include <cctype>
#include "util.h"
#include "i18n.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>

std::string fmt_time(double sec, bool force_hours) {
  if (!std::isfinite(sec) || sec < 0) sec = 0;
  // (a broken file can report any length; long is 32 bits on Windows, so the cast is bounded)
  long long t = (long long)std::min(sec, 1e15);
  long long h = t / 3600, m = (t / 60) % 60, s = t % 60;
  char buf[48];
  if (h > 0 || force_hours) std::snprintf(buf, sizeof buf, "%lld:%02lld:%02lld", h, m, s);
  else std::snprintf(buf, sizeof buf, "%02lld:%02lld", m, s);
  return buf;
}

std::string fmt_delay(double sec) {
  if (!std::isfinite(sec)) sec = 0;  // a broken property must not print "nan s"
  double r = std::round(sec * 10) / 10;
  char buf[32];
  if (std::fabs(r) < 0.05) r = 0;
  std::snprintf(buf, sizeof buf, "%s%.1f s", r > 0 ? "+" : (r < 0 ? "-" : ""), std::fabs(r));
  std::string out = buf;
  char sep = tr(str::number_decimal)[0];  // "0,3 s" in Portuguese, "0.3 s" in English
  for (auto& ch : out) if (ch == '.') ch = sep ? sep : '.';
  return out;
}

std::string file_name(std::string_view p) {
  size_t k = p.find_last_of("/\\");
  return std::string(k == std::string_view::npos ? p : p.substr(k + 1));
}

std::string file_stem(std::string_view p) {
  std::string n = file_name(p);
  size_t d = n.rfind('.');
  return d == std::string::npos || d == 0 ? n : n.substr(0, d);
}

std::string ext_lower(std::string_view p) {
  std::string n = file_name(p);
  size_t d = n.rfind('.');
  if (d == std::string::npos) return "";
  std::string e = n.substr(d + 1);
  for (auto& c : e) c = (char)std::tolower((unsigned char)c);
  return e;
}

bool is_subtitle_path(std::string_view p) {
  static const char* exts[] = {"srt", "vtt", "webvtt", "ass", "ssa", "sub", "sup", "idx", "smi", "lrc"};
  std::string e = ext_lower(p);
  for (auto x : exts) if (e == x) return true;
  return false;
}

bool surely_not_media_path(std::string_view p) {
  static const char* exts[] = {
      // text and documents
      "txt", "md", "markdown", "log", "ini", "cfg", "conf", "json", "xml", "yaml", "yml", "csv", "tsv", "html", "htm",
      "pdf", "doc", "docx", "xls", "xlsx", "ppt", "pptx", "odt", "ods", "odp", "rtf", "epub",
      // programs, scripts and shortcuts
      "exe", "dll", "sys", "msi", "msix", "appx", "bat", "cmd", "com", "scr", "ps1", "psm1", "vbs", "vbe", "js", "jse", "wsf",
      "wsh", "hta", "cpl", "jar", "py", "sh", "reg", "lnk", "url", "pif", "inf",
      // archives and disk images of programs
      "zip", "rar", "7z", "gz", "tgz", "bz2", "xz", "zst", "tar", "cab",
      // pictures
      "jpg", "jpeg", "png", "gif", "bmp", "webp", "tif", "tiff", "heic", "heif", "avif", "ico", "svg", "psd", "ai", "raw"};
  std::string e = ext_lower(p);
  if (e.empty()) return false;
  for (auto x : exts) if (e == x) return true;
  return false;
}

SubKind sub_kind(const std::string& c) {
  if (c.empty()) return SubKind::None;
  if (c == "ass" || c == "ssa") return SubKind::Ass;
  if (c.find("pgs") != std::string::npos || c.find("dvd") != std::string::npos ||
      c.find("dvb") != std::string::npos || c == "xsub" || c == "hdmv_pgs_subtitle")
    return SubKind::Bitmap;
  return SubKind::Text;
}

namespace {
// Endonyms when the name is a word of the Omni's own Latin letters (they read the same in every
// interface language); otherwise the name in the interface language (str::lang_*).
struct LangName { const char* codes; const char* native; str::Id key; };
const LangName kLangs[] = {
    {"pt,por,pob,pt-br,pt-pt,ptbr", "Português", str::kCount}, {"en,eng", "English", str::kCount},
    {"es,spa,es-419,es-es", "Español", str::kCount},           {"fr,fre,fra", "Français", str::kCount},
    {"de,ger,deu", "Deutsch", str::kCount},                     {"it,ita", "Italiano", str::kCount},
    {"nl,dut,nld", "Nederlands", str::kCount},                  {"pl,pol", "Polski", str::kCount},
    {"sv,swe", "Svenska", str::kCount},                         {"no,nor,nob,nno", "Norsk", str::kCount},
    {"da,dan", "Dansk", str::kCount},                           {"fi,fin", "Suomi", str::kCount},
    {"tr,tur", "Türkçe", str::kCount},                          {"ca,cat", "Català", str::kCount},
    {"ro,rum,ron", nullptr, str::lang_ro},                      {"hu,hun", "Magyar", str::kCount},
    {"cs,cze,ces", nullptr, str::lang_cs},                      {"ja,jpn", nullptr, str::lang_ja},
    {"zh,chi,zho,chs,cht", nullptr, str::lang_zh},              {"ko,kor", nullptr, str::lang_ko},
    {"ru,rus", nullptr, str::lang_ru},                          {"uk,ukr", nullptr, str::lang_uk},
    {"ar,ara", nullptr, str::lang_ar},                          {"he,heb", nullptr, str::lang_he},
    {"hi,hin", nullptr, str::lang_hi},                          {"el,gre,ell", nullptr, str::lang_el},
    {"th,tha", nullptr, str::lang_th},                          {"vi,vie", nullptr, str::lang_vi},
    {"bg,bul", "Български", str::kCount}, {"hr,hrv", "Hrvatski", str::kCount},
    {"et,est", "Eesti", str::kCount}, {"is,ice,isl", "Íslenska", str::kCount},
    {"lt,lit", "Lietuvių", str::kCount}, {"lv,lav", "Latviešu", str::kCount},
    {"sk,slo,slk", "Slovenčina", str::kCount}, {"sl,slv", "Slovenščina", str::kCount},
    {"id,ind", nullptr, str::lang_id},                          {"ms,may,msa", nullptr, str::lang_ms},
};

std::string lower(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}

std::string lang_name(const std::string& code) {
  std::string c = lower(code);
  for (auto& l : kLangs) {
    std::string list = l.codes;
    size_t st = 0;
    while (st <= list.size()) {
      size_t e = list.find(',', st);
      if (e == std::string::npos) e = list.size();
      if (list.compare(st, e - st, c) == 0) return l.native ? l.native : tr(l.key);
      st = e + 1;
    }
  }
  return "";
}

bool technical(const std::string& t) {
  static const char* bad[] = {"ac3", "eac3", "dts", "aac", "flac", "opus", "truehd", "atmos", "kbps", "5.1",
                              "7.1", "2.0", "srt", "pgs", "ass", "ssa", "sup", "vobsub", "subrip", "track", "stereo"};
  std::string l = lower(t);
  for (auto b : bad) if (l.find(b) != std::string::npos) return true;
  // a site or release group stamped in the title ("moviesmod.farm", "www..."): not a name
  if (l.find("www") != std::string::npos || l.find("http") != std::string::npos) return true;
  size_t dot = l.rfind('.');
  if (dot != std::string::npos && l.find(' ') == std::string::npos && dot + 2 < l.size() && std::isalpha((unsigned char)l[dot + 1])) return true;
  return t.size() > 24;
}
}  // namespace

namespace {
// (1.5, 8/12) A subtitle's title that starts by naming its language ("English (SDH)", "English
// [Forced]", "Portuguese (Brazil)", "Brazilian Portuguese") said it twice in the menu: "English ·
// English (SDH)". The language's words come off the title's front (the name shown, its English
// names), and what is left is said once: nothing, "SDH", "forced", or the rest ("Brazil")
const char* const* english_names(const std::string& code) {
  struct E { const char* codes; const char* names[4]; };
  static const E k[] = {
      {"pt,por,pob,pt-br,pt-pt,ptbr", {"brazilian portuguese", "portuguese", "brazilian", "portugues"}}, {"en,eng", {"english"}},
      {"es,spa,es-419,es-es", {"latin american spanish", "spanish", "castilian", "espanol"}}, {"fr,fre,fra", {"french", "francais"}},
      {"de,ger,deu", {"german"}}, {"it,ita", {"italian"}}, {"nl,dut,nld", {"dutch"}}, {"pl,pol", {"polish"}}, {"sv,swe", {"swedish"}},
      {"no,nor,nob,nno", {"norwegian"}}, {"da,dan", {"danish"}}, {"fi,fin", {"finnish"}}, {"tr,tur", {"turkish"}}, {"ca,cat", {"catalan"}},
      {"ro,rum,ron", {"romanian"}}, {"hu,hun", {"hungarian"}}, {"cs,cze,ces", {"czech"}}, {"ja,jpn", {"japanese"}},
      {"zh,chi,zho,chs,cht", {"chinese", "mandarin", "cantonese"}}, {"ko,kor", {"korean"}}, {"ru,rus", {"russian"}}, {"uk,ukr", {"ukrainian"}},
      {"ar,ara", {"arabic"}}, {"he,heb", {"hebrew"}}, {"hi,hin", {"hindi"}}, {"el,gre,ell", {"greek"}}, {"th,tha", {"thai"}},
      {"vi,vie", {"vietnamese"}}, {"bg,bul", {"bulgarian"}}, {"hr,hrv", {"croatian"}}, {"et,est", {"estonian"}}, {"is,ice,isl", {"icelandic"}},
      {"lt,lit", {"lithuanian"}}, {"lv,lav", {"latvian"}}, {"sk,slo,slk", {"slovak"}}, {"sl,slv", {"slovenian"}}, {"id,ind", {"indonesian"}},
      {"ms,may,msa", {"malay"}}};
  for (const std::string& c : {code, code.substr(0, code.find('-'))})
    for (auto& e : k) {
      const std::string list = std::string(",") + e.codes + ",";
      if (!c.empty() && list.find("," + c + ",") != std::string::npos) return e.names;
    }
  return nullptr;
}
// What the title says beyond its language, once: "" (nothing more), or the rest; `brackets` true
// when the rest was in brackets ("Portuguese (Brazil)")
std::string title_beyond_language(const std::string& title, const std::string& shown, const std::string& code, bool& brackets) {
  brackets = false;
  std::string l;
  // accents off the shown name's few letters a title may spell without them ("Português", "Español")
  auto plain = [](std::string w) {
    const char* from[] = {"\xc3\xaa", "\xc3\xb1", "\xc3\xa7", "\xc3\xa9", "\xc3\xa1", "\xc3\xad", "\xc3\xb3", "\xc3\xba", "\xc3\xa3", "\xc3\xb5", "\xc3\xa2", "\xc3\xb4", "\xc3\xbc", "\xc3\xb6", "\xc3\xa4"};
    const char* to[] = {"e", "n", "c", "e", "a", "i", "o", "u", "a", "o", "a", "o", "u", "o", "a"};
    for (size_t i = 0; i < sizeof from / sizeof *from; ++i)
      for (size_t at; (at = w.find(from[i])) != std::string::npos;) w.replace(at, std::strlen(from[i]), to[i]);
    return w;
  };
  // (1.5, QA) separators of more than one byte, as release titles write them ("English – SDH",
  // "Français — Forcés", "Polski · napisy"): read as the ASCII ones, so neither they nor a dash
  // before the language ("- English -") reach the menu
  std::string t = title;
  for (const char* wide : {"\xe2\x80\x93", "\xe2\x80\x94", "\xc2\xb7", "\xe2\x80\xa2"})
    for (size_t at; (at = t.find(wide)) != std::string::npos;) t.replace(at, std::strlen(wide), "-");
  {
    size_t a = 0;
    while (a < t.size() && (t[a] == ' ' || t[a] == '-' || t[a] == '_' || t[a] == '|')) ++a;
    t.erase(0, a);
  }
  l = lower(t);
  std::vector<std::string> words = {plain(lower(shown))};
  if (const auto* en = english_names(code))
    for (int i = 0; i < 4 && en[i]; ++i) words.push_back(en[i]);
  std::sort(words.begin(), words.end(), [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
  const std::string lp = plain(l);
  size_t cut = 0;
  for (auto& w : words)
    if (!w.empty() && lp.rfind(w, 0) == 0 && (lp.size() == w.size() || !std::isalpha((unsigned char)lp[w.size()]))) { cut = w.size(); break; }
  if (cut == 0) return title;  // (the title does not start with its language: as it is)
  // the same letters in the title as written (plain() only drops accents' second bytes)
  size_t at = 0;
  for (size_t k = 0, n = 0; k < t.size() && n < cut; ++k) { at = k + 1; if (((unsigned char)t[k] & 0xC0) != 0x80) ++n; }
  std::string rest = t.substr(std::min(at, t.size()));
  // ("- English -": the language said again at the end, after its own dash)
  for (auto& w : words) {
    const std::string pr = plain(lower(rest));
    const size_t e = pr.size() >= w.size() ? pr.size() - w.size() : std::string::npos;
    if (!w.empty() && e != std::string::npos && pr.compare(e, w.size(), w) == 0 && (e == 0 || !std::isalpha((unsigned char)pr[e - 1]))) { rest.erase(e); break; }
  }
  auto sep = [](char c) { return c == ' ' || c == '-' || c == '_' || c == ':' || c == '|' || c == ',' || c == '.' || c == '/'; };
  while (!rest.empty() && sep(rest.front())) rest.erase(rest.begin());
  while (!rest.empty() && sep(rest.back())) rest.pop_back();
  if (rest.size() >= 2 && ((rest.front() == '(' && rest.back() == ')') || (rest.front() == '[' && rest.back() == ']'))) {
    rest = rest.substr(1, rest.size() - 2);
    brackets = true;
  }
  return rest;
}

// (1.5, 9/12) A track's region, said once and in words: "Français (CA) (Canada)" (a title "French
// (Canada)" beside the tag's "CA") is "Français (Canada)"; "Español (419) · Latin American" is
// "Español (Latinoamérica)". The region in the language's own words, as its name is; the title's
// words that only say the region again (English or the language's own) are not repeated, and a
// title that says it where the tag does not ("spa", "Latin American") gives it
struct RegionWord { const char* lang; const char* codes; const char* word; const char* said; };
const RegionWord kRegions[] = {
    {"pt", "br", "Brasil", "brazil,brazilian,brasil,brasileiro,brasileira,br,ptbr,pt-br"},
    {"pt", "pt", "Portugal", "portugal,european,europeu,europeia,europe,pt,pt-pt"},
    {"es", "419,la,lat", "Latinoamérica", "latin american,latin america,latinoamerica,latinoamericano,latino,latam,lat,la,es-la,es-419"},
    {"es", "mx", "México", "mexico,mexican,mexicano,mx"},
    {"es", "es", "España", "spain,european,castilian,castellano,espana,europe,es-es"},
    {"fr", "ca", "Canada", "canada,canadian,canadien,canadienne,quebec,quebecois,qc,ca,fr-ca"},
    {"fr", "fr", "France", "france,european,parisian,europe,fr-fr"},
    {"fr", "be", "Belgique", "belgium,belgian,belgique"},
    {"fr", "ch", "Suisse", "switzerland,swiss,suisse"},
    {"en", "us", "US", "us,usa,american,america,united states,en-us"},
    {"en", "gb,uk", "UK", "uk,gb,british,england,english uk,en-gb"},
    {"en", "au", "Australia", "australia,australian"},
    {"en", "ca", "Canada", "canada,canadian"},
    {"de", "de", "Deutschland", "germany,deutschland"},
    {"de", "at", "Österreich", "austria,austrian,osterreich"},
    {"de", "ch", "Schweiz", "switzerland,swiss,schweiz"},
    {"nl", "nl", "Nederland", "netherlands,nederland,holland"},
    {"nl", "be", "België", "belgium,flemish,vlaams,belgie"},
};
// the base of a tag ("pt" for "pt-BR", "por", "pob") as kLangs knows it, and its region or script
std::string tag_base(const std::string& code) {
  const std::string b = code.substr(0, code.find('-'));
  if (b == "pob") return "pt";
  if (b == "chs" || b == "cht") return "zh";
  for (const auto& l : kLangs) {
    const std::string list = std::string(",") + l.codes + ",";
    if (list.find("," + b + ",") != std::string::npos) return list.substr(1, list.find(',', 1) - 1);
  }
  return b;
}
const RegionWord* region_by_code(const std::string& base, const std::string& region) {
  for (const auto& r : kRegions) {
    if (base != r.lang) continue;
    const std::string list = std::string(",") + r.codes + ",";
    if (list.find("," + region + ",") != std::string::npos) return &r;
  }
  return nullptr;
}
std::string plain_lower(std::string w) {
  w = lower(w);
  const char* from[] = {"\xc3\xaa", "\xc3\xb1", "\xc3\xa7", "\xc3\xa9", "\xc3\xa1", "\xc3\xad", "\xc3\xb3", "\xc3\xba", "\xc3\xa3", "\xc3\xb5", "\xc3\xa2", "\xc3\xb4", "\xc3\xbc", "\xc3\xb6", "\xc3\xa4", "\xc3\x89", "\xc3\x81", "\xc3\x93"};
  const char* to[] = {"e", "n", "c", "e", "a", "i", "o", "u", "a", "o", "a", "o", "u", "o", "a", "e", "a", "o"};
  for (size_t i = 0; i < sizeof from / sizeof *from; ++i)
    for (size_t at; (at = w.find(from[i])) != std::string::npos;) w.replace(at, std::strlen(from[i]), to[i]);
  for (char& c : w) if (c == '_' || c == '.') c = ' ';
  return w;
}
// the region a title's rest names ("Brazil", "Latin American", "European", "Canadian French"), for
// this language: its words without the language's own names and the brackets
const RegionWord* region_by_words(const std::string& base, const std::string& rest) {
  std::string r = " " + plain_lower(rest) + " ";
  for (char& c : r) if (c == '(' || c == ')' || c == '[' || c == ']' || c == '-' || c == ',' || c == '|' || c == ':') c = ' ';
  // a word that is the region and the language at once ("Castilian", "Brazilian"): as it is first
  {
    std::string whole;
    for (char ch : r) if (ch != ' ' || (!whole.empty() && whole.back() != ' ')) whole += ch;
    while (!whole.empty() && whole.back() == ' ') whole.pop_back();
    for (const auto& g : kRegions) {
      if (base != g.lang) continue;
      const std::string list = std::string(",") + g.said + ",";
      if (!whole.empty() && list.find("," + whole + ",") != std::string::npos) return &g;
    }
    if (base == "pt" && (whole == "brazilian portuguese" || whole == "portuguese brazilian")) for (const auto& g : kRegions) if (std::string(g.codes) == "br") return &g;
    if (base == "es" && whole == "latin american spanish") for (const auto& g : kRegions) if (std::string(g.codes).rfind("419", 0) == 0) return &g;
  }
  std::vector<std::string> drop;
  if (const auto* en = english_names(base)) for (int i = 0; i < 4 && en[i]; ++i) drop.push_back(en[i]);
  if (const std::string own = lang_name(base); !own.empty()) drop.push_back(plain_lower(own));
  for (const std::string& d : drop)
    for (size_t at; (at = r.find(" " + d + " ")) != std::string::npos;) r.replace(at, d.size() + 2, " ");
  std::string c;
  for (char ch : r) if (ch != ' ' || (!c.empty() && c.back() != ' ')) c += ch;
  while (!c.empty() && c.back() == ' ') c.pop_back();
  r = c;
  if (r.empty()) return nullptr;
  for (const auto& g : kRegions) {
    if (base != g.lang) continue;
    std::string list = g.said;
    for (size_t st = 0; st <= list.size();) {
      size_t e = list.find(',', st);
      if (e == std::string::npos) e = list.size();
      if (list.compare(st, e - st, r) == 0) return &g;
      st = e + 1;
    }
  }
  return nullptr;
}

// (1.5, 9/12) the language Cue read in a track (track_lang::read), or its tag as the file says it
std::string seen_tag(const Track& t) { return t.lang_seen.empty() ? t.lang : t.lang_seen; }
std::string name_of_tag(const std::string& tag) {
  std::string n = lang_name(tag);
  if (n.empty() && tag.find_first_of("-_") != std::string::npos) n = lang_name(tag.substr(0, tag.find_first_of("-_")));
  return n;
}
// an external track's title that is only its file's name (the engine's): it says nothing more
bool title_is_file(const Track& t) {
  if (!t.external || t.external_file.empty() || t.title.empty()) return false;
  const size_t s = t.external_file.find_last_of("/\\");
  return lower(s == std::string::npos ? t.external_file : t.external_file.substr(s + 1)) == lower(t.title);
}

// The region a track says (its tag, or its title's words when the tag has none): "br", "419", "ca"...
// or "" (none, or Chinese, whose script is part of its name)
std::string said_region(const Track& t) {
  std::string code=lower(seen_tag(t));std::replace(code.begin(),code.end(),'_','-');
  const std::string base=tag_base(code);
  if(base=="zh")return {};
  std::string region=code.find('-')!=std::string::npos?code.substr(code.find('-')+1):std::string();
  if(code=="pob")region="br";
  if(const RegionWord* rw=region_by_code(base,region))return std::string(rw->codes).substr(0,std::string(rw->codes).find(','));
  if(!region.empty())return region;
  if(!t.title.empty())if(const RegionWord* said=region_by_words(base,t.title))return std::string(said->codes).substr(0,std::string(said->codes).find(','));
  return {};
}
// show_region: say the region (the file has the same language from two regions, or it is the
// person's language from another region: "Português (Portugal)" to someone in Brazil)
std::string subtitle_label(const Track& t,size_t ordinal,bool show_region) {
  std::string code=lower(seen_tag(t));std::replace(code.begin(),code.end(),'_','-');
  std::string name=lang_name(code);
  size_t dash=code.find('-');
  if(name.empty()&&dash!=std::string::npos)name=lang_name(code.substr(0,dash));
  const std::string base=tag_base(code);
  std::string region=dash!=std::string::npos?code.substr(dash+1):std::string();
  if(code=="pob")region="br";
  if(code=="chs")region="hans";
  if(code=="cht")region="hant";
  // Chinese: the script is part of the name ("chinês simplificado"), never "(HANS)"
  bool named_region=false;
  if(!name.empty()&&base=="zh"&&!region.empty()) {
    if(region=="hans"||region=="cn"||region=="sg"||region.rfind("hans",0)==0) { name=tr(str::lang_zh_hans); named_region=true; }
    else if(region=="hant"||region=="tw"||region=="hk"||region=="mo"||region.rfind("hant",0)==0) { name=tr(str::lang_zh_hant); named_region=true; }
  }
  const RegionWord* rw=named_region?nullptr:region_by_code(base,region);
  std::string title=t.title, normalized=lower(title);
  bool useful=!title.empty()&&normalized.find("http")==std::string::npos&&normalized.find("www.")==std::string::npos;
  for(const char* generic:{"srt","ass","ssa","pgs","sup","subrip","vobsub","hdmv_pgs_subtitle"})if(normalized==generic||normalized=="["+std::string(generic)+"]")useful=false;
  if(normalized.starts_with("track ")||normalized.starts_with("faixa "))useful=false;
  if(!name.empty()&&title_is_file(t))useful=false;  // ("filme.pt-BR.srt": its language is its name)
  if(name.empty()) {
    if(useful)name=title;
    else if(!code.empty()&&code!="und")name=t.lang;
    else name=i18n::format(str::track_n,{{"n",std::to_string(ordinal)}});
  } else {
    // Qualifiers precede long authored titles, so ellipsis cannot hide accessibility flags.
    // (1.5, 8/12) the title's own words beyond its language: "English (SDH)" says SDH, not English twice
    bool brackets=false;
    // (a title that says the region where the tag does not: "Castilian", "Brazilian Portuguese")
    if(!rw&&region.empty()&&!named_region&&useful)rw=region_by_words(base,title);
    std::string rest=useful?title_beyond_language(title,lang_name(base.empty()?code:base).empty()?name:lang_name(base),code,brackets):std::string();
    // a title that is only its language's name in words ("Brazilian", "Latin American", "Castilian"):
    // its region, said by the name; one that says the tag's own region again, said once
    if(!rest.empty()&&named_region) {
      const std::string pr=plain_lower(rest);
      for(const char* w:{"traditional","simplified","tradicional","simplificado","cht","chs","hant","hans","taiwan","hong kong","mainland"})if(pr==w)rest.clear();
    }
    if(!rest.empty()) {
      const RegionWord* said=region_by_words(base,rest);
      if(!said&&useful&&rest==title) said=region_by_words(base,title);
      if(said&&(!rw||rw==said||std::strcmp(rw->word,said->word)==0)) { if(!rw&&region.empty()&&!named_region)rw=said; if(rw==said||!rw)rest.clear(); }
      else if(said&&rw) {
        // ("European" beside "es-ES" and "fr-FR": the same thing said in another way)
        if(plain_lower(rest)=="european"||plain_lower(rest)=="europe")rest.clear();
      }
    }
    if(!show_region){}
    else if(rw)name+=" ("+std::string(rw->word)+")";
    else if(!region.empty()&&!named_region) {
      std::string up=region;for(auto& c:up)c=(char)std::toupper((unsigned char)c);
      name+=" ("+up+")";
    }
    std::string rl=lower(rest);
    const bool sdh=t.hearing_impaired||rl=="sdh"||rl=="cc"||rl=="hi"||rl=="hearing impaired";
    const bool forced=t.forced||rl=="forced"||rl=="forcada"||rl=="for\xc3\xa7" "ada"||rl=="forc\xc3\xa9s"||rl=="forc\xc3\xa9"||rl=="forzados"||rl=="forzado"||rl=="erzwungen";
    if(rl=="sdh"||rl=="cc"||rl=="hi"||rl=="hearing impaired"||rl=="forced"||rl=="forcada"||rl=="for\xc3\xa7" "ada"||rl=="forc\xc3\xa9s"||rl=="forc\xc3\xa9"||rl=="forzados"||rl=="forzado"||rl=="erzwungen")rest.clear();
    if(forced)name+=" · "+std::string(tr(str::track_forced));
    if(sdh)name+=" · "+std::string(tr(str::track_sdh));
    if(!rest.empty()&&lower(rest)!=lower(name))name+=brackets?" ("+rest+")":" · "+rest;
    return name;
  }
  if(t.forced)name+=" · "+std::string(tr(str::track_forced));
  if(t.hearing_impaired&&lower(name)!="sdh")name+=" · "+std::string(tr(str::track_sdh));
  return name;
}
}
std::vector<std::string> track_labels(const std::vector<Track>& tracks) {
  std::vector<std::string> labels;labels.reserve(tracks.size());
  std::unordered_map<std::string,size_t> counts,seen;
  // (1.5, 9/12) the region only where it tells two tracks apart, or where the person's own language
  // comes from another region than theirs (their language as Cue speaks it: "pt-BR")
  std::vector<std::string> base(tracks.size()),region(tracks.size());
  for(size_t i=0;i<tracks.size();++i)if(tracks[i].type=="sub") {
    std::string code=lower(seen_tag(tracks[i]));std::replace(code.begin(),code.end(),'_','-');
    base[i]=tag_base(code);region[i]=said_region(tracks[i]);
  }
  std::string mine=lower(i18n::tag(i18n::language()));
  const std::string mine_base=tag_base(mine),mine_region=mine.find('-')!=std::string::npos?mine.substr(mine.find('-')+1):std::string();
  for(size_t i=0;i<tracks.size();++i) {
    bool show=false;
    if(tracks[i].type=="sub"&&!region[i].empty()) {
      for(size_t j=0;j<tracks.size()&&!show;++j)if(j!=i&&tracks[j].type=="sub"&&base[j]==base[i]&&!region[j].empty()&&region[j]!=region[i])show=true;
      if(base[i]==mine_base&&!mine_region.empty()&&region[i]!=mine_region)show=true;
    }
    labels.push_back(tracks[i].type=="sub"?subtitle_label(tracks[i],i+1,show):track_label(tracks[i],tracks));
    ++counts[labels.back()];
  }
  // (two tracks the same but for a region only one of them says, "Français (CA)" and "Français":
  // the region tells them apart, not a number)
  {
    bool again=false;
    for(size_t i=0;i<tracks.size();++i)
      if(tracks[i].type=="sub"&&!region[i].empty()&&counts[labels[i]]>1) {
        const std::string named=subtitle_label(tracks[i],i+1,true);
        if(named!=labels[i]) { labels[i]=named; again=true; }
      }
    if(again) { counts.clear(); for(const auto& l:labels)++counts[l]; }
  }
  for(auto& label:labels)if(counts[label]>1) {auto original=label;label+=" "+std::to_string(++seen[original]);}
  return labels;
}

std::string track_label(const Track& t, const std::vector<Track>& all) {
  if(t.type=="sub") {
    auto labels=track_labels(all);
    for(size_t i=0;i<all.size();++i)if(all[i].id==t.id)return labels[i];
    return subtitle_label(t,1,false);
  }
  std::string name = name_of_tag(seen_tag(t));
  // (1.4.1) without a title, the name the file keeps for the track (see Track::name): "Microfone"
  // instead of "faixa 2"
  const std::string& own = t.title.empty() ? t.name : t.title;
  bool title_ok = !own.empty() && !technical(own);
  if (name.empty()) name = title_ok ? own : "";
  if (name.empty()) {
    int n = 1;
    for (auto& o : all) { if (o.id == t.id) break; ++n; }
    name = i18n::format(str::track_n, {{"n", std::to_string(n)}});
  } else if (name_of_tag(seen_tag(t)).empty()) {
    // (1.4.1) named by its title: a number only where two tracks have the same name. ("und", the
    // language of none, counted every titled track as the same language: "Game 1", "Mic 2")
    int same = 0, idx = 0;
    for (auto& o : all) {
      const std::string& oo = o.title.empty() ? o.name : o.title;
      if (name_of_tag(seen_tag(o)).empty() && lower(oo) == lower(own)) { ++same; if (o.id == t.id) idx = same; }
    }
    if (same > 1) name += " " + std::to_string(idx);
  } else {
    // same language twice: tell them apart without jargon
    int same = 0, idx = 0;
    for (auto& o : all) {
      if (name_of_tag(seen_tag(o)) == name_of_tag(seen_tag(t)) && !seen_tag(t).empty()) { ++same; if (o.id == t.id) idx = same; }
    }
    if (same > 1) {
      if (title_ok && lower(own) != lower(name)) name += " · " + lower(own);
      else name += " " + std::to_string(idx);
    }
  }
  if (t.forced && t.type == "sub") name += std::string(" · ") + tr(str::track_forced);
  return name;
}
