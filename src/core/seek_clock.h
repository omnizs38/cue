#pragma once

// (1.5, Biel: "pular no filme: quanto demora para a imagem aparecer") How long the jumps of one
// file took, from the moment the person asked (an arrow, a click on the timeline, a drag) to the
// engine's new picture (its playback-restart). Kept per file, said in one cue.log line when the
// file ends: how many of each kind, the median and the worst. Nothing is shown and nothing changes
// how a jump is made: this only reads the clock.
//
// A jump asked while another is still on its way is timed from the first unanswered ask (the
// person has been waiting since then), under the newest kind. A drag sends many: each picture it
// brings counts once. A file that ends, or a jump that never lands (a new file, the home), drops
// what was in flight.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

class SeekClock {
 public:
  enum Kind { Arrow = 0, Click = 1, Drag = 2, kKinds = 3 };
  static constexpr size_t kKeep = 512;  // per kind and file (a long drag sends hundreds)

  void asked(Kind k, double t) {
    if (k < 0 || k >= kKinds) return;
    if (!pending_) start_ = t;
    pending_ = true;
    kind_ = k;
  }
  // the engine's new picture is up; false when nothing was waiting for it
  bool landed(double t) {
    if (!pending_) return false;
    pending_ = false;
    const double ms = (t - start_) * 1000.0;
    if (!std::isfinite(ms) || ms < 0 || ms > 120000) return false;  // a clock gone wrong, or a jump that never really landed
    auto& v = took_[kind_];
    if (v.size() < kKeep) v.push_back(ms);
    ++count_[kind_];
    return true;
  }
  void drop() { pending_ = false; }
  void clear() {
    pending_ = false;
    for (int k = 0; k < kKinds; ++k) { took_[k].clear(); count_[k] = 0; }
  }
  bool any() const { return count_[0] + count_[1] + count_[2] > 0; }
  int count(Kind k) const { return count_[k]; }
  double median(Kind k) const {
    std::vector<double> v = took_[k];
    if (v.empty()) return -1;
    std::sort(v.begin(), v.end());
    return v.size() % 2 ? v[v.size() / 2] : (v[v.size() / 2 - 1] + v[v.size() / 2]) / 2;
  }
  double worst(Kind k) const {
    if (took_[k].empty()) return -1;
    return *std::max_element(took_[k].begin(), took_[k].end());
  }
  // "seeks (external disk): arrows 12, median 140 ms, worst 820 ms; clicks 3, ...; drag 40, ..."
  std::string summary(const std::string& place) const {
    if (!any()) return {};
    static const char* names[kKinds] = {"arrows", "clicks", "drag"};
    std::string s = "seeks" + (place.empty() ? std::string() : " (" + place + ")") + ":";
    bool first = true;
    for (int k = 0; k < kKinds; ++k) {
      if (!count_[k]) continue;
      char b[96];
      std::snprintf(b, sizeof b, "%s %s %d, median %.0f ms, worst %.0f ms", first ? "" : ";", names[k], count_[k],
                    median((Kind)k), worst((Kind)k));
      s += b;
      first = false;
    }
    return s;
  }

 private:
  bool pending_ = false;
  double start_ = 0;
  Kind kind_ = Arrow;
  std::vector<double> took_[kKinds];
  int count_[kKinds] = {0, 0, 0};
};
