"""Transforma as cenas gravadas pelo simulador em imagens. O cenário é fictício."""
import random, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageFilter

L, A, KT, KM = 1920, 1080, 28.8, 2.9
B = Path(__file__).resolve().parent.parent / "build"
CAIXAS = [(4870, 5050, 60, 60), (4930, 5060, 50, 20), (4970, 4960, 70, 120), (5040, 4950, 45, 45), (5040, 5000, 30, 14), (5070, 4995, 60, 60)]
def F(t, b=True): return ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans%s.ttf" % ("-Bold" if b else ""), max(8, int(t)))
def iso(dx, dy, k): return (dx - dy) * k, (dx + dy) * k / 2

def cena(nome):
    ls = (B / nome).read_text().splitlines(); _, jx, jy, _, _, mapa = ls[0].split(); jx, jy = float(jx), float(jy)
    im = Image.new("RGB", (L, A), (13, 12, 14)); d = ImageDraw.Draw(im); r = random.Random(5)
    tela = lambda x, y: (L / 2 + iso(x - jx, y - jy, KT)[0], A * .46 + iso(x - jx, y - jy, KT)[1])
    for bx, by, w, h in CAIXAS:
        for i in range(bx, bx + w, 5):
            for j in range(by, by + h, 5):
                p = [tela(i, j), tela(i + 5, j), tela(i + 5, j + 5), tela(i, j + 5)]
                if max(q[0] for q in p) < 0 or min(q[0] for q in p) > L or max(q[1] for q in p) < 0 or min(q[1] for q in p) > A: continue
                v = r.randint(-5, 5); d.polygon(p, fill=(52 + v, 45 + v, 38 + v), outline=(38, 33, 28))
    luz = Image.new("L", (L, A), 70); ImageDraw.Draw(luz).ellipse((L/2-620, A*.46-400, L/2+620, A*.46+400), fill=255)
    im = Image.composite(im, Image.new("RGB", (L, A), (6, 6, 8)), luz.filter(ImageFilter.GaussianBlur(150))); d = ImageDraw.Draw(im, "RGBA")
    cx, cy = L / 2, A * .46                                                       # jogador
    d.ellipse((cx - 30, cy - 13, cx + 30, cy + 13), fill=(0, 0, 0, 130)); d.rounded_rectangle((cx - 15, cy - 78, cx + 15, cy), 10, fill=(122, 98, 70)); d.ellipse((cx - 13, cy - 104, cx + 13, cy - 78), fill=(196, 160, 126))
    if mapa == "1":
        m = lambda x, y: (L / 2 + iso(x - jx, y - jy, KM)[0], A / 2 + iso(x - jx, y - jy, KM)[1])
        for bx, by, w, h in CAIXAS: d.polygon([m(bx, by), m(bx + w, by), m(bx + w, by + h), m(bx, by + h)], fill=(44, 58, 78, 190))
        for bx, by, w, h in CAIXAS: d.line([m(bx, by + h), m(bx, by), m(bx + w, by)], fill=(200, 214, 232, 220), width=4)
        x, y = m(jx, jy)
        for w, c in ((7, (0, 0, 0)), (3, (255, 255, 255))): d.line((x-11, y-6, x+11, y+6), fill=c, width=w); d.line((x-11, y+6, x+11, y-6), fill=c, width=w)
        for ux, uy, c in ((5060, 4970, (56, 150, 255)), (4900, 5080, (74, 222, 128))): x, y = m(ux, uy); d.polygon([(x-13, y), (x, y-7), (x+13, y), (x, y+7)], fill=c, outline=(10, 14, 22))
    d.rectangle((L*.2, A*.87, L*.8, A), fill=(24, 21, 19)); d.ellipse((L*.17, A*.8, L*.27, A*1.0), fill=(120, 16, 16), outline=(70, 60, 48), width=6); d.ellipse((L*.73, A*.8, L*.83, A*1.0), fill=(20, 40, 130), outline=(70, 60, 48), width=6)
    ca = lambda v: tuple(int(float(c) * 255) for c in v)                          # daqui em diante: só o que o plugin desenhou
    for l in ls[1:]:
        t = l.split()
        if t[0] == "T": n = list(map(float, t[1:7])); d.polygon(list(zip(n[::2], n[1::2])), fill=ca(t[7:11]))
        if t[0] == "C": x, y, rr, e = map(float, t[1:5]); d.ellipse((x-rr-e/2, y-rr-e/2, x+rr+e/2, y+rr+e/2), outline=ca(t[5:9]), width=max(1, round(e)))
        if t[0] == "X": x, y, s = map(float, t[1:4]); d.text((x, y), " ".join(t[8:]), font=F(s * .82), fill=ca(t[4:8]))
    return im

cs = [("cena_waypoint.txt", "1. Mapa aberto: alvo travado no waypoint", "O anel marca o alvo no mapa e a seta aponta para ele"),
      ("cena_visivel.txt", "2. Mapa fechado: alvo já visível", "Um marcador aparece em cima do lugar")]
o = Image.new("RGB", (len(cs) * 1310 + 30, 850), (12, 12, 16)); d = ImageDraw.Draw(o)
for k, (n, t, s) in enumerate(cs):
    x = 30 + k * 1310; d.text((x, 20), t, font=F(32), fill=(245, 245, 245)); d.text((x, 64), s, font=F(23, False), fill=(180, 184, 196)); o.paste(cena(n).resize((1280, 720), Image.LANCZOS), (x, 108))
o.save(sys.argv[1])
