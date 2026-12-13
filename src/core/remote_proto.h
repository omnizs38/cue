// The remote control's portable half: everything the phone link needs that is not Windows.
// HTTP request parsing, the WebSocket handshake and frames, the JSON both sides speak, which
// files a folder shows, which file is the next episode, and who may pair. The Windows server
// (src/win/remote_server) only moves bytes and calls into this; tests run it on any OS.
#pragma once
#include <cstdint>
#include <map>
#include <utility>
#include <string>
#include <string_view>
#include <vector>

namespace remote {

constexpr int kPort = 7878;          // tried first; the next few if it is taken
constexpr int kPortTries = 12;
constexpr size_t kMaxRequest = 16 * 1024;
constexpr size_t kMaxFrame = 8 * 1024;
constexpr double kPairLifetime = 120;
constexpr int kCodeDigits = 6;
constexpr size_t kMaxTokens = 8;     // phones remembered; the oldest is forgotten past this
constexpr size_t kMaxEvents = 256;
constexpr size_t kMaxOnlineRows = 40;  // (1.5) the online versions the phone is told about
constexpr size_t kAuthEventLimit = 192; // reserve space for disconnects of all 24 clients
inline bool event_room(size_t queued, bool command) { return queued < (command ? 128 : kMaxEvents); }
inline bool auth_event_room(size_t queued) { return queued < kAuthEventLimit; }

// ── HTTP ────────────────────────────────────────────────────────────
struct Request {
  std::string method, path;          // path without the query, percent-decoded
  std::string target;                // the request target exactly as sent (path and query), for signatures
  std::map<std::string, std::string> query, headers;  // header names in lower case
};
// 1 complete (header_len set), 0 needs more bytes, -1 malformed or too large
int parse_request(std::string_view buf, Request& out, size_t& header_len);
bool valid_authority(std::string_view host);
bool valid_ws_key(std::string_view key);
bool valid_token(std::string_view token);
// Small token bucket; each connection has its own bounded budget.
struct RateLimit {
  double credit = 40, last = -1;
  bool take(double now, double rate = 20, double burst = 40);
};
std::string url_decode(std::string_view s);
std::string url_encode(std::string_view s);
std::string http_response(int status, std::string_view type, std::string_view body, bool cache = false,
                          std::string_view nonce = {}, std::string_view authority = {});

// ── WebSocket (RFC 6455, text frames, no extensions) ────────────────
std::string sha1(std::string_view data);  // 20 raw bytes
std::string base64(std::string_view data);
std::string ws_accept(std::string_view key);
std::string ws_handshake(std::string_view key);
struct Frame { int opcode = 0; bool fin = true; std::string payload; };
// 1 one frame decoded (consumed set), 0 needs more, -1 protocol error (unmasked, too big)
int ws_decode(std::string_view buf, Frame& out, size_t& consumed);
std::string ws_encode(int opcode, std::string_view payload);  // server frames are never masked
enum : int { WS_TEXT = 1, WS_CLOSE = 8, WS_PING = 9, WS_PONG = 10 };

// ── who may connect ─────────────────────────────────────────────────
bool private_ipv4(uint32_t host_order);  // 10/8, 172.16/12, 192.168/16, 169.254/16, 127/8
std::string ipv4_text(uint32_t host_order);
std::string device_name(std::string_view user_agent);  // "iPhone", "iPad", "Android", or ""
// Pairing codes are tried by hand: a few mistakes are fine, guessing is not.
class CodeGuard {
 public:
  bool allowed(double now) const;  // false while locked
  void failed(double now);
  void succeeded() { fails_.clear(); }
 private:
  std::vector<double> fails_;
  double locked_until_ = -1;
};
std::string hex(std::string_view bytes);

// ── files ───────────────────────────────────────────────────────────
bool is_video_name(std::string_view name);
bool is_audio_name(std::string_view name);
inline bool is_playable_name(std::string_view n) { return is_video_name(n) || is_audio_name(n); }
// Natural order, case-insensitive: "ep 2" before "ep 10".
bool natural_less(std::string_view a, std::string_view b);
// "S01E03", "s1e3", "1x03", "Ep 3", "E03" -> season/episode (season 0 when unnamed)
bool episode_of(std::string_view name, int& season, int& episode, size_t* marker = nullptr);
// The file after `current` among its siblings: by season/episode when both have one, else by
// natural order. Only playable files count. "" when it is the last one.
bool same_series(std::string_view a, std::string_view b);
// For people: "Twin.Peaks.S01E03.1080p.mkv" -> "Twin Peaks" and "S01E03" ("" when not an episode).
std::string series_title(std::string_view name);
std::string episode_label(std::string_view name);
// For Windows' media card: a film's or an episode's name as people say it.
// "Twin.Peaks.S01E03.1080p.mkv" -> "Twin Peaks" / "S01E03";
// "Blade.Runner.2049.2017.2160p.UHD.mkv" -> "Blade Runner 2049" / "2017"; else the name, cleaned.
void card_words(std::string_view name, std::string& title, std::string& sub);
// Same show (the identity same_series compares); "" when not an episode.
std::string series_id(std::string_view name);
std::string next_file(std::string_view current, const std::vector<std::string>& siblings);
std::string next_episode(std::string_view current, const std::vector<std::string>& siblings);
// What a film offers as "up next" without a list: only the next episode of the same series, a
// video. Numbered as an episode (S01E02, 1x02, Ep 2): the next episode of the same show. Else a
// name that differs from this one only in its numbers ("[Sub] Show - 01 [1080p]" -> "- 02"):
// the next such name. Anything else in the folder (another film, a song) is never offered.
std::string next_in_series(std::string_view current, const std::vector<std::string>& siblings);
// (1.5, users: "seria ideal se o player carregasse sozinho o resto dos arquivos da pasta, já em
// ordem") The series `current` belongs to, as its folder has it, in the order next_in_series walks
// it: by season and episode (2 before 10), else by the number its name differs in; `current` is
// in it (its own place, the episodes before it first). Only videos of the same show; one name per
// episode (the one next_in_series would pick; `current` itself when it is one of two of an
// episode). At most `limit` names, kept around `current` (up to a fifth of them before it). Just
// `current` when it is not part of a series.
std::vector<std::string> series_files(std::string_view current, const std::vector<std::string>& siblings, size_t limit = 512);
// Two or more playable files numbered as episodes: shown as a series (a stack, not a folder).
bool looks_like_series(const std::vector<std::string>& names);
// `path` is `root` or inside it (case-insensitive, either slash, no ".." tricks).
bool path_within(std::string_view root, std::string_view path);

// ── what the two sides say ──────────────────────────────────────────
struct State {
  bool playing_view = false;     // a file is open (else the home)
  std::string file;              // the file's name (what the queue's rows are matched by)
  std::string name;              // (1.5, 8/12) a film's name as people say it ("Severance · S02E03"), shown; "" the file's
  std::string title, artist;     // music: the song's title and artist (as the computer shows them)
  double pos = 0, dur = 0, speed = 1, volume = 100;
  bool paused = true, muted = false, ended = false, audio_only = false;
  uint64_t media = 0;  // changes on every open/home, even for identical basenames
  uint32_t cover = 0;  // music: changes with each song that has a cover; 0 = no cover
  bool has_subs = false, subs_on = false;
  double sub_delay = 0;
  // the automatic sync (1.4.2, as the PC's "sincronia automática"): -1 not for this subtitle
  // (pictures, none on), 0 off (the delay by hand), 1 on; its phase: 0 quiet, 1 listening, 2 just
  // set, 3 not sure; and whether the PC can still take its last answer back
  int sub_sync = -1, sub_sync_phase = 0;
  bool sub_sync_undo = false;
  int sub_size = 36, sub_size_min = 28, sub_size_max = 72;
  double sub_pos = 93, sub_pos_default = 93, sub_pos_min = 12, sub_pos_max = 97;
  int audio_tracks = 0, audio_index = 0;  // index into the audio tracks (0-based); -1: several
  int audio_mix = 0;                      // how many play together (when audio_index is -1)
  int timer = 0;                 // 0 off, -1 end of the episode, else minutes
  double timer_left = 0;         // seconds, for minutes
  uint64_t queue_revision=0;
  bool queue_active=false,queue_busy=false;
  uint64_t queue_notice_id=0;
  int queue_result=0;  // 0 none/working, 1 added, 2 no direct media, 3 failed/at capacity
  std::string queue_notice;
  bool next_auto = false;
  std::string next;              // the next episode's name, or ""
  long long next_id = -1;        // (1.5, 10/12) the queue item next plays (shuffle's pick); -1: the row under the playing one
  std::string prev;              // the file before this one in the queue (what "prev" opens), or ""
  std::string skip;              // a part to skip playing now ("opening", "ending", "recap", "preview"), or ""
  double skip_to = 0;            // where its skip lands (seconds)
  // a film's chapters (start, name; "" unnamed), when the PC has them on and there are two or
  // more: the phone lists them and marks them on its timeline (none: the PC's choice is off)
  std::vector<std::pair<double, std::string>> chapters;
  // (1.5, 7/12) the subtitles found online, as the PC's "online" page shows them: only for a film
  // that can look (a build with the service's key, a file on this PC)
  struct OnlineRow { std::string label, word; bool chosen = false; };  // "WEB · 1080p", "seu arquivo"
  bool online_available = false, online_auto = false;
  int online_state = 0;  // 0 not looked yet, 1 looking, 2 found, 3 none, 4 offline, 5 busy, 6 the day's limit
  std::vector<OnlineRow> online;  // best first; at most kMaxOnlineRows
  // (1.5, 7/12) the PC's switches the phone has too, and whether its window fills the screen
  bool even_volume = false, auto_next = true, fullscreen = false;
  std::string color = "#a0508f"; // the film's light (the phone glows with it)
  std::string lang;              // Cue's interface language tag; the page reloads its words when it changes
};
std::string state_json(const State& s);

struct Command {
  std::string c;                 // see the switch in App::remote_command
  double v = 0;
  bool has_v = false;
  int to=-1;
  uint64_t media = 0;
  bool has_media = false;
  std::string credential;  // internal connection identity
  bool path_validated = false;  // internal only; never accepted from JSON
  std::string path;
  std::string label;  // (1.5) online-pick: the version's label as the phone showed it
};
bool parse_command(std::string_view json, Command& out);

struct Entry {
  std::string name, path;
  bool dir = false, series = false, audio = false;
  double pos = 0, dur = 0;       // from the saved positions, when known
  bool seen = false;             // watched to the end (Cue starts it over next time)
};
std::string listing_json(const std::string& title, const std::string& path, const std::string& parent,
                         const std::vector<Entry>& entries);

std::string escape(std::string_view s);  // a JSON string, quoted
// The words the phone's page is sent (in Cue's language): its own ("remote.*", "queue.*"), and
// the PC's where the phone says the same thing (skip a part, the online page, two switches, the
// full screen button, the decimal separator)
bool page_word(std::string_view key);
// (1.5) at most `max` bytes, cut between characters, "…" after a cut
std::string cut_text(std::string s, size_t max);

}  // namespace remote
