// The room's light after a cut (17/11; the engine 27/11, see LightFlow): asked a moment ahead, applied when the film gets there,
// every change a glide in OKLab (LightFlow: no jolt at the start, no dark middle, a soft landing),
// the zones blended round the ring in OKLab, and nothing asked or painted more often.
#include "../src/core/light_timing.h"
#include "../src/core/light_flow.h"
#include "../src/ui/ambient_ring.h"
#include "../src/ui/atmosphere.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>

static double lin(int c) { const double v = c / 255.0; return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); }
static double luma(Rgb c) { return 0.2126 * lin(c.r) + 0.7152 * lin(c.g) + 0.0722 * lin(c.b); }
static int dist(Rgb a, Rgb b) { return std::max({std::abs(a.r - b.r), std::abs(a.g - b.g), std::abs(a.b - b.b)}); }

int main() {
  // ahead by what a sample costs (and the speed) plus the breath's preroll, never past the cap;
  // nothing ahead when paused
  assert(LightTiming::lead(0.3, 1, false) > 0.3 + LightTiming::kPreroll && LightTiming::lead(0.3, 1, false) <= LightTiming::kLeadMax);
  assert(LightTiming::lead(-1, 1, false) > 0 && LightTiming::lead(5, 1, false) == LightTiming::kLeadMax);
  assert(LightTiming::lead(0.2, 2, false) > LightTiming::lead(0.2, 1, false));
  assert(LightTiming::lead(0.2, 1, true) == 0);
  // the colours wait for the film (the breath begins kPreroll before their frame); a seek far
  // from them drops them; paused: at once
  assert(LightTiming::due(10.5, 10.0, false) == 0);
  assert(LightTiming::due(10.5, 10.5 - LightTiming::kPreroll, false) == 1);
  assert(LightTiming::due(10.3, 10.3, false) == 1);
  assert(LightTiming::due(10.3, 40.0, false) == -1 && LightTiming::due(40.0, 10.0, false) == -1);
  assert(LightTiming::due(10.3, 10.0, true) == 1);
  assert(LightTiming::due(-1, 10.0, false) == 1);
  assert(LightTiming::cut(120) && !LightTiming::cut(10) && LightTiming::tau(120) < LightTiming::tau(10));

  // OKLab: a code goes there and back unchanged
  for (int i = 0; i < 4000; ++i) {
    const Rgb c{(uint8_t)(std::rand() & 255), (uint8_t)(std::rand() & 255), (uint8_t)(std::rand() & 255)};
    assert(dist(from_oklab(to_oklab(c)), c) <= 1);
  }

  // the ring: two neighbouring zones blend without a darker seam, and round the corner it joins up
  {
    Rgb z[FrameColors::kZones];
    double l[FrameColors::kZones];
    for (int k = 0; k < FrameColors::kZones; ++k) { z[k] = k < 4 ? Rgb{230, 40, 30} : Rgb{30, 220, 80}; l[k] = 0.8; }
    Rgb ring[kAmbientRing];
    uint8_t ra[kAmbientRing];
    assert(ambient_ring(z, l, 1280, 720, ring, ra));
    double lo = 1;
    for (int k = 0; k < kAmbientRing; ++k) lo = std::min(lo, luma(ring[k]) / luma(Rgb{230, 40, 30}));
    assert(lo > 0.97);
    int step = 0;
    for (int k = 0; k < kAmbientRing; ++k) { step = std::max(step, dist(ring[k], ring[(k + 1) % kAmbientRing])); assert(std::abs(ra[k] - 204) <= 1); }
    assert(step <= 10 && dist(ring[kAmbientRing - 1], ring[0]) <= 10);  // a gradient, no edge (also past the corner)
    assert(!ambient_ring(z, l, 0, 720, ring, ra));
  }
  // the light's engine (27/11): a moving shot followed at its pace, a new shot on a spring that blooms from
  // where the picture changed, far hues straight in OKLab (no colour that is in neither shot)
  {
    constexpr int Z = FrameColors::kZones;
    const double dt = 1 / 30.0;
    auto ok = [](Rgb c) { return to_oklab(c); };
    Rgb za[Z], zc[Z], out[Z];
    double la[Z], lo[Z];
    for (int k = 0; k < Z; ++k) { za[k] = {200, 110, 40}; zc[k] = {40, 70, 230}; la[k] = 0.7; }
    LightFlow f;
    assert(!f.ready());
    assert(!f.step(0, dt, out, lo) && out[0].r == 0);
    f.add(za, la, 10.0, 9.8, false, 1.5);
    assert(f.ready() && f.jumped());
    f.step(10.0, dt, out, lo);
    assert(dist(out[0], za[0]) <= 1 && std::fabs(lo[0] - 0.7) < 1e-9);
    // a pan: the colour changes evenly, sampled every 1.5 s (a sample arrives 0.25 s before its frame); the
    // light keeps up with the film instead of a whole sample behind, and moves on (almost) every tick
    auto pan = [](double t) { const double u = std::clamp((t - 10.0) / 9.0, 0.0, 1.0);
                              return Rgb{(uint8_t)std::lround(200 - 60 * u), (uint8_t)std::lround(110 + 60 * u), (uint8_t)std::lround(40 + 50 * u)}; };
    double next = 11.5, worst = 0;
    int still = 0, still_max = 0;
    Rgb prev = za[0];
    for (double now = 10.0 + dt; now < 18.0; now += dt) {
      if (now >= next - 0.25) {
        Rgb zp[Z]; for (int k = 0; k < Z; ++k) zp[k] = pan(next);
        f.add(zp, la, next, now, false, 1.5);
        assert(!f.jumped());
        next += 1.5;
      }
      f.step(now, dt, out, lo);
      if (now > 14.75 && now < 18.5) { worst = std::max(worst, (double)dist(out[0], pan(now))); still = dist(out[0], prev) ? 0 : still + 1; still_max = std::max(still_max, still); }
      prev = out[0];
    }
    // (the colour changes ~7 levels a second: an 8-bit step every 4 or 5 ticks at most; it never stands still longer)
    assert(worst <= 4 && still_max <= 10);
    // the pan stops at 19 s: the light goes a little past it (until the next sample says so), comes back,
    // comes to rest exactly on it and stops asking for frames
    bool moving = true; double now = 18.0; int past = 0;
    for (int i = 0; i < 600 && (moving || now < 24.0); ++i) {
      now += dt;
      if (now >= next - 0.25) { Rgb zp[Z]; for (int k = 0; k < Z; ++k) zp[k] = pan(next); f.add(zp, la, next, now, false, 1.5); next += 1.5; }
      moving = f.step(now, dt, out, lo);
      if (now >= 19.0) past = std::max(past, dist(out[0], pan(19.0)));
    }
    assert(!moving && dist(out[0], pan(19.0)) <= 1 && past <= 8);
    // a new shot (orange to blue, far hues): it starts no sooner than kLook before its frame, half way within
    // ~0.6 s, lands within ~1.6 s; every colour on the way lies on the straight line between the two (no pale
    // pink, no colour in neither shot), and it is never darker than the darker end
    Rgb zb[Z]; for (int k = 0; k < Z; ++k) zb[k] = out[k];
    const Lab A = ok(zb[0]), B = ok(zc[0]);
    f.add(zc, la, 30.0, 29.75, false, 1.5);
    assert(!f.jumped());
    double half = -1, landed = -1, off_line = 0, lmin = 1, step_max = 0;
    Rgb was = zb[0];
    for (double t = 29.75 + dt; t < 33.0; t += dt) {
      f.step(t, dt, out, lo);
      const Lab o = ok(out[0]);
      if (t < 30.0 - LightFlow::kLook - 1e-6) assert(dist(out[0], zb[0]) <= 1);
      const double ex = B.a - A.a, ey = B.b - A.b, e2 = ex * ex + ey * ey;
      const double u = std::clamp(((o.a - A.a) * ex + (o.b - A.b) * ey) / e2, 0.0, 1.0);
      off_line = std::max(off_line, std::hypot(o.a - (A.a + ex * u), o.b - (A.b + ey * u)));
      lmin = std::min(lmin, luma(out[0]) / std::min(luma(zb[0]), luma(zc[0])));
      step_max = std::max(step_max, (double)dist(out[0], was)); was = out[0];
      if (half < 0 && u >= 0.5) half = t - 30.0;
      if (landed < 0 && dist(out[0], zc[0]) <= 1) landed = t - 30.0;
    }
    assert(half > 0 && half < 0.65 && landed > 0 && landed < 1.8);
    // it starts softly: no jolt in its first frames (a spring let go toward a jump took 4 then 8 levels)
    assert(off_line < 0.012 && lmin > 0.97 && step_max <= 24);
    {
      LightFlow g; Rgb a[Z], b[Z];
      for (int k = 0; k < Z; ++k) { a[k] = {230, 120, 30}; b[k] = {30, 60, 220}; }
      g.add(a, la, 1.0, 0.8, false, 1.5); g.step(0.8, dt, out, lo);
      g.add(b, la, 2.0, 1.75, false, 1.5);
      Rgb w0 = out[0]; int first = -1, steps[4] = {}, n = 0;
      for (double t = 1.75 + dt; t < 3.0 && n < 4; t += dt) {
        g.step(t, dt, out, lo);
        const int d = dist(out[0], w0); w0 = out[0];
        if (first < 0 && d > 0) first = 0;
        if (first >= 0) steps[n++] = d;
      }
      assert(steps[0] <= 3 && steps[1] <= 6 && steps[0] <= steps[1] && steps[1] <= steps[2]);
    }
    // near hues (red to orange) keep their colourfulness on the way (the arc)
    {
      LightFlow g; Rgb r[Z], y[Z];
      for (int k = 0; k < Z; ++k) { r[k] = {210, 40, 40}; y[k] = {220, 130, 30}; }
      g.add(r, la, 1.0, 0.8, false, 1.5); g.step(0.8, dt, out, lo);
      g.add(y, la, 3.0, 2.75, false, 1.5);
      const double cr = std::hypot(ok(r[0]).a, ok(r[0]).b), cy = std::hypot(ok(y[0]).a, ok(y[0]).b);
      double cmin = 1;
      for (double t = 2.75; t < 5.0; t += dt) { g.step(t, dt, out, lo); const Lab o = ok(out[0]); cmin = std::min(cmin, std::hypot(o.a, o.b)); }
      assert(cmin > 0.95 * std::min(cr, cy));
    }
    // another shot in the middle of one: it turns from where it is, with no jump (and lands on the new one)
    {
      LightFlow g; Rgb gr[Z], pk[Z], rd[Z];
      for (int k = 0; k < Z; ++k) { gr[k] = {60, 200, 70}; pk[k] = {230, 50, 180}; rd[k] = {220, 40, 30}; }
      g.add(gr, la, 1.0, 0.8, false, 1.5); g.step(0.8, dt, out, lo);
      g.add(pk, la, 2.0, 1.75, false, 1.5);
      Rgb w2 = out[0]; int jump = 0;
      for (double t = 1.75 + dt; t < 5.0; t += dt) {
        if (std::fabs(t - 2.35) < dt / 2) g.add(rd, la, 2.6, t, false, 1.5);
        g.step(t, dt, out, lo);
        jump = std::max(jump, dist(out[0], w2)); w2 = out[0];
      }
      assert(jump <= 24 && dist(out[0], rd[0]) <= 1);
    }
    // the bloom: the stretches that changed most go first; with reduced motion, all together
    for (int motion = 1; motion >= 0; --motion) {
      LightFlow g; Rgb a[Z], b[Z];
      for (int k = 0; k < Z; ++k) { a[k] = {40, 70, 230}; b[k] = k < 13 ? Rgb{230, 200, 40} : Rgb{120, 110, 200}; }
      g.set_motion(motion);
      g.add(a, la, 1.0, 0.8, false, 1.5); g.step(0.8, dt, out, lo);
      g.add(b, la, 2.0, 1.75, false, 1.5);
      for (double t = 1.75 + dt; t < 2.0; t += dt) g.step(t, dt, out, lo);
      assert(!g.jumped());
      const double near = dist(out[1], a[1]) / (double)dist(b[1], a[1]), far = dist(out[19], a[19]) / (double)std::max(1, dist(b[19], a[19]));
      if (motion) assert(near > far + 0.1);
      else assert(std::fabs(near - far) < 0.12);
    }
    // a step while paused and a seek back start over
    f.add(za, la, 31.0, 31.0, true, 1.5);
    assert(f.jumped());
    f.add(zc, la, 3.0, 2.9, false, 1.5);
    assert(f.jumped());
    std::printf("light_flow: a pan %.0f levels behind at most; a new shot half way at %.2f s, landed at %.2f s, off the line %.3f\n",
                worst, half, landed, off_line);
  }
  std::printf("light_timing_test: ok (the timing of a film's colours, OKLab both ways, the ring without a dark seam, the light's flow)\n");
}
