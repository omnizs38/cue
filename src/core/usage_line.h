#pragma once

// (1.5, Biel: "processador, memória e placa de vídeo: tocando, pausado, minimizado, com o movimento
// suave ligado e desligado; quanto gasta de bateria no notebook") With `Cue.exe --log`, a line in
// cue.log every minute: what Cue was doing most of that minute, the share of the processor it used
// (all its threads, the engine's included, as Task Manager counts it: 100% is every core busy),
// how it decoded the film, and the power: on the charger or the battery, its level and how much it
// fell since the last line. The graphics card's load is the monitor's (TESTAR\cue-monitor.exe),
// whose lines have the same clock time.
#include <cmath>
#include <cstdio>
#include <string>

namespace usage {

enum class State { Home, Playing, Paused, Minimized, Mini, Music };

inline const char* state_name(State s) {
  switch (s) {
    case State::Home: return "home";
    case State::Playing: return "playing";
    case State::Paused: return "paused";
    case State::Minimized: return "minimized";
    case State::Mini: return "mini player";
    case State::Music: return "music";
  }
  return "?";
}

struct Minute {
  State state = State::Home;
  bool smooth = false;           // the film's frames blended (movimento suave at work)
  std::string decode;            // "d3d11va", "software", "" (no film)
  double cpu_seconds = 0;        // Cue's own processor time over the minute (kernel + user)
  double wall_seconds = 0;       // how long the minute really was
  int cores = 1;                 // logical processors
  int power = -1;                // 1 the charger, 0 the battery, -1 not known (a desktop says 1)
  int battery = -1;              // 0..100, -1 none
  int battery_before = -1;       // at the previous line
  bool saver = false;            // Windows' battery saver on
  // (1.5, 7/12, Biel: "quadros perdidos" num PC fraco) the film's frames lost over the minute
  // (dropped, shown late, or skipped by the decoder); -1: no film playing, not said
  double frames_lost = -1;
};

// Cue's share of the whole processor, 0..100 (Task Manager's "CPU" column)
inline double cpu_share(double cpu_seconds, double wall_seconds, int cores) {
  if (!(wall_seconds > 0) || cores < 1 || !(cpu_seconds >= 0)) return 0;
  const double v = cpu_seconds / wall_seconds / cores * 100.0;
  return std::isfinite(v) ? std::fmax(0.0, std::fmin(100.0, v)) : 0.0;
}

inline std::string line(const Minute& m) {
  char b[256];
  std::string s = std::string("usage: ") + state_name(m.state);
  if (m.state == State::Playing || m.state == State::Paused || m.state == State::Minimized || m.state == State::Mini) {
    if (!m.decode.empty()) s += ", decode " + m.decode;
    s += m.smooth ? ", smooth on" : ", smooth off";
  }
  std::snprintf(b, sizeof b, ", cpu %.1f%% of %d threads", cpu_share(m.cpu_seconds, m.wall_seconds, m.cores), m.cores);
  s += b;
  if (m.frames_lost >= 0 && (m.state == State::Playing || m.state == State::Mini || m.state == State::Minimized)) {
    std::snprintf(b, sizeof b, ", frames lost %.0f", m.frames_lost);
    s += b;
  }
  if (m.power == 0) {
    if (m.battery >= 0 && m.battery_before >= 0) std::snprintf(b, sizeof b, ", battery %d%% (%+d since the last line)", m.battery, m.battery - m.battery_before);
    else if (m.battery >= 0) std::snprintf(b, sizeof b, ", battery %d%%", m.battery);
    else std::snprintf(b, sizeof b, ", battery");
    s += b;
    if (m.saver) s += ", saver on";
  } else if (m.power == 1) {
    s += m.battery >= 0 ? ", charger" : ", mains";
  }
  return s;
}

}  // namespace usage
