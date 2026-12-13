// Linked into the Windows-only tests by tools/build_windows_tests.sh: a failed assert ends the test
// with its message in the console and exit code 3, without Windows' "stopped working" window (the
// runner, rodar-testes-windows.bat, goes on to the next test and says which failed).
#include <windows.h>
#include <csignal>
#include <cstdlib>

namespace {
const int quiet = [] {
  // assert() writes its message, then abort() raises SIGABRT: ending here keeps the crash report away
  std::signal(SIGABRT, [](int) { std::_Exit(3); });
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
  return 0;
}();
}  // namespace
