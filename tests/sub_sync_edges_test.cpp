// (1.5, Biel 6/12) The subtitle sync at its edges, on a made-up film (voice-like sound where the
// lines are, as in sub_sync_test): a subtitle far off (inside the -10..+10 min it looks in: found;
// beyond it: never a wrong delay applied, "sem certeza"), and a film with no words for its first 20
// minutes (the stretches are heard where the subtitle has lines, not at the start).
#include "../src/core/sub_sync_plan.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>

using namespace subsync;

static constexpr double kPi = 3.14159265358979323846;

// lines of 0.6 to 4 s with gaps of 0.2 to 5 s, from `from` to `to` seconds
static Subtitle lines(uint32_t seed, double from, double to) {
  std::mt19937 rng(seed);
  std::uniform_real_distribution<double> len(0.6, 4), gap(0.2, 5), u(0, 1);
  Subtitle s;
  s.format = SubFormat::Srt;
  for (double t = from; t < to - 10;) {
    if (u(rng) < 0.05) { t += 30; continue; }
    Cue c;
    c.start = t;
    c.end = t + len(rng);
    c.text = "line";
    c.raw_index = s.cues.size();
    s.cues.push_back(c);
    t = c.end + gap(rng);
  }
  return s;
}

class Film final : public SoundSource {
 public:
  Film(const Subtitle& said, double seconds) : seconds_(seconds) {
    std::vector<double> buzz;
    for (int i = 0; i < kRate / 160; ++i) {
      double v = 0;
      for (int h = 1; h * 160 < 3800; ++h) {
        const double f = h * 160.0;
        v += (std::exp(-std::pow((f - 700) / 250, 2)) + 0.6 * std::exp(-std::pow((f - 1200) / 300, 2)) +
              0.3 * std::exp(-std::pow((f - 2500) / 400, 2)) + 0.05) * std::sin(2 * kPi * f * i / kRate);
      }
      buzz.push_back(v);
    }
    std::mt19937 rng(5);
    std::uniform_real_distribution<double> noise(-200, 200);
    pcm_.assign((size_t)(seconds * kRate), 0);
    for (size_t i = 0; i < pcm_.size(); ++i) pcm_[i] = (int16_t)(300 * std::sin(2 * kPi * 60 * (double)i / kRate) + noise(rng));
    for (auto& c : said.cues)
      for (size_t i = (size_t)std::max(0.0, c.start * kRate); i < pcm_.size() && i < c.end * kRate; ++i)
        pcm_[i] = (int16_t)std::clamp(pcm_[i] + 4000 * (0.5 + 0.5 * std::sin(2 * kPi * 4.5 * (double)i / kRate)) * buzz[i % buzz.size()],
                                      -32767.0, 32767.0);
  }
  double duration() override { return seconds_; }
  bool listen(double start, double seconds, const std::function<void(const int16_t*, size_t)>& hear) override {
    const size_t a = (size_t)(start * kRate), b = std::min(pcm_.size(), (size_t)((start + seconds) * kRate));
    if (a >= b) return false;
    for (size_t at = a; at < b; at += 4093) hear(pcm_.data() + at, std::min<size_t>(4093, b - at));
    return true;
  }

 private:
  double seconds_;
  std::vector<int16_t> pcm_;
};

static Subtitle moved(Subtitle s, double by) {
  for (auto& c : s.cues) { c.start += by; c.end += by; }
  return s;
}

int main() {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  int n = 0;
  const double len = 2400;
  const Subtitle said = lines(21, 4, len);
  Film film(said, len);
  // 8 minutes early: inside what is looked at, found and applied
  {
    const Outcome o = analyse(moved(said, -480), {}, -1, film, Request{});
    std::printf("8 min off: %s, delay %+.2f, runner-up %.2f\n", verdict_name(o.verdict), o.fit.delay, o.fit.runner_up);
    assert(o.verdict == Verdict::Apply && std::fabs(o.fit.delay - 480) < 0.2); ++n;
  }
  // 12 minutes late: beyond it; never a wrong delay put on the film
  {
    const Outcome o = analyse(moved(said, 720), {}, -1, film, Request{});
    std::printf("12 min off: %s, delay %+.2f, runner-up %.2f\n", verdict_name(o.verdict), o.fit.delay, o.fit.runner_up);
    assert(o.verdict != Verdict::Apply || std::fabs(o.fit.delay + 720) < 0.2); ++n;
  }
  // a film with no words for its first 20 minutes: heard where the lines are, the delay found
  {
    const Subtitle late = lines(22, 1200, len);
    Film quiet(late, len);
    const Outcome o = analyse(moved(late, -4), {}, -1, quiet, Request{});
    std::printf("silent first 20 min: %s, delay %+.2f, runner-up %.2f, %zu parts\n", verdict_name(o.verdict), o.fit.delay, o.fit.runner_up,
                o.parts);
    assert(o.verdict == Verdict::Apply && std::fabs(o.fit.delay - 4) < 0.2); ++n;
  }
  // a film that is silent where the subtitle speaks (another film's subtitle): never applied
  {
    const Subtitle other = lines(23, 4, len);
    const Outcome o = analyse(other, {}, -1, film, Request{});
    std::printf("another film's subtitle: %s, runner-up %.2f\n", verdict_name(o.verdict), o.fit.runner_up);
    assert(o.verdict != Verdict::Apply); ++n;
  }
  std::printf("sub_sync_edges: far off, silent starts and the wrong subtitle never put a wrong delay on (%d checks) passed\n", n);
}
