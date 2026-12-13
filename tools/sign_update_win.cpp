// (1.5) The author signs an update on his own PC, with a double click: "assinar-atualizacao.exe".
// It does what tools/sign_update.py does (docs/SECURITY.md), with Windows' own cryptography (CNG),
// so nothing has to be installed: no Python, no command line.
//
//   * put it in the folder of the installer to publish (Cue-<version>-Setup.exe) and open it;
//   * it asks for the key file (the principal, cue-chave-atualizacao-principal.pem; or the reserve),
//     signs the installer's version, name, SHA-256 and size (update_message, src/core/update_sign.h),
//     checks the signature against the keys Cue carries, and writes Cue-<version>-Setup.exe.sig
//     beside the installer. A key Cue does not carry signs nothing.
//   * "--conferir" (CONFERIR-ASSINATURA.bat), or opened again with the .sig already there: it only
//     checks the .sig, as Cue's updater will, and says so. No key is asked for.
//   * "--quiet": no window (the words on the standard output, the exit code 0 when all is well), and
//     the installer and the key may be named on the command line: for scripts and tests.
//
// The key is read from the file chosen, used once and wiped from memory; it is never written,
// copied or sent anywhere. The version is the installer's name's ("Cue-1.5.1-Setup.exe": 1.5.1);
// the release's tag must be "v" + it, and the file must be published under that same name.
//
// Build (MinGW-w64): make sign-tool  ->  build/assinar-atualizacao.exe
#include <windows.h>
#include <bcrypt.h>
#include <commdlg.h>
#include <wincrypt.h>

#include <array>
#include <cstdio>
#include <string>
#include <vector>

#include "../src/core/update_sign.h"
#include "../src/win/update_verify.h"

#ifndef BCRYPT_ECDSA_PRIVATE_P256_MAGIC
#define BCRYPT_ECDSA_PRIVATE_P256_MAGIC 0x32534345  // "ECS2"
#endif

namespace {
const wchar_t* kTitle = L"Assinar a atualização do Cue";

bool g_quiet = false;  // (--quiet: no window, the words on the standard output; for scripts and tests)
void say(const std::wstring& text, UINT icon = MB_ICONINFORMATION) {
  if (!g_quiet) { MessageBoxW(nullptr, text.c_str(), kTitle, MB_OK | icon); return; }
  const int n = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), nullptr, 0, nullptr, nullptr);
  std::string s((size_t)n, '\0');
  WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), s.data(), n, nullptr, nullptr);
  std::fprintf(stdout, "%s\n", s.c_str());
  std::fflush(stdout);
}
bool ask(const std::wstring& text) {
  if (g_quiet) { say(text + L" (--quiet: sim)"); return true; }
  return MessageBoxW(nullptr, text.c_str(), kTitle, MB_YESNO | MB_ICONQUESTION) == IDYES;
}

std::wstring widen(const std::string& s) {
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  std::wstring w((size_t)n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
  return w;
}
std::string narrow(const std::wstring& w) {
  int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
  std::string s((size_t)n, '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
  return s;
}
bool read_file(const std::wstring& path, std::string& out, size_t max) {
  HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f == INVALID_HANDLE_VALUE) return false;
  LARGE_INTEGER size{};
  bool ok = GetFileSizeEx(f, &size) && size.QuadPart >= 0 && (uint64_t)size.QuadPart <= max;
  if (ok) {
    out.assign((size_t)size.QuadPart, '\0');
    size_t got = 0;
    while (ok && got < out.size()) {
      DWORD n = 0;
      ok = ReadFile(f, out.data() + got, (DWORD)std::min<size_t>(out.size() - got, 1 << 24), &n, nullptr) && n > 0;
      got += n;
    }
  }
  CloseHandle(f);
  return ok;
}
std::string hex(const uint8_t* p, size_t n) {
  static const char* d = "0123456789abcdef";
  std::string s;
  for (size_t i = 0; i < n; ++i) { s += d[p[i] >> 4]; s += d[p[i] & 15]; }
  return s;
}
std::wstring folder_of(const std::wstring& p) { const size_t c = p.find_last_of(L"\\/"); return c == std::wstring::npos ? L"." : p.substr(0, c); }
std::wstring name_of(const std::wstring& p) { const size_t c = p.find_last_of(L"\\/"); return c == std::wstring::npos ? p : p.substr(c + 1); }

// "Cue-1.5.1-Setup.exe" -> "1.5.1" ("" when the name is not an installer's)
std::string version_of(const std::wstring& name) {
  const std::string n = narrow(name);
  const std::string head = "Cue-", tail = "-Setup.exe";
  if (n.size() <= head.size() + tail.size() || n.compare(0, head.size(), head) != 0 || n.compare(n.size() - tail.size(), tail.size(), tail) != 0)
    return {};
  const std::string v = n.substr(head.size(), n.size() - head.size() - tail.size());
  for (char c : v) if (!((c >= '0' && c <= '9') || c == '.')) return {};
  return v.empty() || v.front() == '.' || v.back() == '.' ? std::string() : v;
}

// the installers in a folder (Cue-<version>-Setup.exe)
std::vector<std::wstring> installers_in(const std::wstring& dir) {
  std::vector<std::wstring> out;
  WIN32_FIND_DATAW d{};
  HANDLE h = FindFirstFileW((dir + L"\\Cue-*-Setup.exe").c_str(), &d);
  if (h == INVALID_HANDLE_VALUE) return out;
  do {
    if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !version_of(d.cFileName).empty()) out.push_back(dir + L"\\" + d.cFileName);
  } while (FindNextFileW(h, &d));
  FindClose(h);
  return out;
}

struct Facts { std::string version, name, sha, message; int64_t size = 0; };
bool facts_of(const std::wstring& installer, Facts& f) {
  std::string bytes;
  if (!read_file(installer, bytes, 512ull * 1024 * 1024)) return false;
  std::array<uint8_t, 32> h{};
  if (!sha256_of(bytes, h)) return false;
  f.name = narrow(name_of(installer));
  f.version = version_of(name_of(installer));
  f.sha = hex(h.data(), h.size());
  f.size = (int64_t)bytes.size();
  f.message = update_message(f.version, f.name, f.sha, f.size);
  return !f.message.empty();
}

// which of Cue's keys a signature checks with: 0 the principal, 1 the reserve, -1 none
int signed_by(const std::string& message, const std::array<uint8_t, 64>& sig) {
  std::array<uint8_t, 32> hash{};
  if (!sha256_of(message, hash)) return -1;
  for (int k = 0; k < kUpdateKeyCount; ++k)
    if (ecdsa_p256_verify(kUpdateKeys[k], hash, sig)) return k;
  return -1;
}
const wchar_t* key_name(int k) { return k == 0 ? L"a sua chave principal" : L"a sua chave reserva"; }

// The private number (32 bytes) of a P-256 key in a .pem file: PKCS#8 ("BEGIN PRIVATE KEY", as
// tools/sign_update.py and Python's cryptography write it) or SEC1 ("BEGIN EC PRIVATE KEY"). Both
// hold an ECPrivateKey: INTEGER 1, then the number as an OCTET STRING of 32 bytes
bool private_number(const std::string& pem, std::array<uint8_t, 32>& d) {
  const size_t b = pem.find("-----BEGIN"), e = pem.find("-----END");
  if (b == std::string::npos || e == std::string::npos || e < b) return false;
  const size_t body = pem.find('\n', b);
  if (body == std::string::npos || body > e) return false;
  std::string text = pem.substr(body + 1, e - body - 1);
  DWORD n = 0;
  if (!CryptStringToBinaryA(text.c_str(), (DWORD)text.size(), CRYPT_STRING_BASE64, nullptr, &n, nullptr, nullptr) || n == 0 || n > 4096) {
    SecureZeroMemory(text.data(), text.size());
    return false;
  }
  std::vector<uint8_t> der(n);
  bool ok = CryptStringToBinaryA(text.c_str(), (DWORD)text.size(), CRYPT_STRING_BASE64, der.data(), &n, nullptr, nullptr);
  SecureZeroMemory(text.data(), text.size());
  bool found = false;
  for (size_t i = 0; ok && i + 5 + 32 <= n; ++i)
    if (der[i] == 0x02 && der[i + 1] == 0x01 && der[i + 2] == 0x01 && der[i + 3] == 0x04 && der[i + 4] == 0x20) {
      std::copy(der.begin() + (long)i + 5, der.begin() + (long)i + 37, d.begin());
      found = true;
      break;
    }
  SecureZeroMemory(der.data(), der.size());
  return found;
}

// signs with the private number and the public half it belongs to (one of Cue's keys): the
// signature (r then s) when it checks against that key
bool sign_with(const std::array<uint8_t, 32>& d, const std::array<uint8_t, 64>& pub, const std::string& message, std::array<uint8_t, 64>& sig) {
  std::array<uint8_t, 32> hash{};
  if (!sha256_of(message, hash)) return false;
  std::vector<uint8_t> blob(sizeof(BCRYPT_ECCKEY_BLOB) + 96);
  BCRYPT_ECCKEY_BLOB head{BCRYPT_ECDSA_PRIVATE_P256_MAGIC, 32};
  memcpy(blob.data(), &head, sizeof head);
  memcpy(blob.data() + sizeof head, pub.data(), 64);
  memcpy(blob.data() + sizeof head + 64, d.data(), 32);
  BCRYPT_ALG_HANDLE alg = nullptr;
  BCRYPT_KEY_HANDLE key = nullptr;
  bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) >= 0 &&
            BCryptImportKeyPair(alg, nullptr, BCRYPT_ECCPRIVATE_BLOB, &key, blob.data(), (ULONG)blob.size(), 0) >= 0;
  SecureZeroMemory(blob.data(), blob.size());
  ULONG got = 0;
  if (ok) ok = BCryptSignHash(key, nullptr, hash.data(), (ULONG)hash.size(), sig.data(), (ULONG)sig.size(), &got, 0) >= 0 && got == 64;
  if (key) BCryptDestroyKey(key);
  if (alg) BCryptCloseAlgorithmProvider(alg, 0);
  return ok && ecdsa_p256_verify(pub, hash, sig);
}

bool write_sig(const std::wstring& path, const std::array<uint8_t, 64>& sig) {
  const std::string text = "cue-update-v1 " + hex(sig.data(), sig.size()) + "\n";
  HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f == INVALID_HANDLE_VALUE) return false;
  DWORD n = 0;
  const bool ok = WriteFile(f, text.data(), (DWORD)text.size(), &n, nullptr) && n == text.size();
  CloseHandle(f);
  return ok;
}

// the .sig beside the installer, checked as Cue's updater checks it: -2 missing, -1 does not check
int check_sig(const std::wstring& installer, const Facts& f) {
  std::string text;
  if (!read_file(installer + L".sig", text, (size_t)kUpdateSignatureMax)) return -2;
  std::array<uint8_t, 64> sig{};
  if (!parse_update_signature(text, sig)) return -1;
  return signed_by(f.message, sig);
}

std::wstring pick_key(const std::wstring& dir) {
  // a key beside the installer under the name tools/sign_update.py uses: taken without asking
  const std::wstring beside = dir + L"\\update-key.pem";
  if (GetFileAttributesW(beside.c_str()) != INVALID_FILE_ATTRIBUTES) return beside;
  wchar_t file[MAX_PATH * 4] = L"";
  OPENFILENAMEW o{};
  o.lStructSize = sizeof o;
  o.lpstrFilter = L"Chave de atualização do Cue (*.pem)\0*.pem\0\0";
  o.lpstrFile = file;
  o.nMaxFile = MAX_PATH * 4;
  o.lpstrTitle = L"Escolha a sua chave principal (cue-chave-atualizacao-principal.pem)";
  o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
  return GetOpenFileNameW(&o) ? std::wstring(file) : std::wstring();
}
}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  bool only_check = false;
  std::wstring installer, key_file;
  for (int i = 1; i < argc; ++i) {
    const std::wstring a = argv[i];
    if (a == L"--conferir" || a == L"--check") only_check = true;
    else if (a == L"--quiet") g_quiet = true;
    else if (a.size() > 4 && _wcsicmp(a.c_str() + a.size() - 4, L".pem") == 0) key_file = a;
    else if (!version_of(name_of(a)).empty()) installer = a;
  }
  LocalFree(argv);
  if (installer.empty()) {
    wchar_t self[MAX_PATH * 4] = L"";
    GetModuleFileNameW(nullptr, self, MAX_PATH * 4);
    const std::vector<std::wstring> found = installers_in(folder_of(self));
    if (found.size() != 1) {
      say(found.empty() ? L"Não achei o instalador nesta pasta.\n\nColoque este programa na mesma pasta do Cue-<versão>-Setup.exe e abra de novo."
                        : L"Há mais de um Cue-<versão>-Setup.exe nesta pasta.\n\nDeixe só o que vai ser publicado e abra de novo.",
          MB_ICONWARNING);
      return 2;
    }
    installer = found.front();
  }
  Facts f;
  if (!facts_of(installer, f)) { say(L"Não deu pra ler o instalador:\n" + installer, MB_ICONERROR); return 3; }
  const std::wstring sig_path = installer + L".sig", shown = widen(f.name), tag = L"v" + widen(f.version);
  const int had = check_sig(installer, f);
  if (only_check || had >= 0) {
    if (had >= 0) {
      say(L"Confere.\n\n" + shown + L".sig foi assinado com " + key_name(had) + L" e combina com este instalador (" +
          std::to_wstring(f.size) + L" bytes).\n\nNa release do GitHub: a tag é " + tag + L" e os dois arquivos vão juntos, com estes nomes.");
      return 0;
    }
    say(had == -2 ? L"Ainda não há assinatura: falta o " + shown + L".sig.\n\nAbra o assinar-atualizacao.exe para assinar."
                  : L"NÃO confere: o " + shown + L".sig não foi feito para este instalador (ou não é de uma chave sua).\n\nAssine de novo com o assinar-atualizacao.exe.",
        MB_ICONWARNING);
    return 1;
  }
  if (had == -1 && !ask(L"O " + shown + L".sig que está na pasta não confere com este instalador.\n\nAssinar de novo?")) return 1;
  if (key_file.empty()) key_file = pick_key(folder_of(installer));
  if (key_file.empty()) return 1;
  std::string pem;
  std::array<uint8_t, 32> d{};
  const bool read = read_file(key_file, pem, 16384) && private_number(pem, d);
  SecureZeroMemory(pem.data(), pem.size());
  if (!read) { say(L"Esse arquivo não é uma chave de atualização (.pem) que dê pra ler.", MB_ICONERROR); return 4; }
  std::array<uint8_t, 64> sig{};
  int with = -1;
  for (int k = 0; k < kUpdateKeyCount && with < 0; ++k)
    if (sign_with(d, kUpdateKeys[k], f.message, sig)) with = k;
  SecureZeroMemory(d.data(), d.size());
  if (with < 0) {
    say(L"Essa chave não é uma das duas que o Cue conhece (a principal ou a reserva).\nNada foi assinado.", MB_ICONERROR);
    return 5;
  }
  if (!write_sig(sig_path, sig) || check_sig(installer, f) != with) {
    say(L"Não deu pra gravar o " + shown + L".sig nesta pasta.", MB_ICONERROR);
    return 6;
  }
  say(L"Pronto: " + shown + L".sig, ao lado do instalador.\n\nAssinado com " + key_name(with) + L" e conferido.\n\nNa release do GitHub: a tag é " + tag +
      L"; anexe o " + shown + L" e o " + shown + L".sig juntos, com estes nomes.");
  return 0;
}
