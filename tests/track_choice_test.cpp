// The sound and the subtitle a film opens with (1.5, 9/12). Biel: "o Cue está colocando minhas
// legendas em espanhol. Quero que a escolha seja confiável: se o meu Windows está em português, o
// filme já abre com o áudio em português, quando o filme tiver, e com a legenda em português,
// quando tiver". His choices: a Portuguese dub first; with it, only a forced track; a language chosen
// by hand stays with that film and its series; Portugal's Portuguese is another language.
//
// A table of real films' tracks (his own, read from his mpv.log and state.json, and the kinds of
// release they stand for), each as the engine lists it, and what Cue opens with. Then the files beside
// a film named only by their file names, a tag that lies (the words say), the next episode, the
// languages kept in state.json, and what it costs.
#include <cassert>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../src/core/store.h"
#include "../src/core/sub_fetch.h"
#include "../src/core/text_lang.h"
#include "../src/core/track_lang.h"
#include "../src/core/util.h"
#include "../src/core/i18n.h"

namespace {
Track sub(int64_t id, const char* lang, const char* title = "", bool forced = false, bool sdh = false, bool def = false) {
  Track t;
  t.id = id; t.type = "sub"; t.lang = lang; t.title = title; t.forced = forced; t.hearing_impaired = sdh; t.is_default = def; t.codec = "subrip";
  return t;
}
Track file(int64_t id, const std::string& name, const char* engine_lang = "") {
  Track t = sub(id, engine_lang, "");
  t.external = true;
  t.external_file = "C:\\Filmes\\" + name;
  t.title = name;  // (the engine's title for a file: its name)
  return t;
}
Track snd(int64_t id, const char* lang, const char* title = "", bool def = false) {
  Track t;
  t.id = id; t.type = "audio"; t.lang = lang; t.title = title; t.is_default = def; t.codec = "eac3";
  return t;
}
struct Film {
  const char* name;
  const char* path;
  std::vector<Track> audios, subs;
  int64_t aid, sid;  // what it opens with (0 sid: none)
};
const std::vector<std::string> kBR = {"pt-BR"};

// what Cue opens a film with, as App::apply_media_tracks and auto_subs do, nothing chosen by hand
std::pair<int64_t, int64_t> open_with(Film f, const std::vector<std::string>& mine = kBR) {
  track_lang::read(f.audios, f.path);
  track_lang::read(f.subs, f.path);
  const int64_t aid = track_lang::choose_audio(f.audios, mine);
  std::string heard;
  for (const Track& t : f.audios) if (t.id == aid) heard = t.lang_seen;
  const std::string name = std::filesystem::path(f.path).filename().string();
  const bool own = track_lang::heard_mine(heard, mine, sub_fetch::name_says_mine(name, mine.front()));
  return {aid, track_lang::choose_sub(f.subs, own, mine)};
}
}  // namespace

int main() {
  i18n::set_language(i18n::Lang::PtBR);
  int n = 0;

  // ── 1. the films ──
  const std::vector<Film> films = {
      // his: Teenage Sex and Death at Camp Miasma, as libmpv 0.41 listed it (mpv.log, 8/12): on 8/12
      // 23:30 it opened in European Spanish (track 4), the Spanish picked "by hand" before
      {"Camp Miasma (seu arquivo)", "C:\\Users\\x\\Videos\\Filmes\\Teenage Sex and Death at Camp Miasma.mkv",
       {snd(1, "en-US", "", true)},
       {sub(1, "en-US"), sub(2, "de-DE"), sub(3, "es-419", "Latin American"), sub(4, "es-ES", "European"), sub(5, "fr-FR", "European"),
        sub(6, "it-IT"), sub(7, "nl-NL"), sub(8, "pt-BR", "Brazilian"), sub(9, "tr-TR")},
       1, 8},
      // the same file read by an engine that gives the old three-letter tags only
      {"Camp Miasma, etiquetas de 3 letras", "C:\\f\\Camp Miasma.mkv",
       {snd(1, "eng", "", true)},
       {sub(1, "eng"), sub(2, "ger"), sub(3, "spa", "Latin American"), sub(4, "spa", "European"), sub(5, "fre", "European"), sub(6, "ita"),
        sub(7, "dut"), sub(8, "por", "Brazilian"), sub(9, "tur")},
       1, 8},
      // his: Undertone and Mother Mary on 9/12 09:16, Spanish inside and Portuguese beside the film
      // (the engine took "cue" for the language of the second file)
      {"Undertone (seu arquivo)", "C:\\Users\\x\\Videos\\Filmes\\Undertone.mkv",
       {snd(1, "eng", "", true)},
       {sub(1, "eng"), sub(2, "spa"), sub(3, "es"), file(4, "undertone.pt-br.srt", "pt-BR"), file(5, "undertone.pt-br.cue.srt", "cue")},
       1, 4},
      {"Mother Mary, só espanhol dentro", "C:\\Users\\x\\Videos\\Filmes\\Mother Mary.mkv", {snd(1, "eng", "", true)}, {sub(3, "es")}, 1, 0},
      {"Mother Mary, inglês e espanhol", "C:\\Users\\x\\Videos\\Filmes\\Mother Mary.mkv", {snd(1, "eng", "", true)}, {sub(2, "es"), sub(3, "eng")}, 1, 3},
      // his: Adults (FX), a WEB release; Cue chose its track 6 on 7/12 (cue-abertura log)
      {"Adults S01E02 (seu arquivo)", "C:\\s\\Adults - S01E02.mkv",
       {snd(1, "eng", "", true)},
       {sub(1, "eng"), sub(2, "eng", "SDH", false, true), sub(3, "spa", "Latin American"), sub(4, "fre"), sub(5, "ger"), sub(6, "por"), sub(7, "ita")},
       1, 6},
      // his: Twin Peaks, the subtitle beside it
      {"Twin Peaks S01E03 (seu arquivo)", "C:\\s\\Twin Peaks - S01E03.mkv", {snd(1, "eng", "", true)},
       {file(1, "Twin Peaks - S01E03.pt-BR.srt", "pt-BR")}, 1, 1},
      // his: Zootopia 2, two files named the same but one with the old ".cue"
      {"Zootopia 2 (seu arquivo)", "C:\\f\\Zootopia 2.mp4", {snd(1, "eng", "", true)},
       {file(1, "Zootopia 2.pt-br.cue.srt", "cue"), file(2, "Zootopia 2.pt-br.srt", "pt-BR")}, 1, 1},
      // a Brazilian "dual áudio" release: the dub flagged default
      {"dual áudio, dublado padrão", "C:\\f\\Filme.2024.1080p.DUAL.mkv",
       {snd(1, "por", "Português", true), snd(2, "eng", "English")},
       {sub(1, "por", "Forçada", true), sub(2, "por", "Português"), sub(3, "por", "Português (SDH)", false, true), sub(4, "eng"), sub(5, "spa")},
       1, 1},
      // the same with the original flagged default: the dub still first (Biel's choice A)
      {"dual áudio, original padrão", "C:\\f\\Filme.2024.mkv",
       {snd(1, "eng", "English", true), snd(2, "por", "Português (Dublado)")},
       {sub(1, "eng"), sub(2, "por", "Brazilian"), sub(3, "por", "Forced", true)},
       2, 3},
      // dubbed, no forced track: no subtitle
      {"dublado sem forçada", "C:\\f\\Filme.mkv", {snd(1, "eng", "", true), snd(2, "pt-BR")}, {sub(1, "eng"), sub(2, "pt-BR")}, 2, 0},
      // a remux with every tag "und", the languages only in the titles
      {"remux tudo und", "C:\\f\\Remux.mkv",
       {snd(1, "und", "English DTS-HD MA 5.1", true), snd(2, "und", "Português (Brasil) AC3 2.0")},
       {sub(1, "und", "English"), sub(2, "und", "Português (Brasil)"), sub(3, "und", "Español")},
       2, 0},
      // the same remux, sound only in English: the Portuguese subtitle, by its title
      {"remux und, legenda pelo título", "C:\\f\\Remux.mkv",
       {snd(1, "und", "English", true)}, {sub(1, "und", "English"), sub(2, "", "Portuguese (Brazil)"), sub(3, "und", "PT-BR Forced", true)},
       1, 2},
      // a fansub: a Portuguese track tagged "spa" (the title says it)
      {"anime, etiqueta errada com título", "C:\\a\\[Grupo] Anime - 03.mkv",
       {snd(1, "jpn", "", true)}, {sub(1, "eng", "English"), sub(2, "spa", "Português (Brasil)")},
       1, 2},
      // a WEB-DL's Portuguese three ways
      {"WEB-DL com três portugueses", "C:\\f\\Filme.WEB-DL.mkv",
       {snd(1, "en", "", true)},
       {sub(1, "pt-BR", "", true), sub(2, "pt-BR"), sub(3, "pt-BR", "SDH", false, true), sub(4, "es-419"), sub(5, "en")},
       1, 2},
      {"só o português de SDH", "C:\\f\\Filme.mkv", {snd(1, "en", "", true)}, {sub(1, "en"), sub(2, "pt-BR", "SDH", false, true)}, 1, 2},
      // only Portugal's: another language (Biel's choice B): English
      {"só português de Portugal", "C:\\f\\Filme.mkv",
       {snd(1, "eng", "English", true)}, {sub(1, "eng"), sub(2, "por", "European Portuguese"), sub(3, "spa")},
       1, 1},
      {"só pt-PT, etiqueta com região", "C:\\f\\Filme.mkv", {snd(1, "en", "", true)}, {sub(1, "pt-PT"), sub(2, "en")}, 1, 2},
      // a dub from Portugal only: not chosen on its own; the original, with English subtitles
      {"dublagem de Portugal", "C:\\f\\Desenho.mkv",
       {snd(1, "eng", "", true), snd(2, "por", "European Portuguese")}, {sub(1, "eng"), sub(2, "pt-PT")},
       1, 1},
      // both Portuguese: Brazil's
      {"pt-PT e pt-BR", "C:\\f\\Filme.mkv", {snd(1, "en", "", true)}, {sub(1, "pt-PT"), sub(2, "pob"), sub(3, "en")}, 1, 2},
      // a commentary in Portuguese is not a dub
      {"comentário em português", "C:\\f\\Filme.mkv",
       {snd(1, "eng", "", true), snd(2, "por", "Comentário do diretor")}, {sub(1, "por")},
       1, 1},
      // the file's name says it is dubbed, its sound names no language
      {"nome diz dublado", "C:\\f\\Filme.2023.Dublado.1080p.mkv", {snd(1, "", "", true)}, {sub(1, "por", "Forçada", true), sub(2, "por")}, 1, 1},
      // no Portuguese, no English: the default flagged one, else none (it took the first: Turkish)
      {"sem português nem inglês, sem padrão", "C:\\f\\Film.mkv", {snd(1, "fre", "", true)}, {sub(1, "tur"), sub(2, "spa")}, 1, 0},
      {"sem português nem inglês, com padrão", "C:\\f\\Film.mkv", {snd(1, "fre", "", true)}, {sub(1, "tur"), sub(2, "spa", "", false, false, true)}, 1, 2},
      // a song, a clip: no subtitles at all
      {"sem legendas", "C:\\f\\clip.mp4", {snd(1, "und", "", true)}, {}, 1, 0},
  };
  for (const Film& f : films) {
    const auto [aid, sid] = open_with(f);
    if (aid != f.aid || sid != f.sid)
      std::fprintf(stderr, "FAIL %s: sound %lld (want %lld), subtitle %lld (want %lld)\n", f.name, (long long)aid, (long long)f.aid, (long long)sid, (long long)f.sid);
    assert(aid == f.aid && sid == f.sid);
    ++n;
  }
  // an English-speaking person: an English film without subtitles; the same films for a Spaniard
  {
    const auto r = open_with(films[0], {"en", "en-US"});
    assert(r.first == 1 && r.second == 0);
    const auto e = open_with(films[0], track_lang::people("es", "es-ES"));
    assert(track_lang::people("pt-BR", "pt-BR") == std::vector<std::string>({"pt-BR"}));
    assert(track_lang::people("pt-BR", "pt-PT") == std::vector<std::string>({"pt-PT", "pt-BR"}));
    assert(track_lang::people("en", "pt-BR") == std::vector<std::string>({"en", "pt-BR"}));
    assert(e.first == 1 && e.second == 4);  // (Spain's Spanish before Latin America's)
    n += 2;
  }

  // ── 2. the files beside a film, named only by their names ──
  {
    struct F { const char* name; const char* lang; bool forced, sdh; };
    const F fs[] = {
        {"filme.pt-BR.srt", "pt-BR", false, false},   {"filme.por.srt", "pt", false, false},     {"filme.portugues.srt", "pt", false, false},
        {"filme.pt.forced.srt", "pt", true, false},   {"filme.pt-br.cue.srt", "pt-BR", false, false},
        {"filme.pt-BR.hi.srt", "pt-BR", false, true}, {"filme.PT-BR.sdh.srt", "pt-BR", false, true}, {"filme.hi.srt", "hi", false, false},
        {"Filme [PT-BR].srt", "pt-BR", false, false}, {"filme_ptbr.srt", "pt-BR", false, false},    {"filme.pt_br.srt", "pt-BR", false, false},
        {"Filme.Portuguese.srt", "pt", false, false}, {"Filme.brazilian.srt", "pt-BR", false, false}, {"filme.portugues.brasil.srt", "pt-BR", false, false},
        {"filme.português.srt", "pt", false, false},  {"filme.en.srt", "en", false, false},         {"filme.es-419.srt", "es-419", false, false},
        {"filme.srt", "", false, false},              {"Dune Pt 2.srt", "", false, false},          {"sub-sync-copy-3446c56836bd8868.srt", "", false, false},
        {"filme.pt.forced.sdh.srt", "pt", true, true},
    };
    for (const F& f : fs) {
      bool fo = false, sd = false;
      const std::string l = track_lang::file_language("C:\\Filmes\\" + std::string(f.name), "C:\\Filmes\\filme.mkv", &fo, &sd);
      if (l != f.lang || fo != f.forced || sd != f.sdh) std::fprintf(stderr, "FAIL file %s: %s %d %d\n", f.name, l.c_str(), fo, sd);
      assert(l == f.lang && fo == f.forced && sd == f.sdh);
      ++n;
    }
    // several Portuguese beside the film: the plain one; heard in Portuguese, the forced one
    Film beside{"três arquivos", "C:\\Filmes\\filme.mkv", {snd(1, "eng", "", true)},
                {file(1, "filme.pt.forced.srt"), file(2, "filme.pt-BR.hi.srt", "hi"), file(3, "filme.portugues.srt"), file(4, "filme.en.srt", "en")}, 1, 3};
    assert(open_with(beside).second == 3);
    beside.audios = {snd(1, "por", "", true)};
    assert(open_with(beside).second == 1);
    // the engine's "hi" on a file named for the deaf is not Hindi, and its name says it in the menu
    std::vector<Track> v = {file(1, "filme.pt-BR.hi.srt", "hi")};
    track_lang::read(v, "C:\\Filmes\\filme.mkv");
    assert(v[0].lang_seen == "pt-BR" && v[0].hearing_impaired && !v[0].lang_doubt);
    assert(track_labels(v)[0] == "Português · SDH");
    n += 3;
  }

  // ── 3. titles ──
  {
    struct T { const char* title; const char* lang; };
    const T ts[] = {{"Português (Brasil)", "pt-BR"}, {"Brazilian", "pt-BR"}, {"PT-BR", "pt-BR"}, {"Portuguese", "pt"}, {"Brazilian Portuguese", "pt-BR"},
                    {"Portuguese (Portugal)", "pt-PT"}, {"English (SDH)", "en"}, {"Latin American", "es-419"}, {"Spanish (Latin America)", "es-419"},
                    {"Français (Canada)", "fr-CA"}, {"Dublado", "pt-BR"}, {"EN", "en"}, {"Track 3", ""}, {"[PGS]", ""}, {"English / Français", ""},
                    {"Commentary", ""}, {"Forced", ""}};
    for (const T& t : ts) {
      const std::string l = track_lang::title_language(t.title);
      if (l != t.lang) std::fprintf(stderr, "FAIL title %s: %s\n", t.title, l.c_str());
      assert(l == t.lang);
      ++n;
    }
    // a tag and a title that agree: the title's region ("por" + "Brazilian"), "European" beside a tag
    std::vector<Track> v = {sub(1, "por", "Brazilian"), sub(2, "spa", "European"), sub(3, "por", "European"), sub(4, "spa", "Português"), sub(5, "und"),
                            sub(6, "eng", "Commentary")};
    track_lang::read(v, "");
    assert(v[0].lang_seen == "pt-BR" && !v[0].lang_doubt);
    assert(v[1].lang_seen == "es-ES" && v[2].lang_seen == "pt-PT");
    assert(v[3].lang_seen == "pt" && v[3].lang_doubt);      // (the title, until the words say)
    assert(v[4].lang_seen.empty() && v[4].lang_doubt);      // (nothing says it: its words are read)
    std::vector<Track> a = {snd(1, "eng", "Commentary with the director")};
    track_lang::read(a, "");
    assert(a[0].commentary);
    n += 6;
  }

  // ── 4. whose language ──
  {
    using track_lang::mine_rank;
    assert(mine_rank("pt-BR", "pt-BR") == 2 && mine_rank("pob", "pt-BR") == 2 && mine_rank("por", "pt-BR") == 1 && mine_rank("pt", "pt-BR") == 1);
    assert(mine_rank("pt-PT", "pt-BR") == 0 && mine_rank("es", "pt-BR") == 0 && mine_rank("", "pt-BR") == 0);
    assert(mine_rank("en-GB", "en") == 2 && mine_rank("es-MX", "es-419") == 2 && mine_rank("zh-TW", "zh-Hans") == 0 && mine_rank("zh-CN", "zh-Hans") == 2);
    // a person in Portugal using Cue in Portuguese: their region makes Portugal's theirs
    assert(mine_rank("pt-PT", std::vector<std::string>{"pt-BR", "pt-PT"}) == 2);
    n += 4;
  }

  // ── 5. a tag that lies: the words say (offline) ──
  {
    const std::string pt_br =
        "1\n00:00:01,000 --> 00:00:03,000\nVocê não vai acreditar no que aconteceu aqui hoje.\n\n2\n00:00:04,000 --> 00:00:06,000\n"
        "Eu estou falando sério, cara. Ela disse que vai embora para o Brasil.\n\n3\n00:00:07,000 --> 00:00:09,000\n"
        "Isso é tudo que eu tenho, mas ainda não sei onde está o meu irmão.\n\n4\n00:00:10,000 --> 00:00:12,000\n"
        "Então a gente vai pra casa agora, porque já está tarde e tem muito trabalho.\n\n5\n00:00:13,000 --> 00:00:15,000\n"
        "Você também quer ir com a gente? Sim, obrigado, mas eu fico aqui mesmo.\n";
    const std::string pt_pt =
        "Tu não vais acreditar no que aconteceu aqui hoje. Estou a falar a sério, rapariga.\nEla disse que vai embora para a casa dela de comboio.\n"
        "Isso é tudo o que eu tenho, mas ainda não sei onde está o meu irmão. Estás a ouvir?\nEntão vamos para casa agora, porque já é tarde e tens muito trabalho.\n"
        "Tu também queres ir connosco? Sim, obrigado, mas eu fico aqui mesmo. O pequeno-almoço é às oito.\n";
    const std::string es =
        "No lo vas a creer, pero esto es todo lo que tengo. ¿Dónde está mi hermano?\nYo no sé nada, pero ella dice que se va a su casa ahora.\n"
        "Gracias, pero me quedo aquí. Entonces vamos, que ya es tarde y hay mucho trabajo.\n¿Usted también quiere venir con nosotros? Sí, claro, por qué no.\n";
    const std::string en =
        "You won't believe what happened here today. I'm telling you, it's not a joke.\nShe said she was going home, but I don't know where my brother is.\n"
        "So we go home now, because it's late and there is a lot of work to do.\nDo you want to come with us? Yeah, thanks, but I'll stay right here.\n";
    const std::string fr =
        "Tu ne vas pas le croire, mais c'est tout ce que j'ai. Où est mon frère ?\nJe ne sais pas, mais elle dit qu'elle rentre chez elle maintenant.\n"
        "Merci, mais je reste ici. Alors on y va, il est tard et il y a beaucoup de travail pour nous.\nVous voulez venir avec nous ? Oui, bien sûr, pourquoi pas.\n";
    const std::string de =
        "Du wirst es nicht glauben, aber das ist alles, was ich habe. Wo ist mein Bruder?\nIch weiß es nicht, aber sie sagt, dass sie jetzt nach Hause geht.\n"
        "Danke, aber ich bleibe hier. Also gehen wir, es ist spät und wir haben noch viel zu tun.\nWillst du mit uns kommen? Ja, klar, warum nicht. Auch wenn es so ist.\n";
    const std::string it =
        "Non ci crederai, ma questo è tutto quello che ho. Dov'è mio fratello?\nIo non lo so, ma lei dice che torna a casa adesso, perché è già tardi.\n"
        "Grazie, ma io resto qui. Allora andiamo, che è tardi e c'è molto lavoro per noi.\nVuoi venire con noi? Sì, certo, perché no. Anche lui viene con me.\n";
    struct S { const std::string* text; const char* lang; };
    const S ss[] = {{&pt_br, "pt-BR"}, {&pt_pt, "pt-PT"}, {&es, "es"}, {&en, "en"}, {&fr, "fr"}, {&de, "de"}, {&it, "it"}};
    for (const S& s : ss) {
      const text_lang::Guess g = text_lang::guess(*s.text);
      if (g.lang != s.lang) std::fprintf(stderr, "FAIL words %s: %s (%d/%d br %d pt %d)\n", s.lang, g.lang.c_str(), g.hits, g.runner, g.br, g.pt);
      assert(g.lang == s.lang);
      ++n;
    }
    // the same Portuguese in Windows-1252 (an old .srt), in UTF-16 with its mark, as an ASS file
    std::string w1252;
    for (size_t i = 0; i < pt_br.size(); ++i) {
      const unsigned char c = (unsigned char)pt_br[i];
      if (c == 0xC3 && i + 1 < pt_br.size()) { w1252 += (char)((unsigned char)pt_br[i + 1] + 0x40); ++i; }
      else w1252 += (char)c;
    }
    assert(text_lang::guess(w1252).lang == "pt-BR");
    std::string u16 = "\xFF\xFE";
    for (size_t i = 0; i < pt_br.size();) {
      uint32_t cp = (unsigned char)pt_br[i];
      if (cp >= 0xC0) { cp = ((cp & 31u) << 6) | ((unsigned char)pt_br[i + 1] & 63u); i += 2; } else ++i;
      u16 += (char)(cp & 255); u16 += (char)(cp >> 8);
    }
    assert(text_lang::guess(u16).lang == "pt-BR");
    std::string ass = "[Script Info]\nTitle: English Title Default\n\n[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";
    for (size_t i = 0; i < pt_br.size();) {
      size_t e = pt_br.find('\n', i);
      if (e == std::string::npos) e = pt_br.size();
      const std::string l = pt_br.substr(i, e - i);
      if (l.find("-->") == std::string::npos && !l.empty() && !std::isdigit((unsigned char)l[0])) ass += "Dialogue: 0,0:00:01.00,0:00:03.00,Default,,0,0,0,,{\\i1}" + l + "\n";
      i = e + 1;
    }
    assert(text_lang::guess(ass).lang == "pt-BR");
    // a few words say nothing (unsure, not a guess); the scripts say theirs
    assert(text_lang::guess("1\n00:00:01,000 --> 00:00:02,000\nOk.\n").lang.empty());
    std::string ja, ru;
    for (int i = 0; i < 20; ++i) { ja += "\xe3\x81\x82\xe3\x82\x8a\xe3\x81\x8c\xe3\x81\xa8\xe3\x81\x86\n"; ru += "\xd0\xbf\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82\n"; }
    assert(text_lang::guess(ja).lang == "ja" && text_lang::guess(ru).lang == "ru");
    n += 6;

    // the track tagged "spa" whose words are Portuguese: at the opening English (nothing says it is
    // Portuguese yet), then, the words read (App::lang_heard), the Portuguese one
    Film lie{"etiqueta mente", "C:\\f\\Filme.mkv", {snd(1, "eng", "", true)}, {sub(1, "eng"), sub(2, "spa"), sub(3, "fre")}, 1, 1};
    assert(open_with(lie).second == 1);
    std::vector<Track> v = lie.subs;
    const std::string said = text_lang::guess(pt_br).lang;
    track_lang::read(v, lie.path, [&](const std::string&, const Track& t) { return t.id == 2 ? said : std::string(); });
    assert(v[1].lang_seen == "pt-BR" && !v[1].lang_doubt);
    assert(track_lang::choose_sub(v, false, kBR) == 2);
    assert(track_labels(v)[1] == "Português");
    // the sync's corrected copy of that track (it takes the track's place in the list): read as it
    Track copy = file(9, "sub-sync-copy-3446c56836bd8868.srt");
    copy.lang = "spa"; copy.title = ""; copy.stands_for = "id:2:spa";
    std::vector<Track> w = {sub(1, "eng"), copy};
    track_lang::read(w, lie.path, [&](const std::string& key, const Track&) { return key == "id:2:spa" ? said : std::string(); });
    assert(w[1].lang_seen == "pt-BR" && !w[1].lang_doubt && track_lang::choose_sub(w, false, kBR) == 9);
    Track fcopy = file(10, "sub-sync-copy-93766692c5d68912.srt");
    fcopy.stands_for = "file:" + normalize_path("C:\\Filmes\\filme.pt-BR.srt");
    std::vector<Track> fw = {fcopy};
    track_lang::read(fw, "C:\\Filmes\\filme.mkv");
    assert(fw[0].lang_seen == "pt-BR");
    n += 2;
    // and an unnamed file beside it
    std::vector<Track> u = {sub(1, "eng"), file(2, "filme.srt")};
    track_lang::read(u, "C:\\Filmes\\filme.mkv");
    assert(u[1].lang_doubt && track_lang::choose_sub(u, false, kBR) == 1);
    track_lang::read(u, "C:\\Filmes\\filme.mkv", [&](const std::string&, const Track& t) { return t.external ? said : std::string(); });
    assert(track_lang::choose_sub(u, false, kBR) == 2);
    n += 6;
  }

  // ── 6. a choice by hand, and the next episode ──
  {
    using Store = SettingsStore;
    assert(Store::series_key("C:\\Séries\\Twin Peaks\\Twin Peaks - S01E03.mkv") == Store::series_key("C:\\Séries\\Twin Peaks\\Twin Peaks - S01E04.mkv"));
    assert(!Store::series_key("C:\\s\\Twin.Peaks.S01E03.1080p.mkv").empty());
    assert(Store::series_key("C:\\f\\Teenage Sex and Death at Camp Miasma.mkv").empty());  // (a film on its own)
    assert(Store::series_key("C:\\a\\Show - S01E01.mkv") != Store::series_key("C:\\b\\Show - S01E01.mkv"));  // (another folder, another series)
    Store st;
    Store::SeriesLang* l = st.series_touch("C:\\s\\Adults - S01E02.mkv", 100);
    l->has_sub = true; l->slang = "en"; l->skind = 2; l->alang = "en";
    const Store::SeriesLang* next = st.series_for("C:\\s\\Adults - S01E03.mkv");
    assert(next && next->slang == "en" && next->skind == 2);
    std::vector<Track> ep = {sub(1, "eng"), sub(2, "eng", "SDH", false, true), sub(6, "por")};
    track_lang::read(ep, "");
    assert(track_lang::choose_like(ep, next->slang, next->skind) == 2);
    std::vector<Track> ea = {snd(1, "por", "", true), snd(2, "eng")};
    track_lang::read(ea, "");
    assert(track_lang::choose_audio_like(ea, next->alang) == 2);
    // another film opens as Cue chooses (a choice in one film is not every film's any more)
    assert(st.series_for("C:\\f\\Undertone.mkv") == nullptr);
    n += 7;
  }

  // ── 6b. (1.5, QA; Biel's A) the switch is a choice too: S, the menu's switch, the phone's ──
  // A night of episodes, as App does it: PA::SubVisible through switch_turn (the track made theirs
  // as remember_sub keeps it, "none" for the series when turned off), and each episode opened as
  // subs_at_open does (the file's own choice, else the series', else Cue's).
  {
    using Store = SettingsStore;
    Store st;
    struct Ep { std::string path; int64_t sid = 0; bool visible = true; };
    std::vector<Track> tracks = {sub(1, "eng"), sub(2, "spa"), sub(3, "por", "Brazilian"), sub(4, "por", "Forced", true)};
    track_lang::read(tracks, "");
    // the episode opens: its own choice (RecentItem), else the series', else Cue's (auto_subs)
    auto open_ep = [&](const std::string& path) {
      Ep e; e.path = path;
      const RecentItem* r = st.find(path);
      if (r && r->sid >= 0) e.sid = r->sid;
      else if (const Store::SeriesLang* s = st.series_for(path); s && track_lang::series_sub(s->has_sub, s->slang, s->skind, tracks) >= 0)
        e.sid = track_lang::series_sub(s->has_sub, s->slang, s->skind, tracks);
      else e.sid = track_lang::choose_sub(tracks, false, kBR);
      if (r) e.visible = r->sub_visible;
      st.touch(path, 100, 2400);
      return e;
    };
    auto remember = [&](Ep& e, int64_t id) {  // App::remember_sub
      RecentItem* r = st.find(e.path);
      r->sid = id;
      for (const Track& t : tracks)
        if (t.id == id)
          if (Store::SeriesLang* l = st.series_touch(e.path, 200)) { l->has_sub = true; l->slang = t.lang_seen; l->skind = track_lang::sub_kind_of(t); }
    };
    auto press_s = [&](Ep& e) {  // the S key: as the menu's switch shows it (play.cpp)
      const bool on = !(e.sid != 0 && e.visible);
      const track_lang::SwitchTurn turn = track_lang::switch_turn(on, e.sid, tracks, kBR);
      if (turn.select > 0) e.sid = turn.select;
      if (turn.theirs > 0) remember(e, turn.theirs);
      e.visible = on;
      st.find(e.path)->sub_visible = on;
      if (turn.series_none) assert(st.series_sub_none(e.path, 300));
    };
    Ep e1 = open_ep("C:\\s\\Adults - S01E01.mkv");
    assert(e1.sid == 3 && e1.visible);                   // (Cue's: Portuguese)
    press_s(e1);                                         // S: off
    assert(!e1.visible && e1.sid == 3);                  // the same track, hidden: S again shows it
    Ep e2 = open_ep("C:\\s\\Adults - S01E02.mkv");      // the queue's next episode
    assert(e2.sid == 0);                                 // none, as chosen (it came back before)
    press_s(e2);                                         // one S turns them on (not two)
    assert(e2.sid == 3 && e2.visible);                   // the person's language
    Ep e3 = open_ep("C:\\s\\Adults - S01E03.mkv");
    assert(e3.sid == 3 && e3.visible);                   // on again for the series
    Ep e1b = open_ep("C:\\s\\Adults - S01E01.mkv");     // an episode opened before keeps its own
    assert(e1b.sid == 3 && !e1b.visible);
    // "none" chosen in the menu for a film, then S: kept at the next opening (it came back off)
    Ep f = open_ep("C:\\f\\Undertone.mkv");
    st.find(f.path)->sid = 0; f.sid = 0;                // (the menu's row: note_hand_sub(0))
    assert(!st.series_sub_none(f.path, 300));           // (a film on its own has no series)
    press_s(f);
    assert(f.sid == 3 && f.visible);
    Ep f2 = open_ep("C:\\f\\Undertone.mkv");
    assert(f2.sid == 3 && f2.visible);
    // turned on over a hidden track chosen by Cue: that track becomes the series' language
    Store st2;
    std::vector<Track> en = {sub(1, "eng"), sub(2, "spa")};
    track_lang::read(en, "");
    const track_lang::SwitchTurn t2 = track_lang::switch_turn(true, 2, en, kBR);
    assert(t2.select == -1 && t2.theirs == 2 && !t2.series_none);
    assert(track_lang::switch_turn(true, 0, {}, kBR).theirs == -1);  // (no subtitles: nothing)
    // the series' choice read for an episode whose tracks lack its language: Cue's own
    assert(track_lang::series_sub(true, "fr", 0, en) == -1 && track_lang::series_sub(false, "", 0, en) == -1);
    n += 16;
  }

  // ── 7. kept in state.json ──
  {
    const std::filesystem::path p = std::filesystem::temp_directory_path() / "cue_track_choice_test.json";
    SettingsStore a;
    RecentItem& r = a.touch("C:\\f\\Filme.mkv", 100, 10);
    r.sid = 4; r.sid_lang = "pt-BR"; r.sid_file = normalize_path("C:\\f\\Filme.pt-BR.srt");
    r.heard = {{"id:2:spa", "pt-BR"}, {"file:c:\\f\\filme.srt", "pt"}};
    SettingsStore::SeriesLang* l = a.series_touch("C:\\s\\Show - S01E01.mkv", 50);
    l->has_sub = true; l->slang = "pt-BR"; l->skind = 1; l->alang = "pt-BR";
    assert(a.save(p));
    const std::string json = a.json();
    assert(json.find("\"slang\": \"es-ES\"") == std::string::npos);
    SettingsStore b;
    assert(b.load(p));
    const RecentItem* q = b.find("C:\\f\\Filme.mkv");
    assert(q && q->sid == 4 && q->sid_file == r.sid_file && q->heard.size() == 2);
    for (const auto& [k, v] : q->heard) assert((k == "id:2:spa" && v == "pt-BR") || (k == "file:c:\\f\\filme.srt" && v == "pt"));
    const SettingsStore::SeriesLang* s2 = b.series_for("C:\\s\\Show - S01E02.mkv");
    assert(s2 && s2->has_sub && s2->slang == "pt-BR" && s2->skind == 1 && s2->alang == "pt-BR");
    // (1.5, QA) a 1.4.2 state.json's "slang"/"alang" for every film: neither read nor written back
    {
      const std::filesystem::path old = std::filesystem::temp_directory_path() / "cue_track_choice_old.json";
      std::ofstream(old) << R"({"schema": 6, "prefs": {"slang": "es-ES", "alang": "en", "volume": 80}, "session": {}, "media": []})";
      SettingsStore c;
      assert(c.load(old) && c.volume == 80);
      assert(c.json().find("es-ES") == std::string::npos && c.json().find("\"alang\"") == std::string::npos);
      std::filesystem::remove(old);
      std::filesystem::remove(old.string() + ".bak");
    }
    b.clear_recents(20);
    assert(b.series_langs.empty());
    std::filesystem::remove(p);
    n += 5;
  }

  // ── 8. the online search: Portugal's is not the person's ──
  {
    std::vector<Track> s = {sub(1, "eng"), sub(2, "por", "European")};
    track_lang::read(s, "");
    assert(sub_fetch::should_look(s, "eng", "pt-BR") == sub_fetch::Why::Look);
    std::vector<Track> t = {sub(1, "eng"), sub(2, "spa", "Português (Brasil)")};
    track_lang::read(t, "");
    assert(sub_fetch::should_look(t, "eng", "pt-BR") == sub_fetch::Why::HasOne);
    assert(sub_fetch::should_look({}, "pt-PT", "pt-BR") == sub_fetch::Why::Look);
    n += 3;
  }

  // ── 9. what it costs: nothing a film's opening waits for ──
  {
    std::vector<Track> many;
    for (int i = 1; i <= 64; ++i) many.push_back(sub(i, i % 3 ? "eng" : "spa", i % 5 ? "" : "Português (Brasil)"));
    const auto t0 = std::chrono::steady_clock::now();
    for (int k = 0; k < 100; ++k) {
      std::vector<Track> v = many;
      track_lang::read(v, "C:\\f\\Filme.mkv");
      (void)track_lang::choose_sub(v, false, kBR);
    }
    const double per_open_us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 100;
    std::string big;
    while (big.size() < 65536) big += "1\n00:00:01,000 --> 00:00:03,000\nVocê não vai acreditar no que está acontecendo aqui, cara.\n\n";
    const auto t1 = std::chrono::steady_clock::now();
    const text_lang::Guess g = text_lang::guess(big);
    const double words_us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t1).count();
    assert(g.lang == "pt-BR");
    std::printf("track_choice_test: 64 tracks read and chosen in %.0f us an opening; a subtitle's 64 KB of words in %.0f us (on another thread)\n", per_open_us, words_us);
    assert(per_open_us < 5000 && words_us < 50000);
    n += 2;
  }

  std::printf("track_choice_test: %d checks (%zu real films' tracks, files beside a film, titles, a lying tag read by its words, the next episode, state.json, the online search, the cost)\n",
              n, films.size());
}
