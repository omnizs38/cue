// (1.5, 8/12) The subtitle sync helper's scratch files (core/sub_sync_cache.h: scratch_leftovers)
// are its own while it works: it holds this lock from before its first file until after its last.
// Cue's tidy at start deletes what a helper ended in the middle left behind, holding the same lock,
// so the two never meet: the tidy only goes ahead when the lock is free (it never waits for a
// helper), and a helper that starts meanwhile waits the few milliseconds the deletion takes.
// The lock is named for the Windows session, so it also covers a helper of another Cue (one that
// is closing while a new one opens). When the last holder ended without letting go (a helper ended
// in the middle: the case this is for), Windows gives the lock to the next one, which is right:
// those files are no one's now.
#pragma once
#include <windows.h>

#include <filesystem>
#include <string>

#include "../core/sub_sync_cache.h"

namespace subsync_scratch {

inline constexpr wchar_t kLockName[] = L"Local\\tinyoffice.Cue.subsync.scratch.v1";
inline constexpr DWORD kHelperWait = 60 * 1000;  // ms a helper waits for it (well under kStall)

class Lock {
 public:
  Lock() : h_(CreateMutexW(nullptr, FALSE, kLockName)) {}
  ~Lock() {
    if (owned_) ReleaseMutex(h_);
    if (h_) CloseHandle(h_);
  }
  Lock(const Lock&) = delete;
  Lock& operator=(const Lock&) = delete;
  bool made() const { return h_ != nullptr; }
  bool take(DWORD ms) {
    if (!h_ || owned_) return owned_;
    const DWORD w = WaitForSingleObject(h_, ms);
    owned_ = w == WAIT_OBJECT_0 || w == WAIT_ABANDONED;
    return owned_;
  }

 private:
  HANDLE h_;
  bool owned_ = false;
};

// What a helper ended in the middle left in `folder` (Cue's own), only when no helper works.
// Returns how many files went (0 too when a helper was working: they are its files).
inline int clear_leftovers(const std::wstring& folder) {
  Lock lock;
  if (!lock.take(0)) return 0;
  int gone = 0;
  for (const std::string& name : subsync::scratch_leftovers()) {
    const std::wstring path = folder + L"\\" + std::wstring(name.begin(), name.end());  // (plain ASCII)
    gone += DeleteFileW(path.c_str()) ? 1 : 0;
  }
  std::error_code ec;
  for (std::filesystem::directory_iterator it(std::filesystem::path(folder), ec), end; !ec && it != end; it.increment(ec)) {
    const std::wstring w = it->path().filename().wstring();
    std::string name;
    bool ascii = true;
    for (wchar_t c : w) {
      if (c > 0x7f) { ascii = false; break; }
      name.push_back((char)c);
    }
    std::error_code file_ec;
    if (ascii && subsync::scratch_leftover_name(name) && it->is_regular_file(file_ec))
      gone += DeleteFileW(it->path().c_str()) ? 1 : 0;
  }
  return gone;
}

}  // namespace subsync_scratch
