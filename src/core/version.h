// The one place the version lives. res/cue.rc, the installer and the update check read it.
#pragma once
#include "build_identity.h"
#define CUE_VERSION_MAJOR 1
#define CUE_VERSION_MINOR 5
#define CUE_VERSION_PATCH 0
#define CUE_VERSION "1.5"
#define CUE_VERSION_SHORT "1.5"
// The version whose news the home shows: a fix release (1.2.1, 1.2.3) does not bring them back;
// 1.3 has its own (the mini player, controls that fit any window). 1.4 is about speed and
// battery, nothing new to show on the home, so it keeps 1.3's. 1.4.2 has its own (Biel, 26/11):
// the subtitles on time, a folder on the home, the history in the person's hands.
// 1.5 has its own (Biel, 5/12): subtitles found online, the balanced volume, the next episode by itself.
#define CUE_NEWS_VERSION "1.5"
// Releases are published on GitHub. The update check reads the latest release of this repo.
#define CUE_UPDATE_REPO "tinypeep/cue"
// The project's contact address, shown in About (mailto: link, copied when no mail app answers).
#define CUE_CONTACT_EMAIL "tinypeepstudio@gmail.com"
// (1.5, 12/12) what the program's details say (Explorer's "Detalhes", an antivirus' report): who
// made it and where its code is (res/cue.rc, installer/setup.rc)
#define CUE_LEGAL_COPYRIGHT "Copyright (C) 2026 Gabriel Benzoni. GPL-3.0-or-later."
#define CUE_SOURCE_URL "https://github.com/" CUE_UPDATE_REPO
