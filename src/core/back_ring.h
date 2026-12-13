#pragma once

// (1.5, Biel: "pular no filme ... em pasta de rede") How much of what was just played the engine
// keeps for a step back (`demuxer-max-back-bytes`). Cue keeps 12 MiB (the engine's default is 50):
// at a 1080p film's 8 Mbit/s that is 12 s, more than the left arrow's 5 s and the keyframe before
// it. A 4K film at 40 Mbit/s or more fits 2 s in it, so every step back asked the file again; on
// a network folder that is a round trip and a read of what was just thrown away. Measured with the
// engine on a simulated Wi-Fi folder (tools/seek_timing.cpp, a 4K HEVC film at 40 Mbit/s, the
// processor decoding): the left arrow 1387 -> 847 ms (median), 2258 -> 1542 ms (worst), with 64 MiB.
// On this PC's disks and an external one nothing was gained (the decoding is the wait there), so
// only a film on the network gets more: enough for 15 s of it, never less than before, at most 64 MiB.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace back_ring {

constexpr int64_t kMiB = 1024 * 1024;
constexpr int64_t kDefault = 12 * kMiB, kMost = 64 * kMiB;
constexpr double kSeconds = 15;

// bytes for a film of this size and length; 0 when the default stays (nothing known, or enough)
inline int64_t for_film(int64_t file_bytes, double duration) {
  if (file_bytes <= 0 || !(duration > 1) || !std::isfinite(duration)) return 0;
  const double per_second = file_bytes / duration;
  const double want = per_second * kSeconds;
  if (!(want > kDefault)) return 0;
  return std::min<int64_t>(kMost, (int64_t)std::ceil(want / kMiB) * kMiB);
}

}  // namespace back_ring
