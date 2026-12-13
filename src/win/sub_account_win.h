// (1.5) Subtitles online, the person's own OpenSubtitles account: what Windows keeps for it.
// sub_account.h has the rules and why.
//
//  * save()/load()/forget(): the session (never the password) in Windows' Credential Manager, a
//    generic credential for this user on this PC only (not roaming), which the person can also see
//    and remove in Windows' own "Credential Manager"; its name kept as the credential's user
//  * clipboard_line(): a paste into the account's fields, its first line only
#pragma once
#include <windows.h>

#include <optional>
#include <string>

#include "../core/sub_account.h"

namespace sub_account_win {

bool save(const sub_account::Session& s);
std::optional<sub_account::Session> load();  // an expired one is forgotten here
void forget();

// the clipboard's text, its first line (a password copied with a line break still works), at most
// 1024 characters, as UTF-8; empty when there is none. The caller wipes it (sub_account::wipe)
std::string clipboard_line(HWND owner);

void wipe(std::wstring& s);  // SecureZeroMemory, then empty

}  // namespace sub_account_win
