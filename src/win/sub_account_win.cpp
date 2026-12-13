#include "sub_account_win.h"

#include <wincred.h>

#include <ctime>

#include "platform.h"

namespace sub_account_win {

static const wchar_t* kTarget = L"tinypeep.Cue/OpenSubtitles";

void wipe(std::wstring& s) {
  if (!s.empty()) SecureZeroMemory(s.data(), s.size() * sizeof(wchar_t));
  s.clear();
  s.shrink_to_fit();
}

bool save(const sub_account::Session& s) {
  std::string blob = sub_account::serialize(s);
  if (blob.empty() || blob.size() > CRED_MAX_CREDENTIAL_BLOB_SIZE) {
    sub_account::wipe(blob);
    return false;  // (too long for the vault: the session lives only while Cue is open)
  }
  const std::wstring user = s.user.empty() || s.user.size() > sub_account::kMaxName ? L"OpenSubtitles.com" : widen(s.user);
  CREDENTIALW c{};
  c.Type = CRED_TYPE_GENERIC;
  c.TargetName = (LPWSTR)kTarget;
  c.UserName = (LPWSTR)user.c_str();
  c.CredentialBlobSize = (DWORD)blob.size();
  c.CredentialBlob = (LPBYTE)blob.data();
  c.Persist = CRED_PERSIST_LOCAL_MACHINE;  // (this PC only: never copied with a roaming profile)
  const bool ok = CredWriteW(&c, 0) != FALSE;
  sub_account::wipe(blob);
  return ok;
}

std::optional<sub_account::Session> load() {
  PCREDENTIALW c = nullptr;
  if (!CredReadW(kTarget, CRED_TYPE_GENERIC, 0, &c) || !c) return std::nullopt;
  std::string blob, user;
  if (c->CredentialBlob && c->CredentialBlobSize > 0 && c->CredentialBlobSize <= CRED_MAX_CREDENTIAL_BLOB_SIZE)
    blob.assign((const char*)c->CredentialBlob, c->CredentialBlobSize);
  if (c->CredentialBlob) SecureZeroMemory(c->CredentialBlob, c->CredentialBlobSize);
  if (c->UserName && wcsnlen(c->UserName, 256) < 256 && std::wstring(c->UserName) != L"OpenSubtitles.com") user = narrow(c->UserName);
  CredFree(c);
  auto s = sub_account::deserialize(blob);
  sub_account::wipe(blob);
  if (!s || sub_account::expired(*s, (int64_t)std::time(nullptr))) {
    forget();  // (broken, or no longer good: nothing kept that would only fail)
    return std::nullopt;
  }
  s->user = user;
  return s;
}

void forget() { CredDeleteW(kTarget, CRED_TYPE_GENERIC, 0); }

std::string clipboard_line(HWND owner) {
  if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !OpenClipboard(owner)) return {};
  std::wstring text;
  if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
    if (const wchar_t* p = (const wchar_t*)GlobalLock(h)) {
      const size_t n = wcsnlen(p, GlobalSize(h) / sizeof(wchar_t));
      size_t end = 0;
      while (end < n && end < 1024 && p[end] != L'\r' && p[end] != L'\n') ++end;
      text.assign(p, end);
      GlobalUnlock(h);
    }
  }
  CloseClipboard();
  std::string out = narrow(text);
  wipe(text);
  return out;
}

}  // namespace sub_account_win
