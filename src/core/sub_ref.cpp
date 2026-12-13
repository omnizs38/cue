#include "sub_ref.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

#ifdef _WIN32
#include <windows.h>
#endif

namespace subref {
namespace {

constexpr uint64_t kMaxElement = 48u << 20;  // a Tracks, Cues or moov read whole: never more than this
constexpr size_t kMaxBlock = 1u << 20;        // one subtitle block (a big PGS picture is ~100 kB)
constexpr size_t kMaxLines = 200000;          // per track

// The file, read through a small window (counts what was really read).
class File {
 public:
  explicit File(const std::string& path) {
#ifdef _WIN32
    int n = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, w.data(), n);
    f_ = _wfopen(w.c_str(), L"rb");
#else
    f_ = std::fopen(path.c_str(), "rb");
#endif
    if (f_) {
#ifdef _WIN32
      _fseeki64(f_, 0, SEEK_END);
      size_ = (uint64_t)_ftelli64(f_);
#else
      fseeko(f_, 0, SEEK_END);
      size_ = (uint64_t)ftello(f_);
#endif
    }
  }
  ~File() { if (f_) std::fclose(f_); }
  bool ok() const { return f_ != nullptr; }
  uint64_t size() const { return size_; }
  uint64_t bytes_read() const { return read_; }

  bool read(uint64_t at, size_t n, void* out) {
    if (!f_ || at > size_ || n > size_ - at) return false;
    uint8_t* o = (uint8_t*)out;
    while (n) {
      if (at >= win_at_ && at < win_at_ + win_.size()) {
        const size_t k = std::min(n, (size_t)(win_at_ + win_.size() - at));
        std::memcpy(o, win_.data() + (at - win_at_), k);
        o += k; at += k; n -= k;
        continue;
      }
      if (n >= kWindow) {  // a big read goes straight to the file
        if (!raw(at, n, o)) return false;
        return true;
      }
      win_at_ = at;
      win_.resize((size_t)std::min<uint64_t>(kWindow, size_ - at));
      if (!raw(at, win_.size(), win_.data())) { win_.clear(); return false; }
    }
    return true;
  }

 private:
  static constexpr size_t kWindow = 64 * 1024;
  bool raw(uint64_t at, size_t n, void* out) {
#ifdef _WIN32
    if (_fseeki64(f_, (long long)at, SEEK_SET)) return false;
#else
    if (fseeko(f_, (off_t)at, SEEK_SET)) return false;
#endif
    const size_t got = std::fread(out, 1, n, f_);
    read_ += got;
    return got == n;
  }
  FILE* f_ = nullptr;
  uint64_t size_ = 0, read_ = 0, win_at_ = 0;
  std::vector<uint8_t> win_;
};

uint64_t be(const uint8_t* p, int n) { uint64_t v = 0; for (int i = 0; i < n; ++i) v = v << 8 | p[i]; return v; }

// ── Matroska ─────────────────────────────────────────────────────────
struct El { uint32_t id = 0; uint64_t size = 0, data = 0; bool unknown = false; };

bool vint(File& f, uint64_t at, uint64_t end, bool keep_marker, uint64_t& v, int& len) {
  if (at >= end) return false;
  uint8_t b[8];
  if (!f.read(at, 1, b)) return false;
  len = 1;
  while (len <= 8 && !(b[0] & (0x80 >> (len - 1)))) ++len;
  if (len > 8 || at + len > end || (len > 1 && !f.read(at + 1, len - 1, b + 1))) return false;
  v = keep_marker ? b[0] : (b[0] & (0xFF >> len));
  bool ones = (b[0] & (0xFF >> len)) == (0xFF >> len);
  for (int i = 1; i < len; ++i) { v = v << 8 | b[i]; ones = ones && b[i] == 0xFF; }
  if (!keep_marker && ones) v = ~0ull;
  return true;
}

bool element(File& f, uint64_t at, uint64_t end, El& e) {
  uint64_t id, size; int a, b;
  if (!vint(f, at, end, true, id, a) || a > 4 || !vint(f, at + a, end, false, size, b)) return false;
  e.id = (uint32_t)id;
  e.data = at + a + b;
  e.unknown = size == ~0ull;
  e.size = e.unknown ? end - e.data : size;
  return e.data <= end && e.size <= end - e.data;
}

// An element's children, read whole into memory.
struct Buf {
  std::vector<uint8_t> b;
  bool vint(size_t& at, bool keep, uint64_t& v) const {
    if (at >= b.size()) return false;
    int n = 1; while (n <= 8 && !(b[at] & (0x80 >> (n - 1)))) ++n;
    if (n > 8 || at + n > b.size()) return false;
    v = keep ? b[at] : (b[at] & (0xFF >> n));
    for (int i = 1; i < n; ++i) v = v << 8 | b[at + i];
    at += n; return true;
  }
  bool child(size_t& at, size_t end, uint32_t& id, size_t& d, size_t& s) const {
    uint64_t i, z; size_t p = at;
    if (!vint(p, true, i) || i > 0xFFFFFFFFu || !vint(p, false, z) || p > end || z > end - p) return false;
    id = (uint32_t)i; d = p; s = (size_t)z; at = p + s; return true;
  }
  uint64_t uint(size_t d, size_t s) const { return s >= 1 && s <= 8 ? be(b.data() + d, (int)s) : 0; }
  std::string str(size_t d, size_t s) const {
    std::string r((const char*)b.data() + d, s);
    while (!r.empty() && r.back() == 0) r.pop_back();
    return r;
  }
};

bool read_buf(File& f, const El& e, Buf& out) {
  if (e.size > kMaxElement) return false;
  out.b.resize((size_t)e.size);
  return e.size == 0 || f.read(e.data, (size_t)e.size, out.b.data());
}

struct MkvTrack {
  Track t;
  std::string strip;   // header-stripping bytes put back in front of each block
  std::string header;  // ASS/SSA CodecPrivate
};

void parse_tracks(const Buf& b, std::map<int, MkvTrack>& subs) {
  size_t p = 0; uint32_t id; size_t d, s;
  while (p < b.b.size() && b.child(p, b.b.size(), id, d, s)) {
    if (id != 0xAE) continue;
    MkvTrack m;
    int64_t type = -1;
    std::string lang = "eng", bcp;  // (Matroska's default language)
    size_t q = d; uint32_t cid; size_t cd, cs;
    while (q < d + s && b.child(q, d + s, cid, cd, cs)) {
      if (cid == 0xD7) m.t.number = (int)b.uint(cd, cs);
      else if (cid == 0x83) type = (int64_t)b.uint(cd, cs);
      else if (cid == 0x86) m.t.codec = b.str(cd, cs);
      else if (cid == 0x22B59C) lang = b.str(cd, cs);
      else if (cid == 0x22B59D) bcp = b.str(cd, cs);
      else if (cid == 0x536E) m.t.name = b.str(cd, cs);
      else if (cid == 0x55AA) m.t.forced = b.uint(cd, cs) != 0;
      else if (cid == 0x88) m.t.is_default = b.uint(cd, cs) != 0;
      else if (cid == 0x63A2) m.header = b.str(cd, cs);
      else if (cid == 0x6D80) {  // ContentEncodings > ContentEncoding > ContentCompression
        size_t r = cd; uint32_t eid; size_t ed, es;
        while (r < cd + cs && b.child(r, cd + cs, eid, ed, es)) {
          if (eid != 0x6240) continue;
          size_t u = ed; uint32_t xid; size_t xd, xs;
          while (u < ed + es && b.child(u, ed + es, xid, xd, xs)) {
            if (xid != 0x5034) continue;
            int64_t algo = 0;  // (zlib when not given)
            std::string settings;
            size_t w = xd; uint32_t yid; size_t yd, ys;
            while (w < xd + xs && b.child(w, xd + xs, yid, yd, ys)) {
              if (yid == 0x4254) algo = (int64_t)b.uint(yd, ys);
              else if (yid == 0x4255) settings.assign((const char*)b.b.data() + yd, ys);
            }
            if (algo == 3) m.strip = settings;
            else m.t.compressed = true;
          }
        }
      }
    }
    m.t.language = bcp.empty() ? lang : bcp;
    if (type == 0x11 && m.t.number > 0) {
      m.t.is_text = m.t.codec.rfind("S_TEXT", 0) == 0;
      if (m.t.is_text || m.t.codec == "S_HDMV/PGS") subs[m.t.number] = m;
    }
  }
}

// One subtitle block's payload: a line (text) or, for PGS, whether the display set shows pictures.
struct Block { double time = 0, duration = -1; std::string data; };

// PGS: the display set's composition segment says how many pictures it shows (0: it clears)
int pgs_objects(const std::string& d) {
  size_t p = 0;
  while (p + 3 <= d.size()) {
    const uint8_t type = (uint8_t)d[p];
    const size_t len = ((uint8_t)d[p + 1] << 8) | (uint8_t)d[p + 2];
    if (p + 3 + len > d.size()) break;
    if (type == 0x16 && len >= 11) return (uint8_t)d[p + 3 + 10];
    p += 3 + len;
  }
  return -1;
}

void add_blocks(MkvTrack& m, std::vector<Block>& blocks) {
  std::stable_sort(blocks.begin(), blocks.end(), [](const Block& a, const Block& b) { return a.time < b.time; });
  auto& cues = m.t.cues;
  if (m.t.codec == "S_HDMV/PGS") {
    // a display set with pictures starts a line; the next display set (usually the one that
    // clears) ends it. Compressed blocks can't be looked into: they alternate show / clear.
    for (size_t i = 0; i < blocks.size() && cues.size() < kMaxLines; ++i) {
      const int n = m.t.compressed ? (i % 2 == 0 ? 1 : 0) : pgs_objects(blocks[i].data);
      if (n <= 0) continue;
      subsync::Cue c;
      c.start = blocks[i].time;
      c.end = i + 1 < blocks.size() ? blocks[i + 1].time : c.start + (blocks[i].duration > 0 ? blocks[i].duration : 3);
      if (c.end > c.start) cues.push_back(c);
    }
    return;
  }
  for (size_t i = 0; i < blocks.size() && cues.size() < kMaxLines; ++i) {
    subsync::Cue c;
    c.start = blocks[i].time;
    double dur = blocks[i].duration;
    if (dur <= 0) dur = i + 1 < blocks.size() ? std::min(5.0, blocks[i + 1].time - c.start) : 3;
    c.end = c.start + dur;
    c.text = blocks[i].data;
    if (c.end > c.start) cues.push_back(c);
  }
}

// A Block or SimpleBlock's own header: track number, time relative to its cluster.
bool block_head(const uint8_t* p, size_t n, int& track, int& rel, size_t& head) {
  if (n < 4) return false;
  int len = 1; while (len <= 8 && !(p[0] & (0x80 >> (len - 1)))) ++len;
  if (len > 4 || n < (size_t)len + 3) return false;
  uint64_t v = p[0] & (0xFF >> len);
  for (int i = 1; i < len; ++i) v = v << 8 | p[i];
  track = (int)v;
  rel = (int16_t)((p[len] << 8) | p[len + 1]);
  head = (size_t)len + 3;
  return true;
}

bool read_mkv(File& f, std::vector<Track>& out, ReadStats* stats, bool with_text, int text_number, size_t cap = 0) {
  El head;
  if (!element(f, 0, f.size(), head) || head.id != 0x1A45DFA3 || head.unknown) return false;
  El seg;
  uint64_t at = head.data + head.size;
  for (int guard = 0;; ++guard) {
    if (guard > 8 || !element(f, at, f.size(), seg)) return false;
    if (seg.id == 0x18538067) break;
    at = seg.data + seg.size;
  }
  const uint64_t s0 = seg.data, s1 = seg.data + seg.size;
  uint64_t scale = 1000000, cues_at = 0, first_cluster = 0;
  std::map<int, MkvTrack> subs;
  // the top-level elements before the first cluster (and the index's place, from the SeekHead)
  for (uint64_t p = s0; p < s1;) {
    El e;
    if (!element(f, p, s1, e)) break;
    if (e.id == 0x1F43B675) { first_cluster = p; break; }
    Buf b;
    if (e.id == 0x1549A966 && read_buf(f, e, b)) {
      size_t q = 0; uint32_t id; size_t d, s;
      while (q < b.b.size() && b.child(q, b.b.size(), id, d, s)) if (id == 0x2AD7B1) scale = b.uint(d, s);
    } else if (e.id == 0x1654AE6B && read_buf(f, e, b)) {
      parse_tracks(b, subs);
    } else if (e.id == 0x114D9B74 && read_buf(f, e, b)) {
      size_t q = 0; uint32_t id; size_t d, s;
      while (q < b.b.size() && b.child(q, b.b.size(), id, d, s)) {
        if (id != 0x4DBB) continue;
        size_t r = d; uint32_t cid; size_t cd, cs; uint64_t sid = 0, pos = 0;
        while (r < d + s && b.child(r, d + s, cid, cd, cs)) {
          if (cid == 0x53AB) sid = b.uint(cd, cs);
          else if (cid == 0x53AC) pos = b.uint(cd, cs);
        }
        if (sid == 0x1C53BB6B) cues_at = s0 + pos;
      }
    } else if (e.id == 0x1C53BB6B) {
      cues_at = p;
    }
    if (e.unknown) break;
    p = e.data + e.size;
  }
  if (subs.empty() || !scale) return false;
  const double unit = scale / 1e9;
  std::map<int, std::vector<Block>> blocks;

  // 1. the index: every subtitle block it lists, read where it points
  if (cues_at) {
    El e;
    Buf b;
    if (element(f, cues_at, s1, e) && e.id == 0x1C53BB6B && read_buf(f, e, b)) {
      std::map<uint64_t, std::pair<uint64_t, uint64_t>> clusters;  // position -> (data start, timecode)
      size_t q = 0; uint32_t id; size_t d, s;
      while (q < b.b.size() && b.child(q, b.b.size(), id, d, s)) {
        if (id != 0xBB) continue;
        uint64_t time = 0;
        struct Pos { int track = 0; uint64_t cluster = 0, rel = ~0ull, dur = 0; };
        std::vector<Pos> ps;
        size_t r = d; uint32_t cid; size_t cd, cs;
        while (r < d + s && b.child(r, d + s, cid, cd, cs)) {
          if (cid == 0xB3) time = b.uint(cd, cs);
          else if (cid == 0xB7) {
            Pos pos;
            size_t u = cd; uint32_t xid; size_t xd, xs;
            while (u < cd + cs && b.child(u, cd + cs, xid, xd, xs)) {
              if (xid == 0xF7) pos.track = (int)b.uint(xd, xs);
              else if (xid == 0xF1) pos.cluster = b.uint(xd, xs);
              else if (xid == 0xF0) pos.rel = b.uint(xd, xs);
              else if (xid == 0xB2) pos.dur = b.uint(xd, xs);
            }
            ps.push_back(pos);
          }
        }
        for (auto& pos : ps) {
          auto it = subs.find(pos.track);
          if (it == subs.end() || blocks[pos.track].size() >= kMaxLines) continue;
          Block blk;
          blk.time = time * unit;
          if (pos.dur) blk.duration = pos.dur * unit;
          // the block itself, for its text (or its pictures' count), when the index says where
          bool look = it->second.t.codec == "S_HDMV/PGS" || (with_text && (text_number < 0 || pos.track == text_number)) || !pos.dur;
          // (first_words: that track's first lines only)
          if (cap) look = pos.track == text_number && blocks[pos.track].size() < cap;
          if (cap && pos.track != text_number) continue;
          if (cap && blocks[pos.track].size() >= cap) continue;
          if (look && pos.rel != ~0ull) {
            if (stats) ++stats->blocks_read;
            auto& cl = clusters[pos.cluster];
            if (!cl.first) {
              El c;
              if (element(f, s0 + pos.cluster, s1, c) && c.id == 0x1F43B675) cl.first = c.data;
            }
            El be2;
            if (cl.first && element(f, cl.first + pos.rel, s1, be2) && be2.size <= kMaxBlock) {
              std::vector<uint8_t> raw((size_t)be2.size);
              if (f.read(be2.data, raw.size(), raw.data())) {
                const uint8_t* p = raw.data();
                size_t n = raw.size();
                if (be2.id == 0xA0) {  // BlockGroup: the Block and its duration
                  Buf g; g.b = raw;
                  size_t gq = 0; uint32_t gid; size_t gd, gs;
                  p = nullptr;
                  while (gq < g.b.size() && g.child(gq, g.b.size(), gid, gd, gs)) {
                    if (gid == 0xA1) { p = raw.data() + gd; n = gs; }
                    else if (gid == 0x9B && blk.duration < 0) blk.duration = g.uint(gd, gs) * unit;
                  }
                }
                int tr, rel; size_t h;
                if (p && block_head(p, n, tr, rel, h) && tr == pos.track)
                  blk.data = it->second.strip + std::string((const char*)p + h, n - h);
              }
            }
          }
          blocks[pos.track].push_back(blk);
        }
      }
    }
  }
  bool all_indexed = true;
  for (auto& [n, m] : subs) all_indexed = all_indexed && blocks[n].size() >= 1;
  if (stats) stats->from_index = all_indexed;

  // 2. no index for some track: walk every cluster, keep only the subtitle blocks
  if (!all_indexed && first_cluster && !cap) {
    for (auto& [n, v] : blocks) v.clear();
    for (uint64_t p = first_cluster; p < s1;) {
      El c;
      if (!element(f, p, s1, c)) break;
      if (c.id != 0x1F43B675) { if (c.unknown) break; p = c.data + c.size; continue; }
      uint64_t ctime = 0;
      uint64_t q = c.data, cend = c.data + c.size;
      while (q < cend) {
        El k;
        if (!element(f, q, cend, k)) break;
        if (c.unknown && (k.id == 0x1F43B675 || k.id == 0x1C53BB6B)) { cend = q; break; }  // (the next cluster)
        if (k.id == 0xE7 && k.size <= 8) {
          uint8_t t[8];
          if (f.read(k.data, (size_t)k.size, t)) ctime = be(t, (int)k.size);
        } else if (k.id == 0xA3 || k.id == 0xA0) {
          uint64_t bdata = k.data, bsize = k.size;
          double dur = -1;
          if (k.id == 0xA0) {  // BlockGroup: find its Block and BlockDuration without reading video
            uint64_t g = k.data, gend = k.data + k.size;
            bdata = 0;
            while (g < gend) {
              El x;
              if (!element(f, g, gend, x)) break;
              if (x.id == 0xA1) { bdata = x.data; bsize = x.size; }
              else if (x.id == 0x9B && x.size <= 8) { uint8_t t[8]; if (f.read(x.data, (size_t)x.size, t)) dur = be(t, (int)x.size) * unit; }
              g = x.data + x.size;
            }
          }
          uint8_t h8[12];
          const size_t hn = (size_t)std::min<uint64_t>(bsize, sizeof h8);
          int tr, rel; size_t h;
          if (bdata && f.read(bdata, hn, h8) && block_head(h8, hn, tr, rel, h)) {
            auto it = subs.find(tr);
            if (it != subs.end() && bsize <= kMaxBlock && blocks[tr].size() < kMaxLines) {
              std::string raw((size_t)(bsize - h), '\0');
              if (f.read(bdata + h, raw.size(), raw.data())) {
                Block blk;
                blk.time = ((int64_t)ctime + rel) * unit;
                blk.duration = dur;
                blk.data = it->second.strip + raw;
                blocks[tr].push_back(blk);
              }
            }
          }
        }
        q = k.data + k.size;
      }
      p = cend;
    }
  }
  for (auto& [n, m] : subs) {
    add_blocks(m, blocks[n]);
    m.t.header = m.header;
    out.push_back(m.t);
  }
  return !out.empty();
}

// ── MP4 / MOV ────────────────────────────────────────────────────────
struct Box { uint32_t type = 0; uint64_t data = 0, size = 0; };

bool box(File& f, uint64_t at, uint64_t end, Box& b) {
  uint8_t h[16];
  if (at + 8 > end || !f.read(at, 8, h)) return false;
  uint64_t size = be(h, 4);
  b.type = (uint32_t)be(h + 4, 4);
  uint64_t head = 8;
  if (size == 1) { if (at + 16 > end || !f.read(at + 8, 8, h + 8)) return false; size = be(h + 8, 8); head = 16; }
  else if (size == 0) size = end - at;
  if (size < head || size > end - at) return false;
  b.data = at + head;
  b.size = size - head;
  return true;
}

uint32_t fourcc(const char* s) { return (uint32_t)s[0] << 24 | (uint32_t)s[1] << 16 | (uint32_t)s[2] << 8 | (uint32_t)s[3]; }

// boxes inside a buffer
struct MBuf {
  std::vector<uint8_t> b;
  bool child(size_t& at, size_t end, uint32_t& type, size_t& d, size_t& s) const {
    if (at + 8 > end) return false;
    uint64_t size = be(b.data() + at, 4);
    type = (uint32_t)be(b.data() + at + 4, 4);
    size_t head = 8;
    if (size == 1) { if (at + 16 > end) return false; size = be(b.data() + at + 8, 8); head = 16; }
    else if (size == 0) size = end - at;
    if (size < head || size > end - at) return false;
    d = at + head; s = (size_t)size - head; at += (size_t)size;
    return true;
  }
  bool find(size_t d, size_t s, const char* path, size_t& od, size_t& os) const {
    // path like "mdia/minf/stbl"
    std::string p(path);
    size_t cd = d, cs = s;
    while (!p.empty()) {
      const std::string name = p.substr(0, 4);
      p = p.size() > 5 ? p.substr(5) : "";
      size_t q = cd; uint32_t t; size_t xd, xs; bool found = false;
      while (q < cd + cs && child(q, cd + cs, t, xd, xs)) if (t == fourcc(name.c_str())) { cd = xd; cs = xs; found = true; break; }
      if (!found) return false;
    }
    od = cd; os = cs; return true;
  }
  uint64_t u(size_t at, int n) const { return at + n <= b.size() ? be(b.data() + at, n) : 0; }
};

bool read_mp4(File& f, std::vector<Track>& out, ReadStats* stats, bool with_text, int text_number, size_t cap = 0) {
  uint64_t movie_scale = 1000;
  Box moov{};
  bool have = false;
  for (uint64_t p = 0; p < f.size();) {
    Box b;
    if (!box(f, p, f.size(), b)) break;
    if (b.type == fourcc("moov")) { moov = b; have = true; break; }
    p = b.data + b.size;
  }
  if (!have || moov.size > kMaxElement) return false;
  MBuf m;
  m.b.resize((size_t)moov.size);
  if (!f.read(moov.data, m.b.size(), m.b.data())) return false;
  size_t q = 0; uint32_t t; size_t d, s;
  while (q < m.b.size() && m.child(q, m.b.size(), t, d, s)) {
    if (t == fourcc("mvhd")) movie_scale = m.u(d, 1) == 1 ? m.u(d + 20, 4) : m.u(d + 12, 4);
    if (t != fourcc("trak")) continue;
    size_t hd, hs, md, ms, sd, ss, xd, xs;
    if (!m.find(d, s, "mdia/hdlr", hd, hs) || hs < 12) continue;
    const uint32_t handler = (uint32_t)m.u(hd + 8, 4);
    if (handler != fourcc("sbtl") && handler != fourcc("text") && handler != fourcc("subt")) continue;
    if (!m.find(d, s, "mdia/mdhd", md, ms) || !m.find(d, s, "mdia/minf/stbl", sd, ss)) continue;
    Track tr;
    const bool v1 = m.u(md, 1) == 1;
    const uint64_t scale = v1 ? m.u(md + 20, 4) : m.u(md + 12, 4);
    const uint32_t lang = (uint32_t)(v1 ? m.u(md + 32, 2) : m.u(md + 20, 2));
    tr.language = {char(((lang >> 10) & 31) + 0x60), char(((lang >> 5) & 31) + 0x60), char((lang & 31) + 0x60)};
    if (m.find(d, s, "tkhd", xd, xs)) { tr.number = (int)(m.u(xd, 1) == 1 ? m.u(xd + 20, 4) : m.u(xd + 12, 4)); tr.is_default = (m.u(xd, 4) & 1) != 0; }
    size_t stsd_d, stsd_s;
    if (m.find(sd, ss, "stsd", stsd_d, stsd_s) && stsd_s >= 16) {
      const uint32_t fmt = (uint32_t)m.u(stsd_d + 12, 4);
      tr.codec = {char(fmt >> 24), char(fmt >> 16), char(fmt >> 8), char(fmt)};
      if (tr.codec == "tx3g" && stsd_s >= 20) tr.forced = (m.u(stsd_d + 16, 4) & 0x40000000u) != 0;  // "some samples forced"
    }
    if (tr.codec != "tx3g" || !scale) continue;
    // where the media starts on the film's clock (the edit list's first entries)
    double shift = 0;
    size_t ed, es;
    if (m.find(d, s, "edts/elst", ed, es) && es >= 8) {
      const bool e1 = m.u(ed, 1) == 1;
      const uint64_t n = m.u(ed + 4, 4);
      size_t p = ed + 8;
      for (uint64_t i = 0; i < n && i < 4; ++i) {
        const uint64_t segdur = e1 ? m.u(p, 8) : m.u(p, 4);
        const int64_t mt = e1 ? (int64_t)m.u(p + 8, 8) : (int64_t)(int32_t)m.u(p + 4, 4);
        p += e1 ? 20 : 12;
        if (mt == -1) shift += movie_scale ? segdur / (double)movie_scale : 0;  // an empty edit: a pause first
        else { shift -= mt / (double)scale; break; }
      }
    }
    // the sample table: times (stts), sizes (stsz), places (stsc + stco/co64)
    std::vector<uint64_t> times, durs, sizes, offs;
    size_t a, b2;
    if (m.find(sd, ss, "stts", a, b2)) {
      uint64_t n = m.u(a + 4, 4), tnow = 0;
      for (uint64_t i = 0; i < n && 8 + i * 8 + 8 <= b2; ++i) {
        const uint64_t count = m.u(a + 8 + i * 8, 4), delta = m.u(a + 12 + i * 8, 4);
        for (uint64_t k = 0; k < count && times.size() < kMaxLines * 2; ++k) { times.push_back(tnow); durs.push_back(delta); tnow += delta; }
      }
    }
    if (m.find(sd, ss, "stsz", a, b2)) {
      const uint64_t fixed = m.u(a + 4, 4), n = m.u(a + 8, 4);
      for (uint64_t i = 0; i < n && sizes.size() < times.size(); ++i) sizes.push_back(fixed ? fixed : m.u(a + 12 + i * 4, 4));
    }
    std::vector<uint64_t> chunks;
    if (m.find(sd, ss, "stco", a, b2)) { const uint64_t n = m.u(a + 4, 4); for (uint64_t i = 0; i < n && 8 + i * 4 + 4 <= b2; ++i) chunks.push_back(m.u(a + 8 + i * 4, 4)); }
    else if (m.find(sd, ss, "co64", a, b2)) { const uint64_t n = m.u(a + 4, 4); for (uint64_t i = 0; i < n && 8 + i * 8 + 8 <= b2; ++i) chunks.push_back(m.u(a + 8 + i * 8, 8)); }
    if (m.find(sd, ss, "stsc", a, b2)) {
      const uint64_t n = m.u(a + 4, 4);
      size_t sample = 0;
      for (uint64_t i = 0; i < n; ++i) {
        const uint64_t first = m.u(a + 8 + i * 12, 4), per = m.u(a + 12 + i * 12, 4);
        const uint64_t last = i + 1 < n ? m.u(a + 8 + (i + 1) * 12, 4) : chunks.size() + 1;
        for (uint64_t c = first; c < last && c >= 1 && c <= chunks.size(); ++c) {
          uint64_t o = chunks[(size_t)(c - 1)];
          for (uint64_t k = 0; k < per && sample < sizes.size(); ++k) { offs.push_back(o); o += sizes[sample++]; }
        }
      }
    }
    for (size_t i = 0; i < times.size() && i < sizes.size() && i < offs.size() && tr.cues.size() < kMaxLines; ++i) {
      if (cap && (tr.number != text_number || tr.cues.size() >= cap)) break;  // (first_words)
      if (sizes[i] < 3) continue;  // (an empty sample: the gap between two lines)
      if (!with_text || (text_number >= 0 && tr.number != text_number)) {  // (a sample with text is a line: its time and length are in the table)
        subsync::Cue c;
        c.start = times[i] / (double)scale + shift;
        c.end = c.start + durs[i] / (double)scale;
        if (c.end > c.start) tr.cues.push_back(c);
        continue;
      }
      if (stats) ++stats->blocks_read;
      uint8_t h[2];
      if (!f.read(offs[i], 2, h)) break;
      const size_t len = (size_t)be(h, 2);
      if (!len || len + 2 > sizes[i] || len > 4096) continue;
      std::string text(len, '\0');
      if (!f.read(offs[i] + 2, len, text.data())) break;
      subsync::Cue c;
      c.start = times[i] / (double)scale + shift;
      c.end = c.start + durs[i] / (double)scale;
      c.text = text;
      if (c.end > c.start) tr.cues.push_back(c);
    }
    out.push_back(tr);
  }
  return !out.empty();
}

}  // namespace

bool read_tracks(const std::string& path, std::vector<Track>& out, ReadStats* stats, bool with_text, int text_number) {
  out.clear();
  File f(path);
  if (!f.ok()) return false;
  uint8_t magic[8] = {};
  if (!f.read(0, std::min<uint64_t>(8, f.size()), magic)) return false;
  bool ok;
  if (be(magic, 4) == 0x1A45DFA3) ok = read_mkv(f, out, stats, with_text, text_number);
  else { ok = read_mp4(f, out, stats, with_text, text_number); if (stats) stats->from_index = ok; }
  if (stats) { stats->bytes_read = f.bytes_read(); stats->file_size = f.size(); }
  return ok;
}

std::string first_words(const std::string& path, int text_number, size_t lines) {
  if (text_number < 0 || lines == 0) return {};
  File f(path);
  if (!f.ok()) return {};
  uint8_t magic[8] = {};
  if (!f.read(0, std::min<uint64_t>(8, f.size()), magic)) return {};
  std::vector<Track> out;
  if (be(magic, 4) == 0x1A45DFA3) read_mkv(f, out, nullptr, true, text_number, lines);
  else read_mp4(f, out, nullptr, true, text_number, lines);
  std::string words;
  for (const Track& t : out)
    if (t.number == text_number && t.is_text)
      for (const auto& c : t.cues) {
        if (c.text.empty()) continue;
        std::string line = c.text;
        // (an ASS block: "ReadOrder,Layer,Style,Name,MarginL,MarginR,MarginV,Effect,Text")
        if (t.codec.find("ASS") != std::string::npos || t.codec.find("SSA") != std::string::npos) {
          size_t p = 0;
          for (int k = 0; k < 8 && p != std::string::npos; ++k) p = line.find(',', p ? p + 1 : 0);
          if (p != std::string::npos) line = line.substr(p + 1);
        }
        words += line;
        words += '\n';
      }
  return words;
}

subsync::Subtitle as_subtitle(const Track& t) {
  subsync::Subtitle s;
  if (t.codec == "S_TEXT/ASS" || t.codec == "S_TEXT/SSA") {
    // the track's own header (styles) and its lines as ASS events, so a corrected copy keeps them
    std::string header = t.header;
    if (header.empty()) header = "[Script Info]\nScriptType: v4.00+\n\n[V4+ Styles]\n";
    std::string doc = header;
    if (doc.find("[Events]") == std::string::npos) doc += "\n[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";
    for (auto& c : t.cues) {
      // block: ReadOrder, Layer, Style, Name, MarginL, MarginR, MarginV, Effect, Text
      std::vector<std::string> f;
      size_t at = 0;
      while (f.size() < 8) { const size_t k = c.text.find(',', at); if (k == std::string::npos) break; f.push_back(c.text.substr(at, k - at)); at = k + 1; }
      const std::string text = c.text.substr(std::min(at, c.text.size()));
      auto tm = [](double x) { char b[32]; const long cs = std::lround(std::max(0.0, x) * 100);
        std::snprintf(b, sizeof b, "%ld:%02ld:%02ld.%02ld", cs / 360000, cs / 6000 % 60, cs / 100 % 60, cs % 100); return std::string(b); };
      if (f.size() == 8) doc += "Dialogue: " + f[1] + "," + tm(c.start) + "," + tm(c.end) + "," + f[2] + "," + f[3] + "," + f[4] + "," + f[5] + "," + f[6] + "," + f[7] + "," + text + "\n";
      else doc += "Dialogue: 0," + tm(c.start) + "," + tm(c.end) + ",Default,,0,0,0,," + c.text + "\n";
    }
    subsync::parse_subtitle(doc, s);
    bool words = false;
    for (auto& c : t.cues) words = words || !c.text.empty();
    if (!words) for (auto& c : s.cues) c.speech = c.end - c.start >= 0.1 && c.end - c.start <= 12;
    return s;
  }
  s.format = subsync::SubFormat::Srt;
  s.cues = t.cues;
  for (size_t i = 0; i < s.cues.size(); ++i) s.cues[i].raw_index = i;
  std::stable_sort(s.cues.begin(), s.cues.end(), [](const subsync::Cue& a, const subsync::Cue& b) { return a.start < b.start; });
  bool words = false;  // (times only: the index gave them, the lines themselves were not read)
  for (auto& c : s.cues) words = words || !c.text.empty();
  if (t.is_text && !t.compressed && words) subsync::mark_non_speech(s);
  else for (auto& c : s.cues) c.speech = c.end - c.start >= 0.1 && c.end - c.start <= 12;
  return s;
}

int best_reference(const std::vector<Track>& tracks, int except) {
  size_t most = 0;
  for (auto& t : tracks) most = std::max(most, t.cues.size());
  int best = -1;
  auto rank = [&](const Track& t) { return (t.is_text ? 1000000 : 0) + (long)t.cues.size(); };
  for (int i = 0; i < (int)tracks.size(); ++i) {
    const Track& t = tracks[i];
    if (i == except || t.forced || t.cues.size() < 20 || t.cues.size() * 4 < most) continue;  // (a forced one: few lines)
    if (best < 0 || rank(t) > rank(tracks[best])) best = i;
  }
  return best;
}

}  // namespace subref
