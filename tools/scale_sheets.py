#!/usr/bin/env python3
# The interface-size gallery's sheets (1.5): the windows tools/scale_gallery.cpp drew, one sheet per
# screen and size. Each window is drawn inside its screen, at the screen's proportion (the same width
# for every screen on the sheet), so what the controls take of the screen and of the picture can be
# compared between screens; under them, the bar and a menu at their real pixels (1:1), where the
# pixel font's strokes can be judged.
#   python3 tools/scale_sheets.py <gallery dir> <out dir> [before dir]   (before: before and after side by side)
import csv, os, sys
from PIL import Image, ImageDraw, ImageFont

SRC, OUT = sys.argv[1], sys.argv[2]
BEFORE = sys.argv[3] if len(sys.argv) > 3 else None
os.makedirs(OUT, exist_ok=True)

VIEWS = [("filme-barra", "janela do filme (16:9)"), ("maximizada-configuracoes", "maximizada · configurações"),
         ("telacheia-legendas", "tela cheia · legendas"), ("metade-mais", "metade da tela · menu ..."),
         ("celular-barra", "vídeo de celular"), ("celular-legendas", "vídeo de celular · legendas"),
         ("minima-barra", "janela mínima"), ("minima-estilo", "janela mínima · estilo"),
         ("filme-online", "legendas online"), ("filme-aviso", "aviso"),
         ("home-recentes", "home · recentes"), ("home-pasta", "home · pasta grande"),
         ("musica", "música"), ("mini", "mini player"), ("boas-vindas", "boas-vindas (tamanho)"),
         ("celular-controle", "controle pelo celular")]
CELL_W = 720  # the screen's width on the sheet
try:
    FONT = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 18)
    BIG = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 28)
except OSError:
    FONT = BIG = ImageFont.load_default()


def manifest(d):
    rows = {}
    if not d:
        return rows
    with open(os.path.join(d, "manifest.tsv")) as f:
        for r in csv.reader(f, delimiter="\t"):
            if len(r) < 12:
                continue
            rows[(r[0], int(r[1]), r[2])] = dict(screen=r[0], size=int(r[1]), view=r[2], window=r[3], cw=int(r[4]), ch=int(r[5]),
                                                 s=float(r[6]), ps=float(r[7]), file=r[8], sw=int(r[9]), sh=int(r[10]), dpi=int(r[11]),
                                                 dock=[int(v) for v in r[12].split(",")] if len(r) > 12 else [0, 0, 0, 0],
                                                 panel=[int(v) for v in r[13].split(",")] if len(r) > 13 else [0, 0, 0, 0])
    return rows


def on_screen(d, m):
    """the window inside a screen-shaped frame at CELL_W wide, centred (maximized and full screen fill it)"""
    k = CELL_W / m["sw"]
    frame = Image.new("RGB", (CELL_W, round(m["sh"] * k)), (52, 54, 60))
    im = Image.open(os.path.join(d, m["file"])).convert("RGB")
    w, h = max(1, round(im.width * k)), max(1, round(im.height * k))
    small = im.resize((w, h), Image.LANCZOS)
    frame.paste(small, ((CELL_W - w) // 2, (frame.height - h) // 2 if m["window"] != "maximizada" else 0))
    return frame


def label(m):
    half = " (meio pixel)" if m["ps"] != int(m["ps"]) else ""
    return f'{m["window"]} {m["cw"]}x{m["ch"]} · {m["ps"]:g} px por pixel de arte{half}'


def crop_rect(d, m, r, pad, max_w=1400):
    """a part of the window at its real pixels (1:1): the bar or the open menu, with a little air"""
    im = Image.open(os.path.join(d, m["file"])).convert("RGB")
    x, y, w, h = r
    if w <= 0:
        return None
    p = int(pad * m["ps"])
    box = [max(0, x - p), max(0, y - p), min(im.width, x + w + p), min(im.height, y + h + p)]
    if box[2] - box[0] > max_w:
        box[2] = box[0] + max_w
    return im.crop(tuple(box))


def sheet(rows, d, screen, size, title):
    tiles = []
    for view, name in VIEWS:
        m = rows.get((screen, size, view))
        if not m:
            continue
        tiles.append((name, label(m), on_screen(d, m)))
    if not tiles:
        return None
    cols = 4
    th = max(t[2].height for t in tiles) + 56
    grid = Image.new("RGB", (cols * (CELL_W + 16) + 16, ((len(tiles) + cols - 1) // cols) * th + 60), (24, 24, 28))
    g = ImageDraw.Draw(grid)
    g.text((16, 14), title, font=BIG, fill=(255, 255, 255))
    for i, (name, lab, im) in enumerate(tiles):
        x, y = 16 + (i % cols) * (CELL_W + 16), 60 + (i // cols) * th
        g.text((x, y), name, font=FONT, fill=(255, 205, 140))
        g.text((x, y + 22), lab, font=FONT, fill=(190, 190, 200))
        grid.paste(im, (x, y + 48))
    # the bar and a menu at 1:1
    m = rows.get((screen, size, "filme-barra"))
    mm = rows.get((screen, size, "maximizada-configuracoes"))
    crops = []
    if m and (c := crop_rect(d, m, m["dock"], 3)) is not None:
        crops.append(("a barra do filme, pixels reais (1:1)", c))
    if mm and (c := crop_rect(d, mm, mm["panel"], 3)) is not None:
        crops.append(("configurações na janela maximizada, pixels reais (1:1)", c))
    ch = max([c[1].height for c in crops] + [0]) + 40
    cw = sum(c[1].width + 24 for c in crops) + 16
    out = Image.new("RGB", (max(grid.width, cw), grid.height + ch + 20), (24, 24, 28))
    out.paste(grid, (0, 0))
    o = ImageDraw.Draw(out)
    x = 16
    for name, c in crops:
        o.text((x, grid.height + 4), name, font=FONT, fill=(255, 205, 140))
        out.paste(c, (x, grid.height + 30))
        x += c.width + 24
    return out


after = manifest(SRC)
before = manifest(BEFORE)
names = ["pequena", "padrao", "grande", "maior"]
for (screen, size) in sorted({(k[0], k[1]) for k in after}):
    title = f"{screen} · interface {names[size]}"
    a = sheet(after, SRC, screen, size, title + (" · depois" if BEFORE else ""))
    if BEFORE:
        b = sheet(before, BEFORE, screen, size, title + " · antes")
        if b is not None and a is not None:
            both = Image.new("RGB", (a.width + b.width + 24, max(a.height, b.height)), (60, 60, 66))
            both.paste(b, (0, 0)); both.paste(a, (b.width + 24, 0))
            a = both
    if a is not None:
        a.save(os.path.join(OUT, f"{screen}_{names[size]}.png"), optimize=True)
        print(f"{screen}_{names[size]}.png", a.size)
