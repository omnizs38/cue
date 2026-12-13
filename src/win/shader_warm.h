// The shader warm-up (1.4.2, 26/11). The engine draws with shaders it compiles the first time it
// needs each one, on the thread that draws the picture: while it compiles, the picture stands still.
// A song with its cover needs some twenty a film never uses (the cover, its light and shadow, the
// passage from the film), and on the author's PC the first song after installing stood still for
// 1.07 s, in the middle of the passage (his screen recording, 26/11, 19:45). Compiled once they are
// kept in the shader-cache folder; the uninstaller takes that folder with the rest.
//
// So the first time Cue opens on a PC (or after a new version, another kind of graphics, or a cache
// that went away), 1.5 s after its engine is ready, a helper (`Cue.exe --shader-warm`) plays songs
// and tiny films of its own in an engine set up like Cue's, in a cloaked window on Cue's screen, at
// the lowest priority of the processor and of the graphics card, and turns on each of Cue's
// drawings once: the engine compiles them into the same folder, and Cue's own engine finds them
// there. A file opened meanwhile does not end it (the person who opens Cue for the first time rarely
// rests at the home): Cue holds it still (suspended) while something plays, and lets it go on at
// the home or with the pause, so a film never shares the graphics card with it. The helper is never needed for anything to work.
#pragma once
#include <string>
#include <vector>

// What the warm-up prepared, written in shader-cache\warm.txt when it ends well. Made again when
// any part changes: this list of steps, the shader file, Cue's version, the kind of graphics.
inline constexpr int kShaderWarmSteps = 7;  // 7: a film's picture adjusted (1.5, 7/12); 6: the three kinds of song first, their sizes after (26/11, 23h30)
// (23h40: held still by Cue while it plays; the steps unchanged, the mark too)
std::string shader_warm_mark(const std::string& gpu_tier);

int shader_warm_main(const std::vector<std::string>& args);
