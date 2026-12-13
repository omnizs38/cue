// (1.5, GitHub #25) several audio tracks play together on their own only for a recording made in
// parts, never for a film whose dubs carry no tags
#include "../src/core/audio_mode.h"
#include <cassert>
#include <cstdio>

static Track a(int id, const char* title = "", int ch = 2, const char* codec = "aac", const char* lang = "") {
  Track t; t.id = id; t.type = "audio"; t.title = title; t.channels = ch; t.codec = codec; t.lang = lang; return t;
}

int main() {
  int n = 0;
  // the bug: a film, six tracks, no tags, no names
  assert(!looks_like_multitrack_recording({a(1), a(2), a(3), a(4), a(5), a(6)}, "Filme.2024.1080p.mkv")); ++n;
  assert(!looks_like_multitrack_recording({a(1, "", 6, "ac3"), a(2, "", 6, "ac3")}, "x.mkv")); ++n;          // (5.1 mixes)
  assert(!looks_like_multitrack_recording({a(1, "", 2, "ac3"), a(2, "", 2, "aac")}, "2026-11-30 21-14-03.mkv")); ++n;  // (unlike kinds)
  assert(!looks_like_multitrack_recording({a(1, "Music & Effects"), a(2, "Track 2")}, "Film.mkv")); ++n;
  assert(!looks_like_multitrack_recording({a(1, "Mic", 2, "aac", "eng"), a(2, "Game", 2, "aac", "eng")}, "x.mkv")); ++n;  // (languages: a film's)
  // a recording: named for what the tracks hold, or the file named as recorders name it
  assert(looks_like_multitrack_recording({a(1, "Desktop Audio"), a(2, "Mic/Aux"), a(3, "Discord")}, "clip.mkv")); ++n;
  assert(looks_like_multitrack_recording({a(1, "Áudio do desktop"), a(2, "Microfone")}, "x.mp4")); ++n;
  assert(looks_like_multitrack_recording({a(1), a(2)}, "2026-11-30 21-14-03.mkv")); ++n;                     // OBS
  assert(looks_like_multitrack_recording({a(1), a(2)}, "Valorant 2026.11.30 - 21.14.03.02.mp4")); ++n;      // ShadowPlay
  assert(looks_like_multitrack_recording({a(1), a(2)}, "Replay 2026-11-30.mkv")); ++n;
  assert(!looks_like_multitrack_recording({a(1)}, "2026-11-30 21-14-03.mkv")); ++n;                          // (one track)
  assert(!recording_file_name("Dune.Part.Two.2024.1080p.mkv") && !recording_file_name("S01E05.mkv") && recording_file_name("2026-11-30_21-14-03.mp4")); ++n;
  std::printf("Recordings in parts: tracks play together only with a sign of a recording (names, the recorder's file name), never for a film's untagged dubs, surround mixes or unlike tracks (%d checks) passed\n", n);
}
