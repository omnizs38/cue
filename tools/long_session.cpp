// (1.5, stability pass) Long use of the interface, faster than the clock: does the memory it holds
// keep growing? Three sessions, each in simulated time at 60 frames a second:
//   film:     one 3-hour film: controls coming and going, the timeline hovered with previews,
//             subtitles and the online page opened now and then, notices, pauses, seeks
//   episodes: a night of 40 episodes in a row: a new file each, its tracks, the versions found
//             online, the sync listening, the next-episode notice
//   music:    6 hours of songs (about 1500): a new title, a cover scene, the queue opened
// The heap in use (glibc's mallinfo2) is read after a warm-up and then every simulated hour (or
// every few files); growth after the warm-up is what would be a leak. Not the engine's memory
// (no Windows here): the interface's own. Link with the portable objects of tools/test.sh:
//   g++ -std=c++20 -O2 tools/long_session.cpp build/tests/obj/*.o -o build/long-session
//   build/long-session [film|episodes|music|all] [speed: frames drawn, 1 in N]
#define private public
#include "../src/ui/play.h"
#undef private
#include "../src/ui/home.h"

#include <malloc.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static double heap_mb() { return (double)mallinfo2().uordblks / (1024.0 * 1024.0); }
static void settle() { malloc_trim(0); }

struct Report {
  std::vector<double> mb;
  double first() const { return mb.empty() ? 0 : mb.front(); }
  double peak() const { double p = 0; for (double v : mb) p = std::max(p, v); return p; }
  // growth from the first reading after the warm-up to the last, and the slope by least squares
  double slope() const {
    const size_t n = mb.size();
    if (n < 3) return 0;
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (size_t i = 0; i < n; ++i) { sx += i; sy += mb[i]; sxx += (double)i * i; sxy += i * mb[i]; }
    return (n * sxy - sx * sy) / (n * sxx - sx * sx);
  }
};

static std::vector<uint32_t> fake_picture(int w, int h, uint32_t seed) {
  std::vector<uint32_t> px((size_t)w * h);
  for (size_t i = 0; i < px.size(); ++i) px[i] = 0xff000000u | (uint32_t)((i * 2654435761u + seed * 40503u) & 0xffffff);
  return px;
}

static void fill_film(PlayView& p, int n, double dur) {
  p.in = PlayInput{};
  p.in.dur = dur;
  p.in.time = 0;
  p.in.volume = 80;
  p.in.speed = 1;
  for (int i = 0; i < 3; ++i) { Track t; t.id = i + 1; t.type = "audio"; t.lang = i ? "por" : "eng"; t.title = "Faixa " + std::to_string(i + n); t.selected = i == 0; p.in.audios.push_back(t); }
  for (int i = 0; i < 6; ++i) { Track t; t.id = i + 1; t.type = "sub"; t.lang = i % 2 ? "por" : "eng"; t.title = "Legenda " + std::to_string(i + n); t.selected = i == 1; p.in.subs.push_back(t); }
  p.in.aid = 1; p.in.sid = 2;
  for (int c = 0; c < 24; ++c) p.in.chapters.push_back({c * dur / 24, "Capítulo " + std::to_string(c + 1)});
  p.in.chapters_revision = (uint64_t)n + 1;
  p.in.online_available = true;
  p.in.online_auto = true;
  p.in.next_title = "Episódio " + std::to_string(n + 2);
}

// one simulated stretch of a film: `seconds` of it at 60 frames a second; the view composed every
// frame (as the app's tick), the layers drawn as the app would upload them
static void play_for(PlayView& p, double& t, double seconds, int n, int every) {
  const int frames = (int)(seconds * 60);
  for (int f = 0; f < frames; ++f) {
    t += 1.0 / 60;
    p.in.time = std::fmod(p.in.time + 1.0 / 60, std::max(1.0, p.in.dur));
    const int phase = f % 3600;  // a minute
    if (phase == 0) { p.activity(t); p.mouse_move(p.w_ / 2, p.h_ - 30, t); }                         // the pointer comes
    if (phase > 0 && phase < 300 && phase % every == 0) p.mouse_move(p.w_ / 4 + phase, p.h_ - 40, t); // over the timeline
    if (phase == 200) p.set_thumb(fake_picture(160, 90, (uint32_t)(f + n)), 160, 90, p.in.time);
    if (phase == 400) { p.in.paused = true; p.changed(t); }
    if (phase == 460) { p.in.paused = false; p.changed(t); }
    if (phase == 600 && (f / 3600) % 5 == 0) p.open_panel_for_preview(0, t);   // the subtitle menu
    if (phase == 700 && (f / 3600) % 5 == 0) p.open_panel_for_preview(13, t);  // the online page
    if (phase == 760) {
      p.in.online_state = PlayInput::OnlineState::Found;
      p.in.online.clear();
      for (int v = 0; v < 8; ++v) p.in.online.push_back({"WEB · 1080p · G" + std::to_string(v + n), v + 1, v == 0 ? 1 : 0, false, v == 0});
      p.changed(t);
    }
    if (phase == 900) p.key("esc", false, false, t);
    if (phase == 960) p.key("esc", false, false, t);
    if (phase == 1200) p.toast("CC ✓ legenda " + std::to_string(n), "cc", t);
    if (phase == 1800) { p.key("right", false, false, t); p.flash_seek(10, t); }
    if (phase == 2400) p.flash_volume(60 + (f / 3600) % 30, t);
    if (phase == 3000) p.pointer_left();
    p.tick(t, 1.0 / 60);
    p.take_actions();
  }
}

static Report film(int every) {
  Report r;
  PlayView p;
  p.resize(1920, 1080, 2);
  double t = 1;
  fill_film(p, 0, 3 * 3600);
  p.reset(t);
  p.changed(t);
  play_for(p, t, 600, 0, every);  // warm-up: 10 minutes
  settle();
  r.mb.push_back(heap_mb());
  for (int q = 0; q < 17; ++q) {  // the rest of the 3 hours, in 10-minute steps
    play_for(p, t, 600, q, every);
    settle();
    r.mb.push_back(heap_mb());
  }
  return r;
}

static Report episodes(int every) {
  Report r;
  PlayView p;
  p.resize(1920, 1080, 2);
  double t = 1;
  for (int e = 0; e < 40; ++e) {
    fill_film(p, e, 22 * 60);
    p.reset(t);
    p.begin_cover();
    p.start_iris(t);
    p.changed(t);
    p.in.online_state = PlayInput::OnlineState::Searching;
    p.in.sub_sync_phase = 1;
    p.changed(t);
    play_for(p, t, 90, e, every);  // (an episode's first 90 s, its last 30: the rest is the same minutes)
    p.in.sub_sync_phase = 2;
    p.in.online_state = PlayInput::OnlineState::Found;
    p.changed(t);
    p.set_next_details("Episódio " + std::to_string(e + 2));
    p.set_next_picture(fake_picture(320, 180, (uint32_t)e), 320, 180);
    p.next_notice("Episódio " + std::to_string(e + 2), t, true);
    play_for(p, t, 30, e, every);
    p.close_iris(t);
    for (int f = 0; f < 40; ++f) { t += 1.0 / 60; p.tick(t, 1.0 / 60); p.take_actions(); }
    if (e == 3 || (e > 3 && e % 4 == 3)) { settle(); r.mb.push_back(heap_mb()); }
  }
  return r;
}

static Report music(int every) {
  Report r;
  PlayView p;
  p.resize(1920, 1080, 2);
  double t = 1;
  const int songs = 1500;  // about 6 hours
  for (int s = 0; s < songs; ++s) {
    p.in = PlayInput{};
    p.in.audio_only = true;
    p.in.dur = 200 + s % 90;
    p.in.volume = 70;
    p.in.speed = 1;
    p.in.music_title = "Canção " + std::to_string(s);
    p.in.music_artist = "Artista " + std::to_string(s % 37) + " · Álbum " + std::to_string(s / 12);
    p.in.has_cover = p.in.cover_scene = s % 5 != 0;
    if (p.in.cover_scene) p.in.music_scene = MusicScene::wide();
    for (int q = 0; q < 12; ++q) p.in.queue.push_back({(uint32_t)(s * 16 + q + 1), "Faixa " + std::to_string(s + q), q == 0, false});
    p.in.queue_active = true;
    p.in.queue_revision = (uint64_t)s + 1;
    p.reset(t);
    p.changed(t);
    // a song's first 6 s drawn frame by frame, the rest of it as the app draws music at rest
    for (int f = 0; f < 360; ++f) {
      t += 1.0 / 60;
      p.in.time = f / 60.0;
      if (f == 30) { p.activity(t); p.mouse_move(900, 980, t); }
      if (f == 60 && s % 25 == 0) p.open_panel_for_preview(10, t);  // the queue
      if (f == 90 && s % 25 == 0) p.queue_thumbnail(p.queue_thumbnail_request(), fake_picture(64, 64, (uint32_t)s));
      if (f == 200 && s % 25 == 0) p.key("esc", false, false, t);
      if (f % every == 0) { p.tick(t, 1.0 / 60); p.take_actions(); }
    }
    t += p.in.dur - 6;
    p.tick(t, 1.0 / 60);
    if (s >= 100 && s % 100 == 0) { settle(); r.mb.push_back(heap_mb()); }
  }
  return r;
}

static void say(const char* what, const Report& r, const char* per) {
  std::printf("%-9s first %.2f MB, peak %.2f MB, last %.2f MB, growth %+.3f MB %s (%zu readings)\n", what, r.first(), r.peak(),
              r.mb.empty() ? 0 : r.mb.back(), r.slope(), per, r.mb.size());
}

int main(int argc, char** argv) {
  const std::string which = argc > 1 ? argv[1] : "all";
  const int every = argc > 2 ? std::max(1, std::atoi(argv[2])) : 1;
  const auto t0 = std::chrono::steady_clock::now();
  if (which == "film" || which == "all") say("film", film(every), "per 10 min");
  if (which == "episodes" || which == "all") say("episodes", episodes(every), "per 4 episodes");
  if (which == "music" || which == "all") say("music", music(every), "per 100 songs");
  std::printf("(%.1f s)\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
  return 0;
}
