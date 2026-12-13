#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Subtitle look: font, size, text opacity, background opacity, position, outline, line gap, kerning.
// line spacing range: below 0 the lines come closer than the font's own spacing
// (lines may be pulled closer than the font's own leading: down to -16 px at 44, about a third of a
// line, where descenders still clear the next line's capitals)
constexpr int kLineGapMin = -16, kLineGapMax = 24;
// volume goes past 100% up to this, as a booster (100 stays the natural level)
constexpr double kVolMax = 125;

struct SubStyle {
  int font = 1;        // 0 Omni, 1 Clean, 2 Readable
  int size = 36;       // libass scaled px (relative to a 720 px tall window); 44 until 1.4.1 (the author's choice, 22/11: a line 5% of the picture's height)
  int text_op = 100;   // 0..100
  int bg_op = 45;      // 0 transparent, 1..99 translucent black, 100 solid
  double pos = 93;     // sub-pos, % of window height (bottom of the block)
  int outline = 2;     // 0 = no outline; thickness when the background is transparent
  int line_gap = 0;    // space added between lines (px); negative pulls them together
  int tracking = 1;    // letter spacing, 'kerning' (scaled px, may be negative); 0 until 1.4.1 (a little air with the outline)
  int ass_mode = 0;    // ASS/SSA tracks: 0 original styling, 1 my style
  bool operator==(const SubStyle& o) const {
    return font == o.font && size == o.size && text_op == o.text_op && bg_op == o.bg_op &&
           (int)(pos * 10) == (int)(o.pos * 10) && ass_mode == o.ass_mode && outline == o.outline &&
           line_gap == o.line_gap && tracking == o.tracking;
  }
  bool operator!=(const SubStyle& o) const { return !(*this == o); }
};

constexpr double kSubPosTop = 16, kSubPosCenter = 56, kSubPosBottom = 93;
constexpr double kSubPosMin = 12, kSubPosMax = 97;

// A chapter of a film (MKV and MP4 carry them): where it starts and its name ("" when unnamed).
struct Chapter {
  double t = 0;
  std::string title;
  bool operator==(const Chapter& o) const { return t == o.t && title == o.title; }
};
// The chapter playing at `t`: the last one starting at or before it, -1 before the first or
// without chapters. A file with a single chapter has none worth showing (see chapters_shown).
inline int chapter_at(const std::vector<Chapter>& c, double t) {
  int k = -1;
  for (int i = 0; i < (int)c.size(); ++i) if (c[i].t <= t + 1e-6) k = i; else break;
  return k;
}
inline bool chapters_shown(const std::vector<Chapter>& c) { return c.size() >= 2; }

struct Track {
  int64_t id = 0;
  std::string type;  // video | audio | sub
  std::string lang, title, codec;
  // (1.4.1) the track's name where the file keeps it elsewhere: an MP4's own track name (OBS writes
  // the names given to its audio tracks there), or a handler that names it. Only for the menus'
  // words: nothing that decides what plays reads it (the recording's tracks are mixed as before)
  std::string name;
  bool selected = false, external = false, forced = false, is_default = false;
  std::string external_file;  // an external track's file (subtitles or sound loaded beside the film)
  bool albumart = false;
  int demux_w = 0, demux_h = 0;  // a picture's own size, when the file says
  double demux_fps = 0;          // a film's frame rate, when the file says
  double demux_par = 0;          // its pixels' shape (anamorphic films), when the file says (0: square)
  int demux_rotation = -1;       // how it is turned (phone videos), -1: the engine does not say
  bool hearing_impaired = false;
  int channels = 0;     // (1.5) a sound's channels, when the file says (2 stereo, 6 a 5.1 mix)
  int64_t src_id = -1;  // (1.4.2) the track's own number in the file (Matroska TrackNumber, MP4 track_ID)
  // (1.5, 9/12) the language Cue reads in the track (track_lang::read): its tag, its title ("Português
  // (Brasil)", "Brazilian"), a file's name beside the film ("filme.pt-BR.srt"), or its words when the
  // others are missing or disagree ("spa" on Portuguese lines). "" unknown. `lang` stays as the file
  // says it (a sync's timing and a remembered track are kept by it)
  std::string lang_seen;
  bool lang_doubt = false;  // the tag and the title disagree, or nothing says it: its words are read (text_lang.h)
  bool commentary = false;  // a commentary or an audio description: never chosen on its own
  std::string stands_for;   // a sync's corrected copy: the track it stands for ("id:8:pt-BR", "file:<path>")
};

enum class SubKind { None, Text, Ass, Bitmap };

// (1.4.2, "sincronia") one subtitle track's timing, kept per track: a film's own track by its
// number and language (as the chosen track is remembered), a subtitle file beside it by the file
enum class SyncHow { Manual = 0, Auto = 1, Checked = 2 };  // Checked: the automatic looked, nothing to do (or undone)
inline constexpr size_t kTrackSyncs = 24;  // a file's tracks kept at most
struct TrackSync {
  std::string track;    // "file:<path>" or "id:<n>:<lang>"
  double delay = 0;     // sub-delay (s)
  double speed = 1;     // sub-speed (frame rates)
  SyncHow how = SyncHow::Manual;
  std::string copy;     // the corrected copy in Cue's folder (cuts, the fine pass), empty: none
  // (1.4.2, the automatic's housekeeping: sub_sync_cache.h)
  std::string print;    // what the subtitle was when it was looked at (sub_sync_cache.h: track_print); "" unknown
  int algo = 0;         // the analysis it was looked at with (kSyncAlgo); 0: before this was kept (taken as now); -1: look again
  int fails = 0;        // the helper broke (crashed, stalled) this many times in a row on it
  int64_t failed_at = 0;  // the last time (unix seconds)
  std::string fail_ver; // the Cue that broke on it (a new one tries again)
  int64_t used = 0;     // (1.4.2) a timing kept apart from the recents (SettingsStore::syncs_kept): when it was last of use
};

// Media-specific state: one entry per file, newest first.
struct RecentItem {
  std::string path;
  double pos = 0, dur = 0;
  int64_t last = 0;
  bool has_style = false;
  SubStyle style;
  // tracks the person chose for this file (-1 = never chosen), kept with their language so a
  // changed file never gets the wrong track
  int64_t sid = -1, aid = -1;
  std::string sid_lang, aid_lang;
  // (1.5, 9/12) a subtitle file chosen by hand (beside the film, found online, dragged in): its
  // normalized path, since its number changes from one opening to the next. And the languages read
  // in its tracks' words (text_lang.h): "id:3:spa" or "file:<normalized path>" -> "pt-BR"
  std::string sid_file;
  std::vector<std::pair<std::string, std::string>> heard;
  bool sub_visible = true;
  // (until 1.4.1 one delay for the whole file; kept for the tracks that have no timing of their
  // own, so a film timed by hand before 1.4.2 opens as it was)
  double sub_delay = 0;
  bool ended = false;   // (1.4.2) watched to its end the last time (its sync copies may go: sub_sync_cache.h)
  std::vector<TrackSync> syncs;  // (1.4.2) each track's own timing, newest first
  TrackSync* sync_for(const std::string& track) {
    for (auto& t : syncs) if (t.track == track) return &t;
    return nullptr;
  }
  // what the home says of it beyond its name: a song's artist (from its tags), a book's chapters
  // and the one it was left in (-1: unknown)
  std::string artist;
  int chapters = 0, chapter = -1;
};

enum class DockAnchor { BottomCenter = 0, TopCenter, BottomLeft, BottomRight, Free };
struct DockPlace {
  DockAnchor anchor = DockAnchor::BottomCenter;
  double fx = 0.5, fy = 1.0;  // for Free: fraction of the free space
};
