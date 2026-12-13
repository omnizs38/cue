#pragma once
#include <windows.h>
#include "../core/ui_scale.h"
#include "../core/file_io.h"
#include <ole2.h>
#include <shellapi.h>

#include <functional>
#include <string>
#include <vector>

std::wstring widen(const std::string& s);
std::string narrow(const std::wstring& s);
std::wstring exe_dir();
std::wstring data_dir();  // %APPDATA%\tinypeep\Cue (the old tinyoffice\Cue until it is moved)
// A suffix for files produced by helpers of one Cue process, including when several run at once.
inline std::wstring process_file_suffix() {
  static const std::wstring suffix = [] {
    FILETIME created{}, exit{}, kernel{}, user{};
    GetProcessTimes(GetCurrentProcess(), &created, &exit, &kernel, &user);
    return L"-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
           std::to_wstring((uint64_t(created.dwHighDateTime) << 32) | created.dwLowDateTime);
  }();
  return suffix;
}
bool migrate_data_dir();  // the running Cue moves the old folder once (false: not this time)
// The names of the files (not folders) directly in `dir`, at most `max`, read in one pass with
// the attributes Windows already returns (no per-file look-up: a Downloads folder of thousands
// of files lists in a few milliseconds).
std::vector<std::wstring> folder_files(const std::wstring& dir, size_t max);
// A file on an external drive (USB, FireWire, an SD card; a pen drive or an external hard disk):
// slower to answer than the PC's own disks, and an external hard disk falls asleep when it is not
// read for a while (it then takes seconds to wake). Asked of the drive's description once per drive
// letter (the device, not the disk: never wakes it). False for the PC's own disks, the network, and
// anything not on a drive letter.
bool on_external_drive(const std::string& path);
void forget_drive_kinds();  // a drive came or went (WM_DEVICECHANGE): each letter is asked again

enum class DialogKind { Video, Subtitle, Audio };
std::vector<std::string> open_file_dialog(HWND owner, DialogKind kind);
// as_text: a path copied as text (one line), not yet known to be a file (the caller asks, off the window's thread)
std::vector<std::string> clipboard_files(HWND owner, bool* as_text = nullptr);
void show_in_folder(const std::wstring& file);  // Explorer opens its folder with the file selected (never blocks)
// the remote's shared folders: pick one, name one the way Explorer does ("Vídeos"), and the
// usual places (Videos, Downloads, Desktop) wherever this person keeps them
bool remote_path_allowed(const std::string& root, const std::string& path);
// title: the window's own (empty: "adicionar pasta", the list's and the phone's "+ pasta")
std::string pick_folder_dialog(HWND owner, const std::string& title = {});
// (1.4.2, "mostrar na tela inicial" off) Windows' dialogs keep what was chosen in Windows' own recent
// items (Quick Access) unless told not to: false tells them, for every dialog from now on
void dialogs_add_to_recent(bool on);
std::string folder_display_name(const std::string& path);
std::vector<std::string> default_media_folders();  // Videos, Music, Downloads, Desktop ("" when unknown)
bool register_open_with(std::string* err);  // HKCU only, never steals defaults
void refresh_open_with();  // refresh stale name/path once; no writes when already current

// The art-px scale actually used: DPI first, then the window decides the in-between cases.
// Choices: -1 small, 0 default, 2 medium (half step), 1 large.
// ui_scale lives in core/ui_scale.h so all DPI/size combinations are testable.
bool system_reduce_motion();
bool system_window_animation();  // minimize/restore animated by Windows
bool system_high_contrast();

// OLE drop target for the home. Reports position while dragging so the eyes can follow.
class DropTarget : public IDropTarget {
 public:
  std::function<void(bool has_files, POINT client)> on_enter;
  std::function<void(POINT client)> on_over;
  std::function<void()> on_leave;
  std::function<void(const std::vector<std::string>&)> on_drop;
  bool dropping = false;  // true while on_leave runs as part of a drop (files are about to arrive)
  explicit DropTarget(HWND h) : hwnd_(h) {}
  virtual ~DropTarget() = default;

  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override;
  ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref_); }
  ULONG STDMETHODCALLTYPE Release() override;
  HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD keys, POINTL pt, DWORD* effect) override;
  HRESULT STDMETHODCALLTYPE DragOver(DWORD keys, POINTL pt, DWORD* effect) override;
  HRESULT STDMETHODCALLTYPE DragLeave() override;
  HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD keys, POINTL pt, DWORD* effect) override;

 private:
  HWND hwnd_;
  LONG ref_ = 1;
  bool ok_ = false;
  POINT to_client(POINTL pt) const;
};

std::vector<std::string> files_from_hdrop(HDROP drop);
