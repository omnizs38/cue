// (1.5, security; src/core/update_sign.h) The author's signature of an update, checked with
// Windows' own cryptography (CNG: SHA-256 and ECDSA on the P-256 curve).
#pragma once
#include <array>
#include <cstdint>
#include <string>

// SHA-256 of the bytes (false when Windows could not make it)
bool sha256_of(const std::string& bytes, std::array<uint8_t, 32>& out);
// One key (X then Y), one hash, one signature (r then s): true only when it checks
bool ecdsa_p256_verify(const std::array<uint8_t, 64>& key, const std::array<uint8_t, 32>& hash,
                       const std::array<uint8_t, 64>& sig);
// The message (update_message) signed by one of the author's keys (kUpdateKeys)
bool update_signature_ok(const std::string& message, const std::array<uint8_t, 64>& sig);
