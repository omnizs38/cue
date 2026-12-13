// Subtitle sync (1.4.2): the portable half. The detector heard in pieces, the whole analysis on a
// made-up film (voice-like sound where a subtitle's lines are, moved by a known delay), the track
// checked against the sound, refusals, the answer written and read back, and where it may run.
#include "../src/core/sub_sync_plan.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>

using namespace subsync;

static constexpr double kPi = 3.14159265358979323846;

// A made-up talkative film: lines of 0.6 to 4 s with gaps of 0.2 to 5 s (and now and then a
// scene without words), 25 minutes.
static Subtitle made_up_lines(uint32_t seed) {
  std::mt19937 rng(seed);
  std::uniform_real_distribution<double> len(0.6, 4), gap(0.2, 5), u(0, 1);
  Subtitle s;
  s.format = SubFormat::Srt;
  double t = 4;
  while (t < 1500 - 10) {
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

// Voice-like sound: a buzz of harmonics of 160 Hz weighed by three formants, in syllables of
// about a fifth of a second, where `lines` has its lines (moved by `delay`), over a soft hum.
class MadeUpFilm final : public SoundSource {
 public:
  MadeUpFilm(const Subtitle& lines, double delay, double seconds) : seconds_(seconds) {
    // (made once for the film, kept: every test hears the same one)
    static std::vector<int16_t> made;
    static const Subtitle* made_for = nullptr;
    if (made_for != &lines || delay != 0) {
      std::vector<double> buzz;  // one period of a 160 Hz buzz (50 samples), its harmonics weighed by three formants
      for (int i = 0; i < kRate / 160; ++i) {
        double v = 0;
        for (int h = 1; h * 160 < 3800; ++h) {
          const double f = h * 160.0;
          const double w = std::exp(-std::pow((f - 700) / 250, 2)) + 0.6 * std::exp(-std::pow((f - 1200) / 300, 2)) +
                           0.3 * std::exp(-std::pow((f - 2500) / 400, 2)) + 0.05;
          v += w * std::sin(2 * kPi * f * i / kRate);
        }
        buzz.push_back(v);
      }
      std::mt19937 rng(5);
      std::uniform_real_distribution<double> noise(-200, 200);
      made.assign((size_t)(seconds * kRate), 0);
      for (size_t i = 0; i < made.size(); ++i) {
        const double t = (double)i / kRate;
        made[i] = (int16_t)(300 * std::sin(2 * kPi * 60 * t) + noise(rng));  // (the hum)
      }
      for (auto& c : lines.cues) {
        for (size_t i = (size_t)std::max(0.0, (c.start + delay) * kRate); i < made.size() && i < (c.end + delay) * kRate; ++i) {
          const double t = (double)i / kRate;
          made[i] = (int16_t)std::clamp(made[i] + 4000 * (0.5 + 0.5 * std::sin(2 * kPi * 4.5 * t)) * buzz[i % buzz.size()], -32767.0, 32767.0);
        }
      }
      made_for = delay == 0 ? &lines : nullptr;
    }
    pcm_ = &made;
  }
  double duration() override { return seconds_; }
  bool listen(double start, double seconds, const std::function<void(const int16_t*, size_t)>& hear) override {
    ++calls;
    const size_t a = (size_t)(start * kRate), b = std::min(pcm_->size(), (size_t)((start + seconds) * kRate));
    if (a >= b) return false;
    // (handed over in uneven pieces, as a file read would)
    for (size_t at = a; at < b; at += 4093) hear(pcm_->data() + at, std::min<size_t>(4093, b - at));
    return true;
  }
  int calls = 0;

 private:
  double seconds_;
  const std::vector<int16_t>* pcm_ = nullptr;
};

static subref::Track as_track(const Subtitle& s, const char* lang) {
  subref::Track t;
  t.codec = "S_TEXT/UTF8";
  t.language = lang;
  t.cues = s.cues;
  return t;
}

int main() {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  // ── the detector heard in pieces gives what it gives on the whole ──
  {
    std::mt19937 rng(3);
    std::normal_distribution<double> g(0, 3000);
    std::vector<int16_t> pcm(8000 * 7 + 37);
    for (size_t i = 0; i < pcm.size(); ++i)
      pcm[i] = (int16_t)std::clamp(g(rng) * (0.5 + 0.5 * std::sin(i / 900.0)), -32767.0, 32767.0);
    const auto whole = detect_speech(pcm.data(), pcm.size(), 3);
    SpeechListener ear;
    for (size_t at = 0, k = 1; at < pcm.size(); at += k, k = k * 7 % 313 + 1)
      ear.feed(pcm.data() + at, std::min(k, pcm.size() - at));
    assert(ear.frames() == whole);
  }

  const Subtitle sub = made_up_lines(11);
  const double film = 1500;
  assert(speech_cues(sub) > 200);

  // ── by the sound: 8 stretches of 90 s, a delay of -3 s found and applied ──
  {
    Subtitle late = sub;
    for (auto& c : late.cues) { c.start += 3; c.end += 3; }
    MadeUpFilm sound(sub, 0, film);
    const Outcome o = analyse(late, {}, -1, sound, Request{});
    std::printf("som, 8 x 90: %s, atraso %+.2f, segundo lugar %.2f, %zu trechos, %.0f s ouvidos\n", verdict_name(o.verdict),
                o.fit.delay, o.fit.runner_up, o.parts, o.heard_seconds);
    assert(o.verdict == Verdict::Apply && !o.by_track);
    assert(std::fabs(o.fit.delay + 3) < 0.15 && o.fit.ratio == 1.0);
    assert(o.parts == (size_t)kParts && sound.calls == kParts && std::fabs(o.heard_seconds - kParts * kPartSeconds) < 1);
    assert(!o.has_cuts());
  }
  // ── the whole film, in pieces one after the other ──
  {
    Subtitle late = sub;
    for (auto& c : late.cues) { c.start -= 7.5; c.end -= 7.5; }
    MadeUpFilm sound(sub, 0, film);
    Request rq;
    rq.whole = true;
    const Outcome o = analyse(late, {}, -1, sound, rq);
    std::printf("som, filme inteiro: %s, atraso %+.2f, segundo lugar %.2f\n", verdict_name(o.verdict), o.fit.delay, o.fit.runner_up);
    assert(o.verdict == Verdict::Apply && std::fabs(o.fit.delay - 7.5) < 0.15 && !o.has_cuts());
    assert(sound.calls == (int)std::ceil(film / kWholePiece) && std::fabs(o.heard_seconds - film) < 1);
  }
  // ── already right: nothing to change ──
  {
    MadeUpFilm sound(sub, 0, film);
    const Outcome o = analyse(sub, {}, -1, sound, Request{});
    std::printf("legenda certa: %s, atraso %+.2f, razao %s, segundo lugar %.2f, %zu trechos de corte\n", verdict_name(o.verdict), o.fit.delay, ratio_name(o.fit.ratio).c_str(), o.fit.runner_up, o.cuts.stretches.size());
    assert(o.verdict == Verdict::Right);
    // the whole film: every line heard, no cut invented either
    Request rq;
    rq.whole = true;
    MadeUpFilm again(sub, 0, film);
    assert(analyse(sub, {}, -1, again, rq).verdict == Verdict::Right);
  }
  // ── a cut (a scene 40 s longer in the film from line 150 on): found by the whole film ──
  {
    MadeUpFilm sound(sub, 0, film);
    Subtitle cut = sub;
    for (size_t i = 150; i < cut.cues.size(); ++i) { cut.cues[i].start -= 40; cut.cues[i].end -= 40; }
    Request rq;
    rq.whole = true;
    const Outcome o = analyse(cut, {}, -1, sound, rq);
    std::printf("corte pelo som: %s, %zu trechos:", verdict_name(o.verdict), o.cuts.stretches.size());
    for (auto& st : o.cuts.stretches) std::printf(" [%zu-%zu %+.2f]", st.first, st.last, st.delay);
    std::printf("\n");
    assert(o.verdict == Verdict::Apply && o.cuts.stretches.size() == 2);
    assert(std::fabs(o.cuts.stretches[1].delay - 40) < 0.15 && (long)o.cuts.stretches[1].first - 150 <= 2 && (long)o.cuts.stretches[1].first - 150 >= -2);
    // the stretches never look for cuts
    MadeUpFilm again(sub, 0, film);
    const Outcome q = analyse(cut, {}, -1, again, Request{});
    assert(!q.has_cuts());
  }
  // ── a wrong subtitle with the right rhythm: refused, by stretches and by the whole film (no cut
  //    pieces it together either) ──
  for (int seed = 1; seed <= 2; ++seed) {
    Subtitle wrong = sub;
    shuffle_rhythm(wrong, seed);
    assert(wrong.cues.size() == sub.cues.size());
    for (bool whole : {false, true}) {
      MadeUpFilm sound(sub, 0, film);
      Request rq;
      rq.whole = whole;
      const Outcome o = analyse(wrong, {}, -1, sound, rq);
      std::printf("legenda errada %d (%s): %s, segundo lugar %.2f\n", seed, whole ? "filme inteiro" : "8 x 90",
                  verdict_name(o.verdict), o.fit.runner_up);
      assert(o.verdict == Verdict::Unsure && !o.has_cuts());
    }
  }
  // ── a track of the film: checked by the sound, then the reference ──
  {
    Subtitle late = sub;
    for (auto& c : late.cues) { c.start += 3; c.end += 3; }
    const std::vector<subref::Track> tracks = {as_track(sub, "eng")};
    MadeUpFilm sound(sub, 0, film);
    const Outcome o = analyse(late, tracks, -1, sound, Request{});
    std::printf("faixa boa: %s, %s, faixa contra o som %+.2f (%.2f), atraso %+.2f\n", verdict_name(o.verdict),
                ref_check_name(o.ref_check), o.ref_delay, o.ref_runner_up, o.fit.delay);
    assert(o.by_track && o.ref_track == 0 && o.ref_check == RefCheck::Matches);
    assert(o.verdict == Verdict::Apply && std::fabs(o.fit.delay + 3) < 0.02);
  }
  {
    // a bad track (2 s off): the sound says so, the subtitle goes by the sound
    Subtitle late = sub, bad = sub;
    for (auto& c : late.cues) { c.start += 3; c.end += 3; }
    for (auto& c : bad.cues) { c.start += 2; c.end += 2; }
    const std::vector<subref::Track> tracks = {as_track(bad, "eng")};
    MadeUpFilm sound(sub, 0, film);
    const Outcome o = analyse(late, tracks, -1, sound, Request{});
    std::printf("faixa ruim: %s, %s, faixa contra o som %+.2f, atraso %+.2f\n", verdict_name(o.verdict),
                ref_check_name(o.ref_check), o.ref_delay, o.fit.delay);
    assert(!o.by_track && o.ref_check == RefCheck::Differs);
    assert(o.verdict == Verdict::Apply && std::fabs(o.fit.delay + 3) < 0.15);
    assert(sound.calls == kParts);  // (the stretches heard for the check serve the subtitle too)
  }
  {
    // a track of the film itself being synced is never its own reference; a forced one never is
    Subtitle late = sub;
    for (auto& c : late.cues) { c.start += 3; c.end += 3; }
    subref::Track forced = as_track(sub, "eng");
    forced.forced = true;
    forced.cues.resize(4);
    const std::vector<subref::Track> tracks = {as_track(late, "por"), forced};
    MadeUpFilm sound(sub, 0, film);
    const Outcome o = analyse(late, tracks, 0, sound, Request{});
    assert(o.ref_track == -1 && !o.by_track && o.verdict == Verdict::Apply);
  }
  // ── a film that cannot be heard ──
  {
    struct Deaf final : SoundSource {
      double duration() override { return 1500; }
      bool listen(double, double, const std::function<void(const int16_t*, size_t)>&) override { return false; }
    } deaf;
    assert(analyse(sub, {}, -1, deaf, Request{}).verdict == Verdict::Failed);
  }

  // ── the answer, written and read back ──
  {
    Outcome o;
    o.verdict = Verdict::Apply;
    o.by_track = true;
    o.ref_track = 2;
    o.ref_check = RefCheck::Matches;
    o.ref_delay = 0.19;
    o.fit.delay = -2.87;
    o.fit.ratio = 25.0 / 23.976;
    o.fit.runner_up = 0.29f;
    o.cuts.stretches = {Stretch{0, 120, -2.87, 0}, Stretch{121, 400, 27.13, 2400.5}};
    o.film_seconds = 6720;
    Outcome back;
    assert(decode(encode(o) + "peak_mb=40\n", back));
    assert(back.verdict == Verdict::Apply && back.by_track && back.ref_track == 2 && back.ref_check == RefCheck::Matches);
    assert(std::fabs(back.fit.delay + 2.87) < 1e-9 && std::fabs(back.fit.ratio - 25.0 / 23.976) < 1e-9);
    assert(back.has_cuts() && back.cuts.stretches[1].first == 121 && std::fabs(back.cuts.stretches[1].film_from - 2400.5) < 1e-9);
    assert(!decode("", back) && !decode("verdict=apply\n", back));
    assert(!decode("cue-sub-sync 1\nverdict=apply\ndelay=nan\nratio=1\n", back));
    assert(!decode("cue-sub-sync 1\nverdict=apply\ndelay=1\nratio=7\n", back));
    assert(decode("cue-sub-sync 1\nverdict=failed\n", back) && back.verdict == Verdict::Failed);
  }
  // ── the verdict ──
  {
    Fit f;
    f.runner_up = 0.51f;
    assert(verdict_of(f, false) == Verdict::Unsure);
    f.runner_up = 0.50f;
    f.delay = 0.1;
    assert(verdict_of(f, false) == Verdict::Right);
    assert(verdict_of(f, true) == Verdict::Apply);
    f.runner_up = 0.9f;
    assert(verdict_of(f, true) == Verdict::Apply);  // (the stretches were each checked)
    f.runner_up = 0.5f;
    f.ratio = 24.0 / 23.976;
    assert(verdict_of(f, false) == Verdict::Apply);
  }
  // ── where it may run ──
  {
    DeviceTier pc;
    pc.threads = 16;
    DeviceTier weak = pc;
    weak.threads = 2;
    DeviceTier soft = pc;
    soft.gpu = GpuTier::Software;
    // (on battery: the whole film waits for the charger, the stretches do not; asked or not)
    assert(!allowance(pc, Place::ThisPc, false, false, true).whole && allowance(pc, Place::ThisPc, false, false, true).stretches);
    assert(!allowance(pc, Place::ThisPc, false, true, true).whole);
    auto a = allowance(pc, Place::ThisPc, false, false);
    assert(a.stretches && a.whole);
    for (Place p : {Place::External, Place::Network, Place::CloudOnly}) {
      a = allowance(pc, p, false, false);
      assert(a.stretches == (p != Place::Network) && !a.whole);  // (on their own: the stretches, not over the network)
      a = allowance(pc, p, false, true);
      assert(a.stretches && !a.whole);
      assert(!allowance(pc, p, true, false).stretches && !allowance(weak, p, false, false).stretches);
    }
    for (const DeviceTier& d : {weak, soft}) {
      assert(!allowance(d, Place::ThisPc, false, false).stretches);
      a = allowance(d, Place::ThisPc, false, true);
      assert(a.stretches && !a.whole);
    }
    assert(!allowance(pc, Place::ThisPc, true, false).stretches);
    assert(allowance(pc, Place::ThisPc, true, true).stretches);
    // (1.4.2, 26/11: three kinds of PC) 6 threads or more: the stretches and the whole film; 3 to 5:
    // the stretches alone, on their own or asked; 2 or fewer, or software drawing: off on their own
    // (the switch starts off) and asked, the stretches
    for (int t : {3, 4, 5}) {
      DeviceTier mid = pc;
      mid.threads = t;
      a = allowance(mid, Place::ThisPc, false, false);
      assert(a.stretches && !a.whole && mid.sub_sync() && !mid.sub_sync_whole());
      assert(!allowance(mid, Place::ThisPc, false, true).whole);
    }
    for (int t : {6, 8, 16}) {
      DeviceTier strong = pc;
      strong.threads = t;
      a = allowance(strong, Place::ThisPc, false, false);
      assert(a.stretches && a.whole && strong.sub_sync_whole());
    }
    assert(!weak.sub_sync() && !soft.sub_sync() && !weak.sub_sync_whole());
  }
  // ── what is speech (1.4.2: sounds in any brackets, CJK ones too, ASS signs and songs) ──
  {
    Subtitle t;
    const char* srt =
        "1\n00:00:01,000 --> 00:00:02,000\n[laughs]\n\n"
        "2\n00:00:03,000 --> 00:00:04,000\n[whispers] I know.\n\n"
        "3\n00:00:05,000 --> 00:00:06,000\n*sighs*\n\n"
        "4\n00:00:07,000 --> 00:00:08,000\n\xef\xbc\x88\xe7\xac\x91\xef\xbc\x89\n\n"        // （笑）
        "5\n00:00:09,000 --> 00:00:10,000\n\xe3\x80\x90\xe9\x9f\xb3\xe6\xa5\xbd\xe3\x80\x91\n\n"  // 【音楽】
        "6\n00:00:11,000 --> 00:00:12,000\n\xe2\x99\xac la la \xe2\x99\xac\n\n"
        "7\n00:00:13,000 --> 00:00:14,000\nI *love* you.\n\n"
        "8\n00:00:15,000 --> 00:00:16,000\n(risos) Oi.\n\n"
        "9\n00:00:17,000 --> 00:00:18,000\nLegendas por Fulano\n\n";
    assert(parse_subtitle(srt, t) && t.cues.size() == 9);
    const bool want[9] = {false, true, false, false, false, false, true, true, false};
    for (int i = 0; i < 9; ++i) assert(t.cues[(size_t)i].speech == want[i]);
    Subtitle a;
    const char* ass =
        "[Script Info]\n\n[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
        "Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,Hello there.\n"
        "Dialogue: 0,0:00:03.00,0:00:04.00,Sign - Top,,0,0,0,,Cafe\n"
        "Dialogue: 0,0:00:05.00,0:00:06.00,OP,,0,0,0,,Sora ni\n"
        "Dialogue: 0,0:00:07.00,0:00:08.00,Default,,0,0,0,,{\\pos(320,50)}Station\n"
        "Dialogue: 0,0:00:09.00,0:00:10.00,Default,,0,0,0,,{\\k20}La{\\k30}la\n"
        "Dialogue: 0,0:00:11.00,0:00:12.00,Top,,0,0,0,,Speech up top.\n"
        "Dialogue: 0,0:00:13.00,0:00:14.00,Speed,,0,0,0,,Fast talk.\n";
    assert(parse_subtitle(ass, a) && a.cues.size() == 7);
    const bool want_ass[7] = {true, false, false, false, false, true, true};
    for (int i = 0; i < 7; ++i) assert(a.cues[(size_t)i].speech == want_ass[i]);
  }
  // ── notices and credits are not speech; lines that only look like them are (24/11) ──
  {
    const char* notices[] = {
        "Downloaded from\nYTS.MX", "Official YIFY movies site:\nYTS.LT", "Advertise your product or brand here\ncontact www.OpenSubtitles.org today",
        "Support us and become VIP member\nto remove all ads from OpenSubtitles.org", "Subtitles by explosiveskull", "Sync & corrections by Rafael UPD",
        "Tradu\xc3\xa7\xc3\xa3o e revis\xc3\xa3o: Equipe X", "Legenda por Fulano", "Subt\xc3\xadtulos por aRGENTeaM", "Sous-titres : Team Y",
        "Untertitel: Z", "\xe5\xad\x97\xe5\xb9\x95\xef\xbc\x9a\xe6\x9f\x90\xe5\xad\x97\xe5\xb9\x95\xe7\xbb\x84", "Follow @legendasbr", "subdl.com",
        "Captioning made possible by\nWarner Bros.", "\xc2\xa9 2019 Netflix", "The.Movie.2019.1080p.WEB-DL.x264", "Special thanks to\nthe whole team",
        "Ripped by Foo", "Resync for WEB-DL by Bar"};
    const char* talk[] = {"He's legendary.", "I'll download it tonight.", "Thanks to you, we made it.", "Go to the station.",
                          "Okay.So what now?", "I need a translator.", "Is it legal?", "Mr. Smith is here.", "Wait... to the left!",
                          "Will you support us?", "Me and @ the end", "Robot's memory synced and locked!",
                          "Mem\xc3\xb3ria do rob\xc3\xb4 sincronizada e bloqueada!"};
    std::string srt;
    int n = 0;
    auto add = [&](const char* text) {
      char head[96];
      std::snprintf(head, sizeof head, "%d\n00:%02d:%02d,000 --> 00:%02d:%02d,500\n", n + 1, n / 60, n % 60, n / 60, n % 60);
      srt += head; srt += text; srt += "\n\n"; ++n;
    };
    for (const char* t : notices) add(t);
    for (const char* t : talk) add(t);
    Subtitle t;
    assert(parse_subtitle(srt, t) && t.cues.size() == (size_t)n);
    const size_t k = sizeof notices / sizeof *notices;
    for (size_t i = 0; i < t.cues.size(); ++i)
      if (t.cues[i].speech != (i >= k)) { std::printf("not as expected: %s\n", t.cues[i].text.c_str()); assert(false); }
  }
  // (1.5, found by tools/fuzz_files.cpp) an ASS file whose Format line names fewer fields than the
  // usual ten: read by the names it gives (it used to read past the line's fields, and the
  // corrected copy wrote past them), and a Format without "Text" or "Start" gives no line
  {
    Subtitle a;
    assert(parse_subtitle("[Script Info]\n[Events]\nFormat: Start, End, Text\nDialogue: 0:00:01.00,0:00:02.50,oi, tudo bem\n", a));
    assert(a.cues.size() == 1 && a.cues[0].text == "oi, tudo bem" && a.cues[0].style.empty());
    assert(std::fabs(a.cues[0].start - 1) < 1e-9 && std::fabs(a.cues[0].end - 2.5) < 1e-9);
    const std::string copy = retimed_copy(a, {3.0}, {4.5});
    assert(copy.find("Dialogue:0:00:03.00,0:00:04.50,oi, tudo bem") != std::string::npos);
    Subtitle b;
    assert(!parse_subtitle("[Events]\nFormat: Layer, Start, End, Style\nDialogue: 0,0:00:01.00,0:00:02.00,Default\n", b));
    assert(!parse_subtitle("[Events]\nFormat: Text\nDialogue: x\n", b));
    Subtitle c;  // the usual ten, and no Format line at all: as before
    assert(parse_subtitle("[Events]\nDialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,,a, b\n", c) && c.cues[0].text == "a, b" &&
           c.cues[0].style == "Default");
  }
  std::printf("sub_sync_test: ok\n");
  return 0;
}
