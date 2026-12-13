// (1.5, security) The subtitle service's key as Cue.exe carries it: mixed with a pad by the Makefile
// (OSDB_HEX), so it is not plain text in the file; undone here, once, when it is used. It keeps the
// key out of casual reach (a look at the file's text), not from someone set on finding it.
#pragma once
#include <string>

inline std::string unpad_key(const std::string& hex) {
  static const char pad[] = "cue.tinypeep.1.5";
  std::string out;
  for (size_t i = 0; i + 1 < hex.size(); i += 2) {
    auto nib = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    const int hi = nib(hex[i]), lo = nib(hex[i + 1]);
    if (hi < 0 || lo < 0) return {};
    const size_t n = i / 2;
    out += (char)((hi << 4 | lo) ^ pad[n % (sizeof pad - 1)] ^ (int)(n * 37 & 255));
  }
  return out;
}
