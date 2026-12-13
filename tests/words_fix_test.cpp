// (1.5, 12/12, Biel's PC) Words:
//  * Portuguese says "quadro", not "frame": "salvar quadro" in the picture's menu, "quadro salvo",
//    and the installer's line (the shortcut sheet already said "quadro anterior / próximo"; Spanish
//    says "fotograma", the others their own word).
//  * "escolher pasta…" opens a window called "escolher pasta" (it said "adicionar pasta", the
//    list's "+ pasta"), in every language.
//  * German: "intelligent" beside "volume equilibrado" (it said "smart"), and "Über Cue" / "Über
//    diese Datei" with a capital, as the other lines of their menus.
#include "../src/core/i18n.h"
#include "../src/core/util.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

int main() {
  using i18n::Lang;
  int n = 0;
  i18n::set_language(Lang::PtBR);
  assert(i18n::tr(str::ctx_save_frame) == std::string("salvar quadro"));
  assert(i18n::tr(str::toast_frame_saved) == std::string("quadro salvo"));
  assert(i18n::tr(str::toast_frame_failed) == std::string("não deu pra salvar o quadro"));
  assert(i18n::tr(str::setup_frames_kept) == std::string("quadros salvos não são apagados")); ++n;
  {  // no "frame" left in what Portuguese shows
    std::ifstream f("i18n/pt-BR.json");
    std::string line;
    while (std::getline(f, line)) {
      const size_t colon = line.find("\": \"");
      if (colon != std::string::npos) assert(line.find("frame", colon) == std::string::npos);
    }
    ++n;
  }
  assert(window_title_of("escolher pasta\xE2\x80\xA6") == "escolher pasta" && window_title_of("open...") == "open" &&
         window_title_of("adicionar pasta") == "adicionar pasta"); ++n;
  for (int l = 0; l < i18n::kLangCount; ++l) {
    i18n::set_language((Lang)l);
    const std::string title = window_title_of(i18n::tr(str::home_pick_folder));
    assert(!title.empty() && title != i18n::tr(str::remote_add_folder));
    assert(title.find("\xE2\x80\xA6") == std::string::npos && title.find("...") == std::string::npos);
  }
  ++n;
  {
    std::ifstream f("src/win/app_home_folder.cpp");
    std::stringstream s; s << f.rdbuf();
    assert(s.str().find("pick_folder_dialog(hwnd_, window_title_of(tr(str::home_pick_folder)))") != std::string::npos); ++n;
  }
  i18n::set_language(Lang::De);
  assert(i18n::tr(str::even_smart) == std::string("intelligent"));
  assert(i18n::tr(str::more_about) == std::string("Über Cue"));
  assert(i18n::tr(str::ctx_file_info) == std::string("Über diese Datei") && i18n::tr(str::info_title) == std::string("Über diese Datei")); ++n;
  i18n::set_language(Lang::PtBR);
  std::printf("Words: \"quadro\" in Portuguese, the folder window named as its line, German's \"intelligent\" and \"Über\" (%d checks) passed\n", n);
}
