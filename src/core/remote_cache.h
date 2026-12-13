#pragma once
// The phone remote's memories for this session (contributed by omnizs38, pull request #29):
//  * ThumbCache: the pictures of files and covers already made, at most 400. A hit is the newest
//    use, so the one forgotten first is the least recently used (it was the oldest made, however
//    often it was asked for since).
//  * SeriesCache: whether a folder looks like a series. The phone asks for a dozen folders on every
//    listing, and each answer was a read of that folder on the disk; now each folder is read once
//    a session (a folder that gains episodes keeps its icon until Cue closes, as a picture does).
// Keys are lower-case paths. Both are used from the server's worker threads.
#include <algorithm>
#include <cstddef>
#include <deque>
#include <map>
#include <mutex>
#include <string>

struct ThumbCache {
  static constexpr size_t kMax = 400;
  std::mutex mu;
  std::map<std::string, std::string> items;  // lower-case path -> BMP ("" = none)
  std::deque<std::string> order;             // least recently used first
  bool get(const std::string& k, std::string& out) {
    std::lock_guard<std::mutex> l(mu);
    auto it = items.find(k);
    if (it == items.end()) return false;
    // a hit is the newest use: the front of `order` is what goes first
    auto at = std::find(order.begin(), order.end(), k);
    if (at != order.end() && at + 1 != order.end()) { order.erase(at); order.push_back(k); }
    out = it->second;
    return true;
  }
  void clear() { std::lock_guard<std::mutex> l(mu); items.clear(); order.clear(); }
  void put(const std::string& k, std::string v) {
    std::lock_guard<std::mutex> l(mu);
    if (!items.count(k)) order.push_back(k);
    items[k] = std::move(v);
    while (order.size() > kMax) { items.erase(order.front()); order.pop_front(); }
  }
};

struct SeriesCache {
  static constexpr size_t kMax = 4000;
  std::mutex mu;
  std::map<std::string, bool> items;  // lower-case path -> looks like a series
  bool get(const std::string& k, bool& out) {
    std::lock_guard<std::mutex> l(mu);
    auto it = items.find(k);
    if (it == items.end()) return false;
    out = it->second;
    return true;
  }
  void put(const std::string& k, bool v) {
    std::lock_guard<std::mutex> l(mu);
    if (items.size() < kMax || items.count(k)) items[k] = v;
  }
  void clear() { std::lock_guard<std::mutex> l(mu); items.clear(); }
};
