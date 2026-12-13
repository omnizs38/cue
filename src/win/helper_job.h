// (1.5, security) The job every helper process runs in (thumbnails, the subtitle sync, the sound's
// level, the shader warm-up). These helpers open media files on their own, without the person
// asking for each one (a folder's thumbnails), so a broken or hostile file meets them first. The
// job keeps what such a file could do small, besides ending the helper with Cue as before:
//   * one process only: a helper can never start another program
//   * no clipboard (where a copied password may be), no system settings, display settings or
//     logging Windows off, no other desktops
//   * a crash ends it quietly (no Windows error dialog; Cue sees it end and goes on)
//   * (1.5, the author's yes of 2/12) at most kMemoryLimit of memory: a file that makes a helper
//     ask for more and more (a broken one) ends that helper, not the PC's memory. A film's
//     thumbnails, its sync and the shader warm-up use far less (a 4K HEVC decode a few hundred MB)
// A limit the Windows of the PC does not take is left out; the helper still starts.
#pragma once
#include <windows.h>

namespace helper_job {

inline constexpr DWORD kLimits = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_ACTIVE_PROCESS |
                                 JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION | JOB_OBJECT_LIMIT_PROCESS_MEMORY;
inline constexpr SIZE_T kMemoryLimit = (SIZE_T)1536 << 20;  // 1.5 GB of the helper's own memory (committed)
inline constexpr DWORD kUi = JOB_OBJECT_UILIMIT_READCLIPBOARD | JOB_OBJECT_UILIMIT_WRITECLIPBOARD |
                             JOB_OBJECT_UILIMIT_SYSTEMPARAMETERS | JOB_OBJECT_UILIMIT_DISPLAYSETTINGS |
                             JOB_OBJECT_UILIMIT_EXITWINDOWS | JOB_OBJECT_UILIMIT_DESKTOP;

// A new job with those limits (nullptr when Windows gives none). Assign the helper, made with
// CREATE_SUSPENDED, before it runs
HANDLE create();

}  // namespace helper_job
