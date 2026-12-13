// (1.5, "desempenho e usabilidade": the messages) Why a file did not open, said when it can be told
// without asking a slow disk (src/core/open_failure.h), in 8 languages; pt-BR's lines in the Cue's
// own voice ("não deu pra"); and how the app uses them.
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "../src/core/i18n.h"
#include "../src/core/open_failure.h"

static int checks = 0;
#define CHECK(x) do { assert(x); ++checks; } while (0)

static std::string read(const char* p) {
  std::ifstream f(p, std::ios::binary);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}

int main() {
  using namespace open_failure;
  // the engine does not know the format (also an empty or broken file): wherever it is
  for (Drive d : {Drive::Local, Drive::Network, Drive::Missing, Drive::Other}) CHECK(why(kUnknownFormat, d, -1) == Why::Unreadable);
  // it could not read it: a drive that is not there, a file gone from a local drive
  CHECK(why(kLoadingFailed, Drive::Missing, -1) == Why::DriveAway);
  CHECK(why(kLoadingFailed, Drive::Local, 0) == Why::Gone);
  CHECK(why(kLoadingFailed, Drive::Local, 1) == Why::Unknown);   // there, but not readable: no guess
  CHECK(why(kLoadingFailed, Drive::Network, -1) == Why::Unknown);  // the network is never asked
  CHECK(why(kLoadingFailed, Drive::Other, -1) == Why::Unknown);
  CHECK(why(-20, Drive::Local, 0) == Why::Unknown);  // any other reason: the words it had
  CHECK(why(0, Drive::Local, 0) == Why::Unknown);
  // the file is looked for only on a local drive, and only when the engine could not read it
  CHECK(look_for_file(kLoadingFailed, Drive::Local));
  CHECK(!look_for_file(kLoadingFailed, Drive::Network));
  CHECK(!look_for_file(kLoadingFailed, Drive::Missing));
  CHECK(!look_for_file(kUnknownFormat, Drive::Local));

  // every language has the three new lines, and each one says something else than "could not open"
  for (int li = 0; li < i18n::kLangCount; ++li) {
    i18n::set_language((i18n::Lang)li);
    const std::string base = tr(str::notice_open_failed);
    for (str::Id id : {str::notice_open_gone, str::notice_open_drive, str::notice_open_unreadable}) {
      const std::string t = tr(id);
      CHECK(!t.empty() && t != base);
    }
  }
  i18n::set_language(i18n::Lang::PtBR);
  // pt-BR in Cue's own voice: "não deu pra", lowercase
  CHECK(std::string(tr(str::toast_link_failed)) == "não deu pra abrir o link");
  CHECK(std::string(tr(str::toast_sync_unsure)) == "não deu pra ter certeza");
  CHECK(std::string(tr(str::notice_open_drive)) == "o disco desse arquivo não está ligado");

  // the app: the specific words only on the home's notice for a file that did not open
  const std::string app = read("src/win/app.cpp");
  CHECK(app.find("home_.show_notice(tr(open_failure_words(e->error)), now());") != std::string::npos);
  // the drive's kind from Windows, never a call that waits for a network drive
  const size_t f = app.find("str::Id App::open_failure_words(int engine_error) const {");
  CHECK(f != std::string::npos);
  const std::string body = app.substr(f, app.find("\n}\n", f) - f);
  CHECK(body.find("look_for_file(engine_error, drive) ? (GetFileAttributesW") != std::string::npos);
  CHECK(body.find("CreateFile") == std::string::npos && body.find("FindFirstFile") == std::string::npos);
  std::printf("Open failures said when they can be told (a drive away, a file gone, a file the engine does not know) and pt-BR in the Cue's voice (%d checks) passed\n", checks);
  return 0;
}
