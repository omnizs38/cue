#!/usr/bin/env python3
# The small size's preview sheet (1.5, Biel 9/12): what tools/preview_pequeno.cpp drew, before (the
# small size in teste-36), now, and the standard size beside them. The windows at one reduced scale
# (what the bar takes of each), then the bar, a menu, the mini player and the smallest window at
# their real pixels (1:1), where the pixel font can be judged; the home at half size.
#   python3 tools/preview_pequeno.py <dir> <screen tag: 4k or fhd> <title> <out.png>
import csv, os, sys
from PIL import Image, ImageDraw, ImageFont

D, TAG, TITLE, OUT = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4]
try:
    FONT = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 22)
    BOLD = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 24)
    BIG = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 32)
except OSError:
    FONT = BOLD = BIG = ImageFont.load_default()
BG, FG, DIM, HI = (20, 20, 22), (235, 235, 235), (160, 160, 165), (240, 200, 90)

rows = {}
with open(os.path.join(D, "manifest.tsv")) as f:
    for r in csv.reader(f, delimiter="\t"):
        rows[(r[0], r[1])] = dict(cw=int(r[2]), ch=int(r[3]), s=float(r[4]), ps=float(r[5]), file=r[6],
                                  dock=[int(v) for v in r[7].split(",")], panel=[int(v) for v in r[8].split(",")])

STATES = [("antes", "pequeno no teste-36"), ("agora", "pequeno agora"), ("padrao", "padrão (não muda)")]


def img(state, view):
    m = rows[(TAG + "_" + state, view)]
    return Image.open(os.path.join(D, m["file"])).convert("RGB"), m


def num(v):
    return ("%g" % v).replace(".", ",")


blocks = []  # (kind, payload) laid out top to bottom


def text_block(t, font=FONT, color=FG, pad=10):
    blocks.append(("text", (t, font, color, pad)))


def row_block(cells, gap=24):
    blocks.append(("row", (cells, gap)))


def label_for(view, key, state):
    m = rows[(TAG + "_" + state, view)]
    v = m[key]
    a = rows[(TAG + "_antes", view)][key]
    if state == "agora" and v != a:
        return "%s → %s" % (num(a), num(v)), HI
    if state == "agora":
        return "%s (igual)" % num(v), FG
    return num(v), FG


text_block(TITLE, BIG, FG, 16)
text_block("O pequeno agora é sempre um degrau abaixo do padrão (4 vira 3, 3 vira 2, 2 vira 1,5), nunca menor que 1,5. Em amarelo, o que mudou.", FONT, DIM, 24)

# 1. the windows at one reduced scale
K = 0.25 if TAG == "4k" else 0.5
text_block("As janelas na mesma escala (%s do tamanho real): a barra de cada uma" % ("1/4" if K == 0.25 else "1/2"), BOLD, FG, 12)
for state, name in STATES:
    cells = []
    for view, vname in [("filme", "janela do filme"), ("metade", "meia tela"), ("maximizada", "maximizada")]:
        im, m = img(state, view)
        im = im.resize((int(m["cw"] * K), int(m["ch"] * K)), Image.LANCZOS)
        lab, col = label_for(view, "ps", state)
        cells.append((im, "%s: barra %s" % (vname, lab), col))
    blocks.append(("text", (name, BOLD, HI if state == "agora" else DIM, 6)))
    row_block(cells)

# 2. real pixels
text_block("Em tamanho real (1:1): a barra da meia tela, o menu de legendas na janela do filme, a janela mínima e o mini player", BOLD, FG, 12)


def crop_bar(im, m, pad=24):
    x, y, w, h = m["dock"]
    return im.crop((max(0, x - pad), max(0, y - pad), min(m["cw"], x + w + pad), min(m["ch"], y + h + pad)))


def crop_menu(im, m, pad=24):
    x, y, w, h = m["panel"]
    dx, dy, dw, dh = m["dock"]
    l, t = min(x, dx) - pad, min(y, dy) - pad
    r, b = max(x + w, dx + dw) + pad, max(y + h, dy + dh) + pad
    return im.crop((max(0, l), max(0, t), min(m["cw"], r), min(m["ch"], b)))


for view, vname, how in [("metade", "meia tela · barra", crop_bar), ("filme-legendas", "janela do filme · menu de legendas", crop_menu),
                         ("minima", "janela mínima", None), ("mini", "mini player", None)]:
    cells = []
    for state, name in STATES:
        im, m = img(state, view)
        if how:
            im = how(im, m)
        lab, col = label_for(view, "ps", state)
        cells.append((im, "%s: %s" % (name, lab), col))
    blocks.append(("text", (vname, BOLD, DIM, 6)))
    row_block(cells)

# 3. the home
KH = 0.5 if TAG == "4k" else 0.75
text_block("A home (%s do tamanho real), na janela do filme e maximizada" % ("1/2" if KH == 0.5 else "3/4"), BOLD, FG, 12)
for view, vname in [("home", "janela do filme"), ("home-maximizada", "maximizada")]:
    cells = []
    for state, name in STATES:
        im, m = img(state, view)
        k = KH if view == "home" else KH / 2
        im = im.resize((int(m["cw"] * k), int(m["ch"] * k)), Image.LANCZOS)
        lab, col = label_for(view, "s", state)
        cells.append((im, "%s: %s" % (name, lab), col))
    blocks.append(("text", ("home · " + vname, BOLD, DIM, 6)))
    row_block(cells)

# lay out
M = 28
W = 0
H = M
measure = ImageDraw.Draw(Image.new("RGB", (10, 10)))
for kind, p in blocks:
    if kind == "text":
        t, font, col, pad = p
        bb = measure.textbbox((0, 0), t, font=font)
        W = max(W, bb[2] + 2 * M)
        H += bb[3] + pad
    else:
        cells, gap = p
        w = sum(c[0].width for c in cells) + gap * (len(cells) - 1)
        W = max(W, w + 2 * M)
        H += max(c[0].height for c in cells) + 40 + 18
H += M
sheet = Image.new("RGB", (W, H), BG)
d = ImageDraw.Draw(sheet)
y = M
for kind, p in blocks:
    if kind == "text":
        t, font, col, pad = p
        d.text((M, y), t, font=font, fill=col)
        y += d.textbbox((0, 0), t, font=font)[3] + pad
    else:
        cells, gap = p
        x = M
        hmax = max(c[0].height for c in cells)
        for im, lab, col in cells:
            sheet.paste(im, (x, y + hmax - im.height))
            d.rectangle((x - 1, y + hmax - im.height - 1, x + im.width, y + hmax), outline=(70, 70, 75))
            d.text((x, y + hmax + 8), lab, font=FONT, fill=col)
            x += im.width + gap
        y += hmax + 40 + 18
sheet.save(OUT, optimize=True)
print(OUT, sheet.size)
