// The OpenSubtitles account page, before and after (Biel, 5/12: "mostrar que a maiúscula tá
// ligada"; "não dá a entender que ele tá logando, porque ele apaga a senha"), drawn by the player's own
// code on a 1280x720 film window at Full HD 125%, 1:1. Built once against the code before (without
// -DNEW_LOGIN) and once after (-DNEW_LOGIN); each writes its pictures, and tools/scale_sheets.py-style
// pairing is done by preview_login_sheet.py.
//   g++ -std=c++20 -O2 [-DNEW_LOGIN] tools/preview_login.cpp <ui and core objects> -lpng -o build/preview_login
//   build/preview_login out-folder
#include <png.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "../src/core/i18n.h"
#include "../src/core/sub_account.h"
#define private public
#include "../src/ui/play.h"
#undef private
#include "scale_screens.h"

static void save_png(const Canvas& c, Rect crop, const std::string& path) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return;
  png_structp p = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  png_infop info = png_create_info_struct(p);
  png_init_io(p, f);
  png_set_IHDR(p, info, crop.w, crop.h, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
  png_write_info(p, info);
  std::vector<unsigned char> row((size_t)crop.w * 3);
  for (int y = 0; y < crop.h; ++y) {
    for (int x = 0; x < crop.w; ++x) {
      const uint32_t v = c.px[(size_t)(crop.y + y) * c.w + crop.x + x];
      row[x * 3] = (v >> 16) & 255; row[x * 3 + 1] = (v >> 8) & 255; row[x * 3 + 2] = v & 255;
    }
    png_write_row(p, row.data());
  }
  png_write_end(p, nullptr);
  png_destroy_write_struct(&p, &info);
  std::fclose(f);
}

int main(int argc, char** argv) {
  const std::string out = argc > 1 ? argv[1] : "build";
  i18n::set_language(i18n::Lang::PtBR);
  Screen sc{"fhd-125", 1920, 1080, 125};
  const int W = 1280, H = 720;
  const double s = ui_scale(sc.dpi(), W, H, ui_size_choice(1));
  struct Shot { const char* name; int state; };  // 0 caps lock on, 1 signing in, 2 refused, 3 signed in
  for (int state = 0; state < 4; ++state) {
    PlayView pv;
    pv.in.dur = 5400; pv.in.time = 1869; pv.in.volume = 70; pv.in.w = W; pv.in.h = H;
    pv.in.online_available = true;
    Track e{1, "sub", "eng", "", "subrip"};
    pv.in.subs = {e}; pv.in.sid = 1; pv.in.kind = SubKind::Text; pv.in.sub_visible = true;
    pv.in.online_state = PlayInput::OnlineState::Found;
    pv.in.online = {{"WEB \xc2\xb7 1080p", 0, 1, false, false}, {"Blu-ray \xc2\xb7 1080p", 0, 2, false, false}};
    pv.set_base_scale(s); pv.resize(W, H, s);
    double now = 1; pv.reset(now); pv.changed(now);
    auto run = [&](double secs) { for (double t = 0; t < secs; t += 1 / 60.0) { now += 1 / 60.0; pv.tick(now, 1 / 60.0); pv.take_actions(); } };
    run(0.3);
    std::string name, password;
    if (state == 3) {
      // signed in: back on the versions, "conta: biel · sair", and (after) who is signed in, said
      pv.open_panel_for_preview(13, now);
      pv.in.account_name = "biel";
      pv.build_rows(); pv.layout_rows();
#ifdef NEW_LOGIN
      pv.toast(i18n::format(str::account_welcome, {{"name", "biel"}}), "user", now);
#endif
    } else {
      pv.open_panel_for_preview(14, now);
      pv.type_text("biel", now);
      pv.type_key("tab", false, now);
      pv.type_text("Minha5enha", now);
#ifdef NEW_LOGIN
      if (state == 0) pv.in.caps_lock = true;
#endif
      if (state >= 1) pv.take_login(name, password);
      if (state == 2) pv.in.account_state = PlayInput::AccountState::Refused;
      pv.build_rows(); pv.layout_rows();
    }
    pv.activity(now);
    run(0.6);
    Canvas c; c.resize(W, H);
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x) c.px[(size_t)y * W + x] = 0xFF000000u | (uint32_t)(30 + 20 * y / H) << 16 | (uint32_t)(34 + 16 * y / H) << 8 | 48u;
    for (auto& L : pv.layers) if (L.visible) c.blit(L.c, L.x, L.y);
    for (auto& px : c.px) px |= 0xFF000000u;
    // the menu's place, with room above it for the toast; the same crop for every picture
    const Rect pr = pv.panel_rect();
    Rect crop{std::max(0, pr.x - (int)(150 * s)), std::max(0, pr.y - (int)(90 * s)), 0, 0};
    crop.w = std::min(W - crop.x, pr.w + (int)(300 * s));
    crop.h = std::min(H - crop.y, pr.h + (int)(110 * s));
    if (state == 0) std::printf("panel %d,%d %dx%d crop %d,%d %dx%d scale %.2f\n", pr.x, pr.y, pr.w, pr.h, crop.x, crop.y, crop.w, crop.h, s);
    char file[256];
    std::snprintf(file, sizeof file, "%s/login-%d.png", out.c_str(), state);
    save_png(c, Rect{0, 0, W, H}, file);  // (the whole window: the pairs are cut to one place after)
    sub_account::wipe(password);
  }
  return 0;
}
