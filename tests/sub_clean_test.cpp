// (1.5) A downloaded subtitle written again by Cue (sub_clean.h): what a subtitle needs stays, the
// rest never reaches the engine. Hostile files (fonts inside, drawings, absurd numbers, huge lines,
// control characters, broken times) and random bytes.
#include "../src/core/sub_clean.h"
#include "../src/core/sub_fetch.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <string>

using sub_clean::rebuild;

static bool has(const std::string& s, const std::string& x) { return s.find(x) != std::string::npos; }
// what is inside the "{...}" blocks (the tags the engine reads); text outside them is only words
static std::string tags_of(const std::string& s) {
  std::string out;
  bool in = false;
  for (char c : s) {
    if (c == '{') in = true;
    else if (c == '}') { in = false; out += '|'; }
    else if (in) out += c;
  }
  return out;
}

int main() {
  int n = 0;
  // ── srt: its timings and words, italic, bold, a colour, {\an8} ──
  {
    auto c = rebuild("1\r\n00:00:01,000 --> 00:00:02,500\r\nOlá, <i>mundo</i>\r\n<b>dois</b> <font color=\"#ff0000\">vermelho</font>\r\n\r\n"
                     "2\r\n00:00:03,000 --> 00:00:04,000\r\n{\\an8}em cima\r\n",
                     "srt");
    assert(c && c->ext == "srt"); ++n;
    assert(c->text == "1\n00:00:01,000 --> 00:00:02,500\nOlá, <i>mundo</i>\n<b>dois</b> <font color=\"#ff0000\">vermelho</font>\n\n"
                      "2\n00:00:03,000 --> 00:00:04,000\n{\\an8}em cima\n\n"); ++n;
    // tags Cue does not know go, their words stay; a font with anything but a colour, a lone "<"
    c = rebuild("1\n00:00:01,000 --> 00:00:02,000\n<script>x</script> <img src=a> <font face=\"x\" color=red onload=y>a</font> 3 < 4\n", "srt");
    assert(c && has(c->text, "\nx  <font color=\"red\">a</font> 3  4\n") && !has(c->text, "script") && !has(c->text, "img")); ++n;
    // ass tags in an srt: only {\anN}
    c = rebuild("1\n00:00:01,000 --> 00:00:02,000\n{\\fs500\\p1}m 0 0 l 9 9{\\an7}a\n", "srt");
    assert(c && has(c->text, "m 0 0 l 9 9{\\an7}a") && !has(c->text, "fs500") && !has(c->text, "\\p1")); ++n;
    // control characters, a long line, too many lines
    std::string many = "1\n00:00:01,000 --> 00:00:02,000\n";
    for (int i = 0; i < 20; ++i) many += "linha\x01\x1b[31m " + std::to_string(i) + "\n";
    many += "\n2\n00:00:03,000 --> 00:00:04,000\n" + std::string(5000, 'x') + "\n";
    c = rebuild(many, "srt");
    assert(c && !has(c->text, "\x01") && !has(c->text, "\x1b") && has(c->text, "linha[31m 7\n") && !has(c->text, "linha[31m 8\n")); ++n;
    assert(!has(c->text, std::string(sub_clean::kMaxLineChars + 1, 'x')) && has(c->text, std::string(sub_clean::kMaxLineChars, 'x'))); ++n;
    // broken times, an end before its start, a subtitle with no words: left out; none left: nothing
    c = rebuild("1\n00:00:05,000 --> 00:00:04,000\nback\n\n2\n00:99:01,000 --> 00:99:02,000\nx\n\n3\n00:00:01,000 --> 00:00:02,000\n<i></i>\n\n"
                "4\n00:00:06,000 --> 00:00:07,000\nok\n", "srt");
    assert(c && c->text == "1\n00:00:06,000 --> 00:00:07,000\nok\n\n"); ++n;
    assert(!rebuild("1\n00:00:05,000 --> 00:00:04,000\nback\n", "srt")); ++n;
    // a text that is not cut in the middle of a character
    c = rebuild("1\n00:00:01,000 --> 00:00:02,000\n" + [] { std::string s; for (int i = 0; i < 300; ++i) s += "ã"; return s; }() + "\n", "srt");
    assert(c && sub_fetch::valid_utf8(c->text)); ++n;
  }
  // ── vtt comes out as srt ──
  {
    auto c = rebuild("WEBVTT\n\nNOTE a note\n\nSTYLE\n::cue { color: red }\n\nid1\n01:02.000 --> 01:03.500 align:start position:10%\n"
                     "<v Ana><c.loud>Oi</c></v> <00:01:02.500><i>tudo</i>\n",
                     "vtt");
    assert(c && c->ext == "srt" && c->text == "1\n00:01:02,000 --> 00:01:03,500\nOi <i>tudo</i>\n\n"); ++n;
  }
  // ── ass: styles and lines written again, the rest left out ──
  {
    const std::string ass =
        "[Script Info]\nTitle: x\nScriptType: v4.00+\nPlayResX: 1920\nPlayResY: 99999\nScaledBorderAndShadow: yes\nYCbCr Matrix: TV.709\n"
        "Original Script: someone\n\n"
        "[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, "
        "StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
        "Style: Default,Arial,60,&H00FFFFFF,&H000000FF,&H00000000,&H80000000,-1,0,0,0,100,100,0,0,1,3,1,2,20,20,40,1\n"
        "Style: Huge,Comic,9000,&HFFFFFF,red,&H0,&H0,1,1,0,0,50000,100,0,0,7,999,999,88,0,0,0,1\n\n"
        "[Fonts]\nfontname: evil.ttf\nM1!-8Z)D)!``````````\n\n"
        "[Graphics]\nfilename: x.png\nM1!-8Z\n\n"
        "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
        "Dialogue: 0,0:00:01.00,0:00:02.50,Default,Ana,0,0,0,Banner;10,{\\i1\\fs40\\c&H00FF00&\\pos(960,540)}Olá, mundo\\Nlinha 2\n"
        "Comment: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,a comment\n"
        "Dialogue: 0,0:00:03.00,0:00:04.00,Default,,0,0,0,,{\\p1}m 0 0 l 100 0 100 100{\\p0}\n"
        "Dialogue: 0,0:00:05.00,0:00:06.00,Default,,0,0,0,,{\\blur500\\be99\\fs9000\\t(0,500,\\fs999)\\clip(m 0 0 l 1 1)\\fe1\\xyz}big\n"
        "Dialogue: 0,0:00:07.00,0:00:08.00,Default,,0,0,0,,{\\fad(200,300)\\move(1,2,3,4)\\k50\\an8\\1a&H80&}kara{\\r}oke\n"
        "Dialogue: 0,0:00:09.00,0:00:08.00,Default,,0,0,0,,backwards\n"
        "Dialogue: 0,0:00:10.00,0:00:11.00,Default,,0,0,0,,{\\fs20}\n";
    auto c = rebuild(ass, "ass");
    assert(c && c->ext == "ass"); ++n;
    const std::string& t = c->text;
    // the parts a subtitle needs, and its settings in range
    assert(t.rfind("[Script Info]\nScriptType: v4.00+\nPlayResX: 1920\nPlayResY: 8192\nScaledBorderAndShadow: yes\nYCbCr Matrix: TV.709\n", 0) == 0); ++n;
    assert(!has(t, "Title") && !has(t, "Original Script")); ++n;
    // fonts and pictures inside: gone
    assert(!has(t, "[Fonts]") && !has(t, "evil.ttf") && !has(t, "[Graphics]") && !has(t, "x.png") && !has(t, "M1!-8Z")); ++n;
    // styles: written in the standard order, each number held in its range
    assert(has(t, "\nStyle: Default,Arial,60,&H00FFFFFF,&H000000FF,&H00000000,&H80000000,-1,0,0,0,100,100,0,0,1,3,1,2,20,20,40,1\n")); ++n;
    assert(has(t, "\nStyle: Huge,Comic,300,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,-1,-1,0,0,1000,100,0,0,1,20,20,9,0,0,0,1\n")); ++n;
    // lines: the tags it knows, in range; the effect and comments gone
    assert(has(t, "\nDialogue: 0,0:00:01.00,0:00:02.50,Default,Ana,0,0,0,,{\\i1\\fs40\\c&H00FF00&\\pos(960,540)}Olá, mundo\\Nlinha 2\n")); ++n;
    assert(!has(t, "Banner") && !has(t, "Comment") && !has(t, "a comment")); ++n;
    // a drawing: the whole line goes; absurd numbers held, transforms and shaped clips gone, unknown tags gone
    assert(!has(t, "m 0 0 l 100")); ++n;
    assert(has(t, ",{\\blur20\\be20\\fs300}big\n") && !has(t, "\\t(") && !has(t, "clip") && !has(t, "fe1") && !has(t, "xyz")); ++n;
    assert(has(t, ",{\\fad(200,300)\\move(1,2,3,4)\\k50\\an8\\1a&H80&}kara{\\r}oke\n")); ++n;
    // an end before its start, a line with no words: gone
    assert(!has(t, "backwards") && !has(t, "0:00:10.00")); ++n;
    // written again, it comes out the same
    auto again = rebuild(t, "ass");
    assert(again && again->text == t); ++n;
  }
  // ── ssa: its own styles (colours as numbers, places numbered its way) and lines ──
  {
    auto c = rebuild("[Script Info]\nScriptType: v4.00\n\n[V4 Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, "
                     "TertiaryColour, BackColour, Bold, Italic, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, AlphaLevel, Encoding\n"
                     "Style: Default,Tahoma,24,16777215,65535,65535,0,-1,0,1,2,1,6,30,30,10,0,0\n\n[Events]\n"
                     "Format: Marked, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
                     "Dialogue: Marked=0,0:00:01.00,0:00:02.00,Default,,0000,0000,0000,,{\\a6}em cima, no meio\n",
                     "ssa");
    assert(c && c->ext == "ass"); ++n;
    assert(has(c->text, "\nStyle: Default,Tahoma,24,&H00FFFFFF,&H0000FFFF,&H0000FFFF,&H00000000,-1,0,0,0,100,100,0,0,1,2,1,8,30,30,10,0\n")); ++n;
    assert(has(c->text, "\nDialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,{\\an8}em cima, no meio\n")); ++n;
  }
  // ── through accept: what comes in from the network is the one written again ──
  {
    auto a = sub_fetch::accept("WEBVTT\n\n00:01.000 --> 00:02.000\n<v x>hi\n");
    assert(a && a->ext == "srt" && a->text == "1\n00:00:01,000 --> 00:00:02,000\nhi\n\n"); ++n;
    assert(!sub_fetch::accept("[Script Info]\n[Fonts]\nfontname: a.ttf\nM1!\n[Events]\nDialogue: 0,0:00:01.00,0:00:02.00,D,,0,0,0,,{\\p1}m 0 0\n")); ++n;
  }
  // ── random bytes and broken files: never a crash, always within measure, written again the same ──
  {
    std::mt19937 rng(11);
    const char* frag[] = {"{", "}", "\\", "(", ")", ",", "-->", "\n", "\r\n", ":", ".", "\\fs", "\\pos(", "\\t(", "\\p1", "\\clip(", "&H",
                          "<i>", "<font color=", "[Events]\n", "[Fonts]\n", "Dialogue: ", "Style: ", "Format: ", "0:00:01.00", "00:00:01,000",
                          "9999999999", "-", "é", "\xe4\xb8\xad", "\\N", " "};
    int taken = 0;
    for (int i = 0; i < 6000; ++i) {
      std::string s;
      const int k = i % 3;
      if (k == 0) s = "1\n00:00:01,000 --> 00:00:02,000\n";
      if (k == 1) s = "[Script Info]\n[V4+ Styles]\nStyle: a,b,1\n[Events]\nDialogue: 0,0:00:01.00,0:00:02.00,a,,0,0,0,,";
      const int parts = (int)(rng() % 60);
      for (int p = 0; p < parts; ++p) s += frag[rng() % (sizeof frag / sizeof *frag)];
      if (rng() % 4 == 0) for (int p = 0; p < 20; ++p) s += (char)(rng() % 256);
      if (!sub_fetch::valid_utf8(s)) continue;
      auto c = rebuild(s, k == 1 ? "ass" : k == 2 && rng() % 2 ? "vtt" : "srt");
      if (!c) continue;
      ++taken;
      assert(sub_fetch::valid_utf8(c->text));
      for (unsigned char ch : c->text) assert(ch >= 0x20 || ch == '\n');
      const std::string tags = tags_of(c->text);
      for (size_t at = 0; (at = tags.find("\\p", at)) != std::string::npos; ++at) assert(tags.compare(at, 4, "\\pos") == 0);  // (never \p1, \pbo)
      assert(!has(tags, "\\t") && (c->ext != "ass" || !has(c->text, "\n[Fonts]")));  // (in an srt, "[Fonts]" is only words)
      for (size_t at = 0; (at = tags.find("clip(", at)) != std::string::npos; ++at)  // (a rectangle: numbers only)
        for (size_t k = at + 5; k < tags.size() && tags[k] != ')'; ++k) assert(std::string("0123456789.,-").find(tags[k]) != std::string::npos);
      if (c->ext == "srt") for (size_t at = 0; (at = c->text.find('{', at)) != std::string::npos; ++at)
        assert(c->text.compare(at, 4, "{\\an") == 0 && c->text[at + 5] == '}');
      auto again = rebuild(c->text, c->ext);
      assert(again && again->text == c->text);  // (what Cue writes, read again, is itself)
    }
    assert(taken > 500); ++n;
  }
  {
    // a line past kMaxLineChars cut inside a tag (fuzz_proto, 2/12: "<i>mundo<"): the half tag goes whole,
    // and the line read again is itself
    for (const std::string& end : {std::string(" <i>mundo</i>"), std::string(" <font color=\"#ffcc00\">mundo"), std::string(" {\\an8}mundo")})
      for (size_t pad = sub_clean::kMaxLineChars - 20; pad <= sub_clean::kMaxLineChars + 2; ++pad) {
        const std::string srt = "1\n00:00:01,000 --> 00:00:02,500\nOl\xc3\xa1" + std::string(pad, 'v') + end + "\n\n";
        auto c = rebuild(srt, "srt");
        assert(c);
        const std::string line = c->text.substr(c->text.find("500\n") + 4);
        assert(line.find('<') == std::string::npos || line.find('>', line.rfind('<')) != std::string::npos);
        assert(line.find('{') == std::string::npos || line.find('}', line.rfind('{')) != std::string::npos);
        auto again = rebuild(c->text, "srt");
        assert(again && again->text == c->text);
      }
    ++n;
  }
  std::printf("Subtitles written again: srt, vtt, ass and ssa keep what a subtitle needs; fonts and pictures inside, drawings, transforms, unknown tags, absurd numbers, control characters and broken lines never reach the engine; random files (%d checks) passed\n", n);
}
