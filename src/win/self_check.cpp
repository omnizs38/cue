#include "self_check.h"

#include <winsock2.h>
#include <windows.h>
#include <aclapi.h>
#include <bcrypt.h>
#include <dwmapi.h>
#include <iphlpapi.h>
#include <shlwapi.h>
#include <wincrypt.h>
#include <winhttp.h>
#include <mmsystem.h>

#include <array>
#include <string>
#include <vector>

#include "helper_job.h"
#include "platform.h"
#include "update_verify.h"
#include "../core/update_sign.h"
#include "../core/version.h"
#include "../../installer/folder_access.h"

bool read_sound_probe(const std::wstring& log);  // (sound_parts.cpp: a second of sound through the engine, as its helper reads one)

namespace {

std::array<uint8_t, 64> bytes64(const char* hex) {
  std::array<uint8_t, 64> out{};
  for (int i = 0; i < 64; ++i) out[i] = (uint8_t)std::stoi(std::string(hex + 2 * i, 2), nullptr, 16);
  return out;
}

// a signature made with a test key (not the author's): CNG checks it, and refuses it changed
bool test_signature() {
  const auto key = bytes64("6fe4e924ec094d03b4e69be6b5b467776d44a5a6f8339eaad7676991933da5221c338a350c2746664f7bcbb7af914d00af8f1947aeb9b4c08dd867ec3f787b94");
  const auto sig = bytes64("eac68ae2c8f34aaa063cea4a30b26c92fefde5df7a105afa14fd97db93a21ba6d98c8cd985ce6c07a3f5167101882dbd6099155fdefcb8060b1fb206206b3f85");
  std::string ab;
  for (int i = 0; i < 32; ++i) ab += "ab";
  std::array<uint8_t, 32> hash{};
  if (!sha256_of(update_message("1.6", "Cue-1.6-Setup.exe", ab, 4242), hash)) return false;
  char hx[65];
  for (int i = 0; i < 32; ++i) wsprintfA(hx + 2 * i, "%02x", hash[i]);
  if (std::string(hx, 64) != "ae16600a3b155343d19be258eabbb90270ae6fe9e961fcf5003e430eb8624f19") return false;
  auto bad = sig;
  bad[10] ^= 1;
  return ecdsa_p256_verify(key, hash, sig) && !ecdsa_p256_verify(key, hash, bad);
}

// a text signed by each of the author's keys (made 2/12 with the keys themselves): Cue's two
// public keys check them, each only its own
bool author_key(int which) {
  static const char* sigs[kUpdateKeyCount] = {
      "d6d629bd2677e12b23f026686479140c3b481ff656bf558e9dcda394fcc216c19fa39ca4390e5fdfa630e35cb0d2eddc2d4e7c496d88e8ad0a972f293898814d",
      "87d15ab6d2eea0c010d0f430c9e5f5be328fb5c42e7e6d9718d67be7b7803215b1790cd0b52a87840d0a30d34b5311903a0543281aa3596b4f4a0e563610dd9f"};
  std::array<uint8_t, 32> hash{};
  if (!sha256_of("cue-self-check-v1\nthe author signs, Windows checks\n", hash)) return false;
  const auto sig = bytes64(sigs[which]);
  return ecdsa_p256_verify(kUpdateKeys[which], hash, sig) && !ecdsa_p256_verify(kUpdateKeys[1 - which], hash, sig);
}

// a real helper (this exe, --helper-probe): in the helpers' job it must find itself inside the
// job's limits and read its second of sound (its exit code says which part failed); outside the job
// (in_job false) only the sound, to tell the job's part from the engine's. The engine's log:
// cue-probe-dentro.log / cue-probe-fora.log beside Cue.exe
DWORD helper_probe(bool in_job) {
  wchar_t exe[MAX_PATH * 2];
  if (!GetModuleFileNameW(nullptr, exe, MAX_PATH * 2)) return 100;
  std::wstring cmd = L"\"" + std::wstring(exe) + L"\" --helper-probe" + (in_job ? L"" : L" --outside");
  HANDLE job = in_job ? helper_job::create() : nullptr;
  if (in_job && !job) return 101;
  STARTUPINFOW si{sizeof si};
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(exe, cmd.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
    CloseHandle(job);
    return 102;
  }
  if (job && !AssignProcessToJobObject(job, pi.hProcess)) {
    TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess); CloseHandle(job);
    return 103;
  }
  ResumeThread(pi.hThread);
  DWORD code = 104;
  if (WaitForSingleObject(pi.hProcess, 60000) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code);
  CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
  if (job) CloseHandle(job);  // (ends it too, if it still ran)
  else if (code == 104) TerminateProcess(pi.hProcess, 1);
  return code;
}

// each delay-loaded Windows DLL, loaded by a call of its own, came from System32
bool from_system32(const wchar_t* dll) {
  HMODULE m = GetModuleHandleW(dll);
  wchar_t path[MAX_PATH * 2], sys[MAX_PATH];
  if (!m || !GetModuleFileNameW(m, path, MAX_PATH * 2) || !GetSystemDirectoryW(sys, MAX_PATH)) return false;
  const size_t n = wcslen(sys);
  return _wcsnicmp(path, sys, n) == 0 && path[n] == L'\\';
}
std::wstring system_dlls() {
  BOOL on = FALSE;
  DwmIsCompositionEnabled(&on);
  if (IStream* s = SHCreateMemStream(nullptr, 0)) s->Release();
  (void)timeGetTime();
  (void)WinHttpCheckPlatform();
  UCHAR r[4];
  BCryptGenRandom(nullptr, r, 4, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
  ULONG size = 0;
  GetAdaptersAddresses(AF_UNSPEC, 0, nullptr, nullptr, &size);
  DWORD chars = 0;
  CryptBinaryToStringA(r, 4, CRYPT_STRING_HEX, nullptr, &chars);
  std::wstring bad;
  for (const wchar_t* d : {L"dwmapi.dll", L"shcore.dll", L"winmm.dll", L"winhttp.dll", L"bcrypt.dll", L"iphlpapi.dll", L"crypt32.dll"})
    if (!from_system32(d)) bad += (bad.empty() ? L"" : L", ") + std::wstring(d);
  return bad;
}

// the rule set at start (main.cpp): Windows' own DLLs first, none at low integrity
bool dll_rule() {
  using GetPolicy = BOOL(WINAPI*)(HANDLE, int, PVOID, SIZE_T);
  auto fn = reinterpret_cast<GetPolicy>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetProcessMitigationPolicy")));
  DWORD flags = 0;
  return fn && fn(GetCurrentProcess(), 10 /*ProcessImageLoadPolicy*/, &flags, sizeof flags) && (flags & 0x6) == 0x6;
}

// (1.5) The folder this Cue runs from, when it is an installed Cue's (one named Cue, folder_access.h):
// its own permissions, not the drive's. Protected (nothing inherited from the drive), and no one but
// its owner, SYSTEM and Administrators may change what is in it (the installer sets this, and an
// update does it to an older install: section 19). A Cue folder of another account of the PC is
// left as it was (section 22): said, and fine. Elsewhere (a test build in a folder of the person's)
// there is nothing to check: said, and fine
bool install_folder(std::wstring& note) {
  wchar_t exe[MAX_PATH * 2];
  if (!GetModuleFileNameW(nullptr, exe, MAX_PATH * 2)) { note = L"sem caminho"; return false; }
  std::wstring dir = exe;
  dir = dir.substr(0, dir.find_last_of(L"\\/"));
  if (!folder_access::is_cue_folder(dir)) { note = L"este Cue n\u00e3o est\u00e1 numa pasta instalada: nada a conferir"; return true; }
  PSID owner = nullptr;
  PACL dacl = nullptr;
  PSECURITY_DESCRIPTOR sd = nullptr;
  if (GetNamedSecurityInfoW(dir.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION | OWNER_SECURITY_INFORMATION, &owner, nullptr, &dacl,
                            nullptr, &sd) != ERROR_SUCCESS) {
    note = L"n\u00e3o deu pra ler as permiss\u00f5es";
    return false;
  }
  bool ok = true;
  // this account: the folder's own, or another account's (left as it was)
  HANDLE tok = nullptr;
  std::vector<BYTE> me(256);
  DWORD len = 0;
  bool mine = false;
  if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) {
    if (GetTokenInformation(tok, TokenUser, me.data(), (DWORD)me.size(), &len))
      mine = owner && EqualSid(owner, reinterpret_cast<TOKEN_USER*>(me.data())->User.Sid);
    CloseHandle(tok);
  }
  if (!mine) {
    note = L"pasta de outra conta deste PC: fica como estava";
  } else {
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD rev = 0;
    const bool protected_ = GetSecurityDescriptorControl(sd, &control, &rev) && (control & SE_DACL_PROTECTED);
    // anyone allowed to write, beyond the owner, SYSTEM and Administrators
    std::wstring others;
    const DWORD writing = FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_WRITE_EA | FILE_WRITE_ATTRIBUTES | FILE_DELETE_CHILD | DELETE |
                          WRITE_DAC | WRITE_OWNER | GENERIC_WRITE | GENERIC_ALL;
    BYTE system_sid[SECURITY_MAX_SID_SIZE], admins_sid[SECURITY_MAX_SID_SIZE];
    DWORD n1 = sizeof system_sid, n2 = sizeof admins_sid;
    CreateWellKnownSid(WinLocalSystemSid, nullptr, system_sid, &n1);
    CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, admins_sid, &n2);
    for (DWORD i = 0; dacl && i < dacl->AceCount; ++i) {
      ACE_HEADER* ace = nullptr;
      if (!GetAce(dacl, i, reinterpret_cast<void**>(&ace)) || ace->AceType != ACCESS_ALLOWED_ACE_TYPE) continue;
      auto* a = reinterpret_cast<ACCESS_ALLOWED_ACE*>(ace);
      PSID who = &a->SidStart;
      if (!(a->Mask & writing) || EqualSid(who, owner) || EqualSid(who, system_sid) || EqualSid(who, admins_sid)) continue;
      others = L"outra conta pode gravar nela";
    }
    if (!protected_) { ok = false; note = L"herda as permiss\u00f5es do disco"; }
    else if (!others.empty()) { ok = false; note = others; }
    else note = L"s\u00f3 a sua conta, o sistema e os administradores mudam";
  }
  LocalFree(sd);
  return ok;
}

}  // namespace

int self_check_main() {
  struct Line { const wchar_t* what; bool ok; std::wstring note; };
  std::vector<Line> lines;
  lines.push_back({L"assinatura de teste (Windows)", test_signature(), L""});
  lines.push_back({L"chave principal", author_key(0), L""});
  lines.push_back({L"chave reserva", author_key(1), L""});
  const DWORD outside = helper_probe(false), helper = helper_probe(true);
  lines.push_back({L"motor de som (fora da prisão)", outside == 0, outside ? L"código " + std::to_wstring(outside) : L""});
  lines.push_back({L"processos auxiliares", helper == 0, helper ? L"código " + std::to_wstring(helper) : L""});
  const std::wstring bad = system_dlls();
  lines.push_back({L"DLLs do Windows", bad.empty(), bad});
  lines.push_back({L"regra das DLLs", dll_rule(), L""});
  std::wstring folder_note;
  const bool folder_ok = install_folder(folder_note);
  lines.push_back({L"pasta do Cue", folder_ok, folder_note});
  std::wstring text = L"Autoteste de segurança do Cue " + widen(CUE_VERSION) + L"\n\n";
  bool all = true;
  for (const auto& l : lines) {
    all = all && l.ok;
    text += std::wstring(l.ok ? L"ok      " : L"FALHOU  ") + l.what + (l.note.empty() ? L"" : L" (" + l.note + L")") + L"\n";
  }
  text += all ? L"\nTudo certo." : L"\nAlgo falhou: mande um print desta janela.";
  MessageBoxW(nullptr, text.c_str(), L"Cue", MB_OK | (all ? MB_ICONINFORMATION : MB_ICONWARNING));
  return all ? 0 : 1;
}

int helper_probe_main(bool outside) {
  wchar_t exe[MAX_PATH * 2];
  GetModuleFileNameW(nullptr, exe, MAX_PATH * 2);
  std::wstring log = exe;
  log = log.substr(0, log.find_last_of(L"\\/") + 1) + (outside ? L"cue-probe-fora.log" : L"cue-probe-dentro.log");
  DeleteFileW(log.c_str());
  if (outside) return read_sound_probe(log) ? 0 : 13;
  // inside the helpers' job, with its limits: one process, no clipboard, no system settings
  BOOL in = FALSE;
  if (!IsProcessInJob(GetCurrentProcess(), nullptr, &in) || !in) return 10;
  JOBOBJECT_BASIC_UI_RESTRICTIONS ui{};
  if (!QueryInformationJobObject(nullptr, JobObjectBasicUIRestrictions, &ui, sizeof ui, nullptr) ||
      (ui.UIRestrictionsClass & helper_job::kUi) != helper_job::kUi)
    return 11;
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
  if (!QueryInformationJobObject(nullptr, JobObjectExtendedLimitInformation, &li, sizeof li, nullptr) ||
      li.BasicLimitInformation.ActiveProcessLimit != 1)
    return 12;
  // (1.5) the memory a helper may take (helper_job.h)
  if (!(li.BasicLimitInformation.LimitFlags & JOB_OBJECT_LIMIT_PROCESS_MEMORY) || li.ProcessMemoryLimit != helper_job::kMemoryLimit)
    return 14;
  // and the engine works there, as the sound's helper uses it
  return read_sound_probe(log) ? 0 : 13;
}
