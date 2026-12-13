// (1.5, 7/12, Biel: "deixar o Cue rápido em PC fraco") The round's changes:
//  - the decoder may skip frames to keep up with the sound only for a film the processor decodes,
//    timed by the sound, on a PC of 8 threads or fewer (src/core/device_tier.h); never on the
//    author's PC (16 threads), never with the graphics card decoding, never for a song;
//  - the info page's answers asked without waiting and kept (src/core/file_info_ask.h), the same
//    details the waited-for questions gave;
//  - the window no longer waits on the engine where an arrow's step lands, nor when the mini
//    player starts and ends (src/win/app.cpp).
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "../src/core/device_tier.h"
#include "../src/core/file_info_ask.h"

static int checks = 0;
#define CHECK(x) do { assert(x); ++checks; } while (0)

static std::string read(const char* p) {
  std::ifstream f(p, std::ios::binary);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}

// the text of one function of app.cpp, from its signature to the next top-level function
static std::string function(const std::string& src, const std::string& sig) {
  const size_t a = src.find(sig);
  if (a == std::string::npos) return "";
  const size_t b = src.find("\n}\n", a);
  return src.substr(a, b == std::string::npos ? std::string::npos : b - a);
}

int main() {
  {
    DeviceTier author{GpuTier::Full, 16}, laptop{GpuTier::Light, 4}, middle{GpuTier::Light, 8}, celeron{GpuTier::Light, 2};
    // the author's PC: never, whatever decodes and whatever times the film
    CHECK(std::string(film_framedrop(author, false, "no", "audio")) == "vo");
    CHECK(std::string(film_framedrop(author, false, "no", "display-resample")) == "vo");
    // a weak PC, the processor decoding, the sound timing the film: the decoder may skip
    CHECK(std::string(film_framedrop(laptop, false, "no", "audio")) == "decoder+vo");
    CHECK(std::string(film_framedrop(middle, false, "no", "audio")) == "decoder+vo");
    CHECK(std::string(film_framedrop(celeron, false, "no", "audio")) == "decoder+vo");
    // the graphics card decoding, or not known yet: untouched
    CHECK(std::string(film_framedrop(laptop, false, "d3d11va", "audio")) == "vo");
    CHECK(std::string(film_framedrop(laptop, false, "", "audio")) == "vo");
    // the screen timing the film (display-resample): the test gained nothing there
    CHECK(std::string(film_framedrop(laptop, false, "no", "display-resample")) == "vo");
    CHECK(std::string(film_framedrop(laptop, false, "no", "")) == "vo");
    // a song's picture is drawn, not decoded
    CHECK(std::string(film_framedrop(laptop, true, "no", "audio")) == "vo");
  }
  {
    using namespace file_info_ask;
    Round r;
    CHECK(!r.complete());
    const uint64_t base = r.begin(1ull << 37, false, "C:\\f.mkv");
    CHECK(base >= (1ull << 37));
    CHECK(r.mine(r.id(kBytes)) && r.mine(r.id(kSampleRate)) && !r.mine(r.id(kCount)) && !r.mine(base - 1));
    // every question answered (some with nothing: the engine has no such value)
    r.take_number(r.id(kBytes), true, 123456789);
    r.take_number(r.id(kDuration), true, 5400.5);
    r.take_text(r.id(kContainer), true, "matroska,webm");
    r.take_number(r.id(kDemuxW), false, 0);
    r.take_number(r.id(kDemuxH), false, 0);
    r.take_number(r.id(kParamsW), true, 1920);
    r.take_number(r.id(kParamsH), true, 1080);
    r.take_number(r.id(kFps), true, 23.976);
    r.take_text(r.id(kVideoCodec), true, "hevc");
    r.take_text(r.id(kAudioCodec), true, "aac");
    r.take_text(r.id(kAudioLayout), true, "stereo");
    CHECK(!r.complete());
    r.take_number(r.id(kChannels), true, 2);
    r.take_number(r.id(kSampleRate), false, 0);
    CHECK(!r.complete());  // (8/12: the picture's transfer too, for the card's "HDR")
    r.take_text(r.id(kGamma), true, "pq");
    CHECK(r.complete());
    // the same details refresh_file_info's waited-for questions made: the demuxer's size first,
    // then the picture's; a missing number is its default
    MediaDetails d = r.details("f.mkv", 10);
    CHECK(d.name == "f.mkv" && d.bytes == 123456789 && d.duration == 5400.5 && d.container == "matroska,webm");
    CHECK(d.width == 1920 && d.height == 1080 && d.fps == 23.976 && d.video_codec == "hevc");
    CHECK(d.audio_codec == "aac" && d.audio_layout == "stereo" && d.channels == 2 && d.sample_rate == 0);
    CHECK(d.gamma == "pq");
    // an older round's answer is not this round's
    const uint64_t old = r.id(kBytes);
    r.begin(1ull << 37, false, "C:\\g.mkv");
    CHECK(!r.mine(old) && !r.complete());
    r.take_number(old, true, 1);
    CHECK(!r.complete());
    // a song asks nothing about a picture; a missing length falls back to the one known
    r.begin(1ull << 37, true, "C:\\s.flac");
    for (int f = 0; f < kCount; ++f) {
      if (!asked(f, true)) continue;
      if (numeric(f)) r.take_number(r.id(f), f != kDuration && f != kBytes, 44100);
      else r.take_text(r.id(f), true, "flac");
    }
    CHECK(r.complete());
    d = r.details("s.flac", 200);
    CHECK(d.audio_only && d.duration == 200 && d.bytes == -1 && d.width == 0 && d.video_codec.empty() && d.audio_codec == "flac");
    CHECK(!asked(kGamma, true) && d.gamma.empty());
    r.forget();
    CHECK(!r.complete() && r.path().empty());
  }
  {
    // the app: no waited-for question where an arrow lands, at the mini player, or for the
    // info page once its answers are in; the framedrop told at the file, the decoder, the clock
    const std::string app = read("src/win/app.cpp");
    const std::string landed = function(app, "void App::seek_landed() {");
    CHECK(!landed.empty() && landed.find("get_double") == std::string::npos && landed.find("get_property_async") != std::string::npos);
    const std::string at = function(app, "void App::seek_landed_at(uint64_t request, double at) {");
    CHECK(at.find("landed_serial_ != seek_serial_") != std::string::npos && at.find("request != landed_request_") != std::string::npos);
    CHECK(app.find("mpv_.get_double(\"frame-drop-count\"") == std::string::npos);
    CHECK(app.find("mpv_.get_double(\"vo-delayed-frame-count\"") == std::string::npos);
    const std::string info = function(app, "void App::refresh_file_info() {");
    CHECK(info.find("info_round_.complete()") < info.find("get_double"));
    CHECK(app.find("case O_HWDEC: hwdec_ = str(); apply_framedrop(); break;") != std::string::npos);
    CHECK(function(app, "void App::send_sync() {").find("apply_framedrop();") != std::string::npos);
    CHECK(app.find("observe(\"decoder-frame-drop-count\"") != std::string::npos);
    // the background work that stops when the film loses frames counts the decoder's too
    CHECK(read("src/win/app_sync.cpp").find("lost_frames()") != std::string::npos);
    CHECK(read("src/win/app_warm.cpp").find("lost_frames()") != std::string::npos);
  }
  std::printf("pc_fraco_test: %d checks ok\n", checks);
  return 0;
}
