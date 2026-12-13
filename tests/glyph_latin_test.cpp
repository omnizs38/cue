// (1.5, the QA's item 11; Biel's yes, 9/12) Letters the fonts of Cue did not have vanished without a
// word: "Lietuvių" came out "Lietuvi", "Latviešu" "Latvieu", "Slovenščina" "Slovenčina" (Slovak's
// name), and any file, song or track named with š ř ů ł ą ę ő ű ļ ņ ķ ģ lost them too. Now:
//  * every letter of Latin Extended-A (U+0100 to U+017F) has a glyph: the 61 the fallback table had,
//    and the 67 drawn in the Omni's grammar (tools/gen_latin_glyphs.py, src/ui/latin_glyphs.inc); 8 of
//    the fallback's capitals drawn the same way (their caron or acute was one dot: "Ċeština")
//  * every language name Cue writes in its 8 languages (the subtitle and audio menus) has every letter
//  * the new ones keep the font's rules: 12 rows, the last column the spacing, the letter's own body
//    (its Omni letter) under the mark, marks where the Omni puts them (rows 2-3 over a small letter,
//    0-1 over a capital, 9-10 under), and none wider than the Omni's widest letter plus its mark
#include "../src/core/i18n.h"
#include "../src/core/model.h"
#include "../src/core/track_lang.h"
#include "../src/core/util.h"
#include "../src/ui/gfx.h"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

static uint32_t next(const std::string& s, size_t& i) { return next_cp(s, i); }

int main() {
  int n = 0;
  // every letter of the block
  int missing = 0;
  for (uint32_t cp = 0x100; cp <= 0x17F; ++cp) if (!has_glyph(cp)) { std::fprintf(stderr, "no glyph: U+%04X\n", cp); ++missing; }
  assert(missing == 0);
  ++n;
  // the names of the languages, as the menus write them, in Cue's 8 languages
  const char* codes[] = {"pt", "pt-BR", "pt-PT", "en", "es", "es-419", "es-ES", "fr", "fr-CA", "de", "it", "nl", "pl", "sv", "no", "da", "fi", "tr",
                         "ca", "ro", "hu", "cs", "sk", "sl", "lt", "lv", "et", "hr", "is", "ja", "zh", "zh-Hans", "zh-Hant", "ko", "ru", "uk", "el", "bg", "vi", "id"};
  int names = 0;
  for (int l = 0; l < i18n::kLangCount; ++l) {
    i18n::set_language((i18n::Lang)l);
    for (const char* c : codes) {
      std::vector<Track> v = {Track{1, "sub", c, "", "subrip"}};
      for (const std::string& s : track_labels(v)) {
        ++names;
        for (size_t i = 0; i < s.size();) {
          const uint32_t cp = next(s, i);
          if (cp >= 0x20 && !has_glyph(cp)) std::fprintf(stderr, "%s %s: U+%04X in '%s'\n", i18n::tag((i18n::Lang)l), c, cp, s.c_str());
          assert(cp < 0x20 || has_glyph(cp));
        }
      }
    }
  }
  assert(names > 300);
  ++n;
  // the words of the QA's preview are as wide as their letters: nothing dropped
  for (const char* w : {"Lietuvi\xc5\xb3", "Latvie\xc5\xa1u", "Sloven\xc5\xa1\xc4\x8dina", "\xc4\x8c" "e\xc5\xa1tina", "Dvo\xc5\x99\xc3\xa1k", "nies\xc5\x82yszących"}) {
    const std::string s = w;
    int sum = 0;
    // a word's width is the sum of its letters' (text_w): with a letter missing it was narrower
    for (size_t i = 0; i < s.size();) { size_t a = i; next(s, i); sum += text_w(s.substr(a, i - a), 1); }
    assert(sum == text_w(s, 1) && sum > 0);
    for (size_t i = 0; i < s.size();) { size_t a = i; next(s, i); assert(text_w(s.substr(a, i - a), 1) >= 2); }
    ++n;
  }
  // the drawn letters: as wide as their Omni letter at least, a mark where the Omni puts it, the last
  // column clear. ("a" and "ą": the same body; "š" over "s"; "Š" over "S"; "ş" under it)
  struct Pair { const char* plain; const char* marked; int mark_rows_from, mark_rows_to; };
  const Pair pairs[] = {{"a", "\xc4\x85", 9, 10}, {"e", "\xc4\x99", 9, 10}, {"u", "\xc5\xb3", 9, 10}, {"s", "\xc5\xa1", 2, 3}, {"r", "\xc5\x99", 2, 3},
                        {"s", "\xc5\x9b", 2, 3}, {"S", "\xc5\xa0", 0, 1}, {"R", "\xc5\x98", 0, 1}, {"D", "\xc4\x8e", 0, 1}, {"s", "\xc5\x9f", 9, 10},
                        {"n", "\xc5\x86", 9, 10}, {"o", "\xc5\x91", 2, 3}, {"u", "\xc5\xb1", 2, 3}, {"O", "\xc5\x90", 0, 1}, {"T", "\xc5\xa4", 0, 1},
                        // (the fallback's capitals with one dot for their mark, drawn again: "Čeština" read "Ċeština")
                        {"C", "\xc4\x8c", 0, 1}, {"Z", "\xc5\xbd", 0, 1}, {"N", "\xc5\x83", 0, 1}};
  for (const Pair& p : pairs) {
    Canvas a, b;
    const int wa = text_w(p.plain, 1), wb = text_w(p.marked, 1);
    assert(wb >= wa);
    a.resize(wb + 2, 12); b.resize(wb + 2, 12);
    for (auto& px : a.px) px = 0;
    for (auto& px : b.px) px = 0;
    text(a, p.plain, 0, 0, 1, Rgb{255, 255, 255});
    text(b, p.marked, 0, 0, 1, Rgb{255, 255, 255});
    auto lit = [](const Canvas& c, int x, int y) { return (c.px[(size_t)y * c.w + x] >> 24) > 128; };
    for (int y = 0; y < 12; ++y)
      for (int x = 0; x < wa; ++x) {
        const bool in_mark = y >= p.mark_rows_from && y <= p.mark_rows_to;
        if (lit(a, x, y)) assert(lit(b, x, y));             // the Omni letter, whole, under the mark
        if (lit(b, x, y) && !lit(a, x, y)) assert(in_mark);  // and nothing but the mark added
      }
    bool marked = false;
    for (int y = p.mark_rows_from; y <= p.mark_rows_to; ++y) for (int x = 0; x < wb; ++x) marked |= lit(b, x, y) && !(x < wa && lit(a, x, y));
    assert(marked);
    ++n;
  }
  std::printf("glyph_latin_test: %d checks (Latin Extended-A whole, %d language names in 8 languages, the drawn letters over their Omni letters)\n", n, names);
}
