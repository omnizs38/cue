#include "update_verify.h"

#include <windows.h>
#include <bcrypt.h>

#include <vector>

#include "../core/update_sign.h"

#ifndef BCRYPT_ECDSA_PUBLIC_P256_MAGIC
#define BCRYPT_ECDSA_PUBLIC_P256_MAGIC 0x31534345  // "ECS1"
#endif

bool sha256_of(const std::string& bytes, std::array<uint8_t, 32>& out) {
  BCRYPT_ALG_HANDLE alg = nullptr;
  BCRYPT_HASH_HANDLE h = nullptr;
  bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 &&
            BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) >= 0 &&
            BCryptHashData(h, (PUCHAR)bytes.data(), (ULONG)bytes.size(), 0) >= 0 &&
            BCryptFinishHash(h, out.data(), (ULONG)out.size(), 0) >= 0;
  if (h) BCryptDestroyHash(h);
  if (alg) BCryptCloseAlgorithmProvider(alg, 0);
  return ok;
}

bool ecdsa_p256_verify(const std::array<uint8_t, 64>& key, const std::array<uint8_t, 32>& hash,
                       const std::array<uint8_t, 64>& sig) {
  // the public key as CNG takes it: its header (magic, 32-byte coordinates), then X and Y
  std::vector<uint8_t> blob(sizeof(BCRYPT_ECCKEY_BLOB) + key.size());
  BCRYPT_ECCKEY_BLOB head{BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32};
  memcpy(blob.data(), &head, sizeof head);
  memcpy(blob.data() + sizeof head, key.data(), key.size());
  BCRYPT_ALG_HANDLE alg = nullptr;
  BCRYPT_KEY_HANDLE k = nullptr;
  bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) >= 0 &&
            BCryptImportKeyPair(alg, nullptr, BCRYPT_ECCPUBLIC_BLOB, &k, blob.data(), (ULONG)blob.size(), 0) >= 0;
  // (STATUS_SUCCESS only: STATUS_INVALID_SIGNATURE and every other answer is a no)
  if (ok) ok = BCryptVerifySignature(k, nullptr, (PUCHAR)hash.data(), (ULONG)hash.size(), (PUCHAR)sig.data(),
                                     (ULONG)sig.size(), 0) == 0;
  if (k) BCryptDestroyKey(k);
  if (alg) BCryptCloseAlgorithmProvider(alg, 0);
  return ok;
}

bool update_signature_ok(const std::string& message, const std::array<uint8_t, 64>& sig) {
  std::array<uint8_t, 32> hash{};
  if (message.empty() || !sha256_of(message, hash)) return false;
  for (const auto& key : kUpdateKeys)
    if (ecdsa_p256_verify(key, hash, sig)) return true;
  return false;
}
