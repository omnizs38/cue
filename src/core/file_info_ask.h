#pragma once

// (1.5, 7/12, Biel: "abrir um menu" num PC fraco) The file's info page asked the engine 15 questions
// and waited for each answer, while the film played: the window held for as long as the engine took
// to answer them all (measured with the engine on 2 cores, tools/engine_wait.cpp: 4 ms typical, 16 ms
// at worst; on the author's PC a single answer has waited 11 to 42 ms). The same 15 are now asked
// without waiting once the film shows its first frame, and the answers are kept for the page: it
// opens with them at once. What could have changed since (another sound track, the length of a file
// still growing, the picture's size) throws them away, and the page asks as before.
#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>

#include "media_info.h"

namespace file_info_ask {

enum Field {
  kBytes, kDuration, kContainer, kDemuxW, kDemuxH, kParamsW, kParamsH, kFps, kVideoCodec,
  kAudioCodec, kAudioLayout, kChannels, kSampleRate, kGamma, kCount  // (kGamma, 8/12: "HDR" on the card)
};

// the engine's name for each, and whether it is a number (asked as a double) or a word
inline const char* key(int f) {
  static const char* k[kCount] = {"file-size", "duration", "file-format", "current-tracks/video/demux-w",
                                  "current-tracks/video/demux-h", "video-params/w", "video-params/h",
                                  "current-tracks/video/demux-fps", "current-tracks/video/codec",
                                  "current-tracks/audio/codec", "audio-params/hr-channels",
                                  "audio-params/channel-count", "audio-params/samplerate", "video-params/gamma"};
  return f >= 0 && f < kCount ? k[f] : "";
}
inline bool numeric(int f) {
  return f == kBytes || f == kDuration || f == kDemuxW || f == kDemuxH || f == kParamsW || f == kParamsH || f == kFps ||
         f == kChannels || f == kSampleRate;
}
// a song asks nothing about a picture
inline bool asked(int f, bool audio_only) {
  return !(audio_only && (f == kDemuxW || f == kDemuxH || f == kParamsW || f == kParamsH || f == kFps || f == kVideoCodec || f == kGamma));
}

// The answers for one file. `begin` starts a round (a new id base); `take` keeps one answer if it
// is this round's; `complete` once every question asked has an answer (an unknown one included:
// the engine said it has none, as the waited-for questions would have taken their default).
class Round {
 public:
  // reply ids: base + round * 32 + field; returns the round's base
  uint64_t begin(uint64_t base, bool audio_only, const std::string& path) {
    ++round_;
    base_ = base + (round_ & 0xFFFFFFull) * 32;
    audio_only_ = audio_only;
    path_ = path;
    got_.fill(false);
    num_.fill(0);
    for (auto& s : text_) s.clear();
    return base_;
  }
  uint64_t id(int f) const { return base_ + (uint64_t)f; }
  bool mine(uint64_t reply) const { return base_ && reply >= base_ && reply < base_ + kCount; }
  // a number (ok false: the engine has none; the waited-for question's default stays)
  void take_number(uint64_t reply, bool ok, double v) {
    if (!mine(reply)) return;
    const int f = (int)(reply - base_);
    got_[f] = true;
    num_[f] = ok ? v : 0;
    has_[f] = ok;
  }
  void take_text(uint64_t reply, bool ok, const std::string& v) {
    if (!mine(reply)) return;
    const int f = (int)(reply - base_);
    got_[f] = true;
    text_[f] = ok ? v : std::string();
    has_[f] = ok;
  }
  bool complete() const {
    if (!base_) return false;
    for (int f = 0; f < kCount; ++f)
      if (asked(f, audio_only_) && !got_[f]) return false;
    return true;
  }
  const std::string& path() const { return path_; }
  bool audio_only() const { return audio_only_; }
  void forget() { base_ = 0; path_.clear(); }

  // what refresh_file_info's waited-for questions would have made of the same answers
  // (`duration_fallback`: the length already known, the waited-for question's default)
  MediaDetails details(const std::string& name, double duration_fallback) const {
    MediaDetails info;
    info.name = name;
    info.audio_only = audio_only_;
    info.bytes = has_[kBytes] ? num_[kBytes] : -1;
    info.duration = has_[kDuration] ? num_[kDuration] : duration_fallback;
    info.container = text_[kContainer];
    if (!audio_only_) {
      info.width = (int)(has_[kDemuxW] ? num_[kDemuxW] : 0);
      info.height = (int)(has_[kDemuxH] ? num_[kDemuxH] : 0);
      if (info.width <= 0) info.width = (int)(has_[kParamsW] ? num_[kParamsW] : 0);
      if (info.height <= 0) info.height = (int)(has_[kParamsH] ? num_[kParamsH] : 0);
      info.fps = has_[kFps] ? num_[kFps] : 0;
      info.video_codec = text_[kVideoCodec];
      info.gamma = text_[kGamma];
    }
    info.audio_codec = text_[kAudioCodec];
    info.audio_layout = text_[kAudioLayout];
    info.channels = (int)(has_[kChannels] ? num_[kChannels] : 0);
    info.sample_rate = has_[kSampleRate] ? num_[kSampleRate] : 0;
    return info;
  }

 private:
  uint64_t round_ = 0, base_ = 0;
  bool audio_only_ = false;
  std::string path_;
  std::array<bool, kCount> got_{}, has_{};
  std::array<double, kCount> num_{};
  std::array<std::string, kCount> text_{};
};

}  // namespace file_info_ask
