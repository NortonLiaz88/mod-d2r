"""Prévia de estilos para o automapa do D2R.

Respeita os limites do MaxiMap.dc6: quadros de até 16x32 px, um por tile,
sem transparência parcial. Uso: python3 gerar_previa_mapa.py [visao_geral.png]
O argumento opcional é a folha com os ícones originais (painel "Hoje").
"""
import random, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

W, H, ESC = 16, 32, 3
AQUI = Path(__file__).resolve().parent

# ---------- masmorra de exemplo ----------
N = 27
SALAS = [(1, 9, 7, 7), (11, 1, 7, 6), (11, 10, 6, 6), (20, 8, 6, 8), (10, 19, 8, 6), (1, 20, 5, 5), (21, 20, 5, 5)]
CORR = [(8, 12, 3, 2), (13, 7, 2, 3), (17, 12, 3, 2), (13, 16, 2, 3), (6, 22, 4, 2), (18, 22, 3, 2), (22, 16, 2, 4)]
CHAO = {(x + a, y + b) for x, y, w, h in SALAS + CORR for a in range(w) for b in range(h)}
ITENS = [("waypoint", 4, 12), ("saida", 14, 2), ("bau", 24, 9), ("santuario", 14, 13), ("chefe", 14, 22), ("bau", 2, 22), ("saida", 23, 23)]
JOGADOR = (6, 14)

# ---------- ícones ----------
ART = {
"saida": ["........GGG", "........GGg", ".....GGGGGg", ".....GGgGGg", "..GGGGGgGGg", "..GGgGGgGGg", "GGGGgGGgGGg", "GGgGgGGgGGg"],
"waypoint": ["......B......", "....BBBBB....", "..BBB.L.BBB..", "BBB..LLL..BBB", "..BBB.L.BBB..", "....BBBBB....", "......B......"],
"chefe": ["..WWWWW..", ".WWWWWWW.", "WWWWWWWWW", "WRRWWWRRW", "WRRWWWRRW", "WWWWKWWWW", ".WWWWWWW.", "..WKWKW..", "..WKWKW.."],
"bau": [".YYYYYYYYY.", "YOOOOOOOOOY", "YOOOOOOOOOY", "YYYYYKYYYYY", "YOOOYKYOOOY", "YOOOOOOOOOY", "YYYYYYYYYYY"],
"santuario": ["...C...", "..CCC..", ".CCWCC.", ".CWWWC.", "..CWC..", "...S...", "..SSS..", ".SSSSS."],
}
NATAL = dict(ART)
NATAL.update({
"saida": [".....Y.....", "....YYY....", ".....G.....", "....GGG....", "...GGRGG...", "....GGG....", "..GGGGGGG..", ".GGYGGGRGG.", "...GGGGG...", ".GGGRGGGGG.", "GGYGGGGYGGG", "....OOO....", "....OOO...."],
"waypoint": [".....L.....", ".L...L...L.", "..L.LLL.L..", "...L.L.L...", ".L..LLL..L.", "LLLLLBLLLLL", ".L..LLL..L.", "...L.L.L...", "..L.LLL.L..", ".L...L...L.", ".....L....."],
"chefe": [".....RRR.", "...RRRRRW", "..RRRRRRW", ".RRRRRRR.", "WWWWWWWWW", "WWWWWWWWW", "WKKWWWKKW", "WKKWWWKKW", "WWWWKWWWW", ".WWWWWWW.", "..WKWKW.."],
"bau": ["..YY.YY..", "...YYY...", "RRRRYRRRR", "RRRRYRRRR", "YYYYYYYYY", "RRRRYRRRR", "RRRRYRRRR", "RRRRYRRRR"],
"santuario": ["...Y...", "..YYY..", "..YOY..", "...K...", "..WWW..", "..WRW..", "..RWW..", "..WWR..", ".GGGGG."],
})
CORES = {"G": (74, 222, 128), "g": (22, 130, 70), "B": (56, 150, 255), "L": (170, 225, 255), "W": (244, 240, 230), "R": (226, 48, 48),
         "K": (24, 20, 24), "Y": (255, 214, 84), "O": (166, 98, 34), "C": (200, 130, 255), "S": (150, 150, 165)}

ESTILOS = {
 "limpo": dict(chao=[(44, 58, 78)] * 3 + [(48, 63, 84)], topo=(214, 226, 240), lado=(112, 134, 164), frente=(150, 172, 200), art=ART, borda=(10, 14, 22), cores={}),
 "pergaminho": dict(chao=[(203, 176, 128), (199, 171, 122), (207, 181, 134)], topo=(74, 44, 22), lado=(128, 88, 50), frente=(74, 44, 22), art=ART, borda=(52, 30, 16),
      cores={"G": (60, 150, 74), "g": (26, 84, 42), "B": (28, 84, 168), "L": (120, 180, 236), "R": (190, 30, 24), "Y": (240, 190, 60), "C": (140, 62, 176), "S": (110, 92, 76)}),
 "natal": dict(chao=[(196, 216, 234), (204, 222, 239), (189, 210, 230)], topo=(255, 255, 255), lado="bengala", frente=(120, 160, 196), art=NATAL, borda=(20, 34, 58),
      cores={"G": (34, 148, 72), "L": (30, 120, 220), "B": (255, 255, 255)}),
}

def linha_chao(k): return 2 * (k + 1) if k < 4 else 2 * (7 - k)

def quadro_tile(e, chao, nw, ne, semente):
    """Um quadro 16x32: chão + paredes de trás (NW/NE), tudo no mesmo desenho."""
    q = Image.new("RGBA", (W, H)); p = q.load(); r = random.Random(semente)
    if chao:
        cor = r.choice(e["chao"])
        for k in range(8):
            m = linha_chao(k)
            for x in range(8 - m, 8 + m): p[x, 24 + k] = cor + (255,)
    alt = 5 if chao else 1
    for lado, ativo in (("nw", nw), ("ne", ne)):
        if not ativo: continue
        for i in range(8):
            x = i if lado == "nw" else 8 + i
            base = 27 - i // 2 if lado == "nw" else 24 + i // 2
            if not chao:
                p[x, base] = e["frente"] + (255,); p[x, base - 1] = e["frente"] + (255,)
                continue
            for a in range(alt + 1):
                if a >= alt - 1: c = e["topo"]
                elif e["lado"] == "bengala": c = (214, 40, 48) if ((x + a) // 2) % 2 else (250, 246, 246)
                else: c = e["lado"]
                p[x, base - a] = c + (255,)
    return q

def quadro_icone(e, nome):
    linhas = e["art"][nome]; w, h = max(map(len, linhas)), len(linhas)
    q = Image.new("RGBA", (w + 2, h + 2)); p = q.load(); cores = {**CORES, **e["cores"]}
    for y, l in enumerate(linhas):
        for x, c in enumerate(l):
            if c != ".":
                for dx, dy in ((0, 1), (2, 1), (1, 0), (1, 2)):
                    if p[x + dx, y + dy][3] == 0: p[x + dx, y + dy] = e["borda"] + (255,)
    for y, l in enumerate(linhas):
        for x, c in enumerate(l):
            if c != ".": p[x + 1, y + 1] = cores[c] + (255,)
    assert q.width <= W and q.height <= H, nome
    return q

# ---------- composição ----------
LARG, ALT = N * 16 + 24, N * 8 + 44
def pos(i, j): return (i - j) * 8 + LARG // 2 - 8, (i + j) * 4 + 26 - 24

def fundo():
    r = random.Random(3); im = Image.new("RGBA", (LARG, ALT))
    g = Image.new("L", (LARG // 6 + 2, ALT // 6 + 2)); g.putdata([r.randint(0, 255) for _ in range(g.width * g.height)])
    g = g.resize((LARG, ALT), Image.BICUBIC); a, b = im.load(), g.load()
    for y in range(ALT):
        for x in range(LARG):
            v = b[x, y] / 255 * 12 + r.random() * 5; a[x, y] = (int(20 + v), int(17 + v * .9), int(14 + v * .8), 255)
    return im

def cruz(im, cor):
    x, y = pos(*JOGADOR); d = ImageDraw.Draw(im); x += 8; y += 28
    for w, c in ((3, (10, 10, 10, 255)), (1, cor)):
        d.line((x - 5, y - 3, x + 5, y + 3), fill=c, width=w); d.line((x - 5, y + 3, x + 5, y - 3), fill=c, width=w)

def tiles():
    for s in range(-2, 2 * N + 2):
        for i in range(-1, N + 1):
            j = s - i
            if not -1 <= j <= N: continue
            f = (i, j) in CHAO; nw = f != ((i - 1, j) in CHAO); ne = f != ((i, j - 1) in CHAO)
            if f or nw or ne: yield i, j, f, nw, ne

def painel_novo(nome):
    e = ESTILOS[nome]; im = fundo()
    for i, j, f, nw, ne in tiles():
        im.alpha_composite(quadro_tile(e, f, nw, ne, i * 97 + j), pos(i, j)) if min(pos(i, j)) >= 0 else None
    for n, i, j in ITENS:
        q = quadro_icone(e, n); x, y = pos(i, j); im.alpha_composite(q, (x + 8 - q.width // 2, y + 31 - q.height))
    cruz(im, (255, 255, 255, 255) if nome == "limpo" else (20, 60, 200, 255)); return im

def painel_atual(folha):
    src = Image.open(folha).convert("RGB")
    def cel(n):
        c, l = n % 99, n // 99; q = Image.new("RGBA", (W, H)); p = q.load()
        for x in range(1, W):          # pula a grade verde da folha de referência
            for y in range(1, H):
                v = src.getpixel((c * 48 + x * 3 + 1, l * 96 + y * 3 + 1))
                if max(v) > 48: p[x, y] = v + (255,)
        return q
    im = fundo()
    for i, j, f, nw, ne in tiles():
        for ok, n in ((ne, 20), (nw, 21)):
            if ok: im.alpha_composite(cel(n), pos(i, j))
    for n, i, j in ITENS:
        for c in {"waypoint": [19], "saida": [34, 35], "bau": [318], "santuario": [310], "chefe": []}[n]: im.alpha_composite(cel(c), pos(i, j))
    cruz(im, (90, 150, 255, 255)); return im

def fonte(t, b=False):
    return ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans%s.ttf" % ("-Bold" if b else ""), t)

def montar(paineis, saida):
    pw, ph, topo, pe, m = LARG * ESC, ALT * ESC, 92, 74, 28
    cols = 2; lin = (len(paineis) + 1) // 2
    im = Image.new("RGB", (cols * pw + (cols + 1) * m, lin * (ph + topo + pe) + (lin + 1) * m), (12, 12, 16)); d = ImageDraw.Draw(im)
    leg = [("waypoint", "Waypoint"), ("saida", "Saída"), ("chefe", "Chefe"), ("bau", "Baú"), ("santuario", "Santuário")]
    for k, (t, sub, p, est) in enumerate(paineis):
        x, y = m + (k % 2) * (pw + m), m + (k // 2) * (ph + topo + pe + m)
        d.text((x, y), t, font=fonte(38, True), fill=(245, 245, 245)); d.text((x, y + 50), sub, font=fonte(25), fill=(180, 184, 196))
        im.paste(p.convert("RGB").resize((pw, ph), Image.NEAREST), (x, y + topo))
        if est:
            lx = x
            for n, r in leg:
                q = quadro_icone(ESTILOS[est], n); q = q.resize((q.width * 3, q.height * 3), Image.NEAREST)
                im.paste(q, (lx, y + topo + ph + 40 - q.height // 2), q); lx += q.width + 12
                d.text((lx, y + topo + ph + 26), r, font=fonte(25), fill=(214, 216, 224)); lx += int(d.textlength(r, font=fonte(25))) + 34
    im.save(saida)

if __name__ == "__main__":
    ps = []
    if len(sys.argv) > 1: ps.append(("Hoje", "Reconstrução com os ícones originais: pontilhado e sem chão", painel_atual(sys.argv[1]), None))
    ps += [("A. Planta limpa", "Chão preenchido, paredes nítidas e ícones de cores fortes", painel_novo("limpo"), "limpo"),
           ("B. Pergaminho", "Aparência de mapa antigo desenhado à tinta", painel_novo("pergaminho"), "pergaminho"),
           ("C. Natal", "Neve, paredes de bengala doce, presentes e pinheiros", painel_novo("natal"), "natal")]
    montar(ps, AQUI / "mapa-estilos.png"); print("ok")
