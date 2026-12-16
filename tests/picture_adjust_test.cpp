// (1.5, 7/12) The film's picture ("imagem"): what the engine is given for each step, that the
// skip's dip and the pairing's grey give what they gave before when the picture is untouched,
// that black stays black, that the glide arrives without going past, and that the default
// survives the settings file.
#include "../src/core/picture_adjust.h"
#include "../src/core/store.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

static bool near(double a, double b, double e = 1e-6) { return std::fabs(a - b) <= e; }

// the engine's own maths (libplacebo, pl_color_repr_decode + the gamma line of the decode pass):
// a grey level x through the gain and lift, then the gamma
static double shown(const PictureEngine& e, double x) {
  const double gain = (e.contrast + 100) / 100.0, lift = e.brightness / 100.0;
  const double g = std::exp(std::log(8.0) * e.gamma / 100.0);
  return std::pow(std::max(0.0, x * gain + lift), 1 / g);
}

int main() {
  int n = 0;
  // untouched: nothing at all
  {
    const PictureEngine e = picture_engine({});
    assert(e.brightness == 0 && e.contrast == 0 && e.gamma == 0 && e.saturation == 0 && e.sharp == 0);
    ++n;
  }
  // the skip's dip and the pairing's grey alone: the values they always sent
  for (double d = 0; d <= 1.0001; d += 0.05) {
    const PictureEngine e = picture_engine({}, d, 0);
    assert(near(e.brightness, -100 * d, 1e-9) && near(e.contrast, 0, 1e-9) && e.gamma == 0 && e.saturation == 0);
    const PictureEngine g = picture_engine({}, 0, d);
    assert(near(g.saturation, -100 * d, 1e-9) && g.brightness == 0 && g.contrast == 0);
    n += 2;
  }
  // every step and every mix of them inside the engine's range; black stays black under light
  // and white stays white; the middle grey stays put under contrast
  for (int b = -10; b <= 10; ++b)
    for (int c = -10; c <= 10; ++c)
      for (int s : {-10, 0, 10})
        for (double d : {0.0, 0.3, 1.0}) {
          const PictureEngine e = picture_engine(PictureLevels::of({b, c, s, 10}), d, d);
          for (double v : {e.brightness, e.contrast, e.gamma, e.saturation}) assert(v >= -100 && v <= 100);
          assert(e.sharp >= 0 && e.sharp <= 1);
          if (d == 1.0) assert(shown(e, 1.0) < 1e-9 && shown(e, 0.5) < 1e-9);  // the dip ends in black whatever the contrast
          if (d == 0 && c == 0) { assert(near(shown(e, 0), 0, 1e-9) && near(shown(e, 1), 1, 1e-9)); }
          if (d == 0 && b == 0) assert(near(shown(e, 0.5), 0.5, 1e-9));
          ++n;
        }
  // the light raises the middle, more with each step; the colour at -10 is black and white
  {
    double last = 0;
    for (int b = -10; b <= 10; ++b) {
      const double m = shown(picture_engine(PictureLevels::of({b, 0, 0, 0})), 0.25);
      assert(m > last);
      last = m;
    }
    assert(near(picture_engine(PictureLevels::of({0, 0, -10, 0})).saturation, -100));
    assert(near(picture_engine(PictureLevels::of({0, 0, 10, 0})).saturation, 100));
    assert(near(picture_engine(PictureLevels::of({10, 0, 0, 0})).gamma, 100 * std::log(1.35) / std::log(8.0), 1e-9));
    assert(near(picture_engine(PictureLevels::of({0, 0, 0, 5})).sharp, 0.5));
    n += 4;
  }
  // the glide: arrives, never past where it was sent (no flicker), at about a fifth of a second
  {
    PictureGlide g;
    g.snap({});
    g.aim(PictureLevels::of({10, -10, 4, 7}));
    double t = 0;
    bool moving = true;
    double prev = 0;
    while (moving && t < 2) {
      moving = g.step(1 / 60.0, false);
      t += 1 / 60.0;
      assert(g.shown().v[0] >= prev - 1e-12 && g.shown().v[0] <= 10 + 1e-9 && g.shown().v[1] >= -10 - 1e-9);
      prev = g.shown().v[0];
      if (near(t, 0.1, 0.009)) assert(g.shown().v[0] > 5 && g.shown().v[0] < 10);  // (well on its way after 0.1 s)
    }
    assert(!moving && t < 0.45 && g.shown().v[0] == 10 && g.shown().v[3] == 7);
    // turned round on its way: no jump (the speed it had carries it)
    g.aim({});
    g.step(1 / 60.0, false);
    const double a = g.shown().v[0];
    g.aim(PictureLevels::of({10, 0, 0, 0}));
    g.step(1 / 60.0, false);
    assert(std::fabs(g.shown().v[0] - a) < 2);
    // reduced motion: there at once
    g.aim(PictureLevels::of({-3, 0, 0, 0}));
    assert(!g.step(1 / 60.0, true) && g.shown().v[0] == -3);
    n += 3;
  }
  // only what changed goes to the engine; a return to exactly 0 always goes
  {
    PictureSent s;
    assert(s.differs({}) == 15);
    s.known = true;
    PictureEngine e;
    assert(s.differs(e) == 0);
    e.gamma = 0.01;
    assert(s.differs(e) == 4);  // (0 to not 0: the engine adds its gamma line)
    s.e.gamma = 5; e.gamma = 5.01;
    assert(s.differs(e) == 0);
    e.contrast = 3;
    assert(s.differs(e) == 2);
    n += 4;
  }
  // the light around the window: untouched as it was; grey without colour; brighter with light
  {
    double r = 200, g = 40, b = 10;
    picture_tint({}, r, g, b);
    assert(r == 200 && g == 40 && b == 10);
    picture_tint(PictureLevels::of({0, 0, -10, 0}), r, g, b);
    assert(near(r, g, 1e-9) && near(g, b, 1e-9));
    assert(picture_light({}, 0.4) == 0.4);
    assert(picture_light(PictureLevels::of({10, 0, 0, 0}), 0.4) > 0.4);
    assert(picture_light(PictureLevels::of({10, 0, 0, 0}), 0.0) == 0.0);
    n += 5;
  }
  // the default in the settings file: written only when it is not the file's own, read back
  // clamped (a hand-edited 99 is the end of the slider)
  {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "cue_picture_test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    {
      SettingsStore s;
      s.load(dir / "settings.json");
      assert(s.picture_default.plain());
      s.save(dir / "settings.json");
      std::ifstream f(dir / "settings.json");
      std::stringstream text; text << f.rdbuf();
      assert(text.str().find("\"picture\"") == std::string::npos);
      f.close();
      s.picture_default = {3, -2, 1, 6};
      s.save(dir / "settings.json");
    }
    {
      SettingsStore s;
      s.load(dir / "settings.json");
      assert((s.picture_default == PictureSteps{3, -2, 1, 6}));
    }
    {
      std::ifstream f(dir / "settings.json");
      std::stringstream text; text << f.rdbuf();
      std::string j = text.str();
      const size_t at = j.find("\"bright\": 3");
      assert(at != std::string::npos);
      j.replace(at, 11, "\"bright\": 99");
      std::ofstream(dir / "settings.json") << j;
      SettingsStore s;
      s.load(dir / "settings.json");
      assert(s.picture_default.bright == 10 && s.picture_default.sharp == 6);
    }
    fs::remove_all(dir);
    n += 3;
  }
  std::printf("picture_adjust_test: ok (%d)\n", n);
}
