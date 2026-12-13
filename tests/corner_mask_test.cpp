// (1.5, 10/12) The phone remote's page and the news over the window keep its rounded corners
// (Biel: "a janela fica quadrada e não com os cantos arredondados" when the QR code opened)
#include "../src/core/corner_mask.h"
#include <cassert>
#include <cstdio>
#include <vector>

int main() {
  for (int r : {8, 14, 16}) {
    const int w = 120, h = 80;
    std::vector<uint32_t> px((size_t)w * h, 0xff202020u);
    round_corners(px.data(), w, h, r);
    auto at = [&](int x, int y) { return px[(size_t)y * w + x]; };
    // the very corners: gone; the middle of each edge and the inside: untouched
    for (auto [x, y] : {std::pair{0, 0}, {w - 1, 0}, {0, h - 1}, {w - 1, h - 1}}) assert(at(x, y) == 0);
    for (auto [x, y] : {std::pair{w / 2, 0}, {0, h / 2}, {w - 1, h / 2}, {w / 2, h - 1}, {w / 2, h / 2}, {r, r}}) assert(at(x, y) == 0xff202020u);
    // a soft edge: some pixels partly faded, premultiplied (no channel above the alpha)
    int soft = 0;
    for (int y = 0; y < r; ++y)
      for (int x = 0; x < r; ++x) {
        const uint32_t v = at(x, y), a = v >> 24;
        if (a > 0 && a < 255) ++soft;
        assert(((v >> 16) & 0xff) <= a && ((v >> 8) & 0xff) <= a && (v & 0xff) <= a);
      }
    assert(soft >= r / 2);
    // the four corners alike (mirrored)
    for (int y = 0; y < r; ++y)
      for (int x = 0; x < r; ++x) assert(at(x, y) == at(w - 1 - x, y) && at(x, y) == at(x, h - 1 - y) && at(x, y) == at(w - 1 - x, h - 1 - y));
  }
  // 0 (Windows 10, maximized, full screen): nothing touched; a tiny surface: no reads outside it
  std::vector<uint32_t> px(4 * 3, 0xffffffffu);
  round_corners(px.data(), 4, 3, 0);
  for (auto v : px) assert(v == 0xffffffffu);
  round_corners(px.data(), 4, 3, 50);
  round_corners(nullptr, 4, 3, 8);
  std::puts("corner_mask_test: the overlay's corners follow the window's (three radii, soft, premultiplied, mirrored; square when 0)");
}
