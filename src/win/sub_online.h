// (1.5) Subtitles found online: the network and the disk half (sub_fetch.h is the portable one).
// Everything runs on a thread of its own and answers the window with a message; nothing here
// touches the engine or the interface. Only a build that has the service's key can look: the key
// comes from the build (osdb.key beside the Makefile, kept out of the repository), never from a
// file the person or anyone else could change.
#pragma once
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

#include "../core/sub_account.h"
#include "../core/online_flow.h"
#include "../core/sub_fetch.h"

namespace sub_online {

bool available();  // this build has the service's key

// (Busy, 1.5: the service answered but asked to wait past the waits (429), or was down (5xx): said
// as "OpenSubtitles is busy", not as the person's connection; online_flow.h)
using Status = online_flow::Status;

// (1.5, 6/12) the look (gen) whose answers are still wanted: a newer look, another film or Cue
// closing (~0) moves it on; what is not sent yet is then never sent (no download spent for nothing)
void want(uint64_t gen);

struct Found {             // a search's answer (WM_APP_ONLINE, wParam 0)
  uint64_t gen = 0;        // the App's look this answers (a newer one makes it stale)
  Status status = Status::Ok;
  std::vector<sub_fetch::Candidate> list;  // ranked, best first
  std::string failure;     // (1.5, 6/12) what went wrong and where, for cue.log (online_flow::Failure)
  bool cancelled = false;  // not looked for: no longer wanted
};
struct Got {               // a version fetched and written (WM_APP_ONLINE, wParam 1)
  uint64_t gen = 0;
  size_t index = 0;        // in Found::list
  Status status = Status::Ok;
  std::wstring path;       // where it was written (Cue's own folder, sub_store.h)
  int remaining = -1;      // downloads left today, as the service says
  bool account_refused = false;  // the person's session no longer taken (401): forget it, ask again
  std::string failure;           // (1.5, 6/12) what went wrong and where, for cue.log
  bool cancelled = false;        // not asked for: no longer wanted (nothing spent)
};
struct LoggedIn {          // the login's answer (WM_APP_ONLINE, wParam 2)
  uint64_t gen = 0;
  sub_account::Login result = sub_account::Login::Failed;
  sub_account::Session session;  // with Ok
  int http = 0;                  // (1.5, 5/12) the service's answer code, for cue.log (0: no answer)
  int error = 0;                 // (1.5, 6/12) the network's own code when there was no answer
};

// film: the file on this PC; lang: Cue's language ("pt-BR"). By hash first; nothing matching it,
// by the name (its title, year, season and episode)
void search_async(HWND hwnd, UINT msg, uint64_t gen, const std::wstring& film, const std::string& lang);
// one version: its link, the file (taken only as text, sub_fetch::accept), written under Cue's name
// in Cue's own folder (sub_store.h): store_dir is the film's name's folder there, the film's size's
// folder made under it. account: the person's session (sub_account), or none: the app's 5 a day
void fetch_async(HWND hwnd, UINT msg, uint64_t gen, size_t index, int64_t file_id, const std::wstring& film,
                 const std::string& lang, const std::wstring& store_dir, sub_account::Session account = {});

// the person's own account, as sub_account.h says: the name and password from the account's page
// (UTF-8); the password is taken (the caller's copy left empty) and wiped once sent. One login a
// second, never through a redirect
void login_async(HWND hwnd, UINT msg, uint64_t gen, const std::string& user, std::string& password);
// signing out: the service told to end the session (the app forgets it first, whatever this does)
void logout_async(sub_account::Session s);

}  // namespace sub_online
