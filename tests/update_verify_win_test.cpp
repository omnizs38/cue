// (1.5, security; Windows only) The update signature checked by Windows' own cryptography
// (src/win/update_verify.cpp): a signature made by Python's cryptography with a test key (not the
// author's) checks; one changed bit, another message or another key does not; and the author's
// keys do not accept it. Built and run by tools/test.sh under MSYS2.
#include "../src/core/update_sign.h"
#include "../src/win/update_verify.h"

#include <cassert>
#include <cstdio>
#include <string>

static std::array<uint8_t, 64> bytes64(const char* hex) {
  std::array<uint8_t, 64> out{};
  for (int i = 0; i < 64; ++i) out[i] = (uint8_t)std::stoi(std::string(hex + 2 * i, 2), nullptr, 16);
  return out;
}

int main() {
  const auto key = bytes64("6fe4e924ec094d03b4e69be6b5b467776d44a5a6f8339eaad7676991933da5221c338a350c2746664f7bcbb7af914d00af8f1947aeb9b4c08dd867ec3f787b94");
  const auto sig = bytes64("eac68ae2c8f34aaa063cea4a30b26c92fefde5df7a105afa14fd97db93a21ba6d98c8cd985ce6c07a3f5167101882dbd6099155fdefcb8060b1fb206206b3f85");
  std::array<uint8_t, 32> hash{};
  int n = 0;
  // (the message as Cue builds it: update_sign_test checks the same text)
  std::string ab;
  for (int i = 0; i < 32; ++i) ab += "ab";
  const std::string signed_text = update_message("1.6", "Cue-1.6-Setup.exe", ab, 4242);
  assert(sha256_of(signed_text, hash)); ++n;
  char hx[65];
  for (int i = 0; i < 32; ++i) std::snprintf(hx + 2 * i, 3, "%02x", hash[i]);
  assert(std::string(hx, 64) == "ae16600a3b155343d19be258eabbb90270ae6fe9e961fcf5003e430eb8624f19"); ++n;
  assert(ecdsa_p256_verify(key, hash, sig)); ++n;
  for (int bit : {0, 7, 255, 511}) {
    auto bad = sig;
    bad[bit / 8] ^= (uint8_t)(1 << (bit % 8));
    assert(!ecdsa_p256_verify(key, hash, bad));
  }
  ++n;
  auto other = hash;
  other[31] ^= 1;
  assert(!ecdsa_p256_verify(key, other, sig)); ++n;
  for (const auto& author : kUpdateKeys) assert(!ecdsa_p256_verify(author, hash, sig));
  assert(!update_signature_ok(signed_text, sig) && !update_signature_ok("", sig)); ++n;
  auto wrong_key = key;
  wrong_key[63] ^= 1;  // (not on the curve: the import refuses it)
  assert(!ecdsa_p256_verify(wrong_key, hash, sig)); ++n;
  std::printf("Update signatures through Windows' CNG: a good one checks, a changed bit, hash or key does not (%d checks) passed\n", n);
}
