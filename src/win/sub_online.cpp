#include "../core/key_pad.h"
#include "sub_online.h"

#include <winhttp.h>

#include <algorithm>
#include <filesystem>
#include <atomic>
#include <memory>

#include "../core/detached_thread.h"

#include "../core/file_io.h"
#include "../core/sub_net.h"
#include "../core/sub_store.h"
#include "platform.h"
#include "sub_account_win.h"

#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3 0x00002000
#endif

#ifndef CUE_OSDB_KEY_HEX
#define CUE_OSDB_KEY_HEX ""
#endif

namespace sub_online {

namespace fs = std::filesystem;
using sub_fetch::Candidate;

// (1.5, security; Makefile, key_pad.h) the key, mixed with a pad in the file, undone once
// (1.5, 6/12: never destroyed, as the pacers below: a search still on its way while Cue closes must
// not meet them gone)
static const char* key() {
  static const std::string* k = new std::string(unpad_key(CUE_OSDB_KEY_HEX));
  return k->c_str();
}
bool available() { return key()[0] != 0; }

static const char* kHost = "api.opensubtitles.com";

using online_flow::Reply;

// (1.5, 6/12) the answer still wanted: a newer look, another film or Cue closing moves it on, and a
// request not sent yet is then never sent (online_flow.h)
static std::atomic<uint64_t> g_wanted{0};
void want(uint64_t gen) { g_wanted.store(gen); }
static bool unwanted(uint64_t gen) { return g_wanted.load() != gen; }

// how long one request may take in all, its answer included (each step has its own time too):
// a service that answers a byte at a time never holds a page in "procurando…"
static constexpr ULONGLONG kApiDeadlineMs = 30000, kFileDeadlineMs = 45000;

static std::wstring header_of(HINTERNET req, DWORD which) {
  DWORD size = 0;
  WinHttpQueryHeaders(req, which, WINHTTP_HEADER_NAME_BY_INDEX, WINHTTP_NO_OUTPUT_BUFFER, &size, WINHTTP_NO_HEADER_INDEX);
  if (size == 0 || size >= 8192) return {};
  std::wstring v(size / sizeof(wchar_t) + 1, L'\0');
  if (!WinHttpQueryHeaders(req, which, WINHTTP_HEADER_NAME_BY_INDEX, v.data(), &size, WINHTTP_NO_HEADER_INDEX)) return {};
  v.resize(size / sizeof(wchar_t));
  return v;
}

// One request over https, no redirects followed (call() decides where it may go), the answer
// cut at max_bytes (over it: too_big, and nothing kept)
static Reply request(const wchar_t* method, const std::wstring& host, const std::wstring& path, const std::wstring& headers,
                     const std::string& body, size_t max_bytes, ULONGLONG deadline_ms) {
  Reply r;
  const ULONGLONG t0 = GetTickCount64();
  const std::wstring agent = widen(sub_net::user_agent());  // "Cue v1.5" (the service asks every app to name itself)
  HINTERNET ses = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!ses) ses = WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!ses) return r;
  WinHttpSetTimeouts(ses, 8000, 8000, 15000, 20000);
  // TLS 1.2 or newer only (a Windows 10 too old for 1.3 takes 1.2 alone); the certificate is always
  // checked by WinHTTP (nothing here ever turns that off)
  DWORD tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
  if (!WinHttpSetOption(ses, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls)) {
    tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
    WinHttpSetOption(ses, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls);
  }
  DWORD never = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
  WinHttpSetOption(ses, WINHTTP_OPTION_REDIRECT_POLICY, &never, sizeof never);
  HINTERNET con = WinHttpConnect(ses, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
  HINTERNET req = con ? WinHttpOpenRequest(con, method, path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                           WINHTTP_FLAG_SECURE)
                      : nullptr;
  const bool sent = req && WinHttpSendRequest(req, headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(), (DWORD)-1,
                                              body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)body.data(), (DWORD)body.size(),
                                              (DWORD)body.size(), 0);
  if (!sent) r.error = (int)GetLastError();
  if (sent && !WinHttpReceiveResponse(req, nullptr)) {
    // (1.5, 6/12) asked, and no answer in time: the service is slow, not the person's connection
    r.error = (int)GetLastError();
    r.timed_out = r.error == ERROR_WINHTTP_TIMEOUT;
  } else if (sent) {
    r.sent = true;
    DWORD status = 0, size = sizeof status;
    WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size,
                        WINHTTP_NO_HEADER_INDEX);
    r.status = (int)status;
    r.location = narrow(header_of(req, WINHTTP_QUERY_LOCATION));
    r.retry_after = narrow(header_of(req, WINHTTP_QUERY_RETRY_AFTER));
    std::string buf(16 * 1024, '\0');
    // (1.5, 8/12) a small answer (the api's, at most 64 KB: a login's holds the session's token) gets
    // its whole room at once, so it never grows and leaves an earlier copy in freed memory; what
    // is read and what is dropped are wiped
    if (max_bytes <= 64 * 1024) r.body.reserve(max_bytes);
    for (;;) {
      DWORD got = 0;
      // (cut in the middle: the network went, or the service stopped answering; never half a file)
      if (!WinHttpReadData(req, buf.data(), (DWORD)buf.size(), &got)) {
        r.error = (int)GetLastError();
        r.timed_out = r.error == ERROR_WINHTTP_TIMEOUT;
        r.sent = false;
        sub_account::wipe(r.body);
        break;
      }
      if (got == 0) break;
      if (r.body.size() + got > max_bytes) { r.too_big = true; sub_account::wipe(r.body); break; }
      r.body.append(buf.data(), got);
      if (GetTickCount64() - t0 > deadline_ms) {  // (the whole request took too long: given up)
        r.sent = false;
        r.timed_out = true;
        sub_account::wipe(r.body);
        break;
      }
    }
    SecureZeroMemory(buf.data(), buf.size());
  }
  if (req) WinHttpCloseHandle(req);
  if (con) WinHttpCloseHandle(con);
  WinHttpCloseHandle(ses);
  return r;
}

// the key goes with every request, the api's and the file's (all to the service's own hosts); a
// session's token only where given (a download, signing out)
static std::wstring headers_for(bool api, bool json_body, const std::string& auth) {
  // (1.5, 8/12) its room taken once; the session's line (letters, digits and "-_.+/=" only:
  // token_ok) written into it a character at a time, never through a copy left in freed memory
  std::wstring h;
  h.reserve(256 + auth.size());
  h += L"Api-Key: ";
  h += widen(key());
  h += L"\r\n";
  if (api) h += L"Accept: application/json\r\n";
  if (api && json_body) h += L"Content-Type: application/json\r\n";
  if (!auth.empty()) {
    for (unsigned char c : auth) h += (wchar_t)c;
    h += L"\r\n";
  }
  return h;
}

using online_flow::status_of;

// One request to the service, as its terms ask (1/12): paced with every other request of the app
// (5 a second), asked again when it says to wait (429: its Retry-After, or 1, 2 and 4 s) or is busy
// (5xx: once, after 1.5 s), redirects followed up to three times, https, only to its own hosts
// (sub_net::run). A redirect elsewhere stops it: sent, status 0
// auth: a session's "Authorization" line, sent only to the host this call starts at (a redirect to
// another of the service's hosts goes without it). max_redirects 0: none followed (the login)
static sub_net::Pacer& app_pacer() {
  static sub_net::Pacer* pacer = new sub_net::Pacer;  // (one for the whole app: a search, a download and a login share it)
  return *pacer;
}
static Reply call(const char* method, const sub_net::Url& url, bool api, const std::string& body, size_t max_bytes,
                  const std::string& auth = {}, int max_redirects = sub_net::kMaxRedirects) {
  const ULONGLONG deadline = api ? kApiDeadlineMs : kFileDeadlineMs;
  return sub_net::run<Reply>(
      method, url, !body.empty(), app_pacer(),
      [&](const std::string& m, const sub_net::Url& u, bool with_body) {
        std::wstring h = headers_for(api, with_body, u.host == url.host ? auth : std::string());
        // (1.5, 8/12) the body as it is, not a copy (a login's holds the password): both sides of the
        // choice are the same kind of reference, so nothing is copied for it
        static const std::string kNoBody;
        Reply r = request(widen(m).c_str(), widen(u.host), widen(u.path), h, with_body ? body : kNoBody, max_bytes, deadline);
        if (!auth.empty()) sub_account_win::wipe(h);
        return r;
      },
      [](int64_t ms) { Sleep((DWORD)std::min<int64_t>(ms, 60000)); }, [] { return (int64_t)GetTickCount64(); }, max_redirects);
}

// a search's path on the api
static Reply api_get(const std::string& path) { return call("GET", sub_net::Url{kHost, path}, true, {}, 4u << 20); }

void search_async(HWND hwnd, UINT msg, uint64_t gen, const std::wstring& film, const std::string& lang) {
  auto work = [=] {
    auto* f = new Found;
    f->gen = gen;
    try {
      std::optional<uint64_t> hash;
      uint64_t h = 0, size = 0;
      if (!unwanted(gen) && sub_fetch::movie_hash(fs::path(film), h, size)) hash = h;
      const std::string name = narrow(fs::path(film).filename().wstring());
      auto s = online_flow::search(hash, name, lang, [](const std::string& path) { return api_get(path); },
                                   [gen] { return unwanted(gen); });
      f->status = s.status;
      f->list = std::move(s.list);
      f->failure = s.failure.text();
      f->cancelled = s.cancelled;
    } catch (...) {  // (out of memory, a path the system refuses: nothing found, Cue goes on)
      f->list.clear();
      f->status = Status::Failed;
      f->failure = "search: an error inside Cue";
    }
    if (!PostMessageW(hwnd, msg, 0, (LPARAM)f)) delete f;
  };
  try {
    start_detached(std::move(work));
  } catch (...) {
    auto* f = new Found{gen, Status::Failed, {}};
    f->failure = "search: no thread to run it";
    if (!PostMessageW(hwnd, msg, 0, (LPARAM)f)) delete f;
  }
}

// the file behind a download link: the link itself only from the service's one address
// (sub_fetch::link_allowed); its redirects as call() follows them
static Reply fetch_file(const std::string& link) {
  const auto url = sub_fetch::link_allowed(link) ? sub_net::parse(link) : std::nullopt;
  if (!url) {
    Reply stop;
    stop.sent = true;
    return stop;
  }
  return call("GET", *url, false, {}, sub_fetch::kMaxBytes);
}

// (1.5, 12/12) every folder below Cue's data folder down to `dir` is a plain folder: none a link (a
// junction or a symbolic link) that would send the subtitle somewhere else on the disk
static bool plain_chain(const fs::path& dir, const fs::path& top) {
  if (top.empty()) return false;
  const std::wstring t = top.lexically_normal().wstring();
  for (fs::path p = dir.lexically_normal(); !p.empty(); p = p.parent_path()) {
    const DWORD a = GetFileAttributesW(p.c_str());
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) return false;
    if (_wcsicmp(p.wstring().c_str(), t.c_str()) == 0) return true;  // (Cue's data folder itself: wherever the person keeps it)
    if (a & FILE_ATTRIBUTE_REPARSE_POINT) return false;
    if (p == p.parent_path()) break;
  }
  return false;  // (not under Cue's data folder at all)
}

// (1.5, 8/12) Cue's own folder for the subtitles it downloads (sub_store.h) stays under its limits:
// the films whose subtitles were written longest ago lose theirs. Only Cue's own names, only the
// subtitle files in them (no folder walked into, no link followed), then the folders if empty
static void trim_store(const fs::path& root, const std::string& keep_name, const std::string& keep_size) {
  std::vector<substore::Found> found;
  std::error_code ec;
  auto plain_dir = [](const fs::path& p) {
    const DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && !(a & FILE_ATTRIBUTE_REPARSE_POINT);
  };
  auto subtitle_files = [](const fs::path& dir, std::vector<fs::path>* list, uint64_t* bytes, int64_t* written) {
    WIN32_FIND_DATAW d{};
    HANDLE h = FindFirstFileW((dir / L"*").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
      if (d.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) continue;
      std::wstring ext = fs::path(d.cFileName).extension().wstring();
      for (auto& c : ext) c = (wchar_t)towlower(c);
      if (ext != L".srt" && ext != L".ass" && ext != L".ssa" && ext != L".vtt") continue;
      if (list) list->push_back(dir / d.cFileName);
      if (bytes) *bytes += ((uint64_t)d.nFileSizeHigh << 32) | d.nFileSizeLow;
      const int64_t w = ((int64_t)d.ftLastWriteTime.dwHighDateTime << 32) | d.ftLastWriteTime.dwLowDateTime;
      if (written) *written = std::max(*written, w);
    } while (FindNextFileW(h, &d));
    FindClose(h);
  };
  if (!plain_dir(root)) return;
  for (fs::directory_iterator n(root, ec), end; !ec && n != end; n.increment(ec)) {
    const std::string name = narrow(n->path().filename().wstring());
    if (!substore::name_key_ok(name) || !plain_dir(n->path())) continue;
    std::error_code ec2;
    for (fs::directory_iterator s(n->path(), ec2), end2; !ec2 && s != end2; s.increment(ec2)) {
      const std::string size = narrow(s->path().filename().wstring());
      if (!substore::size_key_ok(size) || !plain_dir(s->path())) continue;
      substore::Found f{name, size};
      subtitle_files(s->path(), nullptr, &f.bytes, &f.written);
      found.push_back(std::move(f));
    }
  }
  for (const substore::Found& f : substore::to_delete(found, keep_name, keep_size)) {
    const fs::path name_dir = root / widen(f.name), size_dir = name_dir / widen(f.size);
    std::vector<fs::path> files;
    subtitle_files(size_dir, &files, nullptr, nullptr);
    for (const fs::path& file : files) DeleteFileW(file.c_str());
    RemoveDirectoryW(size_dir.c_str());  // (only once empty)
    RemoveDirectoryW(name_dir.c_str());
  }
}

void fetch_async(HWND hwnd, UINT msg, uint64_t gen, size_t index, int64_t file_id, const std::wstring& film, const std::string& lang,
                 const std::wstring& store_dir, sub_account::Session account) {
  auto work = [=]() mutable {
    auto* g = new Got;
    g->gen = gen;
    g->index = index;
    try {
      // with the person's account: its token, to the host the service named for it, and their quota
      const bool with_account = account.valid();
      std::string auth = sub_account::authorization(account);
      auto d = online_flow::download(
          file_id, with_account,
          [&](const std::string& body) {
            return call("POST", sub_net::Url{with_account ? account.host : kHost, "/api/v1/download"}, true, body, 64 * 1024, auth);
          },
          [](const std::string& link) { return fetch_file(link); }, [gen] { return unwanted(gen); });
      sub_account::wipe(auth);
      sub_account::wipe(account.token);
      g->status = d.status;
      g->remaining = d.remaining;
      g->account_refused = d.account_refused;
      g->failure = d.failure.text();
      g->cancelled = d.cancelled;
      if (d.subtitle) {
        // (1.5, 8/12) in Cue's own folder, never beside the film (sub_store.h): the film's name's
        // folder, then its size's, under the film's name ("Film.pt-BR.srt", what the engine looks
        // for). The film's size read here, on this thread
        auto exists = [](const fs::path& p) { std::error_code ec; return fs::exists(p, ec); };
        WIN32_FILE_ATTRIBUTE_DATA fa{};
        const bool sized = !store_dir.empty() && GetFileAttributesExW(film.c_str(), GetFileExInfoStandard, &fa) &&
                           !(fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
        const std::string size = substore::size_key(((uint64_t)fa.nFileSizeHigh << 32) | fa.nFileSizeLow);
        fs::path p;
        bool ok = false, trace_refused = false;
        if (sized) {
          const fs::path dir = fs::path(store_dir) / widen(size);
          std::error_code ec;
          fs::create_directories(dir, ec);
          p = sub_fetch::name_beside(dir / fs::path(film).filename(), lang, d.subtitle->ext, exists);
          // (1.5, 12/12) the last gate: a subtitle's name in exactly Cue's folder for it, no folder
          // on the way a link to somewhere else, and the text Cue wrote again still a subtitle
          ok = !p.empty() && sub_fetch::store_place_ok(p, dir) && plain_chain(dir, fs::path(store_dir).parent_path().parent_path()) &&
               sub_fetch::accept(d.subtitle->text).has_value() && write_whole_file(p, d.subtitle->text, process_file_suffix() + L".tmp");
          if (!ok && !p.empty()) trace_refused = true;
        }
        if (ok) {
          g->path = p.wstring();
          trim_store(fs::path(store_dir).parent_path(), narrow(fs::path(store_dir).filename().wstring()), size);
        } else {
          g->status = Status::Failed;
          g->failure = !sized ? "download: the film's size could not be read"
                       : trace_refused ? "download: refused before writing (its name, its folder or its text)"
                                       : "download: the file could not be written in Cue's folder";
        }
      }
    } catch (...) {
      g->path.clear();
      g->status = Status::Failed;
      g->failure = "download: an error inside Cue";
    }
    if (!PostMessageW(hwnd, msg, 1, (LPARAM)g)) delete g;
  };
  try {
    start_detached(std::move(work));
  } catch (...) {
    auto* g = new Got;
    g->gen = gen;
    g->index = index;
    g->status = Status::Failed;
    g->failure = "download: no thread to run it";
    if (!PostMessageW(hwnd, msg, 1, (LPARAM)g)) delete g;
  }
}

void login_async(HWND hwnd, UINT msg, uint64_t gen, const std::string& user, std::string& password) {
  // the password moves into the work and is wiped there; the caller's copy is empty from here on
  auto pw = std::make_shared<std::string>();
  pw->swap(password);
  auto work = [=] {
    auto* l = new LoggedIn;
    l->gen = gen;
    try {
      static sub_net::Pacer* logins = new sub_net::Pacer(1, sub_account::kLoginGapMs);  // (the service: one login a second)
      if (const int64_t wait = logins->reserve((int64_t)GetTickCount64()); wait > 0) Sleep((DWORD)wait);
      std::string body = sub_account::login_body(user, *pw);
      sub_account::wipe(*pw);
      if (body.empty()) l->result = sub_account::Login::Refused;  // (empty, too long, a line break: never sent)
      else {
        // to the api's own address only, never through a redirect (the password goes nowhere else)
        Reply r = call("POST", sub_net::Url{kHost, "/api/v1/login"}, true, body, 64 * 1024, {}, 0);
        sub_account::wipe(body);
        l->result = sub_account::login_result(r.sent, r.status);
        // (1.5, 6/12) asked, and no answer in time: the service's slowness (said "ocupado")
        if (!r.sent && r.timed_out) l->result = sub_account::Login::Busy;
        l->http = r.sent ? r.status : 0;
        l->error = r.sent ? 0 : r.error;
        if (l->result == sub_account::Login::Ok) {
          if (auto s = sub_account::parse_login(r.body)) {
            l->session = std::move(*s);  // (moved, not copied: no copy of the token left behind)
            l->session.user = user;
          } else l->result = sub_account::Login::Failed;
        }
        sub_account::wipe(r.body);
      }
    } catch (...) {
      sub_account::wipe(*pw);
      l->result = sub_account::Login::Failed;
    }
    if (!PostMessageW(hwnd, msg, 2, (LPARAM)l)) {
      sub_account::wipe(l->session.token);
      delete l;
    }
  };
  try {
    start_detached(std::move(work));
  } catch (...) {
    sub_account::wipe(*pw);
    auto* l = new LoggedIn;
    l->gen = gen;
    l->result = sub_account::Login::Failed;
    if (!PostMessageW(hwnd, msg, 2, (LPARAM)l)) delete l;
  }
}

void logout_async(sub_account::Session s) {
  // (the app has already forgotten it; this only asks the service to end it too, and nobody waits)
  if (!s.valid()) return;
  auto work = [s]() mutable {
    try {
      std::string auth = sub_account::authorization(s);
      call("DELETE", sub_net::Url{s.host, "/api/v1/logout"}, true, {}, 64 * 1024, auth, 0);
      sub_account::wipe(auth);
    } catch (...) {
    }
    sub_account::wipe(s.token);
  };
  try {
    start_detached(std::move(work));
  } catch (...) {
  }
}

}  // namespace sub_online
