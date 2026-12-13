// (1.5, security) The Cue folder's own permissions (installer/folder_access.h): set only on a
// folder named Cue, and as a protected list where only the person installing it, SYSTEM and
// Administrators may change anything; every other user may only read and run Cue.
#include "../installer/folder_access.h"

#include <cassert>
#include <cstdio>
#include <string>

using namespace folder_access;

int main() {
  int n = 0;
  // only the Cue folder
  for (const wchar_t* yes : {L"C:\\Cue", L"C:\\Cue\\", L"c:\\cue", L"D:\\Apps\\Cue", L"D:/Apps/cue/", L"\\\\?\\C:\\Cue", L"E:\\CUE"})
    assert(is_cue_folder(yes));
  ++n;
  for (const wchar_t* no : {L"", L"C:\\", L"C:", L"Cue", L"C:\\Users\\biel\\Desktop", L"C:\\Cue\\sub", L"C:\\Cue2", L"C:\\MyCue",
                            L"C:\\Program Files", L"D:\\Apps", L"\\", L"C:\\Cue.old"})
    assert(!is_cue_folder(no));
  ++n;
  // a folder made just now for Cue, any name; never a drive's root
  assert(should_protect(L"D:\\Programas\\Player", true) && should_protect(L"C:\\Cue", false) && should_protect(L"C:\\Cue", true)); ++n;
  for (const wchar_t* no : {L"D:\\Programas\\Player", L"C:\\Users\\biel\\Desktop", L"D:\\Apps"}) assert(!should_protect(no, false));
  ++n;
  for (const wchar_t* no : {L"", L"C:\\", L"C:", L"\\", L"D:\\..", L"D:\\x\\.", L"\\\\?\\C:"}) assert(!should_protect(no, true));
  ++n;
  // the person's SID, and nothing else, goes inside the list
  const std::wstring sid = L"S-1-5-21-1004336348-1177238915-682003330-1001";
  assert(sid_ok(sid) && sid_ok(L"S-1-5-18")); ++n;
  for (const wchar_t* bad : {L"", L"S-1-", L"S-1-5-21-", L"S-1-5;(A;;FA;;;WD)", L"S-1-5)(A;OICI;FA;;;WD", L"WD", L"BU", L"S-2-5-1",
                             L"s-1-5-18", L"S-1-5-18 "})
    assert(!sid_ok(bad));
  ++n;
  const std::wstring sddl = sddl_for(sid);
  assert(sddl == L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;FA;;;" + sid + L")(A;OICI;0x1200a9;;;BU)"); ++n;
  // protected: nothing inherited from the drive (where every authenticated user may add files)
  assert(sddl.rfind(L"D:P(", 0) == 0); ++n;
  // nobody but SYSTEM, Administrators and the person may write; Users read and run (0x1200a9 only)
  assert(sddl.find(L";;;AU)") == std::wstring::npos && sddl.find(L";;;WD)") == std::wstring::npos &&
         sddl.find(L"FA;;;BU") == std::wstring::npos && sddl.find(L";CO)") == std::wstring::npos); ++n;
  assert(0x1200a9 == (0x00120089 | 0x001200A0)); ++n;  // FILE_GENERIC_READ | FILE_GENERIC_EXECUTE: no write bit
  assert((0x1200a9 & (0x0002 | 0x0004 | 0x0010 | 0x0100 | 0x10000 | 0x40000 | 0x80000)) == 0); ++n;  // (write data, append, write EA, write attributes, delete, write DAC, write owner)
  // a SID that is not plain: no list at all (the folder stays as it was)
  assert(sddl_for(L"S-1-5)(A;OICI;FA;;;WD").empty() && sddl_for(L"").empty()); ++n;
  std::printf("The Cue folder's own permissions: only Cue's own folder (named Cue or made for it), protected from the drive's, only the person, SYSTEM and Administrators may change it (%d checks) passed\n", n);
}
