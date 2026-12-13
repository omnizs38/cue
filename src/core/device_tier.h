// What this PC can comfortably do: read once at start (DXGI adapter 0, the one the engine's D3D11
// context draws on, and the processor's logical threads) so a weak laptop or a PC without a GPU
// driver does less work per frame without a setting to find, while a PC with a dedicated card is
// untouched. Pure decisions here; the Windows query lives in win/video_enhance.cpp.
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

enum class GpuTier {
  Full,      // dedicated card (>= 2 GB of its own video memory): the engine's full defaults
  Light,     // integrated graphics (Intel UHD/Iris, AMD APUs) or entry 1-2 GB cards: lighter scaling and clocks
  Software,  // Microsoft Basic Render Driver (WARP) or no DXGI at all: the CPU draws every pixel
};

inline const char* gpu_tier_name(GpuTier t) {
  switch (t) {
    case GpuTier::Full: return "dedicated";
    case GpuTier::Light: return "integrated";
    case GpuTier::Software: return "software";
  }
  return "unknown";
}

// Adapter 0's tier from its DXGI description: software flag / WARP ids first, then its own video
// memory (integrated GPUs report 0 to ~512 MB of shared "dedicated" memory; 1 GB and entry 2 GB
// cards that report < 2 GiB usable in DXGI also benefit from the lighter scaling path).
inline GpuTier gpu_tier_for(bool software_adapter, uint64_t dedicated_bytes) {
  if (software_adapter) return GpuTier::Software;
  if (dedicated_bytes < (2ull << 30)) return GpuTier::Light;
  return GpuTier::Full;
}

struct DeviceTier {
  GpuTier gpu = GpuTier::Full;
  int threads = 8;

  bool software() const { return gpu == GpuTier::Software; }
  bool weak_cpu() const { return threads <= 8; }

  // Music's spectrum picture: 30 fps on a weak CPU or non-dedicated graphics halves the lavfi
  // graph's work while the spectrum's analysis window and decay scale with fps so its motion and
  // the room's 30 Hz light show stay the same.
  int music_fps() const { return weak_cpu() || gpu != GpuTier::Full ? 30 : 60; }

  // The UI overlays sent to the engine while a film plays: 30 Hz on software rendering (every
  // upload is a full-window BGRA copy through the CPU renderer); 60 Hz everywhere else.
  double ui_frame_interval() const { return software() ? 1.0 / 30.0 : 1.0 / 60.0; }

  // Scene colour sampling for the ambient light / accent: half as often on a weak CPU or
  // integrated/software graphics (each sample decodes a small frame in the helper).
  double colour_interval_scale() const { return weak_cpu() || gpu != GpuTier::Full ? 2.0 : 1.0; }

  // Smooth motion (temporal frame blending): never on software rendering, where blending two
  // full frames on the CPU at the monitor's rate makes the film drop frames instead.
  bool allow_smooth_motion() const { return !software(); }

  // "Skip intro" by the sound (reading a few minutes of two episodes in a helper at idle
  // priority): not on a PC with 2 threads or fewer, nor on software rendering, where even an
  // idle helper competes with the film's own decoding. The chapters' names still work there.
  bool sound_parts() const { return !software() && threads > 2; }

  // Subtitle sync on its own (a subtitle came in): the same as the sound parts, a helper at idle
  // priority hearing a few minutes of the film. Asked for by the person it runs anywhere
  // (sub_sync_plan.h, allowance).
  bool sub_sync() const { return !software() && threads > 2; }
  // (1.4.2, 26/11, Biel: "não queria atrapalhar as pessoas que têm computadores mais fracos") The
  // whole film heard on its own in the background (a minute or more of reading and listening):
  // only with 6 threads or more. With 3 to 5 (an i3, a Pentium, a Celeron) the short check alone,
  // once per subtitle; below that (or drawing by software) the switch starts off (sub_sync()).
  bool sub_sync_whole() const { return sub_sync() && threads >= 6; }

  // (1.5, 7/12, Biel: "o vídeo responder na hora" num PC fraco) A film the processor decodes (the
  // graphics card does not take its codec, or there is none) on a PC of 8 threads or fewer: when
  // the decoder falls behind the sound, the engine skips decoding the frames nothing else needs
  // (`framedrop=decoder+vo`) instead of decoding every one late. Measured with the engine on 2
  // cores held to 1.2 of them (tools/play_timing.cpp, a 4K HEVC 10-bit film): the picture was
  // 0.9 s behind the sound on average (1.5 s at worst) and lost 70% of its frames; with it, 23 ms
  // (0.1 s at worst) and 26%. A decoder that keeps up drops nothing (the engine only skips frames
  // when the picture is already late), and the graphics card's decoding is never touched.
  // Only with the sound timing the film (video-sync "audio": film_clock gives it to a film above
  // 1080p on integrated graphics or the battery): timed by the screen (display-resample) the same
  // test gained nothing (the picture 0.5 s behind with it off, 0.8 s with it on), so it stays off.
  bool decoder_framedrop(bool software_decoding, bool sound_clock) const { return software_decoding && sound_clock && weak_cpu(); }
  // (1.5) the film's detail ("imagem", nitidez): a pass on every frame of the film. A graphics
  // card draws it in a moment; drawn by the processor (no card Windows can use) it costs about as
  // much as the rest of the picture, so there the slider rests, saying why
  bool picture_detail() const { return !software(); }
};

// the engine's `framedrop` for a film: "decoder+vo" where DeviceTier::decoder_framedrop says so,
// else the engine's own default ("vo": only the picture's side drops a late frame). A song's picture
// (the spectrum, the cover) is drawn by a filter, never decoded: always "vo".
inline const char* film_framedrop(const DeviceTier& device, bool audio_only, const std::string& hwdec_current, const std::string& video_sync) {
  return !audio_only && device.decoder_framedrop(hwdec_current == "no", video_sync == "audio") ? "decoder+vo" : "vo";
}

// The film's clock (`video-sync`): `display-resample` draws at the screen's refresh rate so the UI
// over the film glides at 60 Hz+, and is what a dedicated card on power uses up to 4K. On
// software rendering every refresh is a full-window CPU copy, so any film uses `audio` (one draw
// per video frame); on integrated graphics or on battery, anything above 1080p (> 1920x1080,
// including 1440p and 4K, turned or not) uses `audio`; above 4K (8K) always uses `audio`.
inline std::string film_clock(int64_t w, int64_t h, bool battery, GpuTier gpu) {
  if (w <= 0 || h <= 0) return "display-resample";
  if (gpu == GpuTier::Software) return "audio";
  const bool above_4k = w > 4096 || h > 2160;
  const bool heavy = std::max(w, h) > 1920 || std::min(w, h) > 1080;
  if (above_4k || (heavy && (battery || gpu == GpuTier::Light))) return "audio";
  return "display-resample";
}

struct RenderOption {
  const char* name;
  const char* value;
};

// Engine scaling options set once at start (`vo=gpu-next`). Dedicated cards keep mpv's own
// defaults. Integrated and software graphics use single-pass hardware bilinear scaling without
// linear-light/sigmoid conversions, anti-ringing downscalers, or dithering.
inline std::vector<RenderOption> render_options(GpuTier gpu) {
  if (gpu == GpuTier::Full) return {};
  return {
      {"scale", "bilinear"},
      {"dscale", "bilinear"},
      {"cscale", "bilinear"},
      {"dither", "no"},
      {"correct-downscaling", "no"},
      {"linear-downscaling", "no"},
      {"sigmoid-upscaling", "no"},
  };
}

// Music's cover scene: the spectrum-alone look always uses `nearest` so its dots stay crisp; with
// the cover, non-dedicated graphics use `bilinear` instead of two multi-tap filters per frame.
// A dedicated card: `catmull_rom` (1.4.1; it was `spline36`). Four taps a side instead of six on
// every pixel of the window, 60 times a second, for a cover the engine was given already sized:
// the same cover at 1:1 on a 4K screen (the author's choice, B, of three side by side), 12% less of
// each frame's work in the engine's own renderer.
inline const char* music_scale(GpuTier gpu, bool cover) {
  if (!cover) return "nearest";
  return gpu != GpuTier::Full ? "bilinear" : "catmull_rom";
}
inline const char* music_dscale(GpuTier gpu, bool cover) {
  if (!cover) return "nearest";
  return gpu != GpuTier::Full ? "bilinear" : "mitchell";
}
