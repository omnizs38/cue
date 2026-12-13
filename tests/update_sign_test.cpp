// (1.5, security) Updates signed by the author (src/core/update_sign.h): what is signed, the
// signature file, and the release's signature found beside its installer. The signature check
// itself is Windows' (update_verify_win_test on Windows; tests/update_sign_test.py checks the same
// message, the keys and a signature made with Python's cryptography).
#include "../src/core/release.h"
#include "../src/core/update_sign.h"

#include <cassert>
#include <cstdio>
#include <set>
#include <string>

int main() {
  int n = 0;
  const std::string sha(64, 'a');
  // what is signed: the version, the name, the hash, the size, each on a line (the same bytes
  // tools/sign_update.py signs; tests/update_sign_test.py holds this text too)
  {
    std::string ab;
    for (int i = 0; i < 32; ++i) ab += "ab";
    assert(update_message("1.6", "Cue-1.6-Setup.exe", ab, 4242) ==
           "cue-update-v1\nversion=1.6\nasset=Cue-1.6-Setup.exe\nsha256=" + ab + "\nsize=4242\n");
  }
  ++n;
  // nothing that could be read two ways: no line breaks or control characters, a full lowercase hash, a size
  for (const char* v : {"", "1.6\nasset=x", "1.6\r", "1.\x01"}) assert(update_message(v, "a.exe", sha, 1).empty());
  for (const char* a : {"", "a\n.exe", "a\x7f"}) assert(update_message("1.6", a, sha, 1).empty());
  for (const std::string& h : {std::string(63, 'a'), std::string(65, 'a'), std::string(64, 'A'), std::string(63, 'a') + "g"})
    assert(update_message("1.6", "a.exe", h, 1).empty());
  assert(update_message("1.6", "a.exe", sha, 0).empty() && update_message("1.6", "a.exe", sha, -5).empty());
  assert(update_message("1.6", std::string(261, 'x'), sha, 1).empty());
  ++n;
  // the signature file
  std::array<uint8_t, 64> sig{};
  const std::string hex = "00ff" + std::string(120, '1') + "AbCd";
  assert(parse_update_signature("cue-update-v1 " + hex + "\n", sig) && sig[0] == 0 && sig[1] == 0xff && sig[2] == 0x11 &&
         sig[62] == 0xab && sig[63] == 0xcd);
  assert(parse_update_signature("cue-update-v1 " + hex, sig) && parse_update_signature("cue-update-v1 " + hex + "\r\n", sig));
  ++n;
  for (const std::string& bad : {std::string(), hex, "cue-update-v2 " + hex, "cue-update-v1  " + hex, "cue-update-v1 " + hex + "00",
                                 "cue-update-v1 " + hex.substr(2), "cue-update-v1 " + hex + "\n\n", "cue-update-v1 " + hex + " ",
                                 "cue-update-v1 " + hex.substr(0, 127) + "g", "Cue-update-v1 " + hex})
    assert(!parse_update_signature(bad, sig));
  ++n;
  // the release: the signature is the file named as the installer plus ".sig", over https, small
  auto rel = [](const std::string& extra) {
    return R"({"tag_name":"v1.6","assets":[{"name":"Cue-1.6-Setup.exe","browser_download_url":"https://github.com/a/b/releases/download/v1.6/Cue-1.6-Setup.exe","size":5000000,"digest":"sha256:)" +
           std::string(64, 'c') + R"("})" + extra + "]}";
  };
  ReleaseInfo r;
  assert(parse_release(rel(R"(,{"name":"Cue-1.6-Setup.exe.sig","browser_download_url":"https://github.com/a/b/releases/download/v1.6/Cue-1.6-Setup.exe.sig","size":143})"), r));
  assert(r.sig_url == "https://github.com/a/b/releases/download/v1.6/Cue-1.6-Setup.exe.sig" && r.version == "1.6");
  ++n;
  for (const char* extra : {"", R"(,{"name":"Cue-1.6-Setup.exe.sha256","browser_download_url":"https://x/y","size":90})",
                            R"(,{"name":"cue-1.6-setup.exe.sig","browser_download_url":"https://x/y","size":143})",
                            R"(,{"name":"Cue-1.6-Setup.exe.sig","browser_download_url":"http://x/y","size":143})",
                            R"(,{"name":"Cue-1.6-Setup.exe.sig","browser_download_url":"https://x/y","size":5000})",
                            R"(,{"name":"Cue-1.6-Setup.exe.sig","browser_download_url":"https://x/y","size":0})",
                            R"(,{"name":"Cue-1.6-Setup.exe.sig","browser_download_url":"https://x/y"})"}) {
    ReleaseInfo q;
    assert(parse_release(rel(extra), q) && q.sig_url.empty());  // (found, but not offered: updater.cpp)
  }
  ++n;
  // the author's two keys: different, and real coordinates (the curve itself: update_sign_test.py)
  std::set<std::array<uint8_t, 64>> keys(kUpdateKeys, kUpdateKeys + kUpdateKeyCount);
  assert(kUpdateKeyCount == 2 && keys.size() == 2);
  for (const auto& k : kUpdateKeys) {
    int zeros = 0;
    for (uint8_t b : k) zeros += b == 0;
    assert(zeros < 8);
  }
  ++n;
  std::printf("Updates signed by the author: the message, the signature file, the release's .sig, the two keys (%d checks) passed\n", n);
}
