// (1.5) "volume equilibrado": a switch in Settings under smoothing, for every film (never for music;
// not in the audio menu, which most films never show), off by default, one choice kept for every film, and the engine's filter it stands for (tools/medir_som).
#define private public
#include "../src/ui/play.h"
#undef private
#include "../src/core/audio_mode.h"
#include "../src/core/store.h"
#include "../src/core/i18n.h"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

static bool load_text(Store& st, const std::string& text) {
  const auto p = std::filesystem::temp_directory_path() / "cue-even-volume.json";
  { std::ofstream f(p, std::ios::binary); f << text; }
  const bool ok = st.load(p);
  std::filesystem::remove(p);
  return ok;
}

int main() {
  int n = 0;
  assert(!PlayView{}.in.even_volume && !Store{}.even_volume); ++n;  // off by default
  for (bool audio : {false, true}) for (bool on : {false, true}) for (int sounds : {1, 2}) {
    PlayView p; p.in.dur = 100; p.in.audio_only = audio; p.in.even_volume = on; p.in.smooth_available = true;
    Track x{1, "audio", "eng", "", "eac3"}, y{2, "audio", "por", "", "aac"};
    p.in.audios = {x}; if (sounds == 2) p.in.audios.push_back(y);
    p.in.aid = 1;
    p.resize(1280, 720, 2); double t = 1; p.reset(t);
    auto find = [&] { int row = -1; for (int i = 0; i < (int)p.rows_.size(); ++i) if (p.rows_[i].id == PlayView::R_EVEN_VOLUME) row = i; return row; };
    // never in the audio menu (it shows only for a film with several sounds: Biel, 30/11)
    if (sounds == 2) { p.open_panel_for_preview(2, t); assert(find() < 0); ++n; }
    p.open_panel_for_preview(11, t);  // Settings ("..." > configurações)
    int row = find();
    // (7/12) a song's Settings have it too now (music can be one of its places), after its chapters,
    // with the choice's word, "smart" (Biel, 7/12: never "só em filmes" in its place)
    if (audio) {
      assert(row > 0 && p.rows_[row - 1].id == PlayView::R_CHAPTERS_ON && p.rows_[row].reason.empty());
      assert(p.rows_[row].tag == tr(str::even_smart)); ++n;
      continue;
    }
    // a film's: under smoothing, whatever its sounds
    assert(row > 0 && p.rows_[row].k == PlayView::RK::Toggle && p.rows_[row].checked == on && std::string_view(p.rows_[row].icon ? p.rows_[row].icon : "") == "level");
    assert(p.rows_[row - 1].id == PlayView::R_SMOOTH); ++n;
    // (1.5) a clip (under 10 min): still a working switch, and "smart" beside it, not "só em filmes"
    // (Biel, 7/12: "ao ver um clipe, ele fica escrito só em filmes, ao invés de smart")
    assert(p.rows_[row].enabled && p.rows_[row].reason.empty() && p.rows_[row].tag == tr(str::even_smart)); ++n;
    // a click turns it the other way, once (a quick second click turns it back, as the switches of Settings)
    p.take_actions(); p.panel_click(row, -1, 0, t);
    auto a = p.take_actions();
    assert(a.size() == 1 && a[0].a == PA::EvenVolume && a[0].v == (on ? 0 : 1) && p.in.even_volume == !on); ++n;
    p.panel_click(row, -1, 0, t);
    a = p.take_actions();
    assert(a.size() == 1 && a[0].v == (on ? 1 : 0) && p.in.even_volume == on); ++n;
  }
  {  // a film: no word beside it
    PlayView p; p.in.dur = 1500; p.resize(1280, 720, 2); double t = 1; p.reset(t);
    p.open_panel_for_preview(11, t);
    int row = -1; for (int i = 0; i < (int)p.rows_.size(); ++i) if (p.rows_[i].id == PlayView::R_EVEN_VOLUME) row = i;
    assert(row > 0 && p.rows_[row].reason.empty()); ++n;
  }
  // the filter: labelled, file-local in the app, the engine's downmix with the voice forward, the
  // compressor and the limiter, in that order, brackets closed
  {
    const std::string af = even_volume_af();
    assert(af.rfind("@cueeven:lavfi=[", 0) == 0 && af.back() == ']'); ++n;
    const auto down = af.find("aresample=ochl=stereo"), comp = af.find("compand="), lim = af.find("alimiter=");
    assert(down != std::string::npos && comp > down && lim > comp && af.find("rematrix_maxval=1000") != std::string::npos); ++n;
    assert(af.find("limit=-1dB") != std::string::npos && af.find("latency=1") != std::string::npos); ++n;
    // (7/12, the pops) it listens ahead, the film's and the song's alike; never a side-chain one (it
    // numbered its sound from zero mid-film: tools/even_volume_engine.sh)
    for (const std::string c : {af, std::string(even_volume_music_af())}) {
      assert(c.find("compand=") != std::string::npos && c.find(":delay=0.0") != std::string::npos && c.find("sidechain") == std::string::npos); ++n;
    }
    assert(af.find("delay=0.012") != std::string::npos && kEvenLookahead == 0.012 && kEvenLookaheadSong == 0.020 &&
           std::string(even_volume_music_af()).find("delay=0.020") != std::string::npos); ++n;
    int depth = 0; for (char c : af) { depth += c == '[' ? 1 : c == ']' ? -1 : 0; assert(depth >= 0 && depth <= 1); }
    assert(depth == 0); ++n;
  }
  // kept in state.json, written only when on (a 1.4.2 reading it sees nothing new)
  {
    Store st;
    assert(st.json().find("even_volume") == std::string::npos); ++n;
    st.even_volume = true;
    const std::string j = st.json();
    assert(j.find("\"even_volume\": true") != std::string::npos); ++n;
    Store b; assert(load_text(b, j) && b.even_volume && b.json() == j); ++n;
    Store c; assert(load_text(c, Store{}.json()) && !c.even_volume); ++n;
  }
  // (subtitles online) the person's yes and the notice shown once, kept the same way
  {
    Store st;
    assert(st.json().find("online_") == std::string::npos); ++n;
    st.online_asked = true;
    Store a; assert(load_text(a, st.json()) && a.online_asked && !a.online_auto); ++n;
    st.online_auto = true;
    Store b; assert(load_text(b, st.json()) && b.online_asked && b.online_auto); ++n;
  }
  // (7/12) where it acts: the rule for each place, a song's chain (the meter first), the place kept
  {
    using W = EvenWhere;
    assert(!even_applies(W::Smart, true, 0) && !even_applies(W::Films, true, 0) && even_applies(W::Both, true, 0) && even_applies(W::Music, true, 0)); ++n;
    assert(!even_applies(W::Smart, false, 300) && even_applies(W::Smart, false, 600) && !even_applies(W::Smart, false, 0)); ++n;
    assert(even_applies(W::Films, false, 300) && even_applies(W::Both, false, 0) && !even_applies(W::Music, false, 7200)); ++n;
    assert(song_af(false, false).empty() && song_af(true, false).find("cuelvl") != std::string::npos && song_af(true, false).find("cueeven") == std::string::npos); ++n;
    const std::string both = song_af(true, true);
    assert(both.find("@cuelvl:") == 0 && both.find(",@cueeven:") != std::string::npos && both.find("aresample") == std::string::npos); ++n;  // (no downmix for music)
    assert(song_af(false, true) == even_volume_music_af()); ++n;
    for (int k = 0; k < kEvenWhereCount; ++k) assert((int)even_where_named(even_where_name((W)k)) == k);
    assert(even_where_of(9) == W::Smart && even_where_named("nonsense") == W::Smart); ++n;
    Store st;
    assert(st.json().find("even_where") == std::string::npos); ++n;  // smart: nothing written
    st.even_where = (int)W::Music;
    const std::string j = st.json();
    assert(j.find("\"even_where\": \"music\"") != std::string::npos); ++n;
    Store b; assert(load_text(b, j) && b.even_where == (int)W::Music); ++n;
  }
  // (7/12) the row's word opens its page; the page's places, the footnote, back where it came from
  for (double s : {1.0, 2.0, 3.0}) {
    PlayView p; p.in.dur = 1500; p.in.even_volume = true; p.resize((int)(1280 * s), (int)(720 * s), s); double t = 1; p.reset(t);
    p.open_panel_for_preview(11, t);
    for (int k = 0; k < 30; ++k) { t += 1 / 60.0; p.tick(t, 1 / 60.0); }
    int row = -1; for (int i = 0; i < (int)p.rows_.size(); ++i) if (p.rows_[i].id == PlayView::R_EVEN_VOLUME) row = i;
    assert(row > 0 && p.rows_[row].tag == tr(str::even_smart) && p.rows_[row].parts.size() == 1); ++n;
    // the word's button: before the switch, inside the row
    const Rect b = p.rows_[row].parts[0], rr = p.rows_[row].r;
    assert(b.x > rr.x + text_w(p.rows_[row].label, s) && b.r() < rr.r() - (int)(kSwitchW * s)); ++n;
    p.take_actions();
    p.panel_click(row, 0, 0, t);
    assert(p.take_actions().empty() && p.panel_ == PlayView::Panel::EvenVol && p.in.even_volume); ++n;  // (the switch stays)
    for (int k = 0; k < 30; ++k) { t += 1 / 60.0; p.tick(t, 1 / 60.0); }
    std::vector<int> opts;
    int note = -1;
    for (int i = 0; i < (int)p.rows_.size(); ++i) {
      if (p.rows_[i].id == PlayView::R_EVEN_WHERE) opts.push_back(i);
      if (p.rows_[i].id == PlayView::R_EVEN_NOTE) note = i;
    }
    assert(opts.size() == 4 && p.rows_[opts[0]].checked && p.rows_[opts[0]].right == tr(str::style_default_value)); ++n;
    assert(note > opts.back() && !p.rows_[note].segs.empty() && p.rows_[note].label == tr(str::even_note_smart)); ++n;
    // the footnote in lines as wide as the page (never wider)
    for (auto& line : p.rows_[note].segs) assert(text_w(line, s) <= p.pw_);
    p.panel_click(opts[3], -1, 0, t);
    auto a = p.take_actions();
    assert(a.size() == 1 && a[0].a == PA::EvenWhere && a[0].v == 3 && p.in.even_where == 3); ++n;
    for (int i = 0; i < (int)p.rows_.size(); ++i) {
      if (p.rows_[i].id == PlayView::R_EVEN_WHERE) assert(p.rows_[i].checked == (p.rows_[i].opt == 3));
      if (p.rows_[i].id == PlayView::R_EVEN_NOTE) assert(p.rows_[i].label == tr(str::even_note_music));
    }
    p.panel_click(opts[3], -1, 0, t);
    assert(p.take_actions().empty()); ++n;  // (the one already chosen: nothing)
    // back: Settings, with the word of the new choice (it says where by itself: no grey words)
    p.key("esc", false, false, t);
    assert(p.panel_ == PlayView::Panel::Settings); ++n;
    for (int i = 0; i < (int)p.rows_.size(); ++i)
      if (p.rows_[i].id == PlayView::R_EVEN_VOLUME) assert(p.rows_[i].tag == tr(str::even_music_short) && p.rows_[i].reason.empty());
    ++n;
    // and from a film's own page of Settings, back there
    p.open_panel(PlayView::Panel::VideoSet, PlayView::B_MORE, t);
    row = -1; for (int i = 0; i < (int)p.rows_.size(); ++i) if (p.rows_[i].id == PlayView::R_EVEN_VOLUME) row = i;
    assert(row > 0); p.panel_click(row, 0, 0, t);
    int back = -1; for (int i = 0; i < (int)p.rows_.size(); ++i) if (p.rows_[i].id == PlayView::R_BACK_EVEN) back = i;
    assert(p.panel_ == PlayView::Panel::EvenVol && back == 0);
    p.panel_click(back, -1, 0, t);
    assert(p.panel_ == PlayView::Panel::VideoSet); ++n;
  }
  std::printf("Even volume: Settings have its switch (a film's and, 7/12, a song's; never the audio menu), off by default, one action per click, the filter's chain in order, kept only when on; where it acts (smart, films and music, films, music): its word and page, the rule, a song's chain, kept (%d checks) passed\n", n);
}
