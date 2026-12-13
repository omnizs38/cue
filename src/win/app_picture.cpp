// The film's picture (1.5, 7/12): the "imagem" panel's light, contrast, colour and detail, given to
// the engine on a glide (picture_adjust.h). The skip's dip to black and the pairing scene's grey
// used to move the engine's brightness and saturation alone; they are given here too, with the
// picture, so neither undoes the other.
#include "app.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace {

// the folder a film lives in, for "the next episode keeps it" (a path's case does not matter on
// Windows; a link's "folder" is everything before its last slash)
std::string folder_key(const std::string& path) {
  const size_t k = path.find_last_of("/\\");
  std::string f = k == std::string::npos ? std::string() : path.substr(0, k);
  for (char& c : f) c = (char)std::tolower((unsigned char)c);
  return f;
}

}  // namespace

// What the screen should show now: the film's picture (a slider under the hand at its level
// between steps), the file's own while the original is held, and nothing at all for a song (its
// picture is Cue's drawing, the cover or the spectrum, never the film's)
PictureLevels App::picture_aim() const {
  if (audio_only_ || picture_compare_) return {};
  PictureLevels l = PictureLevels::of(picture_);
  for (int i = 0; i < 4; ++i)
    if (!std::isnan(picture_live_[i])) l.v[i] = picture_live_[i];
  if (!device_.picture_detail()) l.v[3] = 0;  // (drawn by the processor: no detail pass, see DeviceTier)
  return l;
}

// A file is opening (its kind is known: configure_audio_mode). A film of the same folder as the
// last one keeps its picture (a series, episode after episode); any other film starts at the
// default. A song leaves the film's picture where it was for the next film and shows its own.
// Before the first frame, so a new film never shows the last one's picture for a moment.
void App::picture_for_file() {
  if (!audio_only_) {
    const std::string folder = folder_key(path_);
    if (folder != picture_folder_ || folder.empty()) {
      picture_ = store_.picture_default;
      picture_folder_ = folder;
    }
  }
  for (double& x : picture_live_) x = NAN;
  picture_compare_ = false;
  play_.in.picture = picture_;
  play_.in.picture_default = store_.picture_default;
  play_.in.picture_compare = false;
  picture_glide_.snap(picture_aim());
  send_picture();
}

// the panel moved something (a slider, a step, the reset, the held original): the picture glides there
void App::picture_changed() {
  picture_glide_.aim(picture_aim());
  ensure_anim();
}

bool App::step_picture(double dt) {
  if (picture_glide_.settled() && picture_sent_.known) return false;
  const bool moving = picture_glide_.step(dt, reduce_motion());
  send_picture();
  return moving;
}

// The engine gets the four values only when one changes by enough to show (a glide sends at the
// display's pace; a still picture sends nothing). The detail goes with the shader's other values
// (update_blur_cloud), at the same pace.
void App::send_picture() {
  if (!mpv_ok_) return;
  const PictureEngine e = picture_engine(picture_glide_.shown(), dip_dark_, gray_k_);
  const int d = picture_sent_.differs(e);
  auto put = [&](const char* k, double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.3f", std::fabs(v) < 5e-4 ? 0.0 : v);
    mpv_.set_async(k, b);
  };
  // (each one as it was sent: a value that moved too little to send is still owed)
  if (d & 1) { put("brightness", e.brightness); picture_sent_.e.brightness = e.brightness; }
  if (d & 2) { put("contrast", e.contrast); picture_sent_.e.contrast = e.contrast; }
  if (d & 4) { put("gamma", e.gamma); picture_sent_.e.gamma = e.gamma; }
  if (d & 8) { put("saturation", e.saturation); picture_sent_.e.saturation = e.saturation; }
  picture_sent_.known = true;
}
