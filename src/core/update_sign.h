// (1.5, security) Updates signed by the author. GitHub's SHA-256 of the installer only shows that
// the file arrived whole: it comes from the same release as the file, so whoever could publish a
// release (a stolen GitHub account) could publish a matching one. From 1.5 on, an update also needs
// a signature by one of the author's own keys, kept off GitHub (tools/sign_update.py makes it;
// docs/SECURITY.md). The release carries it as a small file beside the installer
// ("Cue-Setup-1.6.exe.sig"); a release without one, or with one that does not check, is never
// installed. Portable: the check itself is Windows' (ECDSA P-256 in CNG, src/win/updater.cpp).
#pragma once
#include <array>
#include <cstdint>
#include <string>

// The author's public keys (ECDSA P-256, X then Y, big-endian): the one releases are signed with,
// and a reserve kept apart, for the day the first is lost. Either one is enough.
inline constexpr int kUpdateKeyCount = 2;
extern const std::array<uint8_t, 64> kUpdateKeys[kUpdateKeyCount];

// What is signed: the version (the tag without "v"), the installer's name as published, its
// SHA-256 (lowercase hex) and its size. Each on its own line, after a format line:
//   cue-update-v1\nversion=1.6\nasset=Cue-Setup-1.6.exe\nsha256=<64 hex>\nsize=<bytes>\n
// Empty when a part could not be signed as it is (a line break in a name, a bad hash, no size).
std::string update_message(const std::string& version, const std::string& asset, const std::string& sha256,
                           int64_t size);

// The signature file: "cue-update-v1 " then the signature (r then s, 32 bytes each, as 128
// lowercase or uppercase hex), then at most a line break. Nothing else is taken.
bool parse_update_signature(const std::string& text, std::array<uint8_t, 64>& sig);

// The largest signature file taken (it is 143 bytes)
inline constexpr int64_t kUpdateSignatureMax = 1024;
