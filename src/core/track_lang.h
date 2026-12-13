// Which subtitle languages the engine looks for first when a film opens (mpv's "slang"), in the
// person's order: (until 1.5, 9/12, the language they last picked by hand), Cue's own language (the one in Settings,
// or Windows' when it follows Windows), the region Windows is set to, and English last. Each one
// with the names films use for it: "pt-BR", "pob", "pt", "por" for Brazilian Portuguese, since a
// track may be tagged with any of them. (1.4.2, 24/11: it used to put Portuguese before English
// for everyone, and to ignore the language chosen in Cue.)
#pragma once
#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

#include "model.h"

namespace track_lang {

struct Map { const char* two; const char* three; const char* three_b; };
inline constexpr Map kMaps[] = {
    {"pt", "por", nullptr}, {"en", "eng", nullptr}, {"es", "spa", nullptr}, {"fr", "fra", "fre"}, {"de", "deu", "ger"},
    {"zh", "zho", "chi"},   {"ru", "rus", nullptr}, {"ja", "jpn", nullptr}, {"it", "ita", nullptr}, {"ko", "kor", nullptr},
    {"nl", "nld", "dut"},   {"pl", "pol", nullptr}, {"tr", "tur", nullptr}, {"sv", "swe", nullptr}, {"da", "dan", nullptr},
    {"nb", "nob", "nor"},   {"no", "nor", nullptr}, {"fi", "fin", nullptr}, {"cs", "ces", "cze"}, {"el", "ell", "gre"},
    {"he", "heb", nullptr}, {"ar", "ara", nullptr}, {"hi", "hin", nullptr}, {"uk", "ukr", nullptr}, {"hu", "hun", nullptr},
    {"ro", "ron", "rum"},   {"id", "ind", nullptr}, {"vi", "vie", nullptr}, {"th", "tha", nullptr}, {"ca", "cat", nullptr},
    {"hr", "hrv", nullptr}, {"sr", "srp", nullptr}, {"bg", "bul", nullptr}, {"sk", "slk", "slo"}, {"ms", "msa", "may"}};

// The language itself, whatever its spelling: "pt" for "pt-BR", "pob", "por" and "Portuguese"'s "pt"
inline std::string base(const std::string& tag) {
  std::string low;
  for (char c : tag) low += (char)std::tolower((unsigned char)(c == '_' ? '-' : c));
  std::string b = low.substr(0, low.find('-'));
  if (b == "pob") return "pt";
  if (b == "chs" || b == "cht") return "zh";
  for (const Map& m : kMaps)
    if (b == m.two || b == m.three || (m.three_b && b == m.three_b)) return m.two;
  return b;
}

// A language tag ("pt-BR", "fr", "zh-Hans", "por") and the other names films give it.
inline std::vector<std::string> names(const std::string& tag) {
  std::vector<std::string> out;
  if (tag.empty()) return out;
  std::string low;
  for (char c : tag) low += (char)std::tolower((unsigned char)(c == '_' ? '-' : c));
  std::string base = low.substr(0, low.find('-'));
  if (base == "pob") base = "pt";
  out.push_back(tag);
  // the region's own codes first (Brazil's Portuguese is not Portugal's)
  if (low == "pt-br" || low == "pob") out.insert(out.end(), {"pt-BR", "pob"});
  if (low == "pt-pt") out.push_back("pt-PT");
  if (low == "zh-hans" || low == "zh-cn" || low == "zh-sg" || low == "chs") out.insert(out.end(), {"zh-Hans", "zh-CN", "chs"});
  if (low == "zh-hant" || low == "zh-tw" || low == "zh-hk" || low == "cht") out.insert(out.end(), {"zh-Hant", "zh-TW", "cht"});
  if (low == "es-419" || low == "es-mx") out.insert(out.end(), {"es-419", "es-MX"});
  for (const Map& m : kMaps)
    if (base == m.two || base == m.three || (m.three_b && base == m.three_b)) {
      out.push_back(m.two);
      out.push_back(m.three);
      if (m.three_b) out.push_back(m.three_b);
      break;
    }
  if (out.size() == 1 && base != low) out.push_back(base);
  return out;
}

// The whole order, each name once ("picked" may be empty: nothing picked by hand yet).
inline std::string order(const std::string& picked, const std::string& cue_language, const std::string& windows_region) {
  std::vector<std::string> all;
  auto add = [&](const std::string& tag) {
    for (const std::string& n : names(tag)) {
      bool seen = false;
      for (const std::string& a : all) {
        if (a.size() != n.size()) continue;
        bool same = true;
        for (size_t i = 0; i < a.size() && same; ++i) same = std::tolower((unsigned char)a[i]) == std::tolower((unsigned char)n[i]);
        seen |= same;
      }
      if (!seen) all.push_back(n);
    }
  };
  add(picked);
  add(cue_language);
  add(windows_region);
  add("en");
  std::string s;
  for (const std::string& a : all) s += (s.empty() ? "" : ",") + a;
  return s;
}

// A name in the order ("pt-BR", "pob", "pt", "eng"...) and a track's language: the same one. A
// name with its region ("pt-BR", "pob") wants that region; one without takes any ("pt": pt-PT too)
inline bool matches(const std::string& name, const std::string& track) {
  if (track.empty() || name.empty()) return false;
  auto low = [](std::string x) { for (char& c : x) c = (char)std::tolower((unsigned char)(c == '_' ? '-' : c)); return x; };
  const std::string n = low(name), t = low(track);
  if (n == t) return true;
  const bool regional = n.find('-') != std::string::npos || n == "pob" || n == "chs" || n == "cht";
  if (regional) {
    // pt-BR and pob are one; zh-Hans, zh-CN and chs are one
    auto region = [&](const std::string& x) {
      if (x == "pob" || x == "pt-br") return std::string("pt-br");
      if (x == "chs" || x == "zh-hans" || x == "zh-cn" || x == "zh-sg") return std::string("zh-hans");
      if (x == "cht" || x == "zh-hant" || x == "zh-tw" || x == "zh-hk") return std::string("zh-hant");
      return x;
    };
    return region(n) == region(t);
  }
  return base(n) == base(t);
}

// ── what a track is in (1.5, 9/12) ─────────────────────────────────────────────────
// Biel, 9/12: "o Cue está colocando minhas legendas em espanhol. Quero que a escolha seja
// confiável". A track says its language in its tag ("por", "pt-BR", "und", or wrong), its title
// ("Português (Brasil)", "Brazilian", "PT-BR"), a file beside the film in its name
// ("filme.pt-BR.srt", "filme.portugues.srt", "filme.pt.forced.srt"), and in its words
// (text_lang.h). read() takes them in that order of trust: a file's own name first (the engine
// guesses from it too, and took "cue" and "hi" for languages), then the tag and the title
// together; when they disagree, the title (written by a person) and a doubt, settled by the words.

namespace detail {
inline std::string lower_ascii(std::string x) {
  for (char& c : x) c = (char)std::tolower((unsigned char)(c == '_' ? '-' : c));
  return x;
}
// lowercase without the accents Latin languages put on their names ("Português" -> "portugues")
inline std::string plain(const std::string& w) {
  std::string o;
  for (size_t i = 0; i < w.size(); ++i) {
    const unsigned char c = (unsigned char)w[i];
    if (c == 0xC3 && i + 1 < w.size()) {
      const unsigned char d = (unsigned char)w[i + 1] | 0x20;  // (upper and lower of Latin-1 alike)
      static const char* map = "aaaaaaaceeeeiiii_nooooo_ouuuuy_";  // C3 A0..BE, lowercase
      if (d >= 0xA0 && d <= 0xBE && map[d - 0xA0] != '_') { o += map[d - 0xA0]; ++i; continue; }
    }
    o += (char)std::tolower(c);
  }
  return o;
}
inline std::vector<std::string> words(const std::string& text, bool keep_dash) {
  std::vector<std::string> out;
  std::string cur;
  for (char ch : plain(text)) {
    const unsigned char c = (unsigned char)ch;
    if (std::isalnum(c) || c >= 0x80 || (keep_dash && ch == '-' && !cur.empty())) cur += ch;
    else if (!cur.empty()) { out.push_back(cur); cur.clear(); }
  }
  if (!cur.empty()) out.push_back(cur);
  for (auto& w : out) while (!w.empty() && w.back() == '-') w.pop_back();
  return out;
}
// a language's names in words (English and its own), plain: "portuguese", "portugues"
struct Named { const char* tag; const char* words; };
inline constexpr Named kNamed[] = {
    {"pt", "portuguese,portugues,portugues-br,portugues-pt,lusophone"},
    {"pt-BR", "brazilian,brasileiro,brasileira,brasil,brazil,ptbr,pt-br,pob,dublado,dublada,nacional"},
    {"pt-PT", "portugal,pt-pt,europeu,lusitano"},
    {"en", "english,ingles,anglais,englisch,ingles,eng"},
    {"es", "spanish,espanol,espanhol,castellano,castilian,espagnol,spanisch"},
    {"es-419", "latino,latinoamerica,latinoamericano,latam,es-419,es-la,es-mx,mexicano,mexican"},
    {"es-ES", "es-es,espana,castellano-es"},
    {"fr", "french,francais,frances,franzosisch,vf,vff,truefrench"},
    {"fr-CA", "canadian,canada,quebec,quebecois,vfq,fr-ca"},
    {"de", "german,deutsch,alemao,aleman,allemand"},
    {"it", "italian,italiano,italien"},
    {"ja", "japanese,japones,japonais,nihongo"},
    {"zh", "chinese,chines,chinois,mandarin,cantonese"},
    {"zh-Hans", "simplified,chs,zh-hans,zh-cn"},
    {"zh-Hant", "traditional,cht,zh-hant,zh-tw,zh-hk"},
    {"ko", "korean,coreano,coreen"},
    {"ru", "russian,russo,ruso,russe,russisch"},
    {"nl", "dutch,nederlands,holandes,flemish,vlaams"},
    {"pl", "polish,polski,polones"},
    {"tr", "turkish,turkce,turco"},
    {"sv", "swedish,svenska,sueco"},
    {"ar", "arabic,arabe"},
    {"he", "hebrew,hebraico,ivrit"},
    {"hi", "hindi"},
    {"el", "greek,grego,griego"},
    {"cs", "czech,cestina,tcheco"},
    {"hu", "hungarian,magyar,hungaro"},
    {"ro", "romanian,romana,romeno"},
    {"da", "danish,dansk,dinamarques"},
    {"fi", "finnish,suomi,finlandes"},
    {"nb", "norwegian,norsk,noruegues"},
    {"uk", "ukrainian,ucraniano"},
    {"th", "thai,tailandes"},
    {"vi", "vietnamese,vietnamita"},
    {"id", "indonesian,indonesio"},
};
inline bool in_list(const char* list, const std::string& w) {
  const std::string l = std::string(",") + list + ",";
  return !w.empty() && l.find("," + w + ",") != std::string::npos;
}
// a word that names a language (or its region): "brazilian" -> "pt-BR", "portugues" -> "pt"
inline std::string named(const std::string& w) {
  for (const Named& n : kNamed) if (in_list(n.words, w)) return n.tag;
  return {};
}
// a code as films and their files write it: "pt-br", "pob", "por", "pt", "eng" -> its tag; ""
// when it is not one (the junk the engine takes for one: "cue", "sdh", "cc", "forced")
inline std::string code_tag(const std::string& w0) {
  const std::string w = lower_ascii(w0);
  if (w.empty() || w == "und" || w == "mul" || w == "zxx" || w == "mis" || w == "qaa") return {};
  if (w == "pob" || w == "ptbr" || w == "pt-br") return "pt-BR";
  if (w == "pt-pt") return "pt-PT";
  if (w == "chs") return "zh-Hans";
  if (w == "cht") return "zh-Hant";
  const std::string b = w.substr(0, w.find('-'));
  for (const Map& m : kMaps)
    if (b == m.two || b == m.three || (m.three_b && b == m.three_b)) {
      if (w.find('-') == std::string::npos) return m.two;
      // a region or a script after it: "pt-BR", "es-419", "zh-Hant" (as tags write them)
      std::string r = w.substr(w.find('-') + 1);
      if (r.size() == 4) { r[0] = (char)std::toupper((unsigned char)r[0]); return std::string(m.two) + "-" + r; }
      for (char& c : r) c = (char)std::toupper((unsigned char)c);
      return std::string(m.two) + "-" + r;
    }
  return {};
}
inline std::string region_of(const std::string& tag) {
  const size_t d = tag.find('-');
  return d == std::string::npos ? std::string() : lower_ascii(tag.substr(d + 1));
}
// two readings of one language together: the region of the one that says it ("por" + "Brazilian")
inline std::string join(const std::string& a, const std::string& b) {
  if (a.empty()) return b;
  if (b.empty() || base(a) != base(b)) return a;
  return region_of(a).empty() ? b : a;
}
inline bool is_flag(const std::string& w, bool& forced, bool& sdh) {
  if (w == "forced" || w == "forcada" || w == "forcadas" || w == "forzados" || w == "forces" || w == "foreign" || w == "signs") { forced = true; return true; }
  if (w == "sdh" || w == "cc" || w == "hi" || w == "hoh" || w == "surdos" || w == "deaf") { sdh = true; return true; }
  if (w == "default" || w == "full" || w == "completa" || w == "complete" || w == "normal" || w == "cue" || w == "sync" || w == "synced" || w == "fixed")
    return true;
  return false;
}
}  // namespace detail

// The language a track's title names (and the flags it says): "Português (Brasil)" -> pt-BR,
// "Brazilian" -> pt-BR, "PT-BR" -> pt-BR, "English (SDH)" -> en and SDH, "Latin American" -> es-419.
// "" when the title names none (a release group's name, "Track 3")
inline std::string title_language(const std::string& title, bool* forced = nullptr, bool* sdh = nullptr, bool* commentary = nullptr,
                                  bool* says_europe = nullptr) {
  using namespace detail;
  std::string found;
  bool f = false, h = false, european = false;
  const std::vector<std::string> ws = words(title, true);
  for (size_t i = 0; i < ws.size(); ++i) {
    const std::string& w = ws[i];
    if (commentary && (w == "commentary" || w == "comentario" || w == "comentarios" || w == "commentaire" || w == "kommentar" || w == "audiodescricao" ||
                       w == "descriptive" || (w == "description" && i > 0 && ws[i - 1] == "audio")))
      *commentary = true;
    if (w == "hearing" || w == "impaired" || w == "closed") { h = true; continue; }
    if (w == "european" || w == "europe" || w == "europeu" || w == "europeia") { european = true; continue; }
    if (is_flag(w, f, h)) continue;
    std::string t = named(w);
    if (w == "latin" && i + 1 < ws.size() && (ws[i + 1] == "american" || ws[i + 1] == "america")) { t = "es-419"; ++i; }
    // a code as the title: "PT-BR", "POR", "EN" (a lone two-letter word only when it is the whole title)
    if (t.empty() && (w.size() >= 3 || ws.size() == 1)) t = code_tag(w);
    if (t.empty() && w == "pt" && i + 1 < ws.size() && ws[i + 1] == "br") t = "pt-BR";
    if (t.empty()) continue;
    if (found.empty()) found = t;
    else if (base(found) == base(t)) found = join(found, t);
    else if (region_of(t).empty() && region_of(found).empty()) return {};  // two languages: "English / Français"
  }
  // "European" says Europe's own Portuguese, Spanish or French; alone it says nothing
  if (european && region_of(found).empty()) {
    if (base(found) == "pt") found = "pt-PT";
    else if (base(found) == "es") found = "es-ES";
    else if (base(found) == "fr") found = "fr-FR";
  }
  if (says_europe) *says_europe = european;  // (alone: read() gives it to the tag's language)
  if (forced) *forced = f;
  if (sdh) *sdh = h;
  return found;
}

// The language a subtitle (or sound) file beside the film names in its file name, after the film's
// own name: "filme.pt-BR.srt", "filme.por.srt", "filme.portugues.srt", "Filme [PT-BR].srt",
// "filme.pt.forced.srt" (forced), "filme.pt-BR.hi.srt" (for the deaf), "filme.pt-br.cue.srt" (an
// old name Cue gave). "" when it names none. film: the film's path ("" when unknown)
inline std::string file_language(const std::string& file, const std::string& film, bool* forced = nullptr, bool* sdh = nullptr) {
  using namespace detail;
  auto stem = [](const std::string& p) {
    size_t s = p.find_last_of("/\\");
    std::string n = s == std::string::npos ? p : p.substr(s + 1);
    const size_t dot = n.rfind('.');
    if (dot != std::string::npos && n.size() - dot <= 5) n.resize(dot);
    return n;
  };
  std::string name = stem(file);
  const std::string own = stem(film);
  // what follows the film's own name (when the file begins with it); else the whole name
  if (!own.empty() && name.size() > own.size() && plain(name.substr(0, own.size())) == plain(own)) name = name.substr(own.size());
  std::vector<std::string> ws = words(name, true);
  bool f = false, h = false;
  std::string found;
  // from the end: the flags, then the language; the first other word ends it
  for (size_t k = ws.size(); k-- > 0;) {
    std::string w = ws[k];
    if (w == "hi") {
      // "hi" after a language is "for the deaf"; alone, Hindi
      const bool lang_before = k > 0 && (!code_tag(ws[k - 1]).empty() || !named(ws[k - 1]).empty() || ws[k - 1] == "br");
      if (lang_before) { h = true; continue; }
      found = "hi";
      break;
    }
    if (is_flag(w, f, h)) continue;
    std::string t = named(w);
    if (t.empty()) t = code_tag(w);
    if (w == "br" && k > 0 && (ws[k - 1] == "pt" || ws[k - 1] == "por")) { t = "pt-BR"; --k; }
    if (t.empty()) break;
    found = join(t, found);
    // a language and its region in two words ("portugues brasil"): one more
    if (k > 0) {
      std::string t2 = named(ws[k - 1]);
      if (t2.empty()) t2 = code_tag(ws[k - 1]);
      if (!t2.empty() && base(t2) == base(found)) { found = join(found, t2); --k; }
    }
    break;
  }
  if (forced) *forced = f;
  if (sdh) *sdh = h;
  return found;
}

// Reads every track's language (Track::lang_seen, lang_doubt, commentary) and the flags its title
// or file name says (forced, hearing_impaired). film: the film's path. Words read before
// (text_lang.h, kept per file) come in `heard`: "id:3:spa" or "file:<normalized path>" -> a tag.
// A sync's corrected copy (stands_for) is read as the track it stands for
template <class Heard>
inline void read(std::vector<Track>& tracks, const std::string& film, const Heard& heard_words) {
  using namespace detail;
  for (Track& t : tracks) {
    if (t.type != "sub" && t.type != "audio") continue;
    bool f = false, h = false, c = false;
    const std::string tag = code_tag(t.lang);
    std::string seen;
    bool doubt = false;
    if (t.stands_for.rfind("file:", 0) == 0) {
      // a sync's corrected copy of a file: the file's name says it (its own is Cue's: no language)
      seen = file_language(t.stands_for.substr(5), film, &f, &h);
      if (seen.empty()) seen = tag;
      if (seen.empty()) doubt = true;
    } else if (t.external && !t.external_file.empty() && t.stands_for.empty()) {
      seen = file_language(t.external_file, film, &f, &h);
      // (the engine's guess from the same name: only a real code, never "cue", "sdh", "hi")
      if (seen.empty() && t.lang != "hi") seen = tag;
      if (seen.empty()) doubt = t.type == "sub";
    } else {
      bool europe = false;
      std::string named_t = title_language(t.title.empty() ? t.name : t.title, &f, &h, &c, &europe);
      if (named_t.empty() && europe) {
        // "European" beside "por", "spa", "fre": Europe's own
        const std::string b = base(tag);
        named_t = b == "pt" ? "pt-PT" : b == "es" ? "es-ES" : b == "fr" ? "fr-FR" : std::string();
      }
      if (!tag.empty() && named_t.empty()) seen = tag;
      else if (tag.empty() && !named_t.empty()) seen = named_t;
      else if (!tag.empty() && !named_t.empty()) {
        if (base(tag) == base(named_t)) seen = join(tag, named_t);
        else { seen = named_t; doubt = true; }  // "spa" titled "Português": the title, until the words say
      } else doubt = t.type == "sub";
    }
    const std::string key = !t.stands_for.empty() ? t.stands_for : t.external ? "file:" + t.external_file : "id:" + std::to_string(t.id) + ":" + t.lang;
    if (const std::string w = heard_words(key, t); !w.empty()) { seen = w; doubt = false; }
    t.lang_seen = seen;
    t.lang_doubt = doubt;
    t.commentary = c;
    if (t.type == "sub") { t.forced = t.forced || f; t.hearing_impaired = t.hearing_impaired || h; }
  }
}
inline void read(std::vector<Track>& tracks, const std::string& film) {
  read(tracks, film, [](const std::string&, const Track&) { return std::string(); });
}

// ── whose language ──
// The person's languages: Cue's (Settings, or Windows' when it follows Windows), then the region
// Windows is set to. A track is theirs when it is the same language and its region is theirs or
// says none: for someone in Brazil "pt-BR", "pob", "por", "pt" are theirs and "pt-PT" is not (Biel,
// 9/12: Portugal's Portuguese "tratar como outra língua").
// 2: theirs with their own region, 1: theirs, naming no region, 0: not theirs
inline int mine_rank(const std::string& seen, const std::string& person) {
  if (seen.empty() || person.empty()) return 0;
  const std::string tag = detail::code_tag(seen).empty() ? seen : detail::code_tag(seen);
  const std::string me = detail::code_tag(person).empty() ? person : detail::code_tag(person);
  if (base(tag) != base(me)) return 0;
  const std::string r = detail::region_of(tag), mr = detail::region_of(me);
  if (r.empty()) return 1;
  if (mr.empty()) return 2;
  auto same = [](const std::string& a, const std::string& b) {
    auto g = [](const std::string& x) {
      if (x == "cn" || x == "sg" || x == "hans") return std::string("hans");
      if (x == "tw" || x == "hk" || x == "mo" || x == "hant") return std::string("hant");
      if (x == "419" || x == "mx" || x == "la" || x == "ar" || x == "co" || x == "cl" || x == "pe" || x == "us") return std::string("419");
      return x;
    };
    return g(a) == g(b);
  };
  return same(r, mr) ? 2 : 0;
}
// The person's languages in order: Cue's, and Windows' region. When the region is the same language
// told more closely (Cue in "es", Windows in Spain; Cue in "pt-BR", Windows in Portugal), the region
// goes first: Spain's Spanish before Latin America's for a Spaniard
inline std::vector<std::string> people(const std::string& cue, const std::string& region) {
  std::vector<std::string> v;
  if (!region.empty() && !cue.empty() && base(region) == base(cue) && !detail::region_of(region).empty() &&
      detail::region_of(region) != detail::region_of(cue))
    v = {region, cue};
  else {
    if (!cue.empty()) v.push_back(cue);
    if (!region.empty() && region != cue) v.push_back(region);
  }
  return v;
}
inline int mine_rank(const std::string& seen, const std::vector<std::string>& people) {
  for (const std::string& p : people) if (int r = mine_rank(seen, p)) return r;
  return 0;
}

// ── the sound a film opens with (Biel, 9/12: "o filme já abre com o áudio em português, quando o
// filme tiver") ──
// Nothing chosen by hand for the file or its series: a sound in the person's language (their own
// region's first, a dub flagged as default before another), never a commentary; else the one the
// file flags as default (its original, as a rule), else the first that is not a commentary.
inline int64_t choose_audio(const std::vector<Track>& audios, const std::vector<std::string>& mine) {
  if (audios.empty()) return 0;
  int64_t best = 0;
  int score = -1;
  for (const Track& t : audios) {
    if (t.commentary) continue;
    const int r = mine_rank(t.lang_seen, mine.empty() ? std::string() : mine.front());
    if (!r) continue;
    const int s = r * 2 + (t.is_default ? 1 : 0);
    if (s > score) { score = s; best = t.id; }
  }
  // (Cue's language first; the region's when Cue's has no sound)
  for (size_t m = 1; !best && m < mine.size(); ++m)
    for (const Track& t : audios) if (!t.commentary && mine_rank(t.lang_seen, mine[m])) { best = t.id; break; }
  if (best) return best;
  for (const Track& t : audios) if (!t.commentary && t.is_default) return t.id;
  for (const Track& t : audios) if (!t.commentary) return t.id;
  return audios.front().id;
}
// The sound is heard in the person's language: its language, or, naming none, the file's name says
// so ("Dublado", "Nacional": sub_fetch::name_says_mine, passed in as `name_says_mine`)
inline bool heard_mine(const std::string& heard_seen, const std::vector<std::string>& mine, bool name_says_mine) {
  if (heard_seen.empty()) return name_says_mine;
  return mine_rank(heard_seen, mine) > 0;
}

// ── the subtitle a film opens with ──
// (24/11, Biel: "a legenda deve vir ligada, a menos que o filme seja dublado ou no idioma da
// pessoa"; 9/12: "com o áudio em português, só as forçadas")
//  * heard in the person's language: a forced track in it (signs, a line in another tongue), else none
//  * otherwise: the person's language (their region's first, then one naming none; plain before for
//    the deaf; a track whose title and tag disagree after the sure ones), then English, then the one
//    the file flags as default; else none (no random first track: Turkish, Spanish...)
// 0: none
inline int64_t choose_sub(const std::vector<Track>& subs, bool heard_mine_, const std::vector<std::string>& mine) {
  if (subs.empty()) return 0;
  auto best_in = [&](auto&& rank_of, bool forced, bool sdh_pass) -> int64_t {
    int64_t best = 0;
    int score = 0;
    for (const Track& t : subs) {
      if (t.forced != forced || (!forced && t.hearing_impaired != sdh_pass)) continue;
      const int r = rank_of(t);
      if (r <= 0) continue;
      const int s = r * 2 + (t.lang_doubt ? 0 : 1);
      if (s > score) { score = s; best = t.id; }
    }
    return best;
  };
  for (const std::string& m : mine) {
    auto mine_of = [&](const Track& t) { return mine_rank(t.lang_seen, m); };
    if (heard_mine_) { if (int64_t id = best_in(mine_of, true, false)) return id; continue; }
    for (int pass = 0; pass < 2; ++pass) if (int64_t id = best_in(mine_of, false, pass == 1)) return id;
  }
  if (heard_mine_) return 0;
  auto english = [&](const Track& t) { return base(t.lang_seen) == "en" ? 1 : 0; };
  for (int pass = 0; pass < 2; ++pass) if (int64_t id = best_in(english, false, pass == 1)) return id;
  for (const Track& t : subs) if (!t.forced && t.is_default) return t.id;
  return 0;
}
// Subtitles turned on by hand (the S key, the menu's switch, the phone) with none chosen: the
// person's language, then English, then the file's default, then the first full one; forced ones last
inline int64_t choose_on(const std::vector<Track>& subs, const std::vector<std::string>& mine) {
  if (int64_t id = choose_sub(subs, false, mine)) return id;
  for (const Track& t : subs) if (!t.forced) return t.id;
  return subs.empty() ? 0 : subs.front().id;
}
// A language chosen by hand in an episode, for the next ones of the series: the track in that
// language (its kind first: plain, forced, for the deaf). lang "" with kind -1: none
inline int64_t choose_like(const std::vector<Track>& subs, const std::string& lang, int kind) {
  if (lang.empty()) return 0;
  int64_t any = 0;
  for (const Track& t : subs) {
    if (mine_rank(t.lang_seen, lang) != 2 && !(detail::region_of(lang).empty() && mine_rank(t.lang_seen, lang))) continue;
    const int k = t.forced ? 1 : t.hearing_impaired ? 2 : 0;
    if (k == kind) return t.id;
    if (!any && k != 1) any = t.id;
  }
  return any;
}
inline int64_t choose_audio_like(const std::vector<Track>& audios, const std::string& lang) {
  if (lang.empty()) return 0;
  for (const Track& t : audios) if (!t.commentary && mine_rank(t.lang_seen, lang) == 2) return t.id;
  for (const Track& t : audios) if (!t.commentary && mine_rank(t.lang_seen, lang)) return t.id;
  return 0;
}
// a sub's kind, as choose_like keeps it
inline int sub_kind_of(const Track& t) { return t.forced ? 1 : t.hearing_impaired ? 2 : 0; }

// The subtitle an episode opens with by its series' choice: the track in the language chosen in
// another episode, 0 for "none" chosen there, -1 when the series' choice says nothing for this one
// (no choice, or its language is not among these tracks: then Cue's own, auto_subs)
inline int64_t series_sub(bool has_sub, const std::string& slang, int skind, const std::vector<Track>& subs) {
  if (!has_sub) return -1;
  if (slang.empty()) return 0;
  const int64_t id = choose_like(subs, slang, skind);
  return id > 0 ? id : -1;
}

// (1.5, QA; Biel's A, 9/12) The subtitle switch turned by the person, wherever: the S key, the
// menu's switch, the phone's. It is their choice, as a row of the menu, for the film and the next
// episodes of its series, on and off (S hid the subtitle and the next episode, opened by the
// queue, had it again; S turned on over a "none" chosen in the menu was forgotten at the next
// opening). What it does:
//  * on with nothing on: the person's language (choose_on), selected, and theirs once on
//  * on with a track hidden: that track, theirs
//  * off: the film keeps its track, hidden; its series, "none"
struct SwitchTurn {
  int64_t select = -1;       // a track to select (-1: none to select)
  int64_t theirs = -1;       // the track that becomes the person's choice (-1: none)
  bool series_none = false;  // the series' choice becomes "none"
};
inline SwitchTurn switch_turn(bool on, int64_t shown, const std::vector<Track>& subs, const std::vector<std::string>& mine) {
  SwitchTurn t;
  if (subs.empty()) return t;
  if (!on) { t.series_none = true; return t; }
  if (shown > 0) { t.theirs = shown; return t; }
  const int64_t id = choose_on(subs, mine);
  if (id > 0) t.select = t.theirs = id;
  return t;
}

}  // namespace track_lang
