<p align="center">
  <img src="docs/readme/hero.en.png" alt="Cue playing a video, with its ambient light glowing around the window" width="100%">
</p>

<h1 align="center">Cue</h1>

<p align="center">
  <b>The video is the interface.</b><br>
  A free, open-source video and audio player for Windows. Lightweight, local, and built around your content.
</p>

<div align="center">

**[Download Cue](https://github.com/tinypeep/cue/releases/latest)** · [Português](README.pt-BR.md) · [Changelog](docs/CHANGELOG.md) · [Manifesto](MANIFESTO.md)

</div>

<p align="center">
  <img src="docs/readme/subtitles.en.png" alt="Subtitles online, new in 1.5: found in your language, from OpenSubtitles.com, picked and synced for you." width="100%">
</p>
<p align="center">
  <img src="docs/readme/volume.en.png" alt="Balanced volume, new in 1.5: explosions down, voices up." width="49.2%">
  <img src="docs/readme/upnext.en.png" alt="Up next, new in 1.5: the next episode plays itself." width="49.2%">
</p>
<p align="center">
  <img src="docs/readme/picture.en.png" alt="Picture, new in 1.5: brightness, contrast, intensity and sharpness." width="100%">
</p>
<p align="center">
  <img src="docs/readme/light.en.png" alt="Light that follows the scene: ambient lighting, straight from the video." width="100%">
</p>
<p align="center">
  <img src="docs/readme/music.en.png" alt="Music looks good too: cover art and a pixel spectrum." width="49.2%">
  <img src="docs/readme/remote.en.png" alt="Your phone is the remote: scan a QR code, no app to install." width="49.2%">
</p>
<p align="center">
  <img src="docs/readme/mini.en.png" alt="Mini player: keep watching while you work." width="100%">
</p>

## Made for watching

- Minimal pixel interface with two control styles and four sizes that follow the window and the screen's DPI, up to 8K.
- Subtitles with font, size, position, and timing controls.
- **New in 1.5:** subtitles online. When a film has none in your language, Cue finds them on [OpenSubtitles.com](https://www.opensubtitles.com), picks the best one, and syncs it. Pick another version or search again from the subtitle menu.
- **New in 1.5:** balanced volume. Quieter explosions and dialogue at one level, for films, music, or both.
- **New in 1.5:** picture controls. Brightness, contrast, intensity, and sharpness, for one film or as your default.
- Dynamic ambient lighting that follows the scene.
- Audio-only playback with a pixel spectrum visualization that follows the music.
- One window by default (with an option to open Explorer files in new windows), saved playback positions, and on-demand timeline previews.
- Up next: a temporary file/folder queue one click away in the control bar, shared with the phone remote. **New in 1.5:** the next episode plays by itself, and the queue shows the folder's whole season in order.
- Eight languages, selected automatically from Windows or changed in the app.
- A phone remote with a throwback click wheel: pair with a QR code, no app to install. Time, volume and up next modes.

## Get started

Download `Cue-1.5-Setup.exe` from the [latest release](https://github.com/tinypeep/cue/releases/latest) and run it. **Windows x64.** No administrator privileges required.

Open a file, drag it onto Cue, or use **Open with** in File Explorer.

| Shortcut | Action |
|---|---|
| Space | Play / pause |
| F or double-click | Fullscreen |
| ← / → | Seek 5 seconds |
| Page Up / Page Down | Previous / next chapter |
| 0–9 | Seek to 0–90% of a video (full player) |
| C | Subtitle controls |
| N / P | Next file, when Cue found one / previous file in the queue |
| Ctrl+O | Open a file |
| Q | Up next queue |
| Ctrl+Shift+O | Open a folder |
| Esc | Close a panel, leave fullscreen, or return home |

More controls and settings: [User guide](docs/GUIDE.md).

## Build

Use `build.bat` in an MSVC x64 developer prompt, `make CROSS=` with MinGW-w64, or `make` on Linux with `g++-mingw-w64-x86-64`.
Place the release's `libmpv-2.dll` in `build/Cue/`. Run `make setup` to build the installer.

Portable tests: `bash tools/test.sh` (or `tools\native-tests.bat` on Windows with MSYS2). Playback and native interactions require Windows validation.

[Architecture](docs/ARCHITECTURE.md) · [Languages](docs/LANGUAGES.md) · [Releases](docs/UPDATES.md) · [Performance](docs/PERFORMANCE.md) · [Release checks](docs/RELEASE-CHECKLIST.md)

## Thanks

The Russian translation was reviewed with help from [omni38](https://github.com/omnizs38). See [Acknowledgments](docs/THANKS.md).

## License

Cue's code is **GPL-3.0-or-later**. Fonts and third-party components retain their own licenses. See [LICENSE](LICENSE), [copyright](COPYRIGHT.md), and [component licenses](docs/LICENSES.md). What Cue sends and keeps: [privacy policy](PRIVACY.md).

Corresponding playback engine sources are provided as `Cue-1.5-Engine-Source.zip` on the [release page](https://github.com/tinypeep/cue/releases/tag/v1.5).

Forks and modified builds: [NOTICE](NOTICE.md) · [Branding and build identity](docs/BRANDING.md).
