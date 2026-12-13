// The small interface size's preview (1.5, Biel 9/12, his choice "A" with a floor): the film's bar in
// three windows (the film's, half the screen, maximized), a menu open (subtitles) and the home, drawn
// by the interface's own code over a stand-in picture, at one size on one screen. One PNG per view
// and a line per view in manifest.tsv; tools/preview_pequeno.py lays them out, before and after.
//   g++ -std=c++20 -O2 tools/preview_pequeno.cpp <ui and core objects> -lpng -o build/preview_pequeno
//   build/preview_pequeno <out dir> <tag> <width> <height> <percent> <size 0..3>
#include <png.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include "../src/core/i18n.h"
#define private public
#include "../src/ui/play.h"
#include "../src/ui/home.h"
#undef private
#include "scale_screens.h"

static void save_png(const Canvas& c, const std::string& path) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) { std::fprintf(stderr, "cannot write %s\n", path.c_str()); std::exit(1); }
  png_structp p = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  png_infop info = png_create_info_struct(p);
  png_init_io(p, f);
  png_set_compression_level(p, 3);
  png_set_IHDR(p, info, c.w, c.h, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
  png_write_info(p, info);
  std::vector<unsigned char> row((size_t)c.w * 3);
  for (int y = 0; y < c.h; ++y) {
    for (int x = 0; x < c.w; ++x) {
      const uint32_t v = c.px[(size_t)y * c.w + x];
      row[x * 3] = (v >> 16) & 255; row[x * 3 + 1] = (v >> 8) & 255; row[x * 3 + 2] = v & 255;
    }
    png_write_row(p, row.data());
  }
  png_write_end(p, nullptr);
  png_destroy_write_struct(&p, &info);
  std::fclose(f);
}

// a film's frame: a dusk sky, a low sun, hills (as tools/scale_gallery.cpp)
static Canvas film(int W, int H) {
  Canvas c; c.resize(W, H);
  for (int y = 0; y < H; ++y) {
    const double t = y / (double)H;
    for (int x = 0; x < W; ++x) {
      const double u = x / (double)W;
      int r = (int)(40 + 170 * std::pow(t, 1.6)), g = (int)(60 + 70 * t), b = (int)(110 - 40 * t);
      const double dx = u - 0.65, dy = (t - 0.5) * H / W;
      if (dx * dx + dy * dy < 0.0049) { r = 255; g = 214; b = 150; }
      const double hill = 0.62 + 0.06 * std::sin(u * 9.0) + 0.03 * std::sin(u * 23.0);
      if (t > hill) { r = 24; g = 22; b = 30; }
      if (t > 0.84 + 0.04 * std::sin(u * 5.0)) { r = 10; g = 10; b = 14; }
      c.px[(size_t)y * W + x] = 0xFF000000u | (uint32_t)std::clamp(r, 0, 255) << 16 | (uint32_t)std::clamp(g, 0, 255) << 8 | (uint32_t)std::clamp(b, 0, 255);
    }
  }
  return c;
}

static void run(PlayView& pv, double& now, double secs) {
  for (double t = 0; t < secs; t += 1 / 60.0) { now += 1 / 60.0; pv.activity(now); pv.tick(now, 1 / 60.0); pv.take_actions(); }
}

static FILE* g_manifest = nullptr;
static std::string g_out, g_tag;

static void out(const Canvas& c, const char* view, int cw, int ch, double s, double ps, Rect dock, Rect panel) {
  const std::string file = g_tag + "_" + view + ".png";
  save_png(c, g_out + "/" + file);
  std::fprintf(g_manifest, "%s\t%s\t%d\t%d\t%.2f\t%.2f\t%s\t%d,%d,%d,%d\t%d,%d,%d,%d\n", g_tag.c_str(), view, cw, ch, s, ps, file.c_str(), dock.x, dock.y,
               dock.w, dock.h, panel.x, panel.y, panel.w, panel.h);
  std::fflush(g_manifest);
}

static void film_view(const Screen& sc, int choice, const char* view, int cw, int ch, int panel) {
  const double s = ui_scale(sc.dpi(), cw, ch, choice);
  // (as App::play_scale_from: the window's own scale, the film's staircase over the monitor's width)
  const double ps = std::max(s, survey_play_scale(sc.dpi(), cw, ch, choice, s, sc.w));
  PlayView pv;
  pv.in.dur = 5400; pv.in.time = 1869; pv.in.volume = 70;
  Track a{1, "sub", "por", "", "subrip"}, b{2, "sub", "eng", "English (SDH)", "subrip"}, c{3, "sub", "spa", "", "subrip"};
  pv.in.subs = {a, b, c}; pv.in.sid = 1; pv.in.kind = SubKind::Text;
  pv.in.audios = {Track{1, "audio", "eng", "", "aac"}, Track{2, "audio", "por", "", "aac"}}; pv.in.aid = 1;
  pv.in.smooth_available = true;
  pv.in.online_available = true; pv.in.online_auto = true;
  pv.in.whole_px = whole_size(choice);
  pv.in.w = cw; pv.in.h = ch;
  pv.set_base_scale(s); pv.resize(cw, ch, ps);
  double now = 1; pv.reset(now); pv.changed(now);
  run(pv, now, 0.3);
  const Rect d = pv.dock_rect();
  pv.set_hover_for_preview(d.x + d.w * 2 / 3, d.y + d.h - (int)(6 * ps), now);
  run(pv, now, 0.5);
  Rect pr{};
  if (panel >= 0) {
    pv.open_panel_for_preview(panel, now); run(pv, now, 0.7);
    const Layer& L = pv.layers[PlayView::L_PANEL];
    if (L.visible) { pv.set_hover_for_preview(L.x + L.c.w - 4, L.y + 4, now); run(pv, now, 0.3); pr = Rect{L.x, L.y, L.c.w, L.c.h}; }
  }
  Canvas fr = film(cw, ch);
  for (auto& L : pv.layers) if (L.visible) fr.blit(L.c, L.x, L.y);
  out(fr, view, cw, ch, s, ps, pv.dock_rect(), pr);
}

static std::shared_ptr<const HomeThumb> thumb(int w, int h, int hue) {
  auto t = std::make_shared<HomeThumb>();
  t->w = w; t->h = h; t->px.resize((size_t)w * h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const int r = (40 + hue * 50 + 120 * x / w) & 255, g = 50 + 80 * y / h, b = (160 - hue * 30) & 255;
      t->px[(size_t)y * w + x] = 0xFF000000u | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b;
    }
  return t;
}

static void home_view(const Screen& sc, int choice, const char* view, int cw, int ch) {
  const double s = ui_scale(sc.dpi(), cw, ch, choice);
  HomeView hv;
  hv.set_size(cw, ch, s);
  std::vector<HomeRow> rows = {
      {"You Can See Everything", "faltam 1 h 42 min", 0.38, "ontem", false, HomeKind::Video, "C:\\v\\a.mkv", thumb(160, 90, 0)},
      {"POST_04", "visto", 1.0, "há 2 dias", false, HomeKind::Video, "C:\\v\\b.mp4", thumb(90, 160, 1)},
      {"Katy da Voz & As Abusadas - Exorcismo", "4 min", -1, "há 3 dias", false, HomeKind::Video, "C:\\v\\c.mp4", thumb(160, 90, 2)},
      {"Jane Remover - Census Designated", "5 min", -1, "há 1 semana", false, HomeKind::Video, "C:\\v\\d.mp4", thumb(160, 90, 3)},
      {"Twin Peaks S01E05", "faltam 12 min", 0.74, "S01E05 · há 2 semanas", false, HomeKind::Episode, "C:\\v\\e.mkv", thumb(160, 90, 4)},
      {"Pela Janela", "4 min", -1, "Maria Bethânia · há 1 mês", true, HomeKind::Music, "C:\\m\\f.flac"},
  };
  hv.set_rows(rows);
  double now = 10;
  for (double t = 0; t < 1.2; t += 1 / 60.0) { now += 1 / 60.0; hv.tick(now, 1 / 60.0); }
  Canvas c; hv.render(c, now);
  for (auto& px : c.px) px |= 0xFF000000u;
  out(c, view, cw, ch, s, s, Rect{}, Rect{});
}

// the mini player (a film's, 480 px wide at 100%): one scale for its bar and its menus (mini_scale)
static void mini_view(const Screen& sc, int choice, const char* view) {
  const double k = sc.dpi() / 96.0;
  const int cw = (int)std::lround(480 * k), ch = (int)std::lround(480 * k * 9 / 16);
  const double s = mini_scale(sc.dpi(), cw, ch, choice, false);
  PlayView pv;
  pv.in.dur = 5400; pv.in.time = 1869; pv.in.volume = 70;
  pv.in.subs = {Track{1, "sub", "por", "", "subrip"}}; pv.in.sid = 1; pv.in.kind = SubKind::Text;
  pv.in.mini_player = true; pv.in.whole_px = whole_size(choice);
  pv.in.w = cw; pv.in.h = ch;
  pv.set_base_scale(s); pv.resize(cw, ch, s);
  double now = 1; pv.reset(now); pv.changed(now);
  pv.set_hover_for_preview(cw / 2, ch - 10, now);
  run(pv, now, 0.6);
  Canvas fr = film(cw, ch);
  for (auto& L : pv.layers) if (L.visible) fr.blit(L.c, L.x, L.y);
  out(fr, view, cw, ch, s, s, pv.dock_rect(), Rect{});
}

int main(int argc, char** argv) {
  if (argc < 7) { std::fprintf(stderr, "usage: preview_pequeno <out> <tag> <w> <h> <percent> <size 0..3>\n"); return 2; }
  i18n::set_language(i18n::Lang::PtBR);
  g_out = argv[1]; g_tag = argv[2];
  Screen sc{"tela", std::atoi(argv[3]), std::atoi(argv[4]), std::atoi(argv[5])};
  const int choice = ui_size_choice(std::atoi(argv[6]));
  g_manifest = std::fopen((g_out + "/manifest.tsv").c_str(), "a");
  const auto ws = survey_windows(sc);
  auto W = [&](const char* name) { for (auto& w : ws) if (!std::strcmp(w.name, name)) return w; return ws[0]; };
  const WindowCase fw = W("filme 16:9"), half = W("metade"), max = W("maximizada"), home = W("home");
  film_view(sc, choice, "filme", fw.cw, fw.ch, -1);
  film_view(sc, choice, "metade", half.cw, half.ch, -1);
  film_view(sc, choice, "maximizada", max.cw, max.ch, -1);
  film_view(sc, choice, "filme-legendas", fw.cw, fw.ch, 0);
  film_view(sc, choice, "filme-mais", fw.cw, fw.ch, 12);
  home_view(sc, choice, "home", home.cw, home.ch);
  home_view(sc, choice, "home-maximizada", max.cw, max.ch);
  film_view(sc, choice, "minima", W("minima").cw, W("minima").ch, -1);
  mini_view(sc, choice, "mini");
  std::fclose(g_manifest);
  std::printf("%s: %s\n", g_tag.c_str(), kSizeNames[ui_size_index(choice)]);
}
