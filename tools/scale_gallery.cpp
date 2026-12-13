// The interface-size gallery (1.5, "tamanho e escala"): every screen of tools/scale_screens.h, in
// its windows (maximized, full screen, snapped to half, the smallest, a film's, a phone video's,
// the home's), drawn by the interface's own code over a stand-in picture, one PNG per window and a
// manifest (manifest.tsv) of the scales picked. tools/scale_sheets.py lays them out, a sheet per
// screen. Nothing of the engine: the film is a painted sky, music's cover a sketch.
//   g++ -std=c++20 -O2 tools/scale_gallery.cpp <ui and core objects> -lpng -o build/scale_gallery
//   build/scale_gallery out [screen filter] [sizes: "1" the default only, "all" the four]
#include <png.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include "../src/core/audio_mode.h"
#include "../src/core/i18n.h"
#define private public
#include "../src/ui/play.h"
#include "../src/ui/home.h"
#include "../src/ui/onboarding.h"
#include "../src/ui/remote_view.h"
#undef private
#include "scale_screens.h"

static void save_png(const Canvas& c, const std::string& path) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) { std::fprintf(stderr, "cannot write %s\n", path.c_str()); return; }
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

// a film's frame: a dusk sky, a low sun, hills (the same idea as tools/preview_frame.py), and a
// subtitle line drawn by the font Cue gives libass is left out: the bar and the menus are what we look at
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

static Canvas compose(PlayView& pv, const Canvas& base) {
  Canvas fr = base;
  for (auto& L : pv.layers) if (L.visible) fr.blit(L.c, L.x, L.y);
  return fr;
}

static FILE* g_manifest = nullptr;
static std::string g_out;
static Rect g_dock, g_panel;  // where the bar and the open menu are in the picture just made (for the 1:1 crops)
static void out(const Canvas& c, const Screen& sc, int size, const char* view, const WindowCase& wc, double s, double ps) {
  const std::string file = std::string(sc.name) + "_" + kSizeNames[size] + "_" + view + ".png";
  save_png(c, g_out + "/" + file);
  std::fprintf(g_manifest, "%s\t%d\t%s\t%s\t%d\t%d\t%.2f\t%.2f\t%s\t%d\t%d\t%u\t%d,%d,%d,%d\t%d,%d,%d,%d\n", sc.name, size, view, wc.name, wc.cw, wc.ch, s, ps,
               file.c_str(), sc.w, sc.h, sc.dpi(), g_dock.x, g_dock.y, g_dock.w, g_dock.h, g_panel.x, g_panel.y, g_panel.w, g_panel.h);
  g_dock = g_panel = Rect{};
  std::fflush(g_manifest);
}

static void film_setup(PlayView& pv, const WindowCase& wc) {
  pv.in.dur = 5400; pv.in.time = 1869; pv.in.volume = 70; pv.in.fullscreen = wc.fullscreen;
  Track a{1, "sub", "por", "", "subrip"}, b{2, "sub", "eng", "English (SDH)", "subrip"};
  pv.in.subs = {a, b}; pv.in.sid = 1; pv.in.kind = SubKind::Text;
  pv.in.audios = {Track{1, "audio", "eng", "", "aac"}, Track{2, "audio", "por", "", "aac"}}; pv.in.aid = 1;
  pv.in.smooth_available = true;
  pv.in.online_available = true; pv.in.online_auto = true; pv.in.online_state = PlayInput::OnlineState::Found;
  pv.in.online = {{"WEB · 1080p", 1, 1, true, true}, {"Blu-ray · 1080p", 2, 2, false, false}, {"WEB · 720p", 3, 0, false, false}};
}

// a film's window with one thing to look at: the bar (and the timeline's tip), or a menu
static void film_view(const Screen& sc, int size, const WindowCase& wc, const char* view, int panel, bool timeline, const char* toast = nullptr) {
  const int choice = ui_size_choice(size);
  const double s = ui_scale(sc.dpi(), wc.cw, wc.ch, choice);
  const double ps = survey_play_scale(sc.dpi(), wc.cw, wc.ch, choice, s);
  PlayView pv;
  film_setup(pv, wc);
  pv.in.w = wc.cw; pv.in.h = wc.ch;
  pv.set_base_scale(s); pv.resize(wc.cw, wc.ch, ps);
  double now = 1; pv.reset(now); pv.changed(now);
  run(pv, now, 0.3);
  const Rect d = pv.dock_rect();
  if (timeline) pv.set_hover_for_preview(d.x + d.w * 2 / 3, d.y + d.h - (int)(6 * ps), now);
  else pv.set_hover_for_preview(d.cx(), d.y + d.h / 2, now);
  run(pv, now, 0.5);
  if (panel >= 0) {
    pv.open_panel_for_preview(panel, now); run(pv, now, 0.7);
    const Layer& L = pv.layers[PlayView::L_PANEL];  // the pointer rests on the menu (no tip of the bar over it)
    if (L.visible) { pv.set_hover_for_preview(L.x + L.c.w - 4, L.y + 4, now); run(pv, now, 0.3); }
  }
  if (toast) {
    if (!std::strcmp(toast, "online")) pv.online_ask(now);
    else pv.toast("CC", "check", now, true);
    run(pv, now, 0.45);
  }
  g_dock = pv.dock_rect();
  if (const Layer& L = pv.layers[PlayView::L_PANEL]; L.visible) g_panel = Rect{L.x, L.y, L.c.w, L.c.h};
  out(compose(pv, film(wc.cw, wc.ch)), sc, size, view, wc, s, ps);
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

static void home_view(const Screen& sc, int size, const WindowCase& wc, const char* view, bool folder) {
  const int choice = ui_size_choice(size);
  const double s = ui_scale(sc.dpi(), wc.cw, wc.ch, choice);
  HomeView hv;
  hv.set_size(wc.cw, wc.ch, s);
  std::vector<HomeRow> rows = {
      {"You Can See Everything", "faltam 1 h 42 min", 0.38, "ontem", false, HomeKind::Video, "C:\\v\\a.mkv", thumb(160, 90, 0)},
      {"POST_04", "visto", 1.0, "há 2 dias", false, HomeKind::Video, "C:\\v\\b.mp4", thumb(90, 160, 1)},
      {"Katy da Voz & As Abusadas - Exorcismo", "4 min", -1, "há 3 dias", false, HomeKind::Video, "C:\\v\\c.mp4", thumb(160, 90, 2)},
      {"Jane Remover - Census Designated", "5 min", -1, "há 1 semana", false, HomeKind::Video, "C:\\v\\d.mp4", thumb(160, 90, 3)},
      {"Twin Peaks S01E05", "faltam 12 min", 0.74, "S01E05 · há 2 semanas", false, HomeKind::Episode, "C:\\v\\e.mkv", thumb(160, 90, 4)},
      {"Pela Janela", "4 min", -1, "Maria Bethânia · há 1 mês", true, HomeKind::Music, "C:\\m\\f.flac"},
  };
  if (folder) {
    hv.folder_name = "Filmes"; hv.folder_on = true; hv.folder_state = HomeView::Folder::List; hv.folder_cont = true;
    for (int i = 0; i < 14; ++i)
      rows.push_back({"Filme da pasta " + std::to_string(i + 1) + (i % 3 == 0 ? " (versão estendida do diretor)" : ""), "1 h 5" + std::to_string(i % 10) + " min", -1, "",
                      false, HomeKind::Video, "C:\\Filmes\\f" + std::to_string(i) + ".mkv", thumb(160, 90, i % 5)});
  }
  hv.set_rows(rows);
  double now = 10;
  for (double t = 0; t < 1.2; t += 1 / 60.0) { now += 1 / 60.0; hv.tick(now, 1 / 60.0); }
  Canvas c; hv.render(c, now);
  for (auto& px : c.px) px |= 0xFF000000u;
  out(c, sc, size, view, wc, s, s);
}

// music in a wide window: the cover's room stood in for by a dark field and a square
static void music_view_shot(const Screen& sc, int size, const WindowCase& wc, const char* view) {
  const int choice = ui_size_choice(size);
  const unsigned dpi = sc.dpi();
  const int cw = wc.cw, ch = wc.ch;
  const double s = ui_scale(dpi, cw, ch, choice);
  const MusicFrame fr = music_frame_for(cw, ch, music_frame_scale(dpi, cw, ch, choice), MusicFrame::Card, dpi / 96.0);
  double ps = s;
  if (music_frame_stacked(fr)) ps = std::max(ps, music_compact_scale_for(dpi, s, cw, ch, choice));
  if (fr == MusicFrame::Micro || fr == MusicFrame::Strip) ps = std::max(ps, music_small_scale(dpi, cw, ch, choice, fr == MusicFrame::Strip));
  if (fr == MusicFrame::Scene && !wc.fullscreen) ps = std::max(ps, music_wide_scale(dpi, cw, ch, choice));
  PlayView pv;
  pv.in.audio_only = true; pv.in.cover_scene = true; pv.in.cover_art = true; pv.in.has_cover = true;
  pv.in.dur = 190; pv.in.time = 89; pv.in.volume = 70; pv.in.fullscreen = wc.fullscreen;
  pv.in.music_title = "Census Designated"; pv.in.music_artist = "Jane Remover";
  const char* names[] = {"Jane Remover - Beauty Sleep.mp3", "Census Designated.mp3", "Jane Remover - Dream Sequence.mp3", "Music Baby.mp3"};
  for (uint32_t i = 0; i < 4; ++i) pv.in.queue.push_back({i + 1, names[i], i == 1, true});
  pv.in.queue_active = true; pv.in.has_next = pv.in.has_prev = true; pv.in.queue_revision = 1;
  pv.in.w = cw; pv.in.h = ch;
  pv.set_base_scale(s); pv.resize(cw, ch, ps);
  double now = 1; pv.reset(now); pv.changed(now);
  pv.set_hover_for_preview(cw / 2, ch - 20, now);
  MusicView v;
  for (int pass = 0; pass < 3; ++pass) {
    run(pv, now, 0.4);
    int top = ch;
    const Rect d = pv.blur_cloud().controls;
    if (d.h > 0 && d.cy() > ch / 2) top = d.y;
    if (Rect cc = pv.card_cover(); pv.music_card_mode() > 0 && cc.w > 0) {
      v = MusicView{}; v.f = cc.w / (double)pv.in.music_scene.side;
      v.ox = cc.x - pv.in.music_scene.x * v.f; v.oy = cc.y - pv.in.music_scene.y * v.f;
    } else if (fr == MusicFrame::Centre) v = music_view(pv.in.music_scene, fr, cw, ch, top, pv.music_centre_below(), pv.music_stack_above(), -1, pv.music_list_beside());
    else if (fr != MusicFrame::Scene && pv.music_stacked()) v = music_view(pv.in.music_scene, fr, cw, ch, top, pv.music_stack_below(), pv.music_stack_above());
    else v = music_view(pv.in.music_scene, fr, cw, ch, top, -1, 0, pv.music_words_w());
    v.frame = fr; pv.in.music_view = v; pv.changed(now);
  }
  run(pv, now, 0.7);
  Canvas base; base.resize(cw, ch);
  const MusicScene& S = pv.in.music_scene;
  const double cx = v.ox + (S.x + S.side / 2.0) * v.f, cy = v.oy + (S.y + S.side / 2.0) * v.f, hh = S.side / 2.0 * v.f;
  for (int y = 0; y < ch; ++y)
    for (int x = 0; x < cw; ++x) {
      const double d = std::hypot(std::max(std::fabs(x - cx) - hh, 0.0), std::max(std::fabs(y - cy) - hh, 0.0)) / std::max(1.0, hh);
      int g = (int)(70 * std::exp(-d * d / 2));
      uint32_t r = g, gg = g, b = g + 10;
      if (std::fabs(x - cx) < hh && std::fabs(y - cy) < hh) { r = 120; gg = 140; b = 170; }
      base.px[(size_t)y * cw + x] = 0xFF000000u | r << 16 | gg << 8 | b;
    }
  out(compose(pv, base), sc, size, view, wc, s, ps);
}

static void mini_view(const Screen& sc, int size, const char* view) {
  const unsigned dpi = sc.dpi();
  const double k = dpi / 96.0;
  const int cw = (int)std::lround(480 * k), ch = (int)std::lround(480 * k * 9 / 16);
  const int choice = ui_size_choice(size);
  const double s = mini_scale(dpi, cw, ch, choice, false);
  PlayView pv;
  WindowCase wc{"mini player", cw, ch};
  film_setup(pv, wc);
  pv.in.mini_player = true;
  pv.in.w = cw; pv.in.h = ch;
  pv.set_base_scale(s); pv.resize(cw, ch, s);
  double now = 1; pv.reset(now); pv.changed(now);
  pv.set_hover_for_preview(cw / 2, ch - 10, now);
  run(pv, now, 0.6);
  out(compose(pv, film(cw, ch)), sc, size, view, wc, s, s);
}

static void welcome_view(const Screen& sc, int size, const WindowCase& wc, const char* view) {
  const int choice = ui_size_choice(size);
  const double s = ui_scale(sc.dpi(), wc.cw, wc.ch, choice);
  OnboardingView ob;
  ob.ui_scale = choice;
  for (int i = 0; i < kUiSizes; ++i) ob.size_s[i] = ui_scale(sc.dpi(), wc.cw, wc.ch, ui_size_choice(i));
  ob.set_size(wc.cw, wc.ch, s);
  double now = 10, dt = 1 / 60.0;
  ob.start(now);
  for (int i = 0; i < 240; ++i) { now += dt; ob.tick(now, dt); }
  ob.go(3, now);
  for (int i = 0; i < 80; ++i) { now += dt; ob.tick(now, dt); }
  Canvas c; ob.render(c, now);
  for (auto& px : c.px) px |= 0xFF000000u;
  out(c, sc, size, view, wc, s, s);
}

static void remote_view(const Screen& sc, int size, const WindowCase& wc, const char* view) {
  const int choice = ui_size_choice(size);
  const double s = ui_scale(sc.dpi(), wc.cw, wc.ch, choice);
  RemoteView rv;
  rv.address = "192.168.0.12:7878"; rv.code = "481234";
  rv.chips = {{"Filmes", true}, {"Séries", true}, {"Músicas", false}};
  rv.set_link("http://192.168.0.12:7878/#481234");
  rv.set_size(wc.cw, wc.ch, s);
  double now = 1;
  rv.open(now);
  for (int i = 0; i < 90; ++i) { now += 1 / 60.0; rv.tick(now, 1 / 60.0); }
  Canvas c = film(wc.cw, wc.ch);
  Canvas layer; rv.render(layer, now);
  if (layer.w == c.w && layer.h == c.h) c.blit(layer, 0, 0);
  out(c, sc, size, view, wc, s, s);
}

int main(int argc, char** argv) {
  i18n::set_language(i18n::Lang::PtBR);
  g_out = argc > 1 ? argv[1] : "out";
  const std::string filter = argc > 2 ? argv[2] : "";
  const std::string sizes = argc > 3 ? argv[3] : "fhd";
  g_manifest = std::fopen((g_out + "/manifest.tsv").c_str(), "a");
  for (const Screen& sc : survey_screens()) {
    if (!filter.empty() && filter != "all" && std::string(sc.name).find(filter) == std::string::npos) continue;
    const bool fhd = sc.w == 1920 && sc.h == 1080;
    for (int size = 0; size < kUiSizes; ++size) {
      if (size != 1 && !(sizes == "all" || (sizes == "fhd" && fhd))) continue;
      const auto ws = survey_windows(sc);
      auto W = [&](const char* name) { for (auto& w : ws) if (!std::strcmp(w.name, name)) return w; return ws[0]; };
      film_view(sc, size, W("filme 16:9"), "filme-barra", -1, true);
      film_view(sc, size, W("maximizada"), "maximizada-configuracoes", 11, false);
      film_view(sc, size, W("tela cheia"), "telacheia-legendas", 0, false);
      film_view(sc, size, W("metade"), "metade-mais", 12, false);
      film_view(sc, size, W("minima"), "minima-barra", -1, false);
      film_view(sc, size, W("minima"), "minima-estilo", 1, false);
      film_view(sc, size, W("celular 9:16"), "celular-barra", -1, false);
      film_view(sc, size, W("celular 9:16"), "celular-legendas", 0, false);
      film_view(sc, size, W("filme 16:9"), "filme-online", 13, false);
      film_view(sc, size, W("filme 16:9"), "filme-aviso", -1, false, "online");
      home_view(sc, size, W("home"), "home-recentes", false);
      home_view(sc, size, W("home"), "home-pasta", true);
      music_view_shot(sc, size, W("home"), "musica");
      mini_view(sc, size, "mini");
      welcome_view(sc, size, W("home"), "boas-vindas");
      remote_view(sc, size, W("filme 16:9"), "celular-controle");
      std::printf("%s %s\n", sc.name, kSizeNames[size]);
      std::fflush(stdout);
    }
  }
  std::fclose(g_manifest);
}
