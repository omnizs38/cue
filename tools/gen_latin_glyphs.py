"""Generates src/ui/latin_glyphs.inc: the letters of Latin Extended-A (U+0100 to U+017F) that no
font of Cue draws (1.5, the QA of 9/12, item 11; Biel's yes). Without them a name lost its letters:
"Lietuvių" came out "Lietuvi", "Latviešu" "Latvieu", "Slovenščina" "Slovenčina", "Dvořák" "Dvoák".

Each one is made in the Omni's own grammar, from the Omni's own letter and a mark Cue already draws
on another letter: the caron as the Omni's circumflex turned over (the V of č), the ring of the
degree sign (as on å), the cedilla of ç, the acute of ó, the apostrophe, the middle dot. The marks
no letter of Cue has are drawn the same way: the ogonek (ą) as the cedilla turned over and hung on
the right, the stroke of ł across the stem, the double acute of ő as two upright ticks (two acutes
slanted would be the Omni's tilde). Lowercase marks sit on rows 2 and 3, touching the letter, as on
á; capitals' on rows 0 and 1, as on Á; marks below on rows 9 and 10, as on ç.

Eight capitals the fallback table has are drawn here too (Č Ě Ň Ž Ć Ń Ŕ Ź): its 10 px grid leaves
one row over a capital, so their caron and acute were one dot ("Čeština" read "Ċeština"). Letters that
were drawn and left out, because next to their neighbours at 1x and 2x they read wrong (ANDAMENTO,
section 54): listed in LEFT_OUT, with why. The rest of the block (č, ć, ž, ň, ā, ğ...) comes from the
fallback table (Fusion Pixel), as before.

Run: python3 tools/gen_latin_glyphs.py   (reads src/ui/assets.inc; plain Python; --check: compare only)
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "src/ui/latin_glyphs.inc")
ROWS = 12

# (1.5) drawn, compared, and left out: the letter would read as another one. Kept here so a later
# hand sees what was tried
LEFT_OUT = {
}


def c_literal(seq):
    out = bytearray()
    for part in re.findall(r'"((?:[^"\\]|\\.)*)"', seq):
        i = 0
        while i < len(part):
            if part[i] == "\\" and part[i + 1] == "x":
                out.append(int(part[i + 2:i + 4], 16)); i += 4
            elif part[i] == "\\":
                out.append(ord(part[i + 1])); i += 2
            else:
                out.append(ord(part[i])); i += 1
    return out.decode("utf-8")


def omni():
    src = open(os.path.join(ROOT, "src/ui/assets.inc"), encoding="utf-8").read()
    body = src[src.index("kGlyphs[]"):src.index("kBitmaps[]")]
    g = {}
    for m in re.finditer(r'^  \{(.*?), (\d+), "([.#]+)"\},$', body, re.M):
        w, rows = int(m.group(2)), m.group(3)
        g[c_literal(m.group(1))[0]] = [list(rows[y * w:(y + 1) * w]) for y in range(ROWS)]
    return g


class Glyph:
    def __init__(self, base):
        self.px = [r[:] for r in base]

    @property
    def w(self):
        return len(self.px[0])

    def widen(self, n=1, left=False):
        for r in self.px:
            if left:
                r[0:0] = ["."] * n
            else:
                r.extend(["."] * n)
        return self

    def clear_rows(self, *rows):
        for y in rows:
            self.px[y] = ["."] * self.w
        return self

    def dot(self, x, y):
        while x >= self.w - 1:  # (the last column stays the spacing)
            self.widen()
        self.px[y][x] = "#"
        return self

    def mark(self, x, y, pattern):
        for dy, line in enumerate(pattern):
            for dx, ch in enumerate(line):
                if ch == "#":
                    self.dot(x + dx, y + dy)
        return self

    def ink_right(self, y):
        """The rightmost inked column of a row."""
        cols = [x for x, ch in enumerate(self.px[y]) if ch == "#"]
        return max(cols) if cols else 0

    def rows(self):
        return "".join("".join(r) for r in self.px)


CARON = ["#.#", ".#."]
ACUTE = ["..#", ".#."]
CIRC = [".#.", "#.#"]
DACUTE = [".#.#", ".#.#"]  # (two upright ticks: slanted, it is the Omni's tilde)
RING = [".#.", "#.#", ".#."]
APOS = ["#", "#"]
BELOW = ["..#", ".#."]     # the cedilla / comma below of ç: rows 9 and 10


def build(O):
    def g(ch):
        return Glyph(O[ch])

    def ogonek(x_letter):  # hung under the letter's right foot, turned over: < (rows 8, 9, 10)
        gl = g(x_letter)
        r = gl.ink_right(8)
        return gl.mark(r - 1, 9, ["#.", ".#"])

    out = {}
    lower_caron = lambda ch: g(ch).mark(0, 2, CARON)
    upper_caron = lambda ch: g(ch).mark(1, 0, CARON)
    # ── lowercase ──
    out["ą"] = ogonek("a")
    out["ę"] = ogonek("e")
    out["ų"] = ogonek("u")
    out["į"] = g("i").mark(0, 9, ["#.", ".#"])
    out["ď"] = g("d").mark(5, 2, APOS)      # (a column clear of the stem: tight, it read as a bold d)
    out["ľ"] = g("l").mark(2, 2, APOS)
    out["ť"] = g("t").mark(3, 2, APOS)
    out["ř"] = lower_caron("r")
    out["š"] = lower_caron("s")
    out["ś"] = g("s").mark(0, 2, ACUTE)
    out["ŝ"] = g("s").mark(0, 2, CIRC)
    out["ş"] = g("s").mark(-1, 9, BELOW)
    out["ţ"] = g("t").mark(0, 9, BELOW)
    out["ģ"] = g("g").mark(0, 2, ACUTE)       # (Latvian's comma over g, which hangs below)
    out["ķ"] = g("k").mark(0, 9, BELOW)
    out["ļ"] = g("l").mark(-1, 9, BELOW)
    out["ņ"] = g("n").mark(0, 9, BELOW)
    out["ŗ"] = g("r").mark(-1, 9, BELOW)
    out["ĺ"] = g("l").mark(0, 0, ACUTE)
    out["ŀ"] = g("l").dot(2, 5)
    l = g("l").widen(1, left=True)            # ł: the stem one column in, a stroke across it
    out["ł"] = l.mark(0, 4, ["..#", ".#.", "#.."])
    h = g("h").widen(1, left=True)            # ħ: the stroke across the ascender
    out["ħ"] = h.dot(0, 3).dot(2, 3)
    out["ĥ"] = g("h").mark(0, 0, CIRC)
    out["ĵ"] = g("j").clear_rows(2).mark(1, 2, CIRC)
    out["ı"] = g("i").clear_rows(2)
    ij = Glyph([a + b for a, b in zip(O["i"], O["j"])])
    out["ĳ"] = ij
    out["ĸ"] = Glyph([list(r) for r in [".....", ".....", ".....", ".....", "#..#.", "#.#..", "##...", "#.#..", "#..#.", ".....", ".....", "....."]])
    out["ŋ"] = g("n").mark(1, 9, ["..#", "##."])
    out["ŉ"] = Glyph([a + b for a, b in zip(O["'"], O["n"])])
    out["ő"] = g("o").mark(0, 2, DACUTE)
    out["ű"] = g("u").mark(0, 2, DACUTE)
    out["ů"] = g("u").mark(1, 1, RING)
    out["ŧ"] = g("t").mark(0, 6, ["###"])
    out["ſ"] = g("f").clear_rows(4).dot(1, 4)
    out["œ"] = Glyph([list(r) for r in [".......", ".......", ".......", ".......", ".#.##..", "#.#..#.", "#.####.", "#.#....", ".#.###.", ".......", ".......", "......."]])
    # ── capitals ──
    out["Ą"] = ogonek("A")
    out["Ę"] = ogonek("E")
    out["Ų"] = ogonek("U")
    out["Į"] = ogonek("I")
    out["Ď"] = upper_caron("D")
    out["Ř"] = upper_caron("R")
    out["Š"] = upper_caron("S")
    out["Ť"] = upper_caron("T")
    out["Ś"] = g("S").mark(0, 0, ACUTE)
    out["Ŝ"] = g("S").mark(1, 0, CIRC)
    out["Ş"] = g("S").mark(0, 9, BELOW)
    out["Ţ"] = g("T").mark(0, 9, BELOW)
    out["Ģ"] = g("G").mark(0, 9, BELOW)
    out["Ķ"] = g("K").mark(0, 9, BELOW)
    out["Ļ"] = g("L").mark(0, 9, BELOW)
    out["Ņ"] = g("N").mark(0, 9, BELOW)
    out["Ŗ"] = g("R").mark(0, 9, BELOW)
    out["Ĺ"] = g("L").mark(0, 0, ACUTE)
    out["Ľ"] = g("L").mark(2, 2, APOS)
    out["Ŀ"] = g("L").dot(2, 5)
    L = g("L").widen(1, left=True)            # Ł: the stem one column in, the stroke across it
    out["Ł"] = L.mark(0, 4, ["..#", ".#.", "#.."])
    out["Ħ"] = g("H").mark(0, 3, ["#####"])
    out["Ĥ"] = g("H").mark(1, 0, CIRC)
    out["Ĵ"] = g("J").mark(2, 0, CIRC)
    out["İ"] = g("I").dot(1, 0)
    out["Ĳ"] = Glyph([a + b for a, b in zip(O["I"], O["J"])])
    out["Ŋ"] = g("N").mark(2, 9, ["..#", "##."])
    out["Ő"] = g("O").mark(0, 0, DACUTE)
    out["Ű"] = g("U").mark(0, 0, DACUTE)
    out["Ů"] = g("U").mark(1, 0, RING)        # (nestled between the arms: a capital has two rows above)
    out["Ŧ"] = g("T").mark(1, 5, ["###"])
    # (the fallback table has these capitals, but its 10 px grid leaves one row over a capital: their
    # caron and acute were one dot, "Čeština" read "Ċeština", Ć Ń Ź as Ċ Ṅ Ż. Drawn as the others)
    out["Č"] = upper_caron("C")
    out["Ě"] = upper_caron("E")
    out["Ň"] = upper_caron("N")
    out["Ž"] = upper_caron("Z")
    out["Ć"] = g("C").mark(0, 0, ACUTE)
    out["Ń"] = g("N").mark(0, 0, ACUTE)
    out["Ŕ"] = g("R").mark(0, 0, ACUTE)
    out["Ź"] = g("Z").mark(0, 0, ACUTE)
    out["Œ"] = Glyph([list(r) for r in ["........", "........", ".######.", "#..#....", "#..#....", "#..####.", "#..#....", "#..#....", ".######.", "........", "........", "........"]])
    for ch in LEFT_OUT:
        out.pop(ch, None)
    return out


def c_bytes(ch):
    return "".join("\\x%02x" % b for b in ch.encode("utf-8"))


def main():
    O = omni()
    glyphs = build(O)
    for ch, gl in glyphs.items():
        assert 0x100 <= ord(ch) <= 0x17F and ch not in O, ch
        assert all(len(r) == gl.w for r in gl.px) and all(c == "." for r in gl.px for c in r[-1:]), ch  # (the spacing column)
    lines = [
        "// Generated by tools/gen_latin_glyphs.py. Do not edit by hand.",
        "// (1.5) Latin Extended-A letters no font of Cue had, in the Omni's grammar: its letter and a mark",
        "// Cue draws on another one (the caron of c-caron, the degree sign's ring, the cedilla of c-cedilla, the",
        "// acute of o-acute). The ogonek, the stroke of l-stroke and the double acute drawn in the same way.",
        "// Included in gfx.cpp's kExtraGlyphs; they win over the fallback table.",
    ]
    for ch in sorted(glyphs, key=ord):
        gl = glyphs[ch]
        lines.append('    {"%s", %d, "%s"},  // U+%04X' % (c_bytes(ch), gl.w, gl.rows(), ord(ch)))
    text = "\n".join(lines) + "\n"
    if "--check" in sys.argv:  # (tools/test.sh: the table is what this file makes)
        same = open(OUT, encoding="utf-8").read() == text
        print("latin glyphs %s: %d letters" % ("ok" if same else "OUT OF DATE (run tools/gen_latin_glyphs.py)", len(glyphs)))
        sys.exit(0 if same else 1)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("wrote %s: %d letters (%d left out)" % (OUT, len(glyphs), len(LEFT_OUT)))


if __name__ == "__main__":
    main()
