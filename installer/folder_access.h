// (1.5, security) Who may change the folder Cue is installed in. Portable rules; setup.cpp applies
// them with SetNamedSecurityInfoW.
//
// Cue installs in C:\Cue by default, with no administrator. A folder made at the root of the
// system drive takes the drive's own permissions, and those let every account on the PC create
// files in it: someone else's account (or a program running in one) could leave a DLL there that
// Cue.exe would load the next time its owner opens it (Cue imports DLLs that are not KnownDLLs).
// The installer sets the folder's own permissions instead, not inherited from the drive:
//   the person installing it: everything; SYSTEM and Administrators: everything;
//   every other user (Users): read and run Cue, nothing else.
// Only on a folder that is Cue's own: one named "Cue" (the default C:\Cue, or one ending in \Cue),
// or one the installer has just made for it (a new folder, any name). Never on a folder the person
// already had for other things, whose permissions (and their files') are theirs to keep.
#pragma once
#include <string>

namespace folder_access {

// "C:\Cue", "D:\Apps\cue\", "\\?\C:\Cue": yes; "C:\", "C:\Users\biel\Desktop", "C:\Cue\sub": no
inline bool is_cue_folder(std::wstring dir) {
  while (!dir.empty() && (dir.back() == L'\\' || dir.back() == L'/')) dir.pop_back();
  const size_t slash = dir.find_last_of(L"\\/");
  if (slash == std::wstring::npos || slash + 1 >= dir.size()) return false;
  std::wstring leaf = dir.substr(slash + 1);
  for (wchar_t& c : leaf)
    if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
  return leaf == L"cue";
}

// A folder with a name of its own (not a drive's root, not empty)
inline bool has_leaf(std::wstring dir) {
  while (!dir.empty() && (dir.back() == L'\\' || dir.back() == L'/')) dir.pop_back();
  const size_t slash = dir.find_last_of(L"\\/");
  if (slash == std::wstring::npos || slash + 1 >= dir.size()) return false;
  const std::wstring leaf = dir.substr(slash + 1);
  return leaf != L"." && leaf != L".." && leaf.find(L':') == std::wstring::npos;
}

// Whether the installer gives this folder its own permissions: Cue's own folder only
inline bool should_protect(const std::wstring& dir, bool made_now) {
  return is_cue_folder(dir) || (made_now && has_leaf(dir));
}

// A SID in its text form ("S-1-5-21-…"): only digits, "S" and "-" (it goes inside the SDDL below)
inline bool sid_ok(const std::wstring& sid) {
  if (sid.size() < 5 || sid.size() > 184 || sid.compare(0, 4, L"S-1-") != 0) return false;
  for (size_t i = 4; i < sid.size(); ++i)
    if (!((sid[i] >= L'0' && sid[i] <= L'9') || sid[i] == L'-')) return false;
  return sid.back() != L'-';
}

// The folder's permissions in SDDL: protected (P: nothing inherited from the drive), each entry for
// the folder, its subfolders and its files (OICI). FA: full access; 0x1200a9: read and execute
// (FILE_GENERIC_READ | FILE_GENERIC_EXECUTE). Empty when the SID is not a plain one
inline std::wstring sddl_for(const std::wstring& user_sid) {
  if (!sid_ok(user_sid)) return {};
  return L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;FA;;;" + user_sid + L")(A;OICI;0x1200a9;;;BU)";
}

}  // namespace folder_access
