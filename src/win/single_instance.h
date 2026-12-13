#pragma once
#include <windows.h>

#include <string>
#include <vector>

// Kept separate from the engine: a forwarded launch never loads mpv.
class SingleInstance {
 public:
  enum class Result { Primary, Separate, Forwarded, Error };
  static constexpr wchar_t kSeparateWindowProp[] = L"tinyoffice.Cue.separate";
  ~SingleInstance();
  SingleInstance() = default;
  SingleInstance(const SingleInstance&) = delete;
  SingleInstance& operator=(const SingleInstance&) = delete;
  Result route(const std::vector<std::string>& args, bool open_in_new_window);
  static bool decode(const COPYDATASTRUCT* data, std::vector<std::string>& files);
  // Leaving: a Cue started now becomes the new first one at once, instead of waiting for this
  // process to finish ending (call on the thread that took it).
  void release();

 private:
  HANDLE mutex_ = nullptr;
  bool owned_ = false;
};
