// (1.5, stability pass) Mutation fuzzing of the readers that open a person's files inside Cue
// itself, outside the engine: a song's cover in its tags (ID3v2, FLAC, MP4, Ogg), a film's shape
// from its header (the window it opens in), a film's own keyframe index (the timeline's
// previews), whether an .ogg holds a picture, the film's subtitle tracks and a subtitle file (the
// sync), and state.json (a damaged settings file). A broken or strange file must give "nothing
// found", never a crash, a read outside the file, a hang or a runaway allocation.
//   tools/fuzz.sh runs it like the others (ASan + UBSan); real files made by ffmpeg, when there is
//   one, are mutated too (build/fuzz/seeds):  fuzz_files <seed> <rounds> [seed folder]
#include "../src/core/cover_art.h"
#include "../src/core/json.h"
#include "../src/core/keyframe_index.h"
#include "../src/core/media_header.h"
#include "../src/core/ogg_kind.h"
#include "../src/core/store.h"
#include "../src/core/sub_ref.h"
#include "../src/core/sub_sync.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using Bytes = std::string;
static std::mt19937_64 rng;

// ── small files of each kind, built here (the real ones come from the seed folder) ──
static Bytes be32(uint32_t v) { return {(char)(v >> 24), (char)(v >> 16), (char)(v >> 8), (char)v}; }
static Bytes box(const char* t, const Bytes& d) { return be32((uint32_t)d.size() + 8) + std::string(t, 4) + d; }
static Bytes full(const char* t, const Bytes& d) { return box(t, Bytes(4, '\0') + d); }
static Bytes id_bytes(uint32_t id) {
  const int n = id > 0xFFFFFF ? 4 : id > 0xFFFF ? 3 : id > 0xFF ? 2 : 1;
  Bytes b;
  for (int i = n - 1; i >= 0; --i) b += (char)(id >> (i * 8));
  return b;
}
static Bytes el(uint32_t id, const Bytes& d) {
  Bytes b = id_bytes(id) + '\x01';
  for (int s = 48; s >= 0; s -= 8) b += (char)((uint64_t)d.size() >> s);
  return b + d;
}
static Bytes u(uint32_t id, uint64_t v) {
  Bytes d;
  for (int s = 56; s >= 0; s -= 8)
    if ((v >> s) || !d.empty() || s == 0) d += (char)(v >> s);
  return el(id, d);
}
static const Bytes kJpeg = Bytes("\xff\xd8\xff\xe0\x00\x10JFIF\x00\x01\x01\x00\x00\x01\x00\x01\x00\x00", 20) + Bytes(40, 'p') + "\xff\xd9";
static std::vector<Bytes> built() {
  std::vector<Bytes> s;
  // ID3v2.3 with a picture
  {
    Bytes apic = Bytes("\x00image/jpeg\x00\x03\x00", 14) + kJpeg;
    Bytes frame = "APIC" + be32((uint32_t)apic.size()) + Bytes(2, '\0') + apic;
    const uint32_t n = (uint32_t)frame.size();
    s.push_back(Bytes("ID3\x03\x00\x00", 6) + (char)((n >> 21) & 127) + (char)((n >> 14) & 127) + (char)((n >> 7) & 127) + (char)(n & 127) + frame +
                Bytes("\xff\xfb\x90\x00", 4) + Bytes(400, '\0'));
  }
  // FLAC with a PICTURE block
  {
    Bytes pic = be32(3) + be32(10) + "image/jpeg" + be32(0) + be32(1) + be32(1) + be32(24) + be32(0) + be32((uint32_t)kJpeg.size()) + kJpeg;
    s.push_back("fLaC" + Bytes("\x00\x00\x00\x22", 4) + Bytes(34, '\x01') + (char)0x86 + (char)(pic.size() >> 16) + (char)(pic.size() >> 8) +
                (char)pic.size() + pic + Bytes(100, '\0'));
  }
  // MP4 song with covr, after mdat
  s.push_back(box("ftyp", "M4A \x00\x00\x02\x00isom") + box("mdat", Bytes(200, 'a')) +
              box("moov", box("udta", full("meta", box("hdlr", Bytes(20, '\0')) + box("ilst", box("covr", box("data", be32(13) + be32(0) + kJpeg)))))));
  // Matroska film: a video track (with a display size) and a text subtitle with two lines in a cluster
  {
    Bytes tracks = el(0xAE, u(0xD7, 1) + u(0x83, 1) + el(0x86, "V_MPEG4/ISO/AVC") + el(0xE0, u(0xB0, 1920) + u(0xBA, 804) + u(0x54B0, 1920) + u(0x54BA, 800))) +
                   el(0xAE, u(0xD7, 2) + u(0x83, 0x11) + el(0x86, "S_TEXT/UTF8") + el(0x22B59C, "por"));
    Bytes block1 = Bytes("\x82\x00\x10\x80", 4) + "Ola mundo";
    Bytes block2 = Bytes("\x82\x00\x40\x80", 4) + "<i>segunda</i>";
    Bytes cluster = el(0x1F43B675, u(0xE7, 0) + el(0xA0, el(0xA1, block1) + u(0x9B, 900)) + el(0xA0, el(0xA1, block2) + u(0x9B, 700)));
    Bytes cues = el(0x1C53BB6B, el(0xBB, u(0xB3, 0) + el(0xB7, u(0xF7, 1) + u(0xF1, 0))));
    s.push_back(el(0x1A45DFA3, el(0x4282, "matroska")) +
                el(0x18538067, el(0x1549A966, u(0x2AD7B1, 1000000) + u(0x4489, 0)) + el(0x1654AE6B, tracks) + cues + cluster));
  }
  // MP4 film: a turned phone video, with a sync-sample table
  {
    const int32_t one = 1 << 16;
    Bytes tk = be32(0) + be32(0) + be32(1) + be32(0) + be32(0) + Bytes(16, '\0');
    for (int32_t m : {0, one, 0, -one, 0, 0, 0, 0, 0x40000000}) tk += be32((uint32_t)m);
    tk += be32(1920u << 16) + be32(1080u << 16);
    Bytes stbl = box("stbl", full("stts", be32(1) + be32(30) + be32(1000)) + full("stss", be32(3) + be32(1) + be32(11) + be32(21)));
    Bytes trak = box("trak", full("tkhd", tk) + box("mdia", full("mdhd", be32(0) + be32(0) + be32(30000) + be32(30000) + be32(0)) +
                                                             full("hdlr", be32(0) + "vide" + Bytes(13, '\0')) + box("minf", stbl)));
    s.push_back(box("ftyp", "isom\x00\x00\x02\x00") + box("moov", trak) + box("mdat", Bytes(64, '\0')));
  }
  // Ogg: a Theora first page (a film), an Opus one (a song)
  s.push_back(Bytes("OggS\x00\x02", 6) + Bytes(20, '\0') + "\x01\x2a" + Bytes("\x80theora\x03\x02", 9) + Bytes(40, '\x01'));
  s.push_back(Bytes("OggS\x00\x02", 6) + Bytes(20, '\0') + "\x01\x13" + "OpusHead\x01\x02" + Bytes(9, '\0'));
  // subtitles
  s.push_back("1\r\n00:00:01,000 --> 00:00:02,500\r\nOl\xc3\xa1 <i>mundo</i>\r\n\r\n2\r\n00:00:03,000 --> 00:00:04,000\r\n{\\an8}x\r\n");
  s.push_back("WEBVTT\n\nNOTE x\n\n01:02.000 --> 01:03.500 align:start\nhello\n\n00:01:04.000 --> 00:01:05.000\n- a\n- b\n");
  s.push_back("[Script Info]\nScriptType: v4.00+\n[V4+ Styles]\nFormat: Name, Fontname, Fontsize\nStyle: Default,Arial,60\n[Events]\n"
              "Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
              "Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,{\\pos(1,2)}oi\\Ntudo\nDialogue: 0,0:00:03.00,0:00:04.00,Default,,0,0,0,,{\\p1}m 0 0{\\p0}\n");
  // state.json
  s.push_back(R"({"version":3,"volume":80,"muted":false,"language":"pt-BR","online_auto":true,"recents":[{"path":"C:\\Films\\a.mkv","pos":12.5,"dur":7200,)"
              R"("aid":2,"sid":3,"syncs":[{"track":"file:C:\\Films\\a.pt-BR.srt","delay":-1.25,"speed":1.001,"how":1,"copy":"","print":"x","algo":3}]}],)"
              R"("queue":["C:\\Music\\b.flac"],"remote_folders":[{"path":"C:\\Videos","on":true}],"window":{"x":10,"y":20,"w":1280,"h":720}})");
  return s;
}

static Bytes mutate(Bytes s) {
  const int n = 1 + (int)(rng() % 10);
  for (int i = 0; i < n; ++i) {
    const size_t at = s.empty() ? 0 : rng() % (s.size() + 1);
    switch (rng() % 9) {
      case 0: if (at < s.size()) s[at] = (char)rng(); break;
      case 1: if (at < s.size()) s[at] ^= (char)(1u << (rng() % 8)); break;
      case 2: s.insert(at, 1, (char)rng()); break;
      case 3: if (at < s.size()) s.erase(at, 1 + rng() % 16); break;
      case 4: s.resize(rng() % (s.size() + 1)); break;  // cut short
      case 5: {  // a size field turned huge, zero or off by a little
        if (at + 4 <= s.size()) {
          static const uint32_t v[] = {0, 1, 7, 8, 0x7fffffff, 0xffffffff, 0x01000000, 0xfffffff8};
          const Bytes b = be32(v[rng() % 8]);
          std::memcpy(&s[at], b.data(), 4);
        }
        break;
      }
      case 6: if (!s.empty()) { const size_t a = rng() % s.size(); s.insert(at, s.substr(a, 1 + rng() % 64)); } break;  // repeated piece
      case 7: if (at < s.size()) s[at] = (char)("\x01\x80\xff\x00\x7f\x1f"[rng() % 6]); break;  // EBML sizes, unknown lengths
      case 8: { static const char* t[] = {"\r\n", "\n\n", " --> ", "99:99:99,999", "-1", "{\\", "<", "\"", "\\u0000", "[", "{", "\xef\xbb\xbf", "\xc3"};
                s.insert(at, t[rng() % 13]); break; }
    }
  }
  if (s.size() > (1u << 20)) s.resize(1u << 20);
  return s;
}

int main(int argc, char** argv) {
  rng.seed(argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 1);
  const long rounds = argc > 2 ? std::atol(argv[2]) : 20000;
  std::vector<Bytes> seeds = built();
  if (argc > 3) {
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(argv[3], ec)) {
      std::ifstream f(e.path(), std::ios::binary);
      Bytes b((std::istreambuf_iterator<char>(f)), {});
      if (!b.empty() && b.size() <= (1u << 20)) seeds.push_back(std::move(b));
    }
  }
  const fs::path tmp = fs::temp_directory_path() / ("cue-fuzz-files-" + std::to_string(argc > 1 ? std::atoll(argv[1]) : 1));
  const std::string tmp_s = tmp.string();
  long found = 0;
  for (long r = 0; r < rounds; ++r) {
    const Bytes b = (r % 16 == 0) ? seeds[rng() % seeds.size()] : mutate(seeds[rng() % seeds.size()]);
    int outside = 0;
    auto read = [&](uint64_t at, size_t n, void* out) {
      if (at > b.size() || n > b.size() - at) { ++outside; return false; }
      if (n) std::memcpy(out, b.data() + at, n);
      return true;
    };
    // the song's cover in its tags
    const std::string cover = cover_art::embedded_in(b);
    if (cover.size() > cover_art::kMaxCoverBytes) { std::printf("FAIL cover larger than its cap\n"); return 1; }
    found += !cover.empty();
    // the film's shape, its keyframes, whether an .ogg is a film
    const VideoShape v = media_header::shape(read, b.size());
    if (v.valid() && !(v.aspect() > 0 && v.aspect() < 1e6)) { std::printf("FAIL odd shape\n"); return 1; }
    const auto k = keyframes::read_index(read, b.size());
    for (size_t i = 1; i < k.size(); ++i) if (!(k[i] > k[i - 1])) { std::printf("FAIL keyframes out of order\n"); return 1; }
    (void)ogg_kind::has_video(std::string_view(b).substr(0, ogg_kind::kHeadBytes));
    // a subtitle file, as the sync reads it
    subsync::Subtitle sub;
    if (subsync::parse_subtitle(b, sub)) (void)subsync::speech_cues(sub);
    // the settings file
    JVal j;
    (void)json_parse(b, j);
    // on disk: the film's subtitle tracks (the sync's reader), the settings, the cover from a file
    if (r % 4 == 0) {
      { std::ofstream o(tmp, std::ios::binary | std::ios::trunc); o.write(b.data(), (std::streamsize)b.size()); }
      std::vector<subref::Track> tracks;
      subref::ReadStats st;
      if (subref::read_tracks(tmp_s, tracks, &st, true)) {
        for (const auto& t : tracks) (void)subref::as_subtitle(t);
        (void)subref::best_reference(tracks);
      }
      SettingsStore store;
      (void)store.load(tmp);
      (void)cover_art::embedded_in_file(tmp_s);
    }
  }
  std::error_code ec;
  fs::remove(tmp, ec);
  std::printf("fuzz_files: %ld rounds, %zu seeds, %ld covers found, clean\n", rounds, seeds.size(), found);
  return 0;
}
