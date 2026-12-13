// Hosts a SceneView in a layered popup laid exactly over the player's client area: the film (or
// the home) shows faintly underneath, the scene follows the window, and its empty background
// still moves the window like the rest of Cue does.
#pragma once
#include <windows.h>

#include <functional>

#include "../ui/scene_view.h"
#include "vsync.h"
#include "dib_surface.h"

class Overlay {
 public:
  ~Overlay();
  void destroy();
  std::function<void(SceneAct)> on_action;
  std::function<void()> on_closed;
  std::function<void(double now)> on_frame;  // before each frame (a scene's sound, its own timing)

  bool create(HINSTANCE inst);
  void show(SceneView* view, HWND owner, double s, double now);
  void close(double now);
  void follow(HWND owner, double s);
  bool visible() const { return wnd_ && IsWindowVisible(wnd_); }
  double now() const;
  // (1.5, 10/12) the player's own corners, so the layer laid over its client area does not square
  // them off (Windows 11 rounds the window; the phone remote's page and the news drew to the very
  // corner and the window looked square while they were open). 0: square (Windows 10, maximized,
  // full screen)
  void set_corner(int radius) { if (radius != radius_) { radius_ = radius; if (visible()) present(); } }

 private:
  HWND wnd_ = nullptr, owner_ = nullptr;
  SceneView* view_ = nullptr;
  DibSurface surface_;
  double s_ = 2;
  int radius_ = 0;
  Canvas canvas_;
  double last_ = 0;
  bool tracking_ = false;
  bool fresh_ = false;  // shown, no frame yet
  VsyncPacer pacer_;    // frames on the display's own beat (60, 120, 144 Hz)
  double drawn_ = -1;   // when the last frame was presented
  void next();          // ask for the next frame
  LARGE_INTEGER qpf_{};
  bool place(HWND owner);
  void release_surface();
  void frame();
  void present();
  static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
  LRESULT handle(UINT, WPARAM, LPARAM);
};
