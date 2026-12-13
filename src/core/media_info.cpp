#include "media_info.h"
#include "util.h"
#include "i18n.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
std::string number(double n, int places) { return i18n::decimal(n, places); }
std::string unavailable() { return tr(str::info_unavailable); }
std::string codec(std::string s) {
  if(s.empty()) return unavailable();
  if(s=="h264") return "H.264";
  if(s=="hevc") return "HEVC / H.265";
  for(char& c:s) if(c>='a' && c<='z') c-=32;
  return s;
}
std::string format(std::string s) {
  if(s.empty()) return unavailable();
  if(s.find("matroska")!=std::string::npos) return "Matroska / WebM";
  if(s.find("mov")!=std::string::npos && s.find("mp4")!=std::string::npos) return "MP4 / QuickTime";
  return s;
}
std::string file_size(double n) {
  if(!std::isfinite(n) || n<0) return unavailable();
  const str::Id units[]={str::unit_b,str::unit_kb,str::unit_mb,str::unit_gb,str::unit_tb};int k=0;
  while(n>=1000 && k<4) {n/=1000;++k;}
  return number(n,k?2:0)+" "+tr(units[k]);
}
}
InfoFields media_info_fields(const MediaDetails& m) {
  InfoFields fields={{tr(str::info_file),m.name.empty()?unavailable():m.name},{tr(str::info_size),file_size(m.bytes)},
    {tr(str::info_duration),std::isfinite(m.duration)&&m.duration>0&&m.duration<2147483647?fmt_time(m.duration):unavailable()},
    {tr(str::info_format),format(m.container)}};
  // Never report the generated audio waveform as the source video's resolution/codec.
  if(!m.audio_only) {
    fields.push_back({tr(str::info_resolution),m.width>0&&m.height>0?std::to_string(m.width)+" × "+std::to_string(m.height):unavailable()});
    fields.push_back({tr(str::info_fps),std::isfinite(m.fps)&&m.fps>0?number(m.fps,2):unavailable()});
    fields.push_back({tr(str::info_video),codec(m.video_codec)});
  }
  fields.push_back({tr(str::info_audio),m.audio_codec.empty()?std::string(tr(m.audio_tracks==0?str::info_no_audio:str::info_no_audio_track)):codec(m.audio_codec)});
  fields.push_back({tr(str::info_channels),!m.audio_layout.empty()?(m.audio_layout=="stereo"?std::string(tr(str::info_stereo)):m.audio_layout):m.channels>0?(m.channels==1?std::string(tr(str::info_mono)):m.channels==2?std::string(tr(str::info_stereo)):i18n::plural(str::info_channels_n,m.channels)):unavailable()});
  fields.push_back({tr(str::info_frequency),std::isfinite(m.sample_rate)&&m.sample_rate>0?number(m.sample_rate/1000,2)+" kHz":unavailable()});
  return fields;
}

namespace {
std::string lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
std::string ext_of(const std::string& name) {
  const size_t dot = name.find_last_of('.');
  return dot == std::string::npos || dot + 1 >= name.size() || name.size() - dot > 6 ? std::string() : lower(name.substr(dot + 1));
}
std::string video_name(const std::string& c) {
  const std::string v = lower(c);
  if (v.empty()) return {};
  if (v == "h264") return "H.264";
  if (v == "hevc") return "HEVC";
  if (v == "vp9") return "VP9";
  if (v == "vp8") return "VP8";
  if (v == "av1") return "AV1";
  if (v == "mpeg4") return "MPEG-4";
  if (v == "mpeg2video") return "MPEG-2";
  if (v == "prores") return "ProRes";
  return codec(c);
}
std::string audio_name(const std::string& c) {
  const std::string a = lower(c);
  if (a.empty()) return {};
  if (a == "aac") return "AAC";
  if (a == "opus") return "Opus";
  if (a == "vorbis") return "Vorbis";
  if (a == "mp3" || a == "mp3float") return "MP3";
  if (a == "flac") return "FLAC";
  if (a == "alac") return "ALAC";
  if (a == "ac3") return "Dolby Digital";
  if (a == "eac3") return "Dolby Digital Plus";
  if (a == "truehd") return "Dolby TrueHD";
  if (a.rfind("dts", 0) == 0) return "DTS";
  if (a.rfind("pcm", 0) == 0) return "PCM";
  return codec(c);
}
std::string box_name(const std::string& ext, const std::string& container) {
  static const char* known[] = {"mp4", "m4v", "mov", "mkv", "webm", "avi", "wmv", "ts", "m2ts", "flv", "ogg", "ogv", "mp3", "flac",
                                "m4a", "opus", "wav", "aac", "alac", "aiff", "wma", "mka"};
  for (const char* k : known) {
    if (ext != k) continue;
    if (ext == "webm") return "WebM";
    if (ext == "opus") return "Opus";
    std::string u = ext;
    for (char& ch : u) if (ch >= 'a' && ch <= 'z') ch -= 32;
    return u;
  }
  if (container.empty()) return {};
  if (container.find("matroska") != std::string::npos) return "MKV";
  if (container.find("mp4") != std::string::npos) return "MP4";
  return format(container);
}
std::string channels_word(const MediaDetails& m) {
  if (!m.audio_layout.empty()) {
    if (m.audio_layout == "stereo") return tr(str::info_stereo);
    if (m.audio_layout == "mono") return tr(str::info_mono);
    const size_t paren = m.audio_layout.find('(');  // "5.1(side)" is said "5.1"
    return paren == std::string::npos || paren == 0 ? m.audio_layout : m.audio_layout.substr(0, paren);
  }
  if (m.channels == 1) return tr(str::info_mono);
  if (m.channels == 2) return tr(str::info_stereo);
  if (m.channels > 2) return i18n::plural(str::info_channels_n, m.channels);
  return {};
}
std::string fps_word(double fps) {
  if (!std::isfinite(fps) || fps <= 0) return {};
  const double r = std::round(fps);
  return (std::fabs(fps - r) < 0.02 ? std::to_string((long long)r) : number(fps, 2)) + " fps";
}
std::string joined(const std::vector<std::string>& parts) {
  std::string out;
  for (const std::string& p : parts) if (!p.empty()) out += (out.empty() ? "" : " \xc2\xb7 ") + p;
  return out;
}
}  // namespace

std::string picture_class(int w, int h) {
  if (w <= 0 || h <= 0) return {};
  const int lng = std::max(w, h), sht = std::min(w, h);
  if (lng >= 7600 || sht >= 4200) return "8K";
  if (lng >= 3800 || sht >= 2100) return "4K";
  if (lng >= 2500 || sht >= 1400) return "1440p";
  if (lng >= 1900 || sht >= 1060) return "Full HD";
  if (lng >= 1260 || sht >= 700) return "HD";
  return "SD";
}

FileCard media_info_card(const MediaDetails& m) {
  FileCard c;
  const std::string ext = ext_of(m.name);
  c.name = m.name.empty() ? std::string(tr(str::info_unavailable)) : ext.empty() ? m.name : m.name.substr(0, m.name.size() - ext.size() - 1);
  const bool hdr = m.gamma == "pq" || m.gamma == "hlg";
  if (!m.audio_only) {
    if (std::string k = picture_class(m.width, m.height); !k.empty()) c.badges.push_back(k);
    if (hdr) c.badges.push_back("HDR");
    if (std::string f = fps_word(m.fps); !f.empty()) c.badges.push_back(f);
  }
  // a song's sound kept whole (FLAC, ALAC, WAV): worth saying first, as "4K" is for a picture
  if (m.audio_only) {
    const std::string a = lower(m.audio_codec);
    if (a == "flac" || a == "alac" || a == "wavpack" || a == "tta" || a == "ape" || a.rfind("pcm", 0) == 0) c.badges.push_back(tr(str::info_lossless));
  }
  if (std::string ch = m.audio_codec.empty() ? std::string() : channels_word(m); !ch.empty()) c.badges.push_back(ch);
  if (!m.audio_only) {
    const std::string size = m.width > 0 && m.height > 0 ? std::to_string(m.width) + " \xc3\x97 " + std::to_string(m.height) : std::string();
    if (std::string v = joined({size, video_name(m.video_codec)}); !v.empty()) c.lines.push_back({"k-image", tr(str::info_image), v});
  }
  {
    const std::string rate = std::isfinite(m.sample_rate) && m.sample_rate > 0 ? number(m.sample_rate / 1000, m.sample_rate == std::round(m.sample_rate / 1000) * 1000 ? 0 : 1) + " kHz" : std::string();
    const std::string a = m.audio_codec.empty() ? std::string(tr(m.audio_tracks == 0 ? str::info_no_audio : str::info_no_audio_track))
                                                : joined({audio_name(m.audio_codec), rate});
    c.lines.push_back({"k-audio", tr(str::info_sound), a});
  }
  {
    std::string sz;
    if (std::isfinite(m.bytes) && m.bytes >= 0) {
      const str::Id units[] = {str::unit_b, str::unit_kb, str::unit_mb, str::unit_gb, str::unit_tb};
      double n = m.bytes; int k = 0;
      while (n >= 1000 && k < 4) { n /= 1000; ++k; }
      sz = number(n, k ? 1 : 0) + " " + tr(units[k]);
    }
    // (a song's FLAC or MP3 is its sound's name too, said just above: the size alone)
    std::string box = box_name(ext, m.container);
    if (m.audio_only && box == audio_name(m.audio_codec)) box.clear();
    if (std::string f = joined({box, sz}); !f.empty()) c.lines.push_back({"k-file", tr(str::info_file), f});
  }
  if (std::isfinite(m.duration) && m.duration > 0 && m.duration < 2147483647) c.lines.push_back({"clock", tr(str::info_duration), fmt_time(m.duration)});
  return c;
}
