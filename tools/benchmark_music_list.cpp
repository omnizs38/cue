// (1.5, 12/12) Portable cost of a song playing with its list open beside the cover (the case of
// Biel's video): per frame, the interface's tick and the layers it hands over, with the pointer
// resting, moving over the list, and moving over the bar. Not a native measurement (no Windows,
// engine or GPU). Link against the portable objects of tools/test.sh:
//   g++ -std=c++20 -O2 tools/benchmark_music_list.cpp build/tests/obj/*.o -o build/bench-music-list
#define private public
#include "../src/ui/play.h"
#undef private
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>
static size_t allocations = 0;
void* operator new(size_t n) { ++allocations; if (void* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
using Clock = std::chrono::steady_clock;

int main(int argc, char** argv) {
  const int frames = argc > 1 ? std::atoi(argv[1]) : 1200;
  struct Screen { const char* name; int w, h; double s; } screens[] = {{"fhd-125", 1600, 900, 2.5}, {"4k-175", 2880, 1620, 3.5}};
  for (auto sc : screens)
    for (int mode = 0; mode < 3; ++mode) {  // 0 resting, 1 over the list, 2 over the bar
      PlayView p;
      p.in.audio_only = p.in.cover_scene = p.in.has_cover = true;
      p.in.music_title = "Dream Sequence"; p.in.music_artist = "Jane Remover";
      p.in.music_scene = MusicScene::wide();
      p.in.dur = 250; p.in.time = 30;
      for (uint32_t i = 0; i < 40; ++i)
        p.in.queue.push_back({i + 1, "Jane Remover - Song number " + std::to_string(i) + " (audio).mp3", i == 2, true});
      p.in.queue_active = p.in.has_next = p.in.has_prev = true; p.in.queue_revision = 1; p.in.shuffle = true;
      p.resize(sc.w, sc.h, sc.s);
      double t = 1;
      p.reset(t); p.changed(t);
      auto upload = [&](uint64_t& bytes) { for (auto& L : p.layers) if (L.dirty) { L.dirty = false; if (L.visible) bytes += L.c.px.size() * 4; } };
      uint64_t warm = 0;
      p.mouse_move(sc.w / 2, sc.h - 80, t);
      for (int i = 0; i < 60; ++i) { t += 1 / 60.0; p.in.time += 1 / 60.0; p.changed(t); p.tick(t, 1 / 60.0); p.take_actions(); upload(warm); }
      p.open_panel(PlayView::Panel::Queue, PlayView::B_QUEUE, t);
      for (int i = 0; i < 120; ++i) { t += 1 / 60.0; p.in.time += 1 / 60.0; p.changed(t); p.tick(t, 1 / 60.0); p.take_actions(); upload(warm); }
      const Rect pr = p.panel_rect(), d = p.dock_rect();
      const size_t a0 = allocations;
      uint64_t bytes = 0;
      const auto start = Clock::now();
      for (int i = 0; i < frames; ++i) {
        t += 1 / 60.0; p.in.time += 1 / 60.0;
        if (mode == 1) p.mouse_move(pr.x + pr.w / 2, pr.y + 10 + (i * 3) % std::max(1, pr.h - 20), t);
        if (mode == 2) p.mouse_move(d.x + 10 + (i * 5) % std::max(1, d.w - 20), d.y + d.h / 2, t);
        p.changed(t);
        p.tick(t, 1 / 60.0);
        p.take_actions();
        upload(bytes);
      }
      const double ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
      std::printf("%-8s %-10s %7.3f ms/frame %7.1f allocs/frame %8.1f MB/s handed over\n", sc.name,
                  mode == 0 ? "resting" : mode == 1 ? "over-list" : "over-bar", ms / frames, double(allocations - a0) / frames,
                  bytes / (frames / 60.0) / 1e6);
    }
}
