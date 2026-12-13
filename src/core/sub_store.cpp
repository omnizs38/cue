#include "sub_store.h"

#include <algorithm>
#include <cstdio>

namespace substore {

std::string name_key(const std::string& film_path) {
  const size_t slash = film_path.find_last_of("\\/");
  const std::string name = slash == std::string::npos ? film_path : film_path.substr(slash + 1);
  // FNV-1a over the name, A to Z as a to z, then splitmix64's finish: every digit moves with it
  uint64_t h = 1469598103934665603ull;
  for (char c : name) {
    const unsigned char u = (unsigned char)((c >= 'A' && c <= 'Z') ? c + 32 : c);
    h = (h ^ u) * 1099511628211ull;
  }
  h += 0x9e3779b97f4a7c15ull;
  h = (h ^ (h >> 30)) * 0xbf58476d1ce4e5b9ull;
  h = (h ^ (h >> 27)) * 0x94d049bb133111ebull;
  h ^= h >> 31;
  char b[17];
  std::snprintf(b, sizeof b, "%016llx", (unsigned long long)h);
  return b;
}

std::string size_key(uint64_t bytes) { return std::to_string(bytes); }

bool name_key_ok(const std::string& s) {
  if (s.size() != 16) return false;
  for (char c : s)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  return true;
}

bool size_key_ok(const std::string& s) {
  if (s.empty() || s.size() > 20) return false;
  for (char c : s)
    if (c < '0' || c > '9') return false;
  return true;
}

std::vector<Found> to_delete(std::vector<Found> found, const std::string& keep_name, const std::string& keep_size,
                             uint64_t max_bytes, size_t max_films) {
  std::vector<Found> del;
  // newest first; the one just written ahead of all
  std::stable_sort(found.begin(), found.end(), [&](const Found& a, const Found& b) {
    const bool ka = a.name == keep_name && a.size == keep_size, kb = b.name == keep_name && b.size == keep_size;
    if (ka != kb) return ka;
    return a.written > b.written;
  });
  uint64_t total = 0;
  size_t films = 0;
  for (const Found& f : found) {
    if (!name_key_ok(f.name) || !size_key_ok(f.size)) continue;  // (not Cue's: never touched)
    const bool keep = f.name == keep_name && f.size == keep_size;
    total += f.bytes;
    ++films;
    if (!keep && (total > max_bytes || films > max_films)) del.push_back(f);
  }
  return del;
}

}  // namespace substore
