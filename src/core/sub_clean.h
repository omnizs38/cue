// (1.5) A downloaded subtitle written again by Cue (Biel, 30/11: "reforçar ainda mais a segurança").
// The engine never reads the file that came from the internet: Cue reads its timings and its words
// and writes a new one from them, with only what a subtitle needs. srt and vtt come out as srt
// (italic, bold, underline, a colour, the place on the screen: {\an8}); ass and ssa come out as ass
// (its styles, and in each line the tags that set the font, its size, colour, border and shadow,
// the place, a fade, karaoke).
//
// Left out: fonts and pictures inside the file ([Fonts], [Graphics]: the engine would open them,
// and fonts have had their flaws), drawings (\p), animations (\t), shapes as clips, every tag Cue
// does not know, comments, control characters, and anything out of measure (a blur of 500, a font
// of 9000 points, a line of 100 000 characters, a million lines): each number is held in a range,
// each line and the whole file have a size. A file with no line left is no subtitle.
#pragma once
#include <optional>
#include <string>

namespace sub_clean {

inline constexpr size_t kMaxCues = 20000;     // a long film has 1 500 to 3 000
inline constexpr size_t kMaxLineChars = 400;  // bytes of text in one line on the screen
inline constexpr size_t kMaxLines = 8;        // lines in one subtitle (srt)

// text: UTF-8 (sub_fetch::accept has made it so); ext: "srt", "vtt", "ass" or "ssa".
// Answers the new file and its kind ("srt" or "ass"), or nothing when no line is left
struct Clean {
  std::string text, ext;
};
std::optional<Clean> rebuild(const std::string& text, const std::string& ext);

}  // namespace sub_clean
