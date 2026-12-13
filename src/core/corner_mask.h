// (1.5, 10/12) A layer laid over the player's client area keeps the window's rounded corners: the
// corner squares outside a circle of radius r faded out, as Windows 11 draws its own rounding.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

// The corner squares outside a circle of radius r faded out, as Windows' own rounding is drawn
// (premultiplied pixels: every channel by the coverage)
inline void round_corners(uint32_t* px, int w, int h, int r) {
  if (!px || r <= 0) return;
  r = std::min({r, w / 2, h / 2});
  for (int y = 0; y < r; ++y)
    for (int x = 0; x < r; ++x) {
      const double dx = r - (x + 0.5), dy = r - (y + 0.5);
      const double k = std::clamp(r - std::sqrt(dx * dx + dy * dy) + 0.5, 0.0, 1.0);
      if (k >= 1) continue;
      for (uint32_t* p : {&px[(size_t)y * w + x], &px[(size_t)y * w + (w - 1 - x)], &px[(size_t)(h - 1 - y) * w + x], &px[(size_t)(h - 1 - y) * w + (w - 1 - x)]}) {
        uint32_t v = *p, o = 0;
        for (int sh = 0; sh < 32; sh += 8) o |= (uint32_t)std::lround(((v >> sh) & 0xff) * k) << sh;
        *p = o;
      }
    }
}
