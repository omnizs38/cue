// (1.5, 12/12, Biel) The subtitle search on its own (the online page's "auto", and the look as an
// episode opens) never downloads or writes a program, or anything that is not a subtitle:
//  * only the text formats Cue takes (srt, ass/ssa, vtt), confirmed by the content and never by the
//    name or what the service says; a program, a script, an archive or compressed data, a document
//    or a picture refused by its first bytes, whatever follows them; nothing is ever unpacked
//  * the text is written again by Cue (sub_clean): a subtitle's lines and nothing else ([Fonts] and
//    [Graphics] of an ass left out), and what Cue wrote is still a subtitle
//  * the file's name is Cue's own (the film's name, the language, the format), never the server's;
//    a name with a folder, "..", a reserved Windows name, a stream (":"), a double extension that
//    hides a program, a trailing dot or space, or one too long is refused
//  * written only in Cue's folder for that film, nothing above or beside it, no link on the way
//  * at most kMaxBytes downloaded (cut, and nothing kept, past it); the service's answers read with
//    limits (JSON depth and size), a broken or hostile answer refused without stopping Cue
//  * nothing downloaded is opened with Windows' default program or run
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

#include "../src/core/sub_fetch.h"

namespace fs = std::filesystem;
using sub_fetch::accept;
using sub_fetch::store_name_ok;
using sub_fetch::store_place_ok;

static std::string source(const char* path) {
  std::ifstream f(path);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}

static std::string body(const std::string& src, const char* head) {
  const size_t a = src.find(head);
  assert(a != std::string::npos);
  return src.substr(a, src.find("\n}\n", a) - a);
}

static const std::string kSrt = "1\n00:00:01,000 --> 00:00:02,500\nOlá, mundo.\n\n2\n00:00:03,000 --> 00:00:04,000\nTchau.\n";

int main() {
  int n = 0;
  // ── the content: a subtitle is taken, written again, and still one ──
  {
    auto a = accept(kSrt);
    assert(a && a->ext == "srt"); ++n;
    auto again = accept(a->text);
    assert(again && again->ext == a->ext && again->text == a->text); ++n;  // (the gate before writing)
    auto v = accept("WEBVTT\n\n00:01.000 --> 00:02.000\nhello\n");
    assert(v && (v->ext == "srt" || v->ext == "vtt")); ++n;
    const std::string ass =
        "[Script Info]\nScriptType: v4.00+\n\n[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, "
        "BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, "
        "MarginR, MarginV, Encoding\nStyle: Default,Arial,20,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,2,2,10,10,10,1\n\n"
        "[Fonts]\nfontname: evil.ttf\nAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\n\n"
        "[Graphics]\nfilename: x.png\nBBBBBBBB\n\n"
        "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
        "Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,hello\n";
    auto s = accept(ass);
    assert(s && s->ext == "ass"); ++n;
    assert(s->text.find("[Fonts]") == std::string::npos && s->text.find("evil.ttf") == std::string::npos &&
           s->text.find("[Graphics]") == std::string::npos); ++n;  // (an embedded font or picture is never kept)
    // a subtitle whose words look like a command is only words, in a .srt that nothing runs
    auto cmd = accept("1\n00:00:01,000 --> 00:00:02,000\n@echo off & calc.exe\n");
    assert(cmd && cmd->ext == "srt"); ++n;
  }
  // ── a program or an archive is refused by its first bytes, whatever follows them ──
  {
    const char* magics[] = {"MZ", "\x7f" "ELF", "#!/bin/sh\n", "PK\x03\x04", "PK\x05\x06", "\x1f\x8b\x08", "7z\xbc\xaf\x27\x1c",
                            "Rar!\x1a\x07", "\xfd" "7zXZ", "BZh9", "\x28\xb5\x2f\xfd", "MSCF", "\xd0\xcf\x11\xe0", "%PDF-1.7",
                            "{\\rtf1", "\x89PNG", "\xff\xd8\xff\xe0", "GIF89a"};
    for (const char* m : magics) {
      // the magic, then a perfectly good subtitle: the file is still not taken
      std::string bytes = std::string(m, std::strlen(m)) + "\n" + kSrt;
      assert(sub_fetch::binary_magic(bytes)); ++n;
      assert(!accept(bytes)); ++n;
    }
    assert(!sub_fetch::binary_magic(kSrt)); ++n;
    // a real program's header (with its zeros)
    std::string pe("MZ\x90\0\x03\0\0\0\x04\0\0\0\xff\xff\0\0", 16);
    assert(!accept(pe + kSrt)); ++n;
    // a page, or nothing that has a subtitle's timing
    assert(!accept("<!DOCTYPE html><html><body>" + kSrt + "</body></html>")); ++n;
    assert(!accept("<?xml version=\"1.0\"?>" + kSrt)); ++n;
    assert(!accept("just some words, no timing at all\n")); ++n;
    assert(!accept(std::string("1\n00:00:01,000 --> 00:00:02,000\nhi\0there\n", 40))); ++n;  // (a NUL: binary)
    assert(!accept("")); ++n;
  }
  // ── sizes: the download's cap, and nothing that grows past it once decoded ──
  {
    std::string big = kSrt;
    while (big.size() <= sub_fetch::kMaxBytes) big += kSrt;
    assert(!accept(big)); ++n;
    // Windows-1252 that triples in UTF-8 ("€" is 3 bytes): bounded, refused past twice the cap
    std::string cp1252(sub_fetch::kMaxBytes - 64, '\x80');
    cp1252 = "1\n00:00:01,000 --> 00:00:02,000\n" + cp1252;
    assert(!accept(cp1252)); ++n;
    // UTF-16 with an odd length or a lone surrogate: refused, not read past its end
    assert(!accept(std::string("\xff\xfe" "1\0\n", 5))); ++n;
    assert(!accept(std::string("\xff\xfe\x00\xd8\x31\x00", 6))); ++n;
  }
  // ── the name: always Cue's, and only a subtitle's ──
  {
    for (const char* ok : {"Film.pt-BR.srt", "Film (2021).pt-BR.cue2.ass", "S\xc3\xa9rie - ep 01.pt-BR.vtt", "a.b.c.pt-BR.ssa",
                           "Concerto.pt-BR.srt", "Nulo.pt-BR.srt", "COM10.pt-BR.srt", "Com\xc3\xa9" "dia.pt-BR.srt"})
      { assert(store_name_ok(fs::path(ok))); ++n; }
    for (const char* bad : {"x.srt.exe", "x.exe", "Film.exe.pt-BR.srt", "Film.pt-BR.lnk.srt", "Film.scr.srt", "film.ps1.srt",
                            "con.pt-BR.srt", "CON.srt", "nul.srt", "Aux .pt-BR.srt", "COM1.pt-BR.srt", "lpt9.srt", "com\xc2\xb9.srt",
                            "conin$.srt", "a:stream.srt", "Film.pt-BR.srt:Zone.Identifier", "..\\x.srt", "../Film.pt-BR.srt",
                            "./Film.pt-BR.srt", "folder/../Film.pt-BR.srt", "a..b.srt", "..", ".",
                            "film.pt-BR.srt.", "film.pt-BR.srt ", " film.srt", "film.srt\x01", "film\n.srt", "srt", "film.",
                            "film.txt", "film.sub", "film.html", "fi*lm.srt", "fi?lm.srt", "fi|lm.srt", "fi\"lm.srt", "fi<lm.srt"})
      { assert(!store_name_ok(fs::path(bad))); ++n; }
    assert(!store_name_ok(fs::path(std::string(sub_fetch::kMaxName, 'a') + ".srt"))); ++n;
    // name_beside: the film's own name, the language and one of the four formats, whatever was asked
    auto none = [](const fs::path&) { return false; };
    for (const char* ext : {"srt", "ass", "exe", "srt.exe", "../x", ""}) {
      const fs::path p = sub_fetch::name_beside(fs::path("/data/subtitles/0123456789abcdef/1234/Film (2021).mkv"), "pt-BR", ext, none);
      assert(store_name_ok(p)); ++n;
      const std::string e = p.extension().string();
      assert(e == ".srt" || e == ".ass" || e == ".ssa" || e == ".vtt"); ++n;
    }
    // a hostile language tag: only letters, digits and "-" of it, never a folder
    const fs::path t = sub_fetch::name_beside(fs::path("/d/Film.mkv"), "../../evil", "srt", none);
    assert(t.parent_path() == fs::path("/d") && store_name_ok(t)); ++n;
  }
  // ── the place: exactly Cue's folder for the film ──
  {
    const fs::path dir = fs::temp_directory_path() / "cue-subtitles" / "0123456789abcdef" / "1234";
    assert(store_place_ok(dir / "Film.pt-BR.srt", dir)); ++n;
    assert(store_place_ok(dir / "Film.pt-BR.srt", fs::path(dir.string() + "/"))); ++n;
    assert(!store_place_ok(dir.parent_path() / "Film.pt-BR.srt", dir)); ++n;   // above
    assert(!store_place_ok(dir / "x" / "Film.pt-BR.srt", dir)); ++n;          // below
    assert(!store_place_ok(dir / ".." / "1234" / "Film.pt-BR.srt", dir)); ++n; // (through "..", even back to it)
    assert(!store_place_ok(fs::path("Film.pt-BR.srt"), dir)); ++n;            // relative
    assert(!store_place_ok(dir / "Film.pt-BR.srt", fs::path())); ++n;
    assert(!store_place_ok(dir / "Film.exe", dir)); ++n;
  }
  // ── a broken or hostile answer from the service: refused, nothing stops ──
  {
    std::string deep(100000, '[');
    assert(!sub_fetch::parse_download(deep)); ++n;
    assert(sub_fetch::parse_search(deep).empty()); ++n;
    assert(!sub_fetch::search_answer_valid(deep)); ++n;
    assert(!sub_fetch::parse_download("{\"link\": 12}")); ++n;
    assert(!sub_fetch::parse_download("{\"link\": \"https://evil.example/download/x.srt\"}")); ++n;
    assert(!sub_fetch::parse_download("{\"link\": \"http://www.opensubtitles.com/download/x.srt\"}")); ++n;
    for (const char* link : {"https://www.opensubtitles.com/download/../../x", "https://www.opensubtitles.com/download\\x",
                             "https://user@www.opensubtitles.com/download/x", "https://www.opensubtitles.com:8443/download/x",
                             "https://www.opensubtitles.com.evil.example/download/x", "https://www.opensubtitles.com/elsewhere/x.exe",
                             "https://www.opensubtitles.com/download/x y", "file:///C:/Windows/System32/calc.exe"})
      { assert(!sub_fetch::link_allowed(link)); ++n; }
    assert(sub_fetch::link_allowed("https://www.opensubtitles.com/download/abc/subfile/Film.srt")); ++n;
    // garbage of every kind: no crash, nothing taken
    std::string junk;
    for (int i = 0; i < 4096; ++i) junk += (char)((i * 131 + 7) & 0xff);
    assert(!sub_fetch::parse_download(junk) && sub_fetch::parse_search(junk).empty() && !accept(junk)); ++n;
    assert(sub_fetch::parse_search("{\"data\": [{\"attributes\": {\"files\": [{\"file_id\": \"x\"}]}}]}").empty()); ++n;  // (a type that does not fit: skipped)
  }
  // ── the app: the gate, the cap, and nothing opened or run ──
  {
    const std::string online = source("src/win/sub_online.cpp");
    const std::string fetch = body(online, "void fetch_async(");
    const size_t gate = fetch.find("sub_fetch::store_place_ok(p, dir)");
    assert(gate != std::string::npos); ++n;
    assert(fetch.find("plain_chain(dir,", gate) < fetch.find("write_whole_file(p, d.subtitle->text)", gate)); ++n;
    assert(fetch.find("sub_fetch::accept(d.subtitle->text).has_value()", gate) < fetch.find("write_whole_file(p, d.subtitle->text)", gate)); ++n;
    assert(fetch.find("sub_fetch::name_beside(") != std::string::npos); ++n;  // (Cue's name, never the server's)
    const std::string file = body(online, "static Reply fetch_file(const std::string& link) {");
    assert(file.find("sub_fetch::link_allowed(link)") != std::string::npos && file.find("sub_fetch::kMaxBytes") != std::string::npos); ++n;
    // nothing unpacked: no decompression asked of WinHTTP, no zlib
    for (const char* none : {"WINHTTP_OPTION_DECOMPRESSION", "inflate", "zlib", "Accept-Encoding"})
      { assert(online.find(none) == std::string::npos); ++n; }
    // nothing opened or run, in any of the subtitle's code
    for (const char* f : {"src/win/sub_online.cpp", "src/win/app_online.cpp", "src/core/sub_fetch.cpp", "src/core/sub_clean.cpp",
                          "src/core/sub_store.cpp", "src/core/online_flow.h"}) {
      const std::string s = source(f);
      assert(!s.empty());
      for (const char* run : {"ShellExecute", "CreateProcess", "WinExec", "system(", "_wsystem", "_popen", "IShellLink"})
        { assert(s.find(run) == std::string::npos); ++n; }
    }
  }
  std::printf("Subtitle downloads: only text subtitles by their content, programs and archives refused by their first bytes, never unpacked, Cue's own name and folder only, capped sizes, hostile answers refused, nothing opened or run (%d checks) passed\n", n);
}
