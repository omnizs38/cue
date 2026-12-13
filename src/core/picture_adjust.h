#pragma once
// The film's picture (1.5, 7/12): its light, contrast, colour and detail, as the "imagem" panel
// sets them in steps, what the engine is given for them, and the glide from one picture to the
// next. Nothing here touches the engine or the screen: App sends, PlayView draws.
//
// The engine (mpv 0.41 with libplacebo, vo=gpu-next) decodes each frame with a matrix that already
// carries a contrast and a brightness (a gain and a lift on the colour), then raises the result to
// a gamma; saturation scales the colour part of the matrix. The three of them cost nothing: the
// matrix is computed for every frame anyway, and a gamma other than 1 is one more line in the same
// pass. The detail is one short pass of the Cue shader on the film's luma (blur_shader.h).
//
//   light      gamma: the middle tones up or down, black stays black and white stays white
//              (a brightness that only adds would wash the black out to grey: the complaint about
//              other players' "brilho")
//   contrast   gain around the middle grey (the engine's own gain pivots on black: its brightness
//              moves the pivot back to the middle)
//   colour     saturation: -10 is black and white, +10 twice as vivid
//   detail     the edges, crisper (0 to 10; a negative side would only blur)
//
// Steps were chosen on the prévia's frame (7/12); the engine draws within a level or two of it
// (see ANDAMENTO, section 36).
#include <algorithm>
#include <cmath>

struct PictureSteps {
  int bright = 0, contrast = 0, color = 0, sharp = 0;
  static constexpr int kMin = -10, kMax = 10, kSharpMax = 10;
  bool operator==(const PictureSteps&) const = default;
  bool plain() const { return *this == PictureSteps{}; }
  PictureSteps clamped() const {
    return {std::clamp(bright, kMin, kMax), std::clamp(contrast, kMin, kMax), std::clamp(color, kMin, kMax),
            std::clamp(sharp, 0, kSharpMax)};
  }
  // 0 light, 1 contrast, 2 colour, 3 detail
  int get(int which) const { return which == 0 ? bright : which == 1 ? contrast : which == 2 ? color : sharp; }
  void set(int which, int v) { (which == 0 ? bright : which == 1 ? contrast : which == 2 ? color : sharp) = v; }
  static int lowest(int which) { return which == 3 ? 0 : kMin; }
  static int highest(int which) { return which == 3 ? kSharpMax : kMax; }
};

// The same four, in fractions of a step: what the screen shows on the way from one picture to
// another, or under the pointer while a slider is dragged
struct PictureLevels {
  double v[4] = {0, 0, 0, 0};  // light, contrast, colour, detail
  static PictureLevels of(const PictureSteps& s) { return {{(double)s.bright, (double)s.contrast, (double)s.color, (double)s.sharp}}; }
  bool plain(double eps = 1e-4) const {
    for (double x : v) if (std::fabs(x) > eps) return false;
    return true;
  }
};

// The engine's values, in its own units: brightness, contrast, gamma and saturation from -100 to
// 100 (0 untouched), the shader's `sharp` from 0 to 1
struct PictureEngine {
  double brightness = 0, contrast = 0, gamma = 0, saturation = 0, sharp = 0;
};

namespace picture {
constexpr double kGammaStep = 0.035;     // light: the gamma 1 ± 0.35 at the ends
constexpr double kContrastStep = 0.03;   // contrast: the gain 1 ± 0.3 at the ends
constexpr double kColorStep = 0.1;       // colour: saturation 0 to 2

inline double gamma_of(double light) { return std::max(0.2, 1 + kGammaStep * light); }
inline double gain_of(double contrast) { return std::max(0.1, 1 + kContrastStep * contrast); }
inline double saturation_of(double color) { return std::max(0.0, 1 + kColorStep * color); }
}  // namespace picture

// `dip` 0..1: the skip's short passage through black (App::step_dip), 1 black. `gray` 0..1: the
// colour drained while the phone's pairing scene is open (App::scene_gray), 1 grey. Both were the
// engine's brightness and saturation alone before the picture had its panel; with the picture
// untouched they give exactly the values they gave then.
inline PictureEngine picture_engine(const PictureLevels& l, double dip = 0, double gray = 0) {
  dip = std::clamp(dip, 0.0, 1.0);
  gray = std::clamp(gray, 0.0, 1.0);
  const double k = picture::gain_of(l.v[1]);
  // the gain around the middle: x·k + (1 - k)/2, then the dip on its way to black (the gain back
  // to 1 and the lift to -1: black at the end whatever the contrast was)
  const double gain = k + (1 - k) * dip;
  const double lift = 0.5 * (1 - k) * (1 - dip) - dip;
  PictureEngine e;
  e.contrast = std::clamp(100 * (gain - 1), -100.0, 100.0);
  e.brightness = std::clamp(100 * lift, -100.0, 100.0);
  e.gamma = std::clamp(100 * std::log(picture::gamma_of(l.v[0])) / std::log(8.0), -100.0, 100.0);
  e.saturation = std::clamp(100 * (picture::saturation_of(l.v[2]) * (1 - gray) - 1), -100.0, 100.0);
  e.sharp = std::clamp(l.v[3] / PictureSteps::kSharpMax, 0.0, 1.0);
  return e;
}

// The ambient light around the window follows the picture: a zone's colour (0..255, the halo's
// own strong hue) moves away from or towards its grey as the saturation does, and its light (0..1,
// atmosphere.cpp: pow(max channel, 0.8) · 1.15) through the same gain and gamma as the film's
inline void picture_tint(const PictureLevels& l, double& r, double& g, double& b) {
  const double s = picture::saturation_of(l.v[2]);
  if (std::fabs(s - 1) < 1e-6) return;
  const double y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
  r = std::clamp(y + (r - y) * s, 0.0, 255.0);
  g = std::clamp(y + (g - y) * s, 0.0, 255.0);
  b = std::clamp(y + (b - y) * s, 0.0, 255.0);
}
inline double picture_light(const PictureLevels& l, double light) {
  if (std::fabs(l.v[0]) < 1e-6 && std::fabs(l.v[1]) < 1e-6) return light;
  double x = std::pow(std::clamp(light / 1.15, 0.0, 1.0), 1 / 0.8);  // back to the zone's brightest channel
  const double k = picture::gain_of(l.v[1]);
  x = std::clamp((x - 0.5) * k + 0.5, 0.0, 1.0);
  x = std::pow(x, 1 / picture::gamma_of(l.v[0]));
  return std::clamp(std::pow(x, 0.8) * 1.15, 0.0, 1.0);
}

// From one picture to another: each level follows its target on a critically damped spring (no
// overshoot: a picture that went past where it was asked and came back would read as a flicker).
// A slider dragged moves its target continuously and the picture stays a hair behind the hand;
// a step, a reset or the held "original" glide over about a fifth of a second.
class PictureGlide {
 public:
  static constexpr double kResponse = 0.2;  // s (Apple's "response": the spring's period)
  const PictureLevels& shown() const { return shown_; }
  const PictureLevels& target() const { return target_; }
  void aim(const PictureLevels& t) { target_ = t; }
  void snap(const PictureLevels& t) {
    target_ = shown_ = t;
    for (double& x : vel_) x = 0;
  }
  bool settled() const {
    for (int i = 0; i < 4; ++i)
      if (std::fabs(shown_.v[i] - target_.v[i]) > kEps || std::fabs(vel_[i]) > kEps * 4) return false;
    return true;
  }
  // true while it moves; `still`: reduced motion (the picture goes at once)
  bool step(double dt, bool still) {
    if (still) { snap(target_); return false; }
    if (settled()) { snap(target_); return false; }
    dt = std::clamp(dt, 0.0, 0.1);
    const double w = 6.283185307179586 / kResponse;
    for (int i = 0; i < 4; ++i) {
      const double d0 = shown_.v[i] - target_.v[i], v0 = vel_[i];
      const double e = std::exp(-w * dt), c = v0 + w * d0;
      shown_.v[i] = target_.v[i] + (d0 + c * dt) * e;
      vel_[i] = (v0 - w * c * dt) * e;
    }
    if (settled()) { snap(target_); return false; }
    return true;
  }

 private:
  static constexpr double kEps = 0.004;  // a 250th of a step: below what any of the four shows
  PictureLevels shown_, target_;
  double vel_[4] = {0, 0, 0, 0};
};

// What was last given to the engine, so a glide sends only what changed by enough to show
struct PictureSent {
  bool known = false;
  PictureEngine e;
  // which of the four changed (bit 0 brightness, 1 contrast, 2 gamma, 3 saturation)
  int differs(const PictureEngine& n) const {
    if (!known) return 15;
    auto apart = [](double a, double b) { return std::fabs(a - b) > 0.02 || ((a == 0) != (b == 0)); };
    return (apart(e.brightness, n.brightness) ? 1 : 0) | (apart(e.contrast, n.contrast) ? 2 : 0) |
           (apart(e.gamma, n.gamma) ? 4 : 0) | (apart(e.saturation, n.saturation) ? 8 : 0);
  }
};
