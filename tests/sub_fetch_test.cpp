// (1.5) Subtitles found on their own: when to look, the service's hash and queries, reading and
// choosing its answers, and a downloaded file treated as a suspect (sub_fetch.h).
#include "../src/core/sub_fetch.h"

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>

using namespace sub_fetch;

static Track sub(const std::string& lang, bool external = false, bool forced = false) {
  Track t{1, "sub", lang, "", "subrip"};
  t.external = external;
  t.forced = forced;
  return t;
}

int main() {
  int n = 0;
  // ── when to look ──
  assert(should_look({}, "eng", "pt-BR") == Why::Look); ++n;
  assert(should_look({sub("eng"), sub("spa")}, "eng", "pt-BR") == Why::Look); ++n;
  assert(should_look({sub("por")}, "eng", "pt-BR") == Why::HasOne); ++n;         // (a Portuguese track without its region counts)
  assert(should_look({sub("pt-BR", true)}, "eng", "pt-BR") == Why::HasOne); ++n;  // beside the film, "Filme.pt-BR.srt"
  assert(should_look({sub("por", false, true)}, "eng", "pt-BR") == Why::Look); ++n;  // a forced track only: signs, not a subtitle
  assert(should_look({sub("", true)}, "eng", "pt-BR") == Why::HasUnnamed); ++n;   // a .srt the person put there, no language in its name
  assert(should_look({sub("")}, "eng", "pt-BR") == Why::Look); ++n;               // (an unnamed track inside the file does not stop it)
  assert(should_look({}, "por", "pt-BR") == Why::SoundMine); ++n;                 // dubbed, or made in Portuguese
  assert(should_look({}, "pt-BR", "pt-BR") == Why::SoundMine); ++n;
  assert(should_look({}, "", "pt-BR") == Why::SoundUnknown && should_look({}, "und", "pt-BR") == Why::SoundUnknown); ++n;
  {
    // on its own, a sound that names no language is another one (Biel, 30/11) unless something says otherwise
    Track a{1, "audio", "", "", "aac"}, pt{2, "audio", "por", "", "aac"};
    const double kFilm = 95 * 60;
    // a clip (a music video, a trailer): never on its own; nor a length not known
    assert(should_look_auto({}, {a}, "eng", "pt-BR", "Clip.mp4", 4 * 60) == Why::TooShort &&
           should_look_auto({}, {a}, "eng", "pt-BR", "Clip.mp4", 0) == Why::TooShort &&
           should_look_auto({}, {a}, "eng", "pt-BR", "Clip.mp4", 0.0 / 0.0) == Why::TooShort); ++n;
    assert(should_look_auto({}, {a}, "eng", "pt-BR", "Show.S01E01.mkv", 11 * 60) == Why::Look &&
           should_look_auto({}, {a}, "eng", "pt-BR", "x.mkv", kMinMinutes * 60 - 1) == Why::TooShort); ++n;
    assert(should_look_auto({}, {a}, "", "pt-BR", "Mother Mary.mkv", kFilm) == Why::Look); ++n;
    assert(should_look_auto({sub("eng")}, {a}, "und", "pt-BR", "Film.2024.1080p.mkv", kFilm) == Why::Look); ++n;
    assert(should_look_auto({sub("por")}, {a}, "", "pt-BR", "Film.mkv", kFilm) == Why::HasOne); ++n;
    assert(should_look_auto({sub("", true)}, {a}, "", "pt-BR", "Film.mkv", kFilm) == Why::HasUnnamed); ++n;
    assert(should_look_auto({}, {a, pt}, "", "pt-BR", "Film.mkv", kFilm) == Why::SoundMine); ++n;
    for (const char* f : {"Film.2024.DUBLADO.1080p.mkv", "Film 2024 Nacional.mp4", "Film.2024.DUAL.5.1.mkv", "Film [PT-BR].mkv", "film_pt_br.mkv"})
      assert(should_look_auto({}, {a}, "", "pt-BR", f, kFilm) == Why::SoundMine);
    ++n;
    assert(should_look_auto({}, {a}, "", "pt-BR", "Kill.Bill.Pt.1.2003.mkv", kFilm) == Why::Look &&
           should_look_auto({}, {a}, "", "pt-BR", "Film.Pt.II.mkv", kFilm) == Why::Look); ++n;  // ("Pt.1", "Pt.II": a part)
    assert(should_look_auto({}, {a}, "eng", "pt-BR", "Film.DUBLADO.mkv", kFilm) == Why::Look); ++n;       // (a sound that says its language is believed)
    assert(should_look_auto({}, {a}, "", "fr", "Film.TRUEFRENCH.mkv", kFilm) == Why::SoundMine); ++n;
  }
  assert(should_look({}, "eng", "") == Why::NoLanguage); ++n;
  assert(should_look({}, "jpn", "en") == Why::Look && should_look({sub("eng")}, "jpn", "en") == Why::HasOne); ++n;

  // ── the service's names ──
  assert(api_language("pt-BR") == "pt-br" && api_language("pt") == "pt-br" && api_language("pt-PT") == "pt-pt"); ++n;
  assert(api_language("zh-Hans") == "zh-cn" && api_language("zh-Hant") == "zh-tw"); ++n;
  assert(api_language("en") == "en" && api_language("de") == "de" && api_language("ja") == "ja" && api_language("") == ""); ++n;

  // ── the hash: the size plus the 64-bit words of the first and last 64 KiB (Python reference) ──
  {
    const auto dir = std::filesystem::temp_directory_path() / "cue-sub-fetch";
    std::filesystem::create_directories(dir);
    auto write = [&](const char* name, size_t size, int mul, int add) {
      std::ofstream f(dir / name, std::ios::binary);
      for (size_t i = 0; i < size; ++i) f.put((char)((i * mul + add) & 255));
      return dir / name;
    };
    uint64_t h = 0, sz = 0;
    assert(movie_hash(write("a.bin", 200000, 31, 7), h, sz) && sz == 200000 && hex16(h) == "5f9fe02060a3cd40"); ++n;
    assert(movie_hash(write("b.bin", 65536, 13, 1), h, sz) && hex16(h) == "dfa05f1fe0a04000"); ++n;  // (exactly 64 KiB: the same block twice)
    assert(!movie_hash(write("c.bin", 65535, 1, 0), h, sz)); ++n;                                    // too small
    assert(!movie_hash(dir / "none.bin", h, sz)); ++n;
    std::filesystem::remove_all(dir);
  }

  // ── the queries: alphabetical, lowercase ──
  assert(search_by_hash(0x8e245d9679d31e12ull, "pt-BR") == "/api/v1/subtitles?languages=pt-br&moviehash=8e245d9679d31e12"); ++n;
  assert(query_from_name("The.Last.Film.2021.1080p.WEB-DL.x264.mkv") == "the last film"); ++n;
  assert(query_from_name("RuPaul's Drag Race - S18E15.mkv") == "rupaul's drag race"); ++n;
  assert(query_from_name("Twin_Peaks_S01E05_720p.mkv") == "twin peaks"); ++n;
  assert(query_from_name("1917.2019.2160p.mkv") == "1917"); ++n;  // (a title that is a year)
  {
    const NameParts a = parse_name("Dune.Part.Two.2024.1080p.WEB-DL.mkv"), b = parse_name("Show 1x05 Title.mkv");
    assert(a.title == "dune part two" && a.year == 2024 && a.season == 0); ++n;
    assert(b.title == "show" && b.season == 1 && b.episode == 5); ++n;
  }
  // (as checked against the service, 30/11: spaces as "+", the fields in alphabetical order)
  assert(search_by_name("Mother Mary.mkv", "pt-BR") == "/api/v1/subtitles?languages=pt-br&query=mother+mary"); ++n;
  assert(search_by_name("Dune.Part.Two.2024.1080p.WEB-DL.mkv", "pt-BR") == "/api/v1/subtitles?languages=pt-br&query=dune+part+two&year=2024"); ++n;
  assert(search_by_name("RuPaul's Drag Race - S18E15.mkv", "en") ==
         "/api/v1/subtitles?episode_number=15&languages=en&query=rupaul%27s+drag+race&season_number=18"); ++n;
  assert(search_by_name("1080p.mkv", "en").empty()); ++n;

  // ── the answers ──
  {
    const std::string answer = R"({"total_count":5,"data":[
      {"id":"1","type":"subtitle","attributes":{"language":"pt-BR","download_count":900,"hearing_impaired":false,"ai_translated":false,"machine_translated":false,"from_trusted":false,"release":"popular","moviehash_match":false,"fps":23.976,"files":[{"file_id":11,"file_name":"x.srt"}]}},
      {"id":"2","type":"subtitle","attributes":{"language":"pt-BR","download_count":50,"hearing_impaired":false,"ai_translated":false,"machine_translated":false,"release":"exact","moviehash_match":true,"files":[{"file_id":22}]}},
      {"id":"3","type":"subtitle","attributes":{"language":"pt-BR","download_count":5000,"ai_translated":true,"release":"machine","moviehash_match":true,"files":[{"file_id":33}]}},
      {"id":"4","type":"subtitle","attributes":{"language":"pt-BR","download_count":70,"hearing_impaired":true,"release":"exact, for the deaf","moviehash_match":true,"files":[{"file_id":44}]}},
      {"id":"5","type":"subtitle","attributes":{"language":"pt-BR","download_count":99999,"release":"two cds","files":[{"file_id":55},{"file_id":56}]}},
      {"id":"6","type":"subtitle","attributes":{"language":"pt-BR","release":"no file","files":[]}},
      {"id":"7","type":"subtitle","attributes":{"language":"pt-BR","release":"other spelling","movie_hash_match":true,"download_count":10,"files":[{"file_id":77}]}}
    ]})";
    auto c = parse_search(answer);
    assert(c.size() == 5); ++n;  // (the film in two parts and the one without a file are left out)
    rank(c);
    assert(c[0].file_id == 22 && c[1].file_id == 77); ++n;  // the exact version, most downloaded first
    assert(c[2].file_id == 44); ++n;                        // then the exact one for the deaf
    assert(c[3].file_id == 33); ++n;                        // a machine's translation after people's, even exact
    assert(c[4].file_id == 11 && c[4].fps > 23.9); ++n;     // the popular one that is not this version, last
    assert(parse_search("").empty() && parse_search("[]").empty() && parse_search(R"({"data":{}})").empty()); ++n;
    // what the service says each one is for, and only this film's or this episode's kept
    auto f = parse_search(R"({"data":[
      {"attributes":{"release":"a","feature_details":{"year":2021,"title":"Dune"},"files":[{"file_id":1}]}},
      {"attributes":{"release":"b","feature_details":{"year":2024,"title":"Dune: Part Two"},"files":[{"file_id":2}]}},
      {"attributes":{"release":"c","feature_details":{"season_number":1,"episode_number":5},"files":[{"file_id":3}]}},
      {"attributes":{"release":"d","feature_details":{"season_number":1,"episode_number":6},"files":[{"file_id":4}]}},
      {"attributes":{"release":"e","files":[{"file_id":5}]}}]})");
    assert(f.size() == 5 && f[0].year == 2021 && f[2].season == 1 && f[2].episode == 5); ++n;
    auto film = f; keep_matching(film, parse_name("Dune.Part.Two.2024.mkv"));
    assert(film.size() == 4 && film[0].file_id == 2); ++n;  // (2021's goes; the ones that say no year stay)
    auto ep = f; keep_matching(ep, parse_name("Twin Peaks - S01E05.mkv"));
    assert(ep.size() == 1 && ep[0].file_id == 3); ++n;
    // the title too (as the service answered "mother mary", 30/11: "My Mother Mary", "Mary Poppins Returns"...)
    auto t = parse_search(R"({"data":[
      {"attributes":{"release":"a","feature_details":{"year":2020,"title":"My Mother Mary"},"files":[{"file_id":1}]}},
      {"attributes":{"release":"b","feature_details":{"year":2024,"title":"Mother Mary"},"files":[{"file_id":2}]}},
      {"attributes":{"release":"c","feature_details":{"year":2018,"title":"Mary Poppins Returns"},"files":[{"file_id":3}]}},
      {"attributes":{"release":"d","feature_details":{"title":"The One-Armed Man","parent_title":"RuPaul's Drag Race","season_number":17,"episode_number":1},"files":[{"file_id":4}]}}]})");
    auto mm = t; keep_matching(mm, parse_name("Mother Mary.mkv"));
    assert(mm.size() == 1 && mm[0].file_id == 2); ++n;
    auto rp = t; keep_matching(rp, parse_name("RuPauls.Drag.Race.S17E01.mkv"));
    assert(rp.size() == 1 && rp[0].file_id == 4 && rp[0].title == "RuPaul's Drag Race"); ++n;  // (the series' title for an episode)
    assert(parse_search(R"({"data":[{"attributes":{"files":[{"file_id":-3}]}}]})").empty()); ++n;
  }
  {
    auto d = parse_download(R"({"link":"https://www.opensubtitles.com/download/abc/subfile/x.srt","file_name":"../../evil.srt","requests":3,"remaining":2,"reset_time_utc":"2026-12-01T00:00:00.000Z"})");
    assert(d && d->remaining == 2 && d->reset.rfind("2026-12-01", 0) == 0); ++n;  // (the server's file name is never read)
    assert(!parse_download(R"({"link":"http://www.opensubtitles.com/x.srt"})")); ++n;  // not over https
    assert(!parse_download(R"({"link":"https://evil.example/opensubtitles.com/x.srt"})")); ++n;
    assert(!parse_download(R"({"link":"https://opensubtitles.com.evil.example/x.srt"})")); ++n;
    assert(!parse_download(R"({"link":"https://user@opensubtitles.com/x.srt"})")); ++n;
    assert(!parse_download(R"({"message":"You have downloaded your allowed 5 subtitles"})")); ++n;
    // exactly the address the service gave its files from (30/11), and its download path only
    assert(link_allowed("https://www.opensubtitles.com/download/B5555E14DE/subfile/x.srt") && link_allowed("https://WWW.opensubtitles.com/download/x")); ++n;
    for (const char* l : {"https://dl.opensubtitles.org/en/download/file/1.srt", "https://opensubtitles.com/download/x", "https://api.opensubtitles.com/download/x",
                          "https://www.opensubtitles.com/x", "https://www.opensubtitles.com/download/../api/v1/x", "https://www.opensubtitles.com/download\\x",
                          "https://xopensubtitles.com/download/x", "https://www.opensubtitles.com:8443/download/x", "https://www.opensubtitles.com/download/a b",
                          "http://www.opensubtitles.com/download/x", "https://www.opensubtitles.com.evil.example/download/x"})
      assert(!link_allowed(l));
    ++n;
  }

  // ── a downloaded file ──
  {
    const std::string srt = "1\r\n00:00:01,000 --> 00:00:02,500\r\nOlá, <i>mundo</i>\r\n\r\n";
    auto a = accept(srt);
    // (written again by Cue: sub_clean_test)
    const std::string clean = "1\n00:00:01,000 --> 00:00:02,500\nOlá, <i>mundo</i>\n\n";
    assert(a && a->ext == "srt" && a->text == clean); ++n;
    a = accept("\xEF\xBB\xBF" + srt);
    assert(a && a->text == clean); ++n;  // the BOM goes
    a = accept("1\n00:00:01,000 --> 00:00:02,500\nOl\xE1, cora\xE7\xE3o \x93sim\x94\n");  // Windows-1252
    assert(a && valid_utf8(a->text) && a->text.find("Olá, coração “sim”") != std::string::npos); ++n;
    a = accept("WEBVTT\n\n01:02.000 --> 01:03.500 align:start\nhello\n");
    assert(a && a->ext == "srt" && a->text == "1\n00:01:02,000 --> 00:01:03,500\nhello\n\n"); ++n;  // (a vtt comes out as srt)
    a = accept("[Script Info]\nScriptType: v4.00+\n\n[V4+ Styles]\n\n[Events]\nDialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,oi\n");
    assert(a && a->ext == "ass"); ++n;
    a = accept("[Script Info]\nScriptType: v4.00\n\n[Events]\nDialogue: Marked=0,0:00:01.00,0:00:02.00,Default,,0,0,0,,oi\n");
    assert(a && a->ext == "ass" && a->text.find("Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,oi") != std::string::npos); ++n;  // (an ssa as ass)
    // UTF-16 (with its BOM) is turned into UTF-8
    {
      std::string u16 = "\xFF\xFE";
      for (char c : std::string("1\n00:00:01,000 --> 00:00:02,000\nhi\n")) { u16 += c; u16 += '\0'; }
      a = accept(u16);
      assert(a && a->ext == "srt" && a->text.find("hi") != std::string::npos); ++n;
    }
    // never: nothing, too big, binary, a page, an archive, text with no timing, a broken ass
    assert(!accept("")); ++n;
    assert(!accept(std::string(kMaxBytes + 1, 'a'))); ++n;
    assert(!accept(srt + std::string(1, '\0') + "x")); ++n;
    assert(!accept("<!DOCTYPE html><html><body>1\n00:00:01,000 --> 00:00:02,000\nx</body></html>")); ++n;
    assert(!accept("1\n00:00:01,000 --> 00:00:02,000\n<script>alert(1)</script>\n")); ++n;
    assert(!accept(std::string("PK\x03\x04", 4) + "1.srt")); ++n;
    assert(!accept("\x1f\x8b\x08\x00 gzip")); ++n;
    assert(!accept("this is not a subtitle at all\njust words\n")); ++n;
    assert(!accept("1\n0:1:2 --> 3\nx\n")); ++n;
    assert(!accept("[Script Info]\nScriptType: v4.00+\nnothing else\n")); ++n;
    assert(!accept("\xFF\xFE\x00\xD8")); ++n;  // (a broken UTF-16 surrogate)
    // UTF-8 checks
    assert(valid_utf8("abc") && valid_utf8("ação 中文 🎬") && !valid_utf8("\xC0\xAF") && !valid_utf8("\xED\xA0\x80") &&
           !valid_utf8("\xE2\x82") && !valid_utf8("\xF4\x90\x80\x80") && !valid_utf8("\x80")); ++n;
    // random bytes never crash it, and whatever comes out is UTF-8 with no NUL
    std::mt19937 rng(7);
    int taken = 0;
    for (int i = 0; i < 4000; ++i) {
      std::string r(rng() % 600, '\0');
      for (char& c : r) c = (char)(rng() % 256);
      if (i % 3 == 0) r = "1\n00:00:01,000 --> 00:00:02,000\n" + r;
      if (auto x = accept(r)) { ++taken; assert(valid_utf8(x->text) && x->text.find('\0') == std::string::npos); }
    }
    assert(taken > 0); ++n;
  }

  // ── how a version is shown: the source and the picture, a word only when it matters ──
  {
    const std::string dot = " \xc2\xb7 ";
    assert(describe("Dune.Part.Two.2024.1080p.WEB-DL.DDP5.1.H.264-FLUX") == "WEB" + dot + "1080p"); ++n;
    assert(describe("Dune.Part.Two.2024.BluRay.x264-SPARKS") == "Blu-ray"); ++n;
    assert(describe("Dune Part Two 2024 Blu Ray 720p") == "Blu-ray" + dot + "720p"); ++n;
    assert(describe("Dune.Part.Two.2024.2160p.UHD.BluRay.HDR10.x265") == "4K" + dot + "HDR"); ++n;
    assert(describe("Dune.Part.Two.2024.2160p.WEB-DL") == "4K" + dot + "WEB"); ++n;
    assert(describe("Show.S01E02.HDTV.x264-LOL") == "TV" && describe("Film.1999.DVDRip.XviD") == "DVD"); ++n;
    assert(describe("Show.S03E04.720p.AMZN.WEBRip") == "WEB" + dot + "720p"); ++n;
    assert(describe("legenda boa") == "" && describe("") == ""); ++n;
    assert(group_of("Dune.Part.Two.2024.1080p.WEB-DL.DDP5.1.H.264-FLUX") == "FLUX" && group_of("x264-NTb.srt") == "NTb"); ++n;
    assert(group_of("Dune.2021.WEB-DL") == "" && group_of("no group") == "" && group_of("a-b c") == ""); ++n;
    auto cand = [](const char* rel, bool hash, bool ai, int64_t dl, bool hearing = false) {
      Candidate c; c.release = rel; c.hash_match = hash; c.ai = ai; c.downloads = dl; c.hearing = hearing; c.file_id = dl + 1; return c;
    };
    std::vector<Candidate> c = {cand("Dune.2024.1080p.WEB-DL-FLUX", true, false, 50), cand("Dune.2024.1080p.BluRay-SPARKS", false, false, 8200),
                                cand("Dune.2024.2160p.HDR", false, false, 3100), cand("Dune.2024.1080p.WEB-DL-AI", false, true, 9999)};
    rank(c);
    auto s = shown(c);
    assert(s.size() == 4 && s[0].label == "WEB" + dot + "1080p" && s[0].tag == Tag::YourFile); ++n;
    assert(s[1].label == "Blu-ray" + dot + "1080p" && s[1].tag == Tag::MostDownloaded); ++n;
    assert(s[2].label == "4K" + dot + "HDR" && s[2].tag == Tag::None); ++n;
    assert(s[3].tag == Tag::AI); ++n;                                        // (its downloads never make it "most downloaded")
    assert(s[0].label != s[3].label && s[3].label == "WEB" + dot + "1080p" + dot + "AI"); ++n;  // two alike: the group tells them apart
    // a single version of people's own: no "most downloaded" (it says nothing); the exact one never gets it
    c = {cand("A.1080p.WEB-DL", true, false, 99999), cand("B.720p.WEB-DL", false, false, 10)};
    s = shown(c);
    assert(s[0].tag == Tag::YourFile && s[1].tag == Tag::None); ++n;
    // a name that says nothing: its place, for the app's "versão {n}"
    c = {cand("legenda boa", false, false, 5), cand("outra", false, false, 3)};
    s = shown(c);
    assert(s[0].label.empty() && s[0].number == 1 && s[1].number == 2 && s[0].tag == Tag::None); ++n;
    assert(shown({}).empty()); ++n;
  }

  // ── the name: always Cue's, beside the film ──
  {
    std::set<std::filesystem::path> taken;
    auto exists = [&](const std::filesystem::path& p) { return taken.count(p) > 0; };
    const std::filesystem::path film = std::filesystem::path("D:") / "Filmes" / "O Filme (2021).mkv";
    const auto a = name_beside(film, "pt-BR", "srt", exists);
    assert(a.parent_path() == film.parent_path() && a.filename() == "O Filme (2021).pt-BR.srt"); ++n;
    taken.insert(a);
    const auto b = name_beside(film, "pt-BR", "srt", exists);
    assert(b.filename() == "O Filme (2021).pt-BR.cue.srt"); ++n;
    taken.insert(b);
    assert(name_beside(film, "pt-BR", "srt", exists).filename() == "O Filme (2021).pt-BR.cue2.srt"); ++n;
    // what a server could slip in never reaches the name
    assert(name_beside(film, "../../x", "srt/../../y", exists).filename() == "O Filme (2021).x.srt"); ++n;
    assert(name_beside(film, "pt-BR", "exe", exists).extension() == ".srt"); ++n;
  }
  // (1.5, B2) the sync not sure of the version Cue chose: the next one, once, never after the exact
  // version, never the same file, never with the day's last download
  {
    auto c = [](int64_t id, bool hash) { Candidate x; x.file_id = id; x.hash_match = hash; return x; };
    const std::vector<Candidate> list = {c(10, false), c(10, false), c(20, false), c(30, false)};
    assert(second_choice(list, 0, -1, false) == 2 && second_choice(list, 0, 5, false) == 2 && second_choice(list, 0, 2, false) == 2); ++n;
    assert(second_choice(list, 2, -1, false) == 3 && second_choice(list, 3, -1, false) == -1); ++n;  // (the last: none after it)
    assert(second_choice(list, 0, -1, true) == -1); ++n;                                          // (once a film)
    assert(second_choice(list, 0, 1, false) == -1 && second_choice(list, 0, 0, false) == -1); ++n;  // (the last download kept)
    const std::vector<Candidate> exact = {c(10, true), c(20, false)};
    assert(second_choice(exact, 0, -1, false) == -1); ++n;  // (made for this very file: the doubt is the sync's)
    assert(second_choice(list, -1, -1, false) == -1 && second_choice(list, 4, -1, false) == -1 && second_choice({}, 0, -1, false) == -1); ++n;
    const std::vector<Candidate> nofile = {c(10, false), c(0, false)};
    assert(second_choice(nofile, 0, -1, false) == -1); ++n;
  }
  std::printf("Subtitles found on their own: when to look, the service's hash, queries and answers, the best first, its link checked, a downloaded file taken only as text and named by Cue (%d checks) passed\n", n);
}
