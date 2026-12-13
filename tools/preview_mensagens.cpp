// The words for a file that did not open, and pt-BR's toasts in the Cue's own voice (1.5, Biel:
// "mensagens de erro: se estão claras e no jeito do Cue de falar"): before and after, side by side,
// drawn by the interface's own code at the size it has on a notebook (Full HD at 125%, the home's
// window, the default interface size), 1:1, no scaling. A sheet per case, and the home's words in
// all 8 languages at the smallest home window (are they whole?).
//   g++ -std=c++20 -O2 tools/preview_mensagens.cpp <ui and core objects> -lpng -o build/preview_mensagens
//   build/preview_mensagens out
#include <png.h>
#include <algorithm>
#include <cstdio>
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
  if (!f) { std::fprintf(stderr, "cannot write %s\n", path.c_str()); return; }
  png_structp p = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  png_infop info = png_create_info_struct(p);
  png_init_io(p, f);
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

static Canvas home_with(const std::string& notice, int cw, int ch, double s) {
  HomeView hv;
  hv.set_size(cw, ch, s);
  hv.set_rows({{"You Can See Everything", "faltam 1 h 42 min", 0.38, "", false, HomeKind::Video, "C:\\v\\a.mkv"},
               {"Twin Peaks S01E05", "faltam 12 min", 0.74, "", false, HomeKind::Episode, "C:\\v\\e.mkv"},
               {"Pela Janela", "4 min", -1, "", true, HomeKind::Music, "C:\\m\\f.flac"}});
  double now = 10;
  for (double t = 0; t < 1.2; t += 1 / 60.0) { now += 1 / 60.0; hv.tick(now, 1 / 60.0); }
  if (!notice.empty()) hv.show_notice(notice, now);
  for (double t = 0; t < 0.3; t += 1 / 60.0) { now += 1 / 60.0; hv.tick(now, 1 / 60.0); }
  Canvas c;
  hv.render(c, now);
  for (auto& px : c.px) px |= 0xFF000000u;
  return c;
}

static Canvas film_toast(const std::string& words, int cw, int ch, double s) {
  PlayView pv;
  pv.in.dur = 5400; pv.in.time = 1869; pv.in.volume = 70; pv.in.w = cw; pv.in.h = ch;
  pv.set_base_scale(s); pv.resize(cw, ch, s);
  double now = 1; pv.reset(now); pv.changed(now);
  auto run = [&](double secs) { for (double t = 0; t < secs; t += 1 / 60.0) { now += 1 / 60.0; pv.activity(now); pv.tick(now, 1 / 60.0); pv.take_actions(); } };
  run(0.3);
  pv.toast(words, nullptr, now);
  run(0.45);
  Canvas c; c.resize(cw, ch);
  for (int y = 0; y < ch; ++y)  // a dark film's frame: the toast is what we look at
    for (int x = 0; x < cw; ++x) c.px[(size_t)y * cw + x] = 0xFF000000u | (uint32_t)(30 + 20 * y / ch) << 16 | (uint32_t)(34 + 16 * y / ch) << 8 | 48u;
  for (auto& L : pv.layers) if (L.visible) c.blit(L.c, L.x, L.y);
  return c;
}

// two crops of the same place and size, side by side under "antes" and "depois", in Cue's own font
static Canvas pair(const Canvas& a, const Canvas& b, Rect crop, double s) {
  const int gap = 16 * (int)s, head = 22 * (int)s;
  Canvas o; o.resize(crop.w * 2 + gap * 3, crop.h + head + gap);
  for (auto& px : o.px) px = 0xFF101014u;
  for (int k = 0; k < 2; ++k) {
    const Canvas& src = k ? b : a;
    const int ox = gap + k * (crop.w + gap), oy = head;
    for (int y = 0; y < crop.h; ++y)
      for (int x = 0; x < crop.w; ++x) o.px[(size_t)(oy + y) * o.w + ox + x] = src.px[(size_t)(crop.y + y) * src.w + crop.x + x];
    text(o, k ? "depois" : "antes", ox, 6 * (int)s, s, k ? Rgb{255, 255, 255} : Rgb{150, 150, 160});
  }
  return o;
}

int main(int argc, char** argv) {
  const std::string out = argc > 1 ? argv[1] : "build/preview-mensagens";
  i18n::set_language(i18n::Lang::PtBR);
  // Full HD at 125%: the home's window as it opens, the default size
  Screen sc{"fhd-125", 1920, 1080, 125};
  WindowCase home{}; for (auto& w : survey_windows(sc)) if (w.home) home = w;
  const double s = ui_scale(sc.dpi(), home.cw, home.ch, ui_size_choice(1));
  std::printf("home %dx%d, scale %.2f\n", home.cw, home.ch, s);
  // the notice's place: under the face, the whole width around it
  const std::string before = "não deu pra abrir";
  struct Case { const char* file; str::Id id; };
  const Case cases[] = {{"1-arquivo-sumiu", str::notice_open_gone}, {"2-disco-desligado", str::notice_open_drive},
                        {"3-arquivo-desconhecido", str::notice_open_unreadable}};
  const Canvas a = home_with(before, home.cw, home.ch, s);
  // find the notice's row: where the two pictures differ, and some room around it
  for (const Case& k : cases) {
    const Canvas b = home_with(tr(k.id), home.cw, home.ch, s);
    int y0 = b.h, y1 = 0;
    for (int y = 0; y < b.h; ++y)
      for (int x = 0; x < b.w; ++x)
        if (a.px[(size_t)y * a.w + x] != b.px[(size_t)y * b.w + x]) { y0 = std::min(y0, y); y1 = std::max(y1, y); }
    const int cy = (y0 + y1) / 2, ch = std::min(home.ch, (int)(150 * s)), cw = std::min(home.cw, (int)(420 * s));
    Rect crop{std::max(0, home.cw / 2 - cw / 2 - (int)(120 * s)), std::clamp(cy - ch * 2 / 3, 0, home.ch - ch), cw, ch};
    // the column's middle: the face's own x
    save_png(pair(a, b, crop, s), out + "/previa-mensagem-" + k.file + ".png");
  }
  // pt-BR's toasts in its own voice ("não deu pra")
  struct Toast { const char* file; const char* before; str::Id id; };
  const Toast toasts[] = {{"4-link", "não foi possível abrir o link", str::toast_link_failed},
                          {"5-sincronia", "não deu para ter certeza", str::toast_sync_unsure}};
  const int fw = 1280, fh = 720;
  const double fs = ui_scale(sc.dpi(), fw, fh, ui_size_choice(1));
  for (const Toast& t : toasts) {
    const Canvas ta = film_toast(t.before, fw, fh, fs), tb = film_toast(tr(t.id), fw, fh, fs);
    int y0 = fh, y1 = 0, x0 = fw, x1 = 0;
    for (int y = 0; y < fh; ++y)
      for (int x = 0; x < fw; ++x)
        if (ta.px[(size_t)y * fw + x] != tb.px[(size_t)y * fw + x]) { y0 = std::min(y0, y); y1 = std::max(y1, y); x0 = std::min(x0, x); x1 = std::max(x1, x); }
    const int cw = std::min(fw, (int)(300 * fs)), ch = std::min(fh, (int)(60 * fs));
    Rect crop{std::clamp((x0 + x1) / 2 - cw / 2, 0, fw - cw), std::clamp((y0 + y1) / 2 - ch / 2, 0, fh - ch), cw, ch};
    save_png(pair(ta, tb, crop, fs), out + "/previa-mensagem-" + t.file + ".png");
  }
  // every language, the smallest home window at 100%: each new line whole, inside the window
  Screen small{"1280x800-100", 1280, 800, 100};
  WindowCase sh{}; for (auto& w : survey_windows(small)) if (w.name == std::string("minima")) sh = w;
  const double ss = ui_scale(small.dpi(), sh.cw, sh.ch, ui_size_choice(1));
  int worst_room = 1 << 30;
  for (int li = 0; li < i18n::kLangCount; ++li) {
    i18n::set_language((i18n::Lang)li);
    for (str::Id id : {str::notice_open_failed, str::notice_open_gone, str::notice_open_drive, str::notice_open_unreadable}) {
      const int w = text_w(tr(id), ss);
      worst_room = std::min(worst_room, sh.cw - w);
      if (w > sh.cw - (int)(20 * ss)) std::printf("too wide: %s %s (%d px in %d)\n", i18n::tag((i18n::Lang)li), tr(id), w, sh.cw);
    }
  }
  std::printf("smallest window %dx%d at scale %.2f: the longest line leaves %d px\n", sh.cw, sh.ch, ss, worst_room);
  return 0;
}
