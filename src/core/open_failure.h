#pragma once

// (1.5, Biel: "mensagens de erro: se estão claras") Why a file did not open, when it can be told
// at once and without asking a slow disk: the engine's own reason (a format it does not know, a
// file it could not read) and the drive's kind (Windows knows it without the disk). A file on this
// PC's disks or a drive of its own is looked for (the engine has just read that disk: it is awake);
// on the network nothing is asked (a share that dropped can take many seconds to answer), and
// what cannot be told keeps the words it had: "não deu pra abrir".
namespace open_failure {

enum class Why { Unknown, Gone, DriveAway, Unreadable };
enum class Drive { Local, Network, Missing, Other };  // Local: a fixed or removable disk (a pen drive)

// the engine's codes (mpv/client.h: MPV_ERROR_LOADING_FAILED, MPV_ERROR_UNKNOWN_FORMAT)
constexpr int kLoadingFailed = -13, kUnknownFormat = -17;

// file_there: only asked for on a local drive (-1 not asked, 0 not there, 1 there)
inline Why why(int engine_error, Drive drive, int file_there) {
  if (engine_error == kUnknownFormat) return Why::Unreadable;  // (an empty or broken file too: the engine reads it, it is not a film)
  if (engine_error != kLoadingFailed) return Why::Unknown;
  if (drive == Drive::Missing) return Why::DriveAway;           // (a pen drive pulled out, an external disk off)
  if (drive == Drive::Local && file_there == 0) return Why::Gone;
  return Why::Unknown;
}

// should the file itself be looked for? only on a local drive, and only for a loading failure
inline bool look_for_file(int engine_error, Drive drive) { return engine_error == kLoadingFailed && drive == Drive::Local; }

}  // namespace open_failure
