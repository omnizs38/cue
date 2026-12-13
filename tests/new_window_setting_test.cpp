#define private public
#include "../src/ui/play.h"
#undef private
#include <cassert>
#include <cstdio>

int main() {
  for (bool home : {false, true}) {
    PlayView p;
    p.resize(1280, 720, 2);
    p.reset(1);
    p.in.new_window_available = true;
    if (home) p.open_settings_over_home({200, 400, 200, 30}, 1);
    else { p.in.dur = 600; p.open_panel(PlayView::Panel::Settings, -1, 1); }
    int row = 0;
    while (row < (int)p.rows_.size() && p.rows_[row].id != PlayView::R_OPEN_IN_NEW_WINDOW) ++row;
    assert(row < (int)p.rows_.size() && !p.rows_[row].checked);
    p.take_actions();
    auto check = [&](bool want) {
      auto actions = p.take_actions();
      assert(actions.size() == 1 && actions[0].a == PA::OpenInNewWindow && (actions[0].v > 0.5) == want);
      assert(p.in.open_in_new_window == want && p.rows_[row].checked == want);
    };
    p.panel_click(row, -1, 0, 1); check(true);
    p.panel_click(row, -1, 0, 1); check(false);
    p.panel_adjust(row, 1, 1); check(true);
    p.panel_adjust(row, -1, 1); check(false);
  }
  std::puts("new window setting: home and playback switches work by mouse and keyboard");
}
