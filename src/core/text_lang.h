// A subtitle's language from its own words (1.5, 9/12; Biel: "se a etiqueta mentir, o Cue pode olhar
// o texto da legenda para saber o idioma, sem internet, sem atrasar a abertura do filme e sem pesar
// no PC"). No model and no list of a language's every word: the few dozen short words a language
// says all the time ("não", "você", "que", "the", "you"), which no other one shares as a whole, are
// counted in the first lines; the script alone says Japanese, Chinese, Korean, Russian, Arabic,
// Hebrew, Greek and Thai. Brazil's Portuguese and Portugal's are told apart by how each says the same
// thing ("você"/"tu", "estou fazendo"/"estou a fazer", "trem"/"comboio").
//
// What it reads: an SRT, VTT or ASS file's bytes (UTF-8, UTF-16 or Windows-1252: the Portuguese
// subtitles of the 2000s), or a track's lines read from the film (sub_ref.h, text_number and
// ReadLimits). 16 KB are enough: on Biel's ten subtitles (nine pt-BR, one es-ES) every one was right,
// in 0.4 ms each.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace text_lang {

struct Guess {
  std::string lang;    // "pt-BR", "pt-PT", "pt", "es", "en", "ja"...; "" unsure
  int hits = 0, runner = 0;  // the words that said it, and the next language's
  int br = 0, pt = 0;        // Brazil's and Portugal's ways of saying it
};

namespace detail {
// the text as UTF-8, whatever it came as
inline std::string as_utf8(const std::string& in) {
  if (in.size() >= 2 && (uint8_t)in[0] == 0xFF && (uint8_t)in[1] == 0xFE) {  // UTF-16 LE
    std::string o;
    for (size_t i = 2; i + 1 < in.size(); i += 2) {
      uint32_t c = (uint8_t)in[i] | (uint32_t)(uint8_t)in[i + 1] << 8;
      if (c < 0x80) o += (char)c;
      else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); }
      else { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
    }
    return o;
  }
  if (in.size() >= 2 && (uint8_t)in[0] == 0xFE && (uint8_t)in[1] == 0xFF) {  // UTF-16 BE
    std::string sw;
    for (size_t i = 0; i + 1 < in.size(); i += 2) { sw += in[i + 1]; sw += in[i]; }
    sw[0] = (char)0xFF; sw[1] = (char)0xFE;
    return as_utf8(sw);
  }
  size_t start = in.size() >= 3 && (uint8_t)in[0] == 0xEF && (uint8_t)in[1] == 0xBB && (uint8_t)in[2] == 0xBF ? 3 : 0;
  // valid UTF-8 (a cut last character aside)?
  bool ok = true;
  for (size_t i = start; i < in.size() && ok;) {
    const uint8_t c = (uint8_t)in[i];
    int n = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
    if (n < 0) { ok = false; break; }
    if (i + n >= in.size()) break;
    for (int k = 1; k <= n; ++k) if (((uint8_t)in[i + k] >> 6) != 2) ok = false;
    i += n + 1;
  }
  if (ok) return in.substr(start);
  // Windows-1252 (Latin-1 with its own 0x80..0x9F)
  static const uint16_t w1252[32] = {0x20AC, 0x81, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0x8D, 0x17D, 0x8F,
                                     0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0x9D, 0x17E, 0x178};
  std::string o;
  for (size_t i = start; i < in.size(); ++i) {
    uint32_t c = (uint8_t)in[i];
    if (c >= 0x80 && c < 0xA0) c = w1252[c - 0x80];
    if (c < 0x80) o += (char)c;
    else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); }
    else { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
  }
  return o;
}
// the spoken lines only: an ASS file's Dialogue text, an SRT's without its numbers and times
inline std::string lines_of(const std::string& t) {
  const bool ass = t.find("[Script Info]") != std::string::npos || t.find("\nDialogue:") != std::string::npos;
  std::string o;
  for (size_t i = 0; i < t.size();) {
    size_t e = t.find('\n', i);
    if (e == std::string::npos) e = t.size();
    std::string l = t.substr(i, e - i);
    i = e + 1;
    if (ass) {
      if (l.rfind("Dialogue:", 0) != 0) continue;
      size_t p = 0;
      for (int k = 0; k < 9 && p != std::string::npos; ++k) p = l.find(',', p + (k ? 1 : 0));
      if (p == std::string::npos) continue;
      l = l.substr(p + 1);
      for (size_t at; (at = l.find("\\N")) != std::string::npos;) l.replace(at, 2, " ");
    } else if (l.find("-->") != std::string::npos || l.rfind("WEBVTT", 0) == 0) continue;
    o += l;
    o += '\n';
  }
  return o;
}
// lowercase, the Latin-1 capitals too ("NÃO" -> "não")
inline std::string low_word(const std::string& w) {
  std::string o;
  for (size_t i = 0; i < w.size(); ++i) {
    const unsigned char c = (unsigned char)w[i];
    if (c < 0x80) { o += (char)(c >= 'A' && c <= 'Z' ? c + 32 : c); continue; }
    if (c == 0xC3 && i + 1 < w.size()) {
      unsigned char d = (unsigned char)w[i + 1];
      if (d >= 0x80 && d <= 0x9E && d != 0x97) d += 0x20;
      o += (char)c; o += (char)d; ++i;
      continue;
    }
    o += (char)c;
  }
  return o;
}
struct Lang { const char* code; const char* words; };
// the short words each language says all the time, and that no other one here shares
inline constexpr Lang kWords[] = {
    {"pt", " não que de da do em um uma você vocês é eu ele ela isso isto aqui está estou são tem tenho meu minha seu sua com para pra por mas como muito bem sim nós ao à dos das nos na no foi ser vai vou sei quando onde porque também então agora já obrigado obrigada ainda mesmo nada coisa só tudo "},
    {"es", " no que de la el en un una es yo él ella eso esto aquí está estoy son tiene tengo mi tu su con para por pero como muy bien sí nosotros al los las del lo le se fue ser va voy sé cuando dónde porque también entonces ahora ya gracias todavía mismo nada cosa solo todo usted qué hay hola "},
    {"en", " the you i to a and of it is that in what me we he this for my on have your do be not are was know just don't it's i'm can with all so get but there they here like right go yeah oh well will out come got about "},
    {"fr", " je de la le et les des un une est pas tu vous il elle ce qui que ne on en du au mais pour avec mon ma suis c'est j'ai bien oui non sur nous qu'il ça ici fait tout très "},
    {"de", " ich du die der das und ist nicht sie es ein eine zu den was mit wir mir ihr sich auf ja nein für bin dich hast hat aber auch noch so wie wenn mein dem des "},
    {"it", " non che di il la è un una per sono io tu lo mi ti si ma cosa ho hai questo come bene sì noi gli del della ci ne con perché anche ora qui già "},
    {"nl", " ik je de het een is niet en van dat wat ze we in hij zijn er op dit maar met voor jij mij hem ook al nog wel kan heb "},
    {"tr", " bir bu ve ne de da için ben sen o mi mı değil var yok çok ama gibi beni seni ile şey evet hayır neden nasıl "},
    {"pl", " nie to się że jest na w i z co ja ty jak tak mnie mi do czy już tu go ale ma "},
    {"sv", " jag du det att är och inte en på har vad som han hon vi för med mig dig kan ska här "},
    {"ro", " nu că de la și în un o ce eu tu el ea este sunt am ai cu pe pentru dar mai bine da ne vă "},
};
inline bool has(const char* list, const std::string& w) {
  if (w.empty() || w.size() > 12) return false;
  const std::string k = " " + w + " ";
  return std::strstr(list, k.c_str()) != nullptr;
}
// the writing alone says these
inline const char* script_of(const std::string& t) {
  int kana = 0, han = 0, cyr = 0, hangul = 0, arab = 0, hebr = 0, greek = 0, thai = 0;
  for (size_t i = 0; i < t.size();) {
    const unsigned char c = (unsigned char)t[i];
    uint32_t cp = 0;
    int n = 1;
    if (c < 0x80) cp = c;
    else if ((c >> 5) == 6 && i + 1 < t.size()) { cp = ((c & 31u) << 6) | ((unsigned char)t[i + 1] & 63u); n = 2; }
    else if ((c >> 4) == 14 && i + 2 < t.size()) { cp = ((c & 15u) << 12) | (((unsigned char)t[i + 1] & 63u) << 6) | ((unsigned char)t[i + 2] & 63u); n = 3; }
    else n = (c >> 3) == 30 ? 4 : 1;
    i += n;
    if (cp >= 0x3040 && cp <= 0x30FF) ++kana;
    else if (cp >= 0x4E00 && cp <= 0x9FFF) ++han;
    else if (cp >= 0x0400 && cp <= 0x04FF) ++cyr;
    else if (cp >= 0xAC00 && cp <= 0xD7AF) ++hangul;
    else if (cp >= 0x0600 && cp <= 0x06FF) ++arab;
    else if (cp >= 0x0590 && cp <= 0x05FF) ++hebr;
    else if (cp >= 0x0370 && cp <= 0x03FF) ++greek;
    else if (cp >= 0x0E00 && cp <= 0x0E7F) ++thai;
  }
  struct { const char* l; int n; } s[] = {{"ja", kana ? kana + han : 0}, {"zh", kana ? 0 : han}, {"ru", cyr}, {"ko", hangul},
                                           {"ar", arab}, {"he", hebr}, {"el", greek}, {"th", thai}};
  const char* best = nullptr;
  int count = 0;
  for (auto& x : s) if (x.n > count) { count = x.n; best = x.l; }
  return count >= 30 ? best : nullptr;
}
inline bool ends_with(const std::string& w, const char* e) {
  const size_t n = std::strlen(e);
  return w.size() > n + 1 && w.compare(w.size() - n, n, e) == 0;
}
}  // namespace detail

// bytes: a subtitle file's first bytes (or a track's lines, one per line). Only the first 16 KB of
// its lines are read
inline Guess guess(const std::string& bytes) {
  using namespace detail;
  Guess g;
  std::string text = lines_of(as_utf8(bytes.substr(0, 65536)));
  if (text.size() > 16384) text.resize(16384);
  if (const char* s = script_of(text)) { g.lang = s; g.hits = 30; return g; }
  constexpr int kLangs = (int)(sizeof kWords / sizeof *kWords);
  int score[kLangs] = {};
  std::string w, prev;
  bool tag = false, aux_a = false;
  auto flush = [&] {
    if (w.empty()) return;
    const std::string l = low_word(w);
    w.clear();
    for (int k = 0; k < kLangs; ++k) if (has(kWords[k].words, l)) ++score[k];
    // Brazil or Portugal
    if (l == "você" || l == "pra" || l == "tá" || l == "tô" || l == "cara" || l == "legal" || l == "trem" || l == "ônibus" || l == "celular" ||
        l == "banheiro" || l == "garota" || l == "moleque")
      ++g.br;
    if (l == "tu" || l == "tens" || l == "estás" || l == "vós" || l == "facto" || l == "equipa" || l == "comboio" || l == "autocarro" || l == "telemóvel" ||
        l == "rapariga" || l == "fixe" || l == "miúdo" || l == "connosco" || l == "contacto" || l == "ecrã" || l == "casa-de-banho" || l == "pequeno-almoço")
      ++g.pt;
    // "estou a fazer" is Portugal's, "estou fazendo" Brazil's
    const bool aux = prev == "estou" || prev == "está" || prev == "estás" || prev == "estamos" || prev == "estão" || prev == "estava" || prev == "estavam";
    if (aux && (ends_with(l, "ando") || ends_with(l, "endo") || ends_with(l, "indo"))) ++g.br;
    if (aux_a && (ends_with(l, "ar") || ends_with(l, "er") || ends_with(l, "ir"))) ++g.pt;
    aux_a = aux && l == "a";
    prev = l;
  };
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '{' || c == '<') tag = true;
    if (tag) { if (c == '}' || c == '>') tag = false; continue; }
    const unsigned char u = (unsigned char)c;
    if (u >= 0x80 || (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || c == '\'') w += c;
    else flush();
  }
  flush();
  int b = 0, r = -1;
  for (int k = 1; k < kLangs; ++k) {
    if (score[k] > score[b]) { r = b; b = k; }
    else if (r < 0 || score[k] > score[r]) r = k;
  }
  g.hits = score[b];
  g.runner = r >= 0 ? score[r] : 0;
  // sure: twenty words at least, and half as many again as the next language's
  if (g.hits >= 20 && g.hits * 2 >= g.runner * 3) g.lang = kWords[b].code;
  if (g.lang == "pt") {
    if (g.br >= 3 && g.br >= g.pt * 3) g.lang = "pt-BR";
    else if (g.pt >= 3 && g.pt >= g.br * 3) g.lang = "pt-PT";
  }
  return g;
}

}  // namespace text_lang
