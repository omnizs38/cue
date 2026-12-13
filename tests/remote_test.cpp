// The remote control's portable half: QR codes, HTTP/WebSocket framing, pairing, files, JSON.
#include "../src/core/qr.h"
#include "../src/core/remote_proto.h"
#include "../src/core/remote_sound.h"
#include "../src/core/json.h"
#include "../src/core/store.h"
#include <filesystem>
#include "../src/core/secret_store.h"
#include <algorithm>
#include <cassert>
#include <regex>
#include <set>
#include "../src/core/i18n.h"
#include "../src/core/strings.h"
#include <fstream>
#include <sstream>
#include <cstdio>
#include <cstring>

using namespace remote;

static void qr_checks() {
  // reference: Project Nayuki's encoder, same text, ECC M, automatic mask (version 3, mask 3)
  static const char* expected[] = {
    "#######.#..#.###...#..#######", "#.....#.#..###..#.#.#.#.....#", "#.###.#..#......#.##..#.###.#",
    "#.###.#.#...#.##.####.#.###.#", "#.###.#..#....#.#.###.#.###.#", "#.....#..#..##.##..##.#.....#",
    "#######.#.#.#.#.#.#.#.#######", "........#####..###.#.........", "#.##.###...#.#.#.#.##.#..#.##",
    "...#...##..#.###.###..#.#...#", ".#..#####....#..#.#.##....##.", "######..###.#...#.#......#..#",
    ".#.####.##.##.##.#####.#.##..", "##.#...#..#.#.#.##.#####...##", "...#..##.#####.###.#....#####",
    "##..#....##.#.#.#..#.#.#...#.", "##.#.#####....##..#....##..#.", "...##..#.#.#..#.#.........##.",
    "#.#.#.#####..###.##.#.#..##..", "...#.#.#.#######.##.#.##..#..", ".#.#.##.#....##..#.########..",
    "........#####....#.##...#####", "#######.###...#.#####.#.##.#.", "#.....#.#..#.##.#.###...##..#",
    "#.###.#..####..####.########.", "#.###.#.#..#.#.#.##.....#.#.#", "#.###.#.#.###.#.#.#.##......#",
    "#.....#...##...#..#.##.##..#.", "#######.#.##...##...#..###.#.",
  };
  QrCode q = qr_encode("http://192.168.0.12:7878/#c=4812", QrEcc::M);
  assert(q.version == 3 && q.mask == 3 && q.size == 29);
  for (int y = 0; y < q.size; ++y)
    for (int x = 0; x < q.size; ++x) assert(q.dark(x, y) == (expected[y][x] == '#'));
  assert(!q.dark(-1, 0) && !q.dark(0, 99));
  // capacity: version 10-M holds 213 bytes; one more does not fit
  assert(qr_encode(std::string(213, 'a')).version == 10);
  assert(qr_encode(std::string(214, 'a')).size == 0);
  assert(qr_encode("x", QrEcc::L).version == 1);
}

static void http_checks() {
  Request r;
  size_t hl = 0;
  std::string req = "GET /list?k=abc&p=C%3A%5CV%C3%ADdeos+novos HTTP/1.1\r\nHost: 192.168.0.12:7878\r\nUser-Agent: x\r\n\r\n";
  assert(parse_request(req.substr(0, 20), r, hl) == 0);
  assert(parse_request(req, r, hl) == 1 && hl == req.size());
  assert(r.method == "GET" && r.path == "/list");
  assert(r.query["k"] == "abc" && r.query["p"] == "C:\\Vídeos novos");
  assert(r.headers["host"] == "192.168.0.12:7878");
  assert(parse_request("garbage\r\n\r\n", r, hl) == -1);
  assert(parse_request(std::string(kMaxRequest + 10, 'a'), r, hl) == -1);
  assert(url_decode(url_encode("a b/ç?&=")) == "a b/ç?&=");
  std::string resp = http_response(200, "text/plain", "hi");
  assert(resp.find("Content-Length: 2\r\n") != std::string::npos && resp.substr(resp.size() - 2) == "hi");
}

static void ws_checks() {
  // RFC 6455's own example
  assert(ws_accept("dGhlIHNhbXBsZSBub25jZQ==") == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");
  assert(hex(sha1("abc")) == "a9993e364706816aba3e25717850c26c9cd0d89d");
  assert(base64("") == "" && base64("f") == "Zg==" && base64("fo") == "Zm8=" && base64("foo") == "Zm9v");
  // a masked "Hello" from the RFC
  const unsigned char masked[] = {0x81, 0x85, 0x37, 0xfa, 0x21, 0x3d, 0x7f, 0x9f, 0x4d, 0x51, 0x58};
  Frame f;
  size_t used = 0;
  std::string buf((const char*)masked, sizeof masked);
  assert(ws_decode(buf.substr(0, 5), f, used) == 0);
  assert(ws_decode(buf, f, used) == 1 && used == sizeof masked && f.opcode == WS_TEXT && f.payload == "Hello");
  const unsigned char unmasked[] = {0x81, 0x05, 'H', 'e', 'l', 'l', 'o'};
  assert(ws_decode(std::string((const char*)unmasked, sizeof unmasked), f, used) == -1);
  std::string out = ws_encode(WS_TEXT, std::string(300, 'x'));
  assert((unsigned char)out[0] == 0x81 && (unsigned char)out[1] == 126 && out.size() == 304);
  assert(ws_encode(WS_PONG, "").size() == 2);
}

static void pairing_checks() {
  assert(private_ipv4(0xC0A8000C));   // 192.168.0.12
  assert(private_ipv4(0x0A000001));   // 10.0.0.1
  assert(private_ipv4(0xAC1F0001));   // 172.31.0.1
  assert(!private_ipv4(0xAC200001));  // 172.32.0.1
  assert(!private_ipv4(0x08080808));  // 8.8.8.8
  assert(ipv4_text(0xC0A8000C) == "192.168.0.12");
  assert(device_name("Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X)") == "iPhone");
  assert(device_name("Mozilla/5.0 (Linux; Android 14; Pixel 8)") == "Android");
  assert(device_name("Mozilla/5.0 (Windows NT 10.0)") == "");
  CodeGuard g;
  for (int i = 0; i < 5; ++i) { assert(g.allowed(i)); g.failed(i); }
  assert(g.allowed(5));
  g.failed(5);
  assert(!g.allowed(6) && !g.allowed(64) && g.allowed(66));
}

static void file_checks() {
  assert(is_video_name("a.MKV") && is_audio_name("b.flac") && !is_playable_name("c.srt") && !is_playable_name("d"));
  assert(is_video_name("tape.dv") && is_video_name("TAPE.DIF") && is_video_name("old.divx") && !is_audio_name("tape.dv"));  // camcorder DV, DivX
  assert(natural_less("ep 2.mkv", "ep 10.mkv") && !natural_less("ep 10.mkv", "ep 2.mkv"));
  assert(natural_less("Abc", "abd") && natural_less("a01", "a1b"));
  int s = 0, e = 0;
  assert(episode_of("Show.S01E03.1080p.mkv", s, e) && s == 1 && e == 3);
  assert(episode_of("show s2 e10.mp4", s, e) && s == 2 && e == 10);
  assert(episode_of("Show 1x04.avi", s, e) && s == 1 && e == 4);
  assert(!episode_of("clip 1920x1080.mp4", s, e));
  assert(episode_of("Anime - Ep 12.mkv", s, e) && s == 0 && e == 12);
  assert(episode_of("serie capitulo 7.mp4", s, e) && e == 7);
  assert(!episode_of("the end 2.mp4", s, e));
  assert(!episode_of("movie.mkv", s, e));
  // (1.5, 8/12) a screen's shape is not an episode: Biel's "video-feed-4x5-teste" was S04E05, and
  // a folder of a post's formats played on by itself; "1x01" and "4x05" still are episodes
  for (const char* n : {"video-feed-4x5-teste.mp4", "story-9x16.mp4", "post 1x1.mp4", "banner_16x9.mov", "reel 9x16 final.mp4", "ultrawide 21x9.mkv"})
    assert(!episode_of(n, s, e) && episode_label(n).empty());
  assert(episode_of("Show 1x01.mkv", s, e) && s == 1 && e == 1);
  assert(episode_of("Show 4x05.mkv", s, e) && s == 4 && e == 5);
  assert(episode_of("Show 2x10.mkv", s, e) && s == 2 && e == 10);
  // a lone "e" with a space is "and": "Parte 1 e 2" is not episode 2; "Show E02", "show.e3" are
  assert(!episode_of("Parte 1 e 2.mp4", s, e) && !episode_of("Ato 1 e 2 (ao vivo).mkv", s, e));
  assert(episode_of("Show E02.mkv", s, e) && e == 2 && episode_of("show.e3.mkv", s, e) && e == 3);
  {
    const std::vector<std::string> formats = {"post-1x1.mp4", "post-4x5.mp4", "post-9x16.mp4", "post-16x9.mp4"};
    for (auto& f : formats) assert(next_in_series(f, formats).empty() && series_files(f, formats).size() == 1);
    const std::vector<std::string> sizes = {"clip 1280x720.mp4", "clip 1920x1080.mp4", "clip 3840x2160.mp4"};
    for (auto& f : sizes) assert(next_in_series(f, sizes).empty());
    // a numbered series with a shape in its names still goes on: "aula 1 9x16", "aula 2 9x16"
    const std::vector<std::string> lessons = {"aula 1 9x16.mp4", "aula 2 9x16.mp4", "aula 10 9x16.mp4"};
    assert(next_in_series("aula 2 9x16.mp4", lessons) == "aula 10 9x16.mp4");
  }

  std::vector<std::string> folder = {"Show.S01E10.mkv", "Show.S01E02.mkv", "Show.S01E01.mkv", "Show.S01E01.srt",
                                     "Show.S02E01.mkv", "notes.txt", "Show.S01E03.mkv"};
  assert(next_episode("Show.S01E01.mkv", folder) == "Show.S01E02.mkv");
  assert(next_episode("Show.S01E03.mkv", folder) == "Show.S01E10.mkv");
  assert(next_episode("Show.S01E10.mkv", folder) == "Show.S02E01.mkv");
  assert(next_episode("Show.S02E01.mkv", folder).empty());
  std::vector<std::string> plain = {"aula 10.mp4", "aula 2.mp4", "aula 1.mp4", "leia.pdf"};
  assert(next_episode("aula 2.mp4", plain) == "aula 10.mp4");
  assert(next_episode("aula 10.mp4", plain).empty());
  assert(next_episode("solo.mp4", {"solo.mp4"}).empty());
  assert(looks_like_series(folder) && !looks_like_series(plain));

  assert(path_within("C:\\Users\\a\\Videos", "C:\\Users\\a\\Videos\\x\\y.mkv"));
  assert(path_within("C:\\Users\\a\\Videos", "c:/users/A/videos"));
  assert(!path_within("C:\\Users\\a\\Videos", "C:\\Users\\a\\VideosX\\y.mkv"));
  assert(!path_within("C:\\Users\\a\\Videos", "C:\\Users\\a\\Videos\\..\\secret.txt"));
  assert(!path_within("C:\\Users\\a\\Videos", "C:\\Users\\a"));
  assert(path_within("D:\\", "D:\\Filmes\\a.mkv"));
  assert(!path_within("", "C:\\x"));
}

static void json_checks() {
  State s;
  s.playing_view = true;
  s.file = "Fala \"aí\".mkv";
  s.pos = 12.5;
  s.dur = 100;
  s.next = "S01E04";
  JVal j;
  assert(json_parse(state_json(s), j));
  assert(j["t"].str() == "state" && j["view"].str() == "play" && j["file"].str() == "Fala \"aí\".mkv");
  assert(j["pos"].num() == 12.5 && j["sub"]["posDefault"].num() == 93 && j["next"].str() == "S01E04");
  // (1.5, 8/12) the name shown: the film's as people say it, sent only when there is one
  assert(j["name"].t == JVal::Null);
  s.name = "Severance \xc2\xb7 S02E03";
  assert(json_parse(state_json(s), j) && j["name"].str() == "Severance \xc2\xb7 S02E03" && j["file"].str() == "Fala \"aí\".mkv");
  s.name.clear();
  {
    std::string t, sub;
    card_words("Severance.S02E03.Who.Is.Alive.2160p.ATVP.WEB-DL.DDP5.1.Atmos.DV.HDR.H.265-FLUX.mkv", t, sub);
    assert(t == "Severance" && sub == "S02E03");
    std::ifstream page("assets/remote/index.html", std::ios::binary), app("src/win/app_remote.cpp", std::ios::binary);
    std::stringstream ps, as; ps << page.rdbuf(); as << app.rdbuf();
    assert(ps.str().find("$('file').textContent = song ? S.title : (S.name || stem(S.file));") != std::string::npos);
    assert(as.str().find("remote::card_words(st.file, t, sub);") != std::string::npos && as.str().find("st.name = named;") != std::string::npos);
  }
  // (a broken container's huge length stays bounded and valid for the page)
  s.pos = 1e300; s.dur = 1e300;
  assert(json_parse(state_json(s), j) && j["pos"].num() == 1e9 && j["dur"].num() == 1e9);
  s.pos = 12.5; s.dur = 100;
  // the file before this one in the queue: the phone's back button asks the PC for it ("prev")
  assert(j["prev"].str().empty());
  s.prev = "02 song.mp3";
  assert(json_parse(state_json(s), j) && j["prev"].str() == "02 song.mp3");
  s.prev.clear();
  assert(j["lang"].t == JVal::Null);  // unset: omitted
  s.lang = "ru";
  assert(json_parse(state_json(s), j) && j["lang"].str() == "ru");  // the page reloads its words when this changes
  // music: the song's title and artist travel with the state; a film never sends them
  s.title = "Dream Sequence"; s.artist = "Jane Remover \xc2\xb7 Census Designated";
  assert(json_parse(state_json(s), j) && j["title"].t == JVal::Null);
  s.audio_only = true;
  assert(json_parse(state_json(s), j) && j["title"].str() == "Dream Sequence" && j["artist"].str() == "Jane Remover \xc2\xb7 Census Designated");
  s.audio_only = false; s.title.clear(); s.artist.clear();
  // a film's chapters: two or more travel (start to the ms, rounded up, so a jump lands inside
  // its chapter); one alone, or none (the PC has them off), not at all
  s.chapters = {{0, "Abertura"}};
  assert(json_parse(state_json(s), j) && j["ch"].t == JVal::Null);
  s.chapters = {{0, "Abertura"}, {1190.0004, ""}, {2310.5, "A \"liga\xc3\xa7\xc3\xa3o\""}};
  assert(json_parse(state_json(s), j) && j["ch"].t == JVal::Arr && j["ch"].a.size() == 3);
  assert(j["ch"].a[1].a[0].num() == 1190.001 && j["ch"].a[1].a[1].str().empty());
  assert(j["ch"].a[2].a[0].num() == 2310.5 && j["ch"].a[2].a[1].str() == "A \"liga\xc3\xa7\xc3\xa3o\"");
  s.chapters.clear();
  // the words of Windows' media card
  {
    std::string t, u;
    card_words("Twin.Peaks.S01E03.1080p.WEB.mkv", t, u); assert(t == "Twin Peaks" && u == "S01E03");
    card_words("Blade.Runner.2049.2017.2160p.UHD.BluRay.x265.mkv", t, u); assert(t == "Blade Runner 2049" && u == "2017");
    card_words("1917.2019.1080p.mkv", t, u); assert(t == "1917" && u == "2019");
    card_words("C:\\Filmes\\Mr. Robot - pilot.mp4", t, u); assert(t == "Mr. Robot - pilot" && u.empty());
    card_words("[Group] Some_Movie_(2008)_[1080p].mkv", t, u); assert(t == "Some Movie" && u == "2008");
    card_words("vacation clip.mov", t, u); assert(t == "vacation clip" && u.empty());
    card_words("2019.mp4", t, u); assert(t == "2019" && u.empty());
  }
  Command c;
  assert(parse_command("{\"c\":\"seek\",\"v\":61.5}", c) && c.c == "seek" && c.has_v && c.v == 61.5);
  assert(parse_command("{\"c\":\"prev\"}", c) && c.c == "prev" && !c.has_v);  // since 1.4: the PC picks the file
  assert(parse_command("{\"c\":\"open\",\"path\":\"C:\\\\a.mkv\"}", c) && c.path == "C:\\a.mkv" && !c.has_v);
  assert(!parse_command("{\"v\":1}", c) && !parse_command("nope", c) && !parse_command("[1]", c));
  // (1.5, 7/12) the PC's switches and the window's full screen, always said
  assert(json_parse(state_json(s), j) && j["even"].t == JVal::Bool && !j["even"].boolean() && j["autoplay"].boolean() && !j["fs"].boolean());
  s.even_volume = true; s.auto_next = false; s.fullscreen = true;
  assert(json_parse(state_json(s), j) && j["even"].boolean() && !j["autoplay"].boolean() && j["fs"].boolean());
  // the online page: only for a film that can look; [label, word, chosen], cut at 80 bytes, 40 at most
  assert(j["online"].t == JVal::Null);
  s.online_available = true; s.online_auto = true; s.online_state = 2;
  s.online = {{"WEB \xc2\xb7 1080p", "seu arquivo", true}, {"Blu-ray \xc2\xb7 720p", "", false}};
  assert(json_parse(state_json(s), j) && j["online"]["av"].boolean() && j["online"]["auto"].boolean() && j["online"]["st"].num() == 2);
  assert(j["online"]["v"].a.size() == 2 && j["online"]["v"].a[0].a[0].str() == "WEB \xc2\xb7 1080p" && j["online"]["v"].a[0].a[1].str() == "seu arquivo");
  assert(j["online"]["v"].a[0].a[2].boolean() && !j["online"]["v"].a[1].a[2].boolean() && j["online"]["v"].a[1].a[1].str().empty());
  s.online_state = 99; s.online.assign(50, {std::string(70, 'a') + "\xc3\xa7\xc3\xa7\xc3\xa7\xc3\xa7\xc3\xa7\xc3\xa7", "", false});
  assert(json_parse(state_json(s), j) && j["online"]["st"].num() == 6 && j["online"]["v"].a.size() == kMaxOnlineRows);
  {
    const std::string l = j["online"]["v"].a[0].a[0].str();  // (never half a character: 70 + 4 whole "ç" and "…")
    assert(l == std::string(70, 'a') + "\xc3\xa7\xc3\xa7\xc3\xa7\xc3\xa7\xc3\xa7\xe2\x80\xa6" && l == cut_text(s.online[0].label, 80));
  }
  assert(cut_text("curto", 80) == "curto");
  s.online_available = false; s.online.clear();
  assert(json_parse(state_json(s), j) && j["online"].t == JVal::Null);
  // their commands: a switch is 0 or 1; a version by its place and its label; a look is asked, never a number
  for (const char* k : {"fs", "even", "autoplay", "online-auto"}) {
    assert(parse_command(std::string("{\"c\":\"") + k + "\",\"v\":1}", c) && c.c == k && c.v == 1);
    assert(parse_command(std::string("{\"c\":\"") + k + "\",\"v\":0}", c) && c.v == 0);
    assert(!parse_command(std::string("{\"c\":\"") + k + "\",\"v\":2}", c) && !parse_command(std::string("{\"c\":\"") + k + "\"}", c));
  }
  assert(parse_command("{\"c\":\"online-pick\",\"v\":3,\"label\":\"WEB \xc2\xb7 1080p\"}", c) && c.v == 3 && c.label == "WEB \xc2\xb7 1080p");
  assert(!parse_command("{\"c\":\"online-pick\",\"v\":3}", c));                      // (no label: no pick)
  assert(!parse_command("{\"c\":\"online-pick\",\"v\":1.5,\"label\":\"a\"}", c));
  assert(!parse_command("{\"c\":\"online-pick\",\"v\":-1,\"label\":\"a\"}", c));
  assert(!parse_command("{\"c\":\"online-pick\",\"v\":40,\"label\":\"a\"}", c));
  assert(!parse_command("{\"c\":\"online-pick\",\"v\":0,\"label\":\"" + std::string(257, 'a') + "\"}", c));
  assert(parse_command("{\"c\":\"online-search\",\"v\":1}", c) && !parse_command("{\"c\":\"online-search\",\"v\":0}", c));
  std::vector<Entry> es = {{"pasta", "C:\\p", true, false, false, 0, 0}, {"a.mkv", "C:\\p\\a.mkv", false, false, false, 30, 60}};
  assert(json_parse(listing_json("vídeos", "C:\\p", "", es), j));
  assert(j["items"].a.size() == 2 && j["items"].a[0]["dir"].boolean() && j["items"].a[1]["dur"].num() == 60);
}

// (1.5, 7/12) every word the phone's page names is one it is sent (remote::page_word), and one the
// catalog has: a word left out shows on the phone as its key ("remote.switch_off")
static void page_word_checks() {
  std::ifstream f("assets/remote/index.html", std::ios::binary);
  std::stringstream ss; ss << f.rdbuf();
  const std::string page = ss.str();
  assert(page.size() > 10000);
  std::set<std::string> keys;
  const std::regex quoted("'((?:remote|queue|player|online|audio|more|tip|number)\\.[a-z0-9_]+)'");
  for (auto it = std::sregex_iterator(page.begin(), page.end(), quoted); it != std::sregex_iterator(); ++it) keys.insert((*it)[1]);
  std::set<std::string> catalog;
  for (int i = 0; i < str::kCount; ++i) catalog.insert(i18n::key_name((str::Id)i));
  for (const auto& k : {"online.credit", "online.searching", "audio.even_volume", "more.auto_next", "tip.fullscreen", "remote.switch_off"})
    assert(keys.count(k));
  for (const auto& k : keys) {
    if (k.back() == '_') {  // a key's start, its end chosen as the page goes ('player.skip_' + kind)
      assert(page_word(k) && std::any_of(catalog.begin(), catalog.end(), [&](const std::string& c) { return c.rfind(k, 0) == 0; }));
      continue;
    }
    if (!page_word(k) || !catalog.count(k)) std::fprintf(stderr, "the page's word %s: %s\n", k.c_str(), page_word(k) ? "not in the catalog" : "not sent");
    assert(page_word(k) && catalog.count(k));
  }
  assert(!page_word("account.password") && !page_word("remote") && !page_word("tip.fullscreen.x"));
}

static void store_checks() {
  auto file = std::filesystem::temp_directory_path() / "cue-remote-store.json";
  Store a;
  assert(!a.remote_on && a.remote_sound && !a.remote_folders_set && a.remote_tokens.empty());
  assert(a.news_seen.empty());  // before 1.1 nobody saw a "what's new": an update shows it once
  a.news_seen = "1.1";
  a.remote_on = true;
  a.remote_sound = false;
  a.remote_folders_set = true;
  a.remote_folders = {{"C:\\Users\\a\\Vídeos", true}, {"D:\\Filmes", false}};
  a.remote_tokens = {std::string(64, 'a'), std::string(64, 'b'), "short"};
  a.seal_remote();
  assert(a.remote_sealed.size() == 2);  // a malformed token is never kept
  assert(a.save(file));
  auto read_file = [&] { std::ifstream f(file, std::ios::binary); std::stringstream ss; ss << f.rdbuf(); return ss.str(); };
  {
    const std::string text = read_file();
    assert(text.find("\"credentials\"") != std::string::npos && text.find("\"tokens\"") == std::string::npos);
#ifdef _WIN32
    // Windows: sealed by DPAPI, the credentials themselves nowhere in the file
    assert(text.find("dpapi:") != std::string::npos);
    assert(text.find(std::string(64, 'a')) == std::string::npos && text.find(std::string(64, 'b')) == std::string::npos);
#endif
  }
  Store b;
  assert(b.load(file));
  assert(b.remote_on && !b.remote_sound && b.remote_folders_set && b.remote_folders.size() == 2);
  assert(b.remote_folders[0].path == "C:\\Users\\a\\Vídeos" && b.remote_folders[0].on && !b.remote_folders[1].on);
  // still sealed after loading: opening Cue never waits for the credentials
  assert(b.remote_tokens.empty() && !b.remote_unsealed && b.remote_sealed.size() == 2);
  b.seal_remote();  // nothing to do while sealed: the sealed credentials are not lost
  assert(b.remote_sealed.size() == 2);
  assert(b.unseal_remote() == 0 && b.remote_unsealed);
  assert(b.remote_tokens.size() == 2 && b.remote_tokens[0] == std::string(64, 'a') && b.remote_tokens[1] == std::string(64, 'b'));
  assert(b.news_seen == "1.1");
  // an unchanged state stays byte for byte the same: the sealed form is kept from save to save
  {
    const std::string before = read_file();
    b.seal_remote();
    assert(b.save(file) && read_file() == before);
    // a new phone: only it is sealed; the others keep their form
    b.remote_tokens.push_back(std::string(64, 'c'));
    b.seal_remote();
    assert(b.remote_sealed.size() == 3);
    assert(b.save(file));
    Store c;
    assert(c.load(file) && c.unseal_remote() == 0 && c.remote_tokens.size() == 3 && c.remote_tokens[2] == std::string(64, 'c'));
    // all forgotten (the remote turned off): nothing remains on disk
    c.remote_tokens.clear();
    c.seal_remote();
    assert(c.remote_sealed.empty() && c.save(file));
    Store d;
    assert(d.load(file) && d.remote_unsealed && d.remote_tokens.empty() && d.remote_sealed.empty());
  }
  // a state.json from before 1.4 (credentials in the clear): the phones stay paired, and the
  // next save writes them only sealed
  {
    { std::ofstream f(file, std::ios::binary | std::ios::trunc);
      f << "{\"schema\":2,\"prefs\":{\"remote\":{\"on\":true,\"tokens\":[\"" << std::string(64, 'd') << "\", \"bad\"]}}}"; }
    Store old;
    assert(old.load(file));
    assert(old.remote_unsealed && old.remote_needs_seal && old.remote_tokens.size() == 1 && old.remote_tokens[0] == std::string(64, 'd'));
    // a save before the sealing (a setting changed at once) keeps them as they were
    assert(old.save(file));
    { Store mid; assert(mid.load(file) && mid.remote_needs_seal && mid.remote_tokens.size() == 1); }
    old.seal_remote();
    assert(!old.remote_needs_seal && old.remote_sealed.size() == 1);
    assert(old.save(file));
    const std::string text = read_file();
    assert(text.find("\"tokens\"") == std::string::npos && text.find("\"credentials\"") != std::string::npos);
    Store again;
    assert(again.load(file) && again.unseal_remote() == 0 && again.remote_tokens.size() == 1 && again.remote_tokens[0] == std::string(64, 'd'));
  }
  // what cannot be read back (another account's DPAPI, a damaged entry, a duplicate) is dropped:
  // that phone pairs again; the others are kept
  {
    Store e;
    e.remote_sealed = {"dpapi:AAAA", "garbage", secret::seal(std::string(64, 'e')), secret::seal(std::string(64, 'e'))};
    e.remote_unsealed = false;
    assert(e.unseal_remote() == 3 && e.remote_tokens.size() == 1 && e.remote_sealed.size() == 1);
  }
  std::filesystem::remove(file);
  std::filesystem::remove(file.string() + ".bak");
}

static void sound_checks() {
  auto loop = remote_sound::wav(remote_sound::Kind::Waiting);
  auto chime = remote_sound::wav(remote_sound::Kind::Connected);
  assert(loop.size() > 44 && std::memcmp(loop.data(), "RIFF", 4) == 0 && std::memcmp(loop.data() + 8, "WAVE", 4) == 0);
  assert(chime.size() > 44 && chime.size() < loop.size());
  // the loop is seamless: its first and last samples are both near silence-to-pad continuity
  auto sample = [&](const std::vector<char>& w, size_t i) {
    return (int)(short)((unsigned char)w[44 + i * 2] | (unsigned char)w[45 + i * 2] << 8);
  };
  size_t n = (loop.size() - 44) / 2;
  assert(std::abs(sample(loop, 0) - sample(loop, n - 1)) < 1200);
  int peak = 0;
  for (size_t i = 0; i < n; ++i) peak = std::max(peak, std::abs(sample(loop, i)));
  assert(peak > 500 && peak < 9000);  // audible, never loud
}

int main() {
  qr_checks();
  http_checks();
  ws_checks();
  pairing_checks();
  file_checks();
  json_checks();
  sound_checks();
  page_word_checks();
  store_checks();
  std::puts("remote checks passed");
}
