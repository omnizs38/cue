// The interface's size on the screens people use (1.5, Biel: "tamanho e escala"): for each screen
// (resolution and Windows' scale) and each kind of window (maximized, full screen, snapped to half
// the screen, the smallest window, a film's own window, a phone video's window, the home), the scale
// Cue picks (physical px per art px) and what that makes of the controls: the bar's height, the
// text's capital height, both in px, as a share of the window and of the screen, and in DIPs.
// Nothing runs: the same functions the app calls (ui_scale.h, video_window.h).
//   g++ -std=c++20 -O2 tools/scale_survey.cpp <the ui and core objects> -o build/scale_survey
//   build/scale_survey [--csv]
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../src/core/ui_scale.h"
#include "../src/core/video_window.h"
#define private public
#include "../src/ui/play.h"
#undef private
#include "scale_screens.h"

int main(int argc, char** argv) {
  const bool csv = argc > 1 && !std::strcmp(argv[1], "--csv");
  if (csv) std::printf("screen,dpi,window,cw,ch,size,s,ps,half,dip_per_art,dock_h_px,dock_pct_win,cap_px,art_per_kscreen\n");
  for (const Screen& sc : survey_screens()) {
    if (!csv) std::printf("\n== %s (%dx%d a %d%%%s) ==\n", sc.name, sc.w, sc.h, sc.pct, sc.reference ? ", a referência do Biel" : "");
    for (const WindowCase& wc : survey_windows(sc)) {
      for (int i = 0; i < kUiSizes; ++i) {
        const int choice = ui_size_choice(i);
        const Survey v = survey(sc, wc, choice);
        if (csv) {
          std::printf("%s,%u,%s,%d,%d,%d,%.2f,%.2f,%d,%.3f,%d,%.2f,%d,%.3f\n", sc.name, sc.dpi(), wc.name, wc.cw, wc.ch, i, v.s, v.ps,
                      v.half, v.ps / (sc.dpi() / 96.0), v.dock_h, 100.0 * v.dock_h / wc.ch, v.cap, 1000.0 * v.ps / sc.h);
          continue;
        }
        if (i != 1 && !(sc.w == 1920 && sc.h == 1080)) continue;  // the other sizes: on Full HD only
        std::printf("  %-14s %5dx%-5d %-8s s=%.1f ps=%.1f%s  barra %3d px (%4.1f%% da janela)  letra %2d px  %.2f DIP/px de arte  botao %2d px (%2.0f DIP)\n",
                    wc.name, wc.cw, wc.ch, kSizeNames[i], v.s, v.ps, v.half ? " (meio)" : "       ", v.dock_h,
                    100.0 * v.dock_h / wc.ch, v.cap, v.ps / (sc.dpi() / 96.0), v.target, v.target / (sc.dpi() / 96.0));
      }
    }
  }
}
