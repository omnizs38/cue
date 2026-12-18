// Subtitle sync (1.4.2): the automatic's housekeeping, so that it never weighs on the PC (Biel,
// 24/11: "performance é o foco total"). Portable rules, used by win/app_sync.cpp and win/sub_sync.cpp:
//  * a result is kept per subtitle track with a print of what was looked at (the subtitle's own
//    words, or the film's size for one of its tracks) and the analysis it was made with: it is
//    redone only when that changes, never because the film was opened again;
//  * "not sure" is an answer and is kept; a helper that broke (crashed, stalled) is tried again
//    later and later: the next time the film opens, then a day after, then a week after; a new
//    Cue (or a changed subtitle) starts over;
//  * a safety catch: when the analysis breaks on kBreakerFilms different films in a row, the
//    automatic rests for the rest of that run of Cue (the PC, not the films: an antivirus, a
//    codec) and is back the next time Cue opens (the Biel's call, 25/11: kept in memory only,
//    never in state.json); the count is kept, so a PC still broken rests again at its first
//    failure; the `a` key still works, and an analysis that works ends the rest;
//  * the corrected copies in Cue's folder go once their film was watched to its end, was not
//    opened for kCopyDays, or left the recent list; the folder never holds more than kCopyBytes;
//    a film opened again after its copy went is looked at again;
//  * the helper is watched by its progress (what it reads and writes), not by a clock: kStall
//    without any is a hang; kLongest at most in any case.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "model.h"

struct SettingsStore;

namespace subsync {

inline constexpr int kSyncAlgo = 1;                    // the analysis (raise it when results get better)
inline constexpr int kBreakerFilms = 3;                // films in a row whose analysis broke: rest
inline constexpr int64_t kCopyDays = 14;               // a copy kept this long after its film was last opened
inline constexpr uint64_t kCopyBytes = 20ull << 20;    // the copies' folder at most (20 MB)
inline constexpr double kStall = 120;                  // s without progress: the helper hangs
inline constexpr double kLongest = 60 * 60;            // s at most, whatever the progress (a loop)
inline constexpr double kLongestStretches = 5 * 60;    // the short stretches, at most

// A subtitle file's print from its bytes ("s<size>.<hash>"): the same words, the same print,
// wherever the file is and whatever its date says (OneDrive changes dates on its own).
std::string text_print(const std::string& bytes);
// One of the film's own tracks: the film's size stands for the film.
std::string film_print(uint64_t film_size);

// Whether the automatic may look at a track again on its own (the `a` key always may):
// - no entry, or an entry kept by hand: as before (the caller decides);
// - a print that changed, or an analysis older than kSyncAlgo: yes (what was looked at changed)
// - the helper broke on it: after the backoff above.
bool stale(const TrackSync& e, const std::string& print_now);
bool retry_due(const TrackSync& e, int64_t now, const std::string& version);

// The safety catch: a film whose analysis broke (`film` a short print of its path), or one that
// worked. True when the automatic should rest from now on.
bool note_failure(int& streak, std::string& last, const std::string& film);
inline void note_success(int& streak, std::string& last) { streak = 0; last.clear(); }

// The corrected copies to keep: those of recent films opened within kCopyDays and not watched to
// their end. The others' entries lose their copy here (copy cleared, analysis set to 0: looked at
// again if the film opens). Returns the copies to keep (as the entries name them).
std::vector<std::string> keep_copies(std::vector<RecentItem>& recents, int64_t now);
// (1.4.2) the same over the whole store: the recent list
// while it is off, and the timings kept without a file's name (theirs kept kCopyDays after they
// were last of use)
std::vector<std::string> keep_copies(SettingsStore& store, int64_t now);

// (1.5, 8/12, Biel: "teve uma instância que ele passou a legenda de outro filme") A corrected
// copy's name is never one used before. They were numbered by the order of a session's syncs
// (1, 2, 3 from each start), so one session's second copy wrote over an earlier session's second
// copy, which another film's memory still named: "Undertone" opened with the lines of "Camp
// Miasma", corrected the same afternoon. Now the name is the moment it is written (in 100 ns
// steps) mixed with the process and the sync's number: 16 hexadecimal digits.
std::string copy_stem(uint64_t moment, uint64_t process, uint64_t job);  // "sub-sync-copy-0123456789abcdef"
// A copy named the old way (a session's number: by now perhaps another film's): not trusted; its
// film is heard again (once) and gets a copy of its own
bool copy_trusted(const std::string& path);

// (1.5, 8/12) The helper's scratch, in Cue's folder under fixed names: its answer (kScratch, the
// app's own: deleted by it before and after every run) and what only the helper touches while it
// works, the two files of samples it takes turns with (kScratchSamples: "sub-sync.tmp.a.pcm" and
// ".b.pcm") and its answer while half written (".part"). A helper ended in the middle (a film or
// Cue closed while it listened) left those behind, about 200 kB (seen on the Biel's PC, 8/12).
// Cue's tidy at start deletes them, and never while a helper works, this Cue's or another's
// (win/sub_sync.cpp: the helper holds a lock the whole time it works; the tidy only takes it
// when it is free, without waiting). Only these names: never a copy, nothing else in the folder.
inline constexpr const char* kScratch = "sub-sync.tmp";
inline constexpr const char* kScratchSamples[2] = {".a.pcm", ".b.pcm"};
std::vector<std::string> scratch_leftovers();  // the names above, in Cue's folder
// The samples and half-written answer of a per-process scratch base ("sub-sync-<pid>-<time>.tmp"),
// not its final answer (the app reads and deletes that itself).
bool scratch_leftover_name(const std::string& name);

// Of the files found in the copies' folder (name, size, last written), the ones to delete: not
// kept, or past kCopyBytes (the oldest first).
struct FoundCopy { std::string path; uint64_t size = 0; int64_t written = 0; };
std::vector<std::string> copies_to_delete(const std::vector<FoundCopy>& found, const std::vector<std::string>& keep);

// The helper's progress: true when it is to be ended now (hung, or too long).
struct Watch {
  double started = 0, last_progress = 0;
  uint64_t last_io = 0;
};
bool watch_ends(Watch& w, double now, uint64_t io, bool whole);

}  // namespace subsync
