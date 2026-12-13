// Which subtitle languages a film opens with first: the one picked by hand, Cue's language, the
// Windows region, English last; each with the names films tag it with, each once.
#include <cassert>
#include <cstdio>
#include <string>
#include "../src/core/track_lang.h"

int main() {
  using track_lang::order;
  // a Brazilian, nothing picked yet: Brazil's names before Portugal's, English last
  assert(order("", "pt-BR", "pt-BR") == "pt-BR,pob,pt,por,en,eng");
  // a French person: no Portuguese before English any more (1.4.1 put "por" in for everyone)
  assert(order("", "fr", "fr-FR") == "fr,fra,fre,fr-FR,en,eng");
  // Cue in German on a Windows set to Brazil: German first, then the region
  assert(order("", "de", "pt-BR") == "de,deu,ger,pt-BR,pob,pt,por,en,eng");
  // (picked by hand: no longer passed since 1.5, 9/12, but the order still takes one first)
  assert(order("spa", "pt-BR", "pt-BR") == "spa,es,pt-BR,pob,pt,por,en,eng");
  assert(order("pob", "en", "en-US") == "pob,pt-BR,pt,por,en,eng,en-US");
  // Chinese: Simplified's names; English alone
  assert(order("", "zh-Hans", "zh-CN") == "zh-Hans,zh-CN,chs,zh,zho,chi,en,eng");
  assert(order("", "en", "en-US") == "en,eng,en-US");
  // which subtitle a film opens with (nothing chosen by hand for it); the tracks' languages as Cue
  // reads them (track_lang::read). The whole table of real files: track_choice_test.cpp
  {
    using track_lang::choose_sub;
    auto T = [](int64_t id, const char* lang, bool forced = false, bool sdh = false, bool def = false) {
      Track t; t.id = id; t.type = "sub"; t.lang = lang; t.forced = forced; t.hearing_impaired = sdh; t.is_default = def; return t;
    };
    auto C = [](std::vector<Track> v, bool heard_mine, std::vector<std::string> me) { track_lang::read(v, ""); return choose_sub(v, heard_mine, me); };
    const std::vector<std::string> me = {"pt-BR", "pt-BR"};
    // an English film with English subtitles only, for a Brazilian: on
    assert(C({T(1, "eng"), T(2, "eng", false, true)}, false, me) == 1);
    // Portuguese there: Brazil's first, the plain one before the one for the deaf; Portugal's is not theirs (9/12)
    assert(C({T(1, "eng"), T(2, "por", false, true), T(3, "pt-PT"), T(4, "pt-BR")}, false, me) == 4);
    assert(C({T(1, "eng"), T(2, "pob", false, true), T(3, "pob")}, false, me) == 3);
    assert(C({T(1, "eng"), T(2, "por")}, false, me) == 2);
    assert(C({T(1, "eng"), T(2, "pt-PT")}, false, me) == 1);
    // dubbed in Portuguese, or made in Brazil: off, but its forced track (signs) on
    assert(C({T(1, "por"), T(2, "eng")}, true, me) == 0);
    assert(C({T(1, "por"), T(2, "por", true), T(3, "eng")}, true, me) == 2);
    // a French film with Japanese subtitles only: the file's default one, else none (9/12: no random first track)
    assert(C({T(1, "jpn"), T(2, "kor", false, false, true)}, false, me) == 2);
    assert(C({T(1, "jpn")}, false, me) == 0);
    // an American with Cue in English: an English film opens without subtitles; a French one with English ones
    assert(C({T(1, "eng"), T(2, "fre")}, true, {"en", "en-US"}) == 0);
    assert(C({T(1, "fre"), T(2, "eng")}, false, {"en", "en-US"}) == 2);
    assert(C({}, false, me) == 0);
  }
  std::puts("Subtitle languages: the hand-picked one, Cue's, the region's and English, each with its other names, once; the subtitle a film opens with (on, unless heard in the person's own language) passed");
}
