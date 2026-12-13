#include "sub_net.h"

#include <algorithm>

#include "version.h"

namespace sub_net {

std::string user_agent() { return std::string("Cue v") + CUE_VERSION_SHORT; }

static std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
  return s;
}

static bool ends_with(const std::string& s, const std::string& end) {
  return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}

bool host_is_service(const std::string& host_in) {
  const std::string host = lower(host_in);
  if (host.empty() || host.size() > 253 || host.front() == '.' || host.front() == '-' || host.find("..") != std::string::npos) return false;
  for (char c : host)
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-')) return false;
  // (a whole label: "evilopensubtitles.com" is not theirs)
  for (const char* own : {"opensubtitles.com", "opensubtitles.org"})
    if (host == own || ends_with(host, std::string(".") + own)) return true;
  return false;
}

std::optional<Url> parse(const std::string& url) {
  if (url.size() > 2048) return std::nullopt;
  for (char c : url)
    if ((unsigned char)c <= 0x20 || (unsigned char)c >= 0x7f) return std::nullopt;  // (no space, no control, no other script)
  if (lower(url.substr(0, 8)) != "https://") return std::nullopt;
  const size_t start = 8;
  size_t end = url.find_first_of("/?#", start);
  if (end == std::string::npos) end = url.size();
  const std::string host = url.substr(start, end - start);
  if (host.find_first_of("@:\\%") != std::string::npos || !host_is_service(host)) return std::nullopt;  // (no user, no port)
  std::string path = url.substr(end);
  if (const size_t hash = path.find('#'); hash != std::string::npos) path.resize(hash);  // (a fragment is never sent)
  if (path.empty() || path[0] == '?') path = "/" + path;
  if (path.find('\\') != std::string::npos || path.find("..") != std::string::npos) return std::nullopt;
  return Url{lower(host), path};
}

std::optional<Url> follow(const std::string& from_host, const std::string& location) {
  if (location.empty() || !host_is_service(from_host)) return std::nullopt;
  if (location.rfind("//", 0) == 0) return parse("https:" + location);
  if (location[0] == '/') return parse("https://" + lower(from_host) + location);
  return parse(location);  // (https only: "http://", another scheme or a bare word are refused there)
}

bool is_redirect(int status) { return status == 301 || status == 302 || status == 303 || status == 307 || status == 308; }

int64_t Pacer::reserve(int64_t now_ms) {
  std::lock_guard lock(m_);
  int64_t slot = now_ms;
  if ((int)slots_.size() >= n_) slot = std::max(now_ms, slots_.front() + window_);
  // (a clock that went back never puts a slot before the last one)
  if (!slots_.empty()) slot = std::max(slot, slots_.back());
  slots_.push_back(slot);
  while ((int)slots_.size() > n_) slots_.pop_front();
  return slot - now_ms;
}

int64_t parse_retry_after(const std::string& value) {
  size_t a = 0, b = value.size();
  while (a < b && (value[a] == ' ' || value[a] == '\t')) ++a;
  while (b > a && (value[b - 1] == ' ' || value[b - 1] == '\t')) --b;
  if (a == b || b - a > 9) return -1;
  int64_t s = 0;
  for (size_t i = a; i < b; ++i) {
    if (value[i] < '0' || value[i] > '9') return -1;
    s = s * 10 + (value[i] - '0');
  }
  return s;
}

int64_t retry_wait_ms(int status, const std::string& retry_after, int tries) {
  if (status == 429) {
    if (tries < 0 || tries >= kMaxTries429) return -1;
    const int64_t backoff = int64_t(1000) << tries;  // 1, 2, 4 s
    const int64_t said = parse_retry_after(retry_after);
    if (said < 0) return backoff;
    const int64_t ms = std::max<int64_t>(said * 1000, 1000);  // ("0": still a moment, never at once)
    return ms > kMaxWaitMs ? -1 : ms;
  }
  if (status >= 500 && status <= 599) return tries == 0 ? 1500 : -1;  // (busy: once more, as before)
  return -1;
}

}  // namespace sub_net
