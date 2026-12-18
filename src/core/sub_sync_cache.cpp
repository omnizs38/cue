#include <cctype>
#include "sub_sync_cache.h"

#include <algorithm>
#include <cstdio>

#include "store.h"

namespace subsync {

namespace {
uint64_t fnv64(const std::string& s) {
  uint64_t h = 1469598103934665603ull;
  for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; }
  return h;
}
}  // namespace

std::string text_print(const std::string& bytes) {
  char b[48];
  std::snprintf(b, sizeof b, "s%zu.%016llx", bytes.size(), (unsigned long long)fnv64(bytes));
  return b;
}

std::string film_print(uint64_t film_size) { return "f" + std::to_string(film_size); }

bool stale(const TrackSync& e, const std::string& print_now) {
  if (e.how == SyncHow::Manual) return false;  // (the person's: never redone on its own)
  if (!e.print.empty() && !print_now.empty() && e.print != print_now) return true;
  return e.algo < 0 || (e.algo > 0 && e.algo < kSyncAlgo);
}

bool retry_due(const TrackSync& e, int64_t now, const std::string& version) {
  if (e.fails <= 0) return true;
  if (e.fail_ver != version) return true;  // (a new Cue: start over)
  const int64_t wait = e.fails == 1 ? 0 : e.fails == 2 ? 24 * 3600 : 7 * 24 * 3600;
  return now - e.failed_at >= wait;
}

bool note_failure(int& streak, std::string& last, const std::string& film) {
  if (film != last) { ++streak; last = film; }  // (the same film breaking again is not more evidence)
  return streak >= kBreakerFilms;
}

std::vector<std::string> keep_copies(std::vector<RecentItem>& recents, int64_t now) {
  std::vector<std::string> keep;
  for (auto& r : recents) {
    const bool fresh = !r.ended && now - r.last <= kCopyDays * 24 * 3600;
    for (auto& e : r.syncs) {
      if (e.copy.empty()) continue;
      if (fresh) { keep.push_back(e.copy); continue; }
      e.copy.clear();
      if (e.how != SyncHow::Manual) e.algo = -1;  // (looked at again if the film opens)
    }
  }
  return keep;
}

std::vector<std::string> keep_copies(SettingsStore& store, int64_t now) {
  std::vector<std::string> keep = keep_copies(store.recents, now);
  for (auto& e : store.syncs_kept) {
    if (e.copy.empty()) continue;
    if (now - e.used <= kCopyDays * 24 * 3600) { keep.push_back(e.copy); continue; }
    e.copy.clear();
    if (e.how != SyncHow::Manual) e.algo = -1;
  }
  return keep;
}

std::string copy_stem(uint64_t moment, uint64_t process, uint64_t job) {
  // (splitmix64 over the three: any change in one changes all 16 digits; the moment alone already
  // never repeats on one PC)
  uint64_t x = moment ^ (process * 0x9E3779B97F4A7C15ull) ^ (job * 0xBF58476D1CE4E5B9ull);
  x += 0x9E3779B97F4A7C15ull;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
  x ^= x >> 31;
  static const char hex[] = "0123456789abcdef";
  std::string out = "sub-sync-copy-";
  for (int i = 15; i >= 0; --i) out += hex[(x >> (i * 4)) & 15];
  return out;
}

bool copy_trusted(const std::string& path) {
  const size_t slash = path.find_last_of("\\/");
  const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
  const std::string pre = "sub-sync-copy-";
  if (name.rfind(pre, 0) != 0 || name.size() < pre.size() + 16) return false;
  for (size_t i = pre.size(); i < pre.size() + 16; ++i)
    if (!std::isxdigit((unsigned char)name[i]) || std::isupper((unsigned char)name[i])) return false;
  return name.size() == pre.size() + 16 || name[pre.size() + 16] == '.';
}

std::vector<std::string> scratch_leftovers() {
  const std::string base = kScratch;
  return {base + kScratchSamples[0], base + kScratchSamples[1], base + ".part"};
}

bool scratch_leftover_name(const std::string& name) {
  const std::string pre = "sub-sync-";
  if (name.rfind(pre, 0) != 0) return false;
  size_t i = pre.size();
  auto digits = [&] {
    const size_t b = i;
    while (i < name.size() && name[i] >= '0' && name[i] <= '9') ++i;
    return i > b;
  };
  if (!digits() || i >= name.size() || name[i] != '-') return false;
  ++i;
  if (!digits()) return false;
  const std::string rest = name.substr(i);
  return rest == ".tmp.a.pcm" || rest == ".tmp.b.pcm" || rest == ".tmp.part";
}

std::vector<std::string> copies_to_delete(const std::vector<FoundCopy>& found, const std::vector<std::string>& keep) {
  std::vector<std::string> del;
  std::vector<const FoundCopy*> kept;
  for (auto& f : found) {
    bool k = false;
    for (auto& p : keep) k = k || normalize_path(p) == normalize_path(f.path);
    if (k) kept.push_back(&f); else del.push_back(f.path);
  }
  // past the limit: the oldest go first
  std::sort(kept.begin(), kept.end(), [](const FoundCopy* a, const FoundCopy* b) { return a->written > b->written; });
  uint64_t total = 0;
  for (const FoundCopy* f : kept) {
    total += f->size;
    if (total > kCopyBytes) del.push_back(f->path);
  }
  return del;
}

bool watch_ends(Watch& w, double now, uint64_t io, bool whole) {
  if (w.started <= 0) { w.started = w.last_progress = now; w.last_io = io; return false; }
  if (io != w.last_io) { w.last_io = io; w.last_progress = now; }
  if (now - w.started > (whole ? kLongest : kLongestStretches)) return true;
  return now - w.last_progress > kStall;
}

}  // namespace subsync
