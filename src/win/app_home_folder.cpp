// (1.4.2, "mostrar uma pasta"; Biel, 25/11, ANDAMENTO.md sections 26 to 29) A folder of the
// person's own on the home, in place of the recents. The ··· menu's "mostrar uma pasta…" (it took
// the place of "abrir pasta") chooses it; then "mostrar Filmes" with its switch (off, the recents
// come back, the folder stays chosen); Settings' "escolher pasta…" chooses another. Dropping a
// folder on Cue still plays all of it.
//  * read on a worker at a low priority (its disk reads too), two levels down at most, with
//    ceilings for a huge folder (home_folder.h); nothing is opened to read it, only its listing
//  * pictures and where each was left only for the files the recents know (opened before, with
//    "mostrar na tela inicial" on): a file never opened gets the drawn stand-in, never a frame of its own
//  * gone (a drive away, deleted, renamed): its name, quiet, and "a pasta não está aqui"; it comes
//    back on its own (a drive arriving, the home coming back, Cue brought forward, every 15 s while
//    the home is in view)
#include "app.h"

#include "../core/i18n.h"
#include "../core/util.h"
#include "home_folder_win.h"
#include "platform.h"

struct HomeFolderJob {
  HWND hwnd;
  UINT msg;
  unsigned gen;
  std::string root;
  home_folder::Scan scan;
};

namespace {
// the list waits for the folder at the start, as it waits for the pictures already on disk
const std::string kFolderWait = std::string("\x01") + "folder";

DWORD WINAPI home_folder_worker(void* p) {
  auto* job = static_cast<HomeFolderJob*>(p);
  // (in the background: its reads give way to anything else on the disk, a film playing first)
  SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
  job->scan = home_folder::scan(job->root, list_folder_win);
  SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_END);
  if (!PostMessageW(job->hwnd, job->msg, job->gen, (LPARAM)job)) delete job;
  return 0;
}
}  // namespace

void App::read_home_folder(bool force) {
  if (!home_folder_shown()) return;
  if (home_dir_busy_) { home_dir_again_ = true; return; }  // (one at a time: the next when it answers)
  if (!force && now() - home_dir_asked_ < 5.0) return;
  home_dir_asked_ = now();
  auto* job = new HomeFolderJob{hwnd_, WM_APP_HOME_FOLDER, ++home_dir_gen_, store_.home_folder, {}};
  HANDLE th = CreateThread(nullptr, 0, home_folder_worker, job, 0, nullptr);
  if (!th) { delete job; return; }
  CloseHandle(th);
  home_dir_busy_ = true;
  // (a folder that answers at once never shows "lendo a pasta…")
  if (!home_dir_read_) SetTimer(hwnd_, T_HOME_FOLDER, 400, nullptr);
}

void App::on_home_folder(HomeFolderJob* job) {
  std::unique_ptr<HomeFolderJob> own(job);
  home_dir_busy_ = false;
  const bool current = job->gen == home_dir_gen_ && job->root == store_.home_folder;
  if (current) {
    const bool was = home_dir_read_ && home_dir_scan_.found;
    home_dir_scan_ = std::move(job->scan);
    home_dir_read_ = true;
    home_dir_slow_ = false;
    KillTimer(hwnd_, T_HOME_FOLDER);
    trace(std::string("home folder read: ") + (home_dir_scan_.found ? std::to_string(home_dir_scan_.files.size()) + " files" : "not there") +
          (home_dir_scan_.truncated ? " (a ceiling reached)" : ""));
    if (!home_dir_scan_.found) SetTimer(hwnd_, T_HOME_FOLDER, 15000, nullptr);  // (gone: looked for again while the home shows)
    if (home_folder_shown()) {
      // (back after being away: the list comes in as the recents' did, not in one jump)
      if (!was && home_dir_scan_.found && mode_ == Mode::Home && !home_.list_held(now())) home_.swap_animated(now(), &home_back_, true);
      refresh_recents(false);
      if (mode_ == Mode::Home) { InvalidateRect(hwnd_, nullptr, FALSE); ensure_anim(); }
    }
  }
  // the start: the list was waiting for the folder (and the pictures it shows)
  if (list_waits_for_.erase(kFolderWait) && list_waits_for_.empty() && home_.list_held(now())) {
    KillTimer(hwnd_, T_LIST_HOLD);
    home_.show_list(now());
    release_engine();
    if (mode_ == Mode::Home) { InvalidateRect(hwnd_, nullptr, FALSE); ensure_anim(); }
  }
  if (home_dir_again_) { home_dir_again_ = false; read_home_folder(true); }
}

void App::on_home_folder_timer() {
  KillTimer(hwnd_, T_HOME_FOLDER);
  if (!home_folder_shown()) return;
  if (home_dir_busy_ && !home_dir_read_) {
    // still reading (a network share, a drive waking up): the line says so
    home_dir_slow_ = true;
    refresh_recents(false);
    if (mode_ == Mode::Home) { InvalidateRect(hwnd_, nullptr, FALSE); ensure_anim(); }
    return;
  }
  if (home_dir_read_ && !home_dir_scan_.found) {
    // gone: looked for again only while the home is in view (else when it comes back)
    if (mode_ == Mode::Home && IsWindowVisible(hwnd_) && !IsIconic(hwnd_)) read_home_folder(true);
    SetTimer(hwnd_, T_HOME_FOLDER, 15000, nullptr);
  }
}

// "mostrar uma pasta…" (the ···) or "escolher pasta…" (Settings): Windows' folder picker (it does
// not add the folder to Windows' own recent places while "mostrar na tela inicial" is off)
void App::choose_home_folder() {
  // (1.5, 12/12) the window says what the line said: "escolher pasta" (it said "adicionar pasta")
  const std::string p = pick_folder_dialog(hwnd_, window_title_of(tr(str::home_pick_folder)));
  if (p.empty()) return;
  if (mode_ == Mode::Home) home_.swap_animated(now(), &home_back_);
  const bool same = normalize_path(p) == normalize_path(store_.home_folder);
  store_.home_folder = p;
  store_.home_folder_on = true;
  if (!same) { home_dir_read_ = false; home_dir_slow_ = false; home_dir_scan_ = {}; ++home_dir_gen_; }
  save_state();
  home_.set_size(cw_, ch_, s_);
  read_home_folder(true);
  refresh_recents(false);
  ensure_anim();
}

// the folder's × in the ···: it is let go (the recents come back; the menu stays open, its line gone)
void App::forget_home_folder() {
  if (store_.home_folder.empty()) return;
  home_.swap_animated(now(), &home_back_, true);
  store_.home_folder.clear();
  store_.home_folder_on = false;
  home_dir_read_ = false; home_dir_slow_ = false; home_dir_scan_ = {}; ++home_dir_gen_;
  KillTimer(hwnd_, T_HOME_FOLDER);
  save_state();
  home_.set_size(cw_, ch_, s_);
  refresh_recents(false);
  ensure_anim();
}

// the ···'s "recentes" or "Filmes": what the column shows (one or the other)
void App::set_home_folder_on(bool on) {
  if (store_.home_folder.empty() || store_.home_folder_on == on) return;
  home_.swap_animated(now(), &home_back_, true);
  store_.home_folder_on = on;
  save_state();
  home_.set_size(cw_, ch_, s_);
  if (on) read_home_folder(true);
  refresh_recents(false);
  ensure_anim();
}
