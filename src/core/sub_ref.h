// The subtitle tracks inside a film, read from the container itself (study step 6): their lines'
// times (and text, when it is text) without decoding anything. They are the best reference a
// subtitle can be lined up with: they come from the same release as the video.
//
// - Matroska/WebM: S_TEXT/UTF8 (SRT), S_TEXT/ASS and S_TEXT/SSA, S_TEXT/WEBVTT, S_HDMV/PGS (the
//   times of each picture: a display set with pictures starts a line, the next one ends it; no OCR).
//   First the file's index (Cues): mkvmerge indexes every subtitle block, with its duration, so
//   only those blocks are read. Without that, every cluster is walked (the whole file is read,
//   only the subtitle blocks' bytes are kept).
// - MP4/MOV: tx3g (mov_text) tracks: the sample table gives each line's time and length.
//
// The file is untrusted: every size is bounded and checked before use, anything unexpected ends
// that track (or the file) with what was read so far. Written for the prototype, in the style of
// Cue's own keyframe_index.h.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "sub_sync.h"

namespace subref {

struct Track {
  int number = 0;            // Matroska TrackNumber / MP4 track_ID
  std::string codec;         // "S_TEXT/UTF8", "S_TEXT/ASS", "S_HDMV/PGS", "tx3g", ...
  std::string language;      // "por", "eng", "pt-BR", ...
  std::string name;
  bool forced = false, is_default = false;
  bool is_text = true;       // false: pictures (PGS)
  bool compressed = false;   // the blocks are zlib-compressed: times only, no text
  std::string header;        // ASS/SSA: the track's own header (styles), for the corrected copy
  std::vector<subsync::Cue> cues;
};

struct ReadStats {
  bool from_index = false;      // lines found through the Cues index, not by walking the file
  uint64_t bytes_read = 0;      // how much of the file was read
  uint64_t file_size = 0;
  size_t blocks_read = 0;       // lines looked into (each one a seek on a hard disk)
};

// false: not a container this reads, or nothing found. stats: optional.
// with_text: also read each text line's words (to leave out [music] and the like). Without it,
// a line whose time and length the index (MKV Cues, MP4 sample table) already gives is not
// looked at: on a hard disk every line read is one more seek (about 1,500 in a film).
// Pictures (PGS) are always looked at: whether a display set shows or clears is inside it.
// text_number >= 0: the words of that track only (its number in the file), the others as without
// with_text (a corrected copy of one of the film's own tracks needs its words, the rest only times).
bool read_tracks(const std::string& path, std::vector<Track>& out, ReadStats* stats = nullptr, bool with_text = false,
                 int text_number = -1);

// (1.5, 9/12) A track's first lines' words only, for its language (text_lang.h): at most `lines`
// of them, through the file's index alone (a Matroska file without Cues, or an MP4 without its
// sample table, is not walked: "" then). Every other track is left alone. A few dozen seeks.
std::string first_words(const std::string& path, int text_number, size_t lines);

// One track as a Subtitle (its non-speech lines marked when it has text).
subsync::Subtitle as_subtitle(const Track& t);

// The track a subtitle is best lined up with (study decision 5): text before pictures, never a
// forced one (few lines), and among those the one with most lines. -1: none worth it.
int best_reference(const std::vector<Track>& tracks, int except = -1);

}  // namespace subref
