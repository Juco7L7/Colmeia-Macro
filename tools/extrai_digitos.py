#!/usr/bin/env python3
"""Gera core/digitos.h: modelos dos dígitos 0-9 do HUD novo do BSS.

O texto do Pollen muda de tamanho (encolhe quando o número fica comprido), então
cada caractere vira uma grade normalizada GW x GH, que não depende do tamanho.
'/' e ',' saem pela altura em relação à linha, sem modelo.

Mesma segmentação e mesma grade do core/ocr.c (se mudar uma, mude a outra):
  - miolo claro: branco no Pollen, amarelo-claro no Honey (o contorno escuro
    separa um caractere do outro);
  - componentes 4-conectados do miolo; pedaços que se sobrepõem em x (>= 50% do
    mais estreito) são o mesmo caractere;
  - grade: cada célula conta SS x SS amostras do miolo dentro da caixa do caractere.

Uso:  python -I tools/extrai_digitos.py            (usa a lista AMOSTRAS abaixo)
Confere também cada amostra contra os modelos das outras (deixa uma de fora).
"""
import glob
import math
import os
import sys
from PIL import Image

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.dirname(AQUI)

# posições relativas ao meio da tela (w/2) e ao topo (+offset_y) — iguais às do ocr.c
TOPO, BASE = 26, 53            # linhas de texto dentro do miolo
POLLEN_X = (62, 279)           # miolo da caixa Pollen (x 744-962 em 1366)
HONEY_X = (-240, -21)          # miolo da caixa Honey (x 443-662 em 1366)
GW, GH, SS = 8, 12, 4

# print (em calibracao/) -> (texto do Honey, texto do Pollen)
# (aceita padrão de glob; no campo o sufixo " (+2/sec)" é cortado e não entra no texto)
AMOSTRAS = {
    "jogo_na_hive_pollen_vazio.png": ("188,167,635", "0/8,727,469"),
    "hive_honey164_pollen0.png": ("164,917,750", "0/8,727,469"),
    "pollen_parcial_2102522.png": ("167,687,421", "2,102,522/8,727,469"),
    "loading/abertura4/062_*.png": ("167,747,393", "16/11,261,609"),
    "loading/abertura4/066_*.png": ("167,747,674", "619/8,727,469"),
    "loading/abertura4/067_*.png": ("167,747,756", "759/11,841,430"),
    "loading/abertura4/068_*.png": ("167,747,856", "927/11,841,430"),
    "loading/abertura4/073_*.png": ("167,747,898", "1,012/11,831,600"),
    "loading/abertura4/084_*.png": ("167,750,019", "5,420/8,727,469"),
    # coletando no campo (número subindo, sufixo "(+N/sec)", barra verde)
    "coleta/213100.png": ("168,964,175", "3,468/15,197,523"),
    "coleta/213103.png": ("168,968,035", "10,060/15,197,523"),
    "coleta/213106.png": ("168,974,258", "20,024/15,197,523"),
    "coleta/213109.png": ("168,977,120", "24,583/15,197,523"),
    "coleta/213112.png": ("169,302,007", "99,252/15,197,523"),
    "coleta/213115.png": ("169,346,287", "134,744/15,197,523"),
    "coleta/213118.png": ("169,376,940", "123,856/15,197,523"),
    "coleta/215025.png": ("169,441,165", "1,999/14,727,604"),
    "coleta/215028.png": ("169,441,254", "2,144/8,727,469"),
    "coleta/215055.png": ("169,441,441", "2,448/13,407,978"),
    "coleta/215201.png": ("168,943,939", "6,826/15,197,523"),
    "coleta/215207.png": ("168,950,553", "13,616/15,197,523"),
    "coleta/215210.png": ("168,958,646", "23,797/15,197,523"),
    "coleta/215408.png": ("169,629,936", "317,318/18,996,904"),
    "coleta/215411.png": ("169,648,897", "328,720/18,996,904"),
    "coleta/215414.png": ("169,727,185", "340,592/18,996,904"),
    "coleta/215417.png": ("169,741,979", "353,915/15,197,523"),
    "coleta/215420.png": ("169,749,015", "361,218/15,197,523"),
    "coleta/215423.png": ("169,786,883", "379,232/15,197,523"),
}


def claro_branco(c):
    """Miolo do texto do Pollen. Igual a ocr_claro() do ocr.c."""
    r, g, b = c[:3]
    mn, mx = min(r, g, b), max(r, g, b)
    return mn >= 160 and mx - mn <= 70


def claro_amarelo(c):
    """Miolo do texto do Honey (#FFE280). Igual a ocr_claro_amarelo() do ocr.c."""
    r, g, b = c[:3]
    return r + g + b >= 480 and min(r, g) >= 150 and b < r - 40


def segmenta(px, x0, x1, y0, y1, claro):
    """Caracteres da faixa [x0,x1) x [y0,y1): lista de (x, y, w, h, mascara[h][w])."""
    W, H = x1 - x0, y1 - y0
    m = [[claro(px[x0 + x, y0 + y]) for x in range(W)] for y in range(H)]
    lab = [[0] * W for _ in range(H)]
    comps = []
    for y in range(H):
        for x in range(W):
            if not m[y][x] or lab[y][x]:
                continue
            k = len(comps) + 1
            pilha, pts = [(x, y)], []
            lab[y][x] = k
            while pilha:
                cx, cy = pilha.pop()
                pts.append((cx, cy))
                for nx, ny in ((cx + 1, cy), (cx - 1, cy), (cx, cy + 1), (cx, cy - 1)):
                    if 0 <= nx < W and 0 <= ny < H and m[ny][nx] and not lab[ny][nx]:
                        lab[ny][nx] = k
                        pilha.append((nx, ny))
            xs = [p[0] for p in pts]
            ys = [p[1] for p in pts]
            comps.append([min(xs), max(xs), min(ys), max(ys), pts])
    comps = [c for c in comps if len(c[4]) >= 3]
    comps.sort(key=lambda c: c[0])
    grupos = []
    for c in comps:
        if grupos:
            g = grupos[-1]
            ov = min(g[1], c[1]) - max(g[0], c[0]) + 1
            if ov * 2 >= min(g[1] - g[0] + 1, c[1] - c[0] + 1):
                g[0], g[1] = min(g[0], c[0]), max(g[1], c[1])
                g[2], g[3] = min(g[2], c[2]), max(g[3], c[3])
                g[4] = g[4] + c[4]
                continue
        grupos.append([c[0], c[1], c[2], c[3], list(c[4])])
    out = []
    pecas = []
    for gr in grupos:
        pecas.extend(divide(*gr))
    for gx0, gx1, gy0, gy1, pts in pecas:
        w, h = gx1 - gx0 + 1, gy1 - gy0 + 1
        if w > 16 or h > 24:          # borda, reflexo: não é texto
            continue
        mk = [[0] * w for _ in range(h)]
        for x, y in pts:
            mk[y - gy0][x - gx0] = 1
        out.append((x0 + gx0, y0 + gy0, w, h, mk))
    return out


def divide(gx0, gx1, gy0, gy1, pts):
    """Caracteres encostados viram um bloco mais largo que alto: divide nos vales da
    contagem de miolo por coluna, perto das posições esperadas. Igual ao ocr.c."""
    w, h = gx1 - gx0 + 1, gy1 - gy0 + 1
    if w <= h or h < 6 or w > 4 * h:
        return [(gx0, gx1, gy0, gy1, pts)]
    if w > 96:
        return []
    col = [0] * w
    for x, y in pts:
        col[x - gx0] += 1
    np_ = max(2, math.floor(w / (0.65 * h) + 0.5))
    cortes = [0]
    for q in range(1, min(np_, 15)):
        alvo, folga = q * w / np_, w / (4 * np_)
        lo, hi = max(1, int(alvo - folga)), min(w - 1, int(alvo + folga))
        melhor = lo
        for i in range(lo, hi + 1):
            if col[i] < col[melhor] or (col[i] == col[melhor] and abs(i - alvo) < abs(melhor - alvo)):
                melhor = i
        cortes.append(melhor)
    cortes.append(w)
    out = []
    for a, b in zip(cortes, cortes[1:]):
        ps = [p for p in pts if gx0 + a <= p[0] <= gx0 + b - 1]
        if ps:
            out.append((min(p[0] for p in ps), max(p[0] for p in ps), min(p[1] for p in ps), max(p[1] for p in ps), ps))
    return out


def corta_sufixo(gs):
    """Para no primeiro espaço (vão > ~meia altura de linha). Igual ao ocr.c."""
    if not gs:
        return gs
    hs = sorted(g[3] for g in gs)
    H = hs[len(hs) // 2]
    vao = max(H * 55 // 100, 6)
    out = [gs[0]]
    for g in gs[1:]:
        if g[0] - (out[-1][0] + out[-1][2] - 1) - 1 > vao:
            break
        out.append(g)
    return out


def grade(w, h, mk):
    """GW x GH células, cada uma 0..SS*SS. Igual a grade() do ocr.c."""
    g = []
    for i in range(GH):
        for j in range(GW):
            n = 0
            for a in range(SS):
                sy = ((i * SS + a) * 2 + 1) * h // (2 * GH * SS)
                for b in range(SS):
                    sx = ((j * SS + b) * 2 + 1) * w // (2 * GW * SS)
                    n += mk[sy][sx]
            g.append(n)
    return g


def furos(w, h, mk):
    """Buracos do caractere (fundo cercado, 4-conectado, >= 2 px): (quantos, y médio/h
    do maior). 8 tem 2; 0, 4, 6, 9 têm 1 (6 embaixo, 9 em cima). Igual ao ocr.c."""
    W, H = w + 2, h + 2
    m = [[0] * W for _ in range(H)]
    for y in range(h):
        for x in range(w):
            m[y + 1][x + 1] = mk[y][x]
    vis = [[False] * W for _ in range(H)]
    pilha = [(0, 0)]
    vis[0][0] = True
    while pilha:
        x, y = pilha.pop()
        for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if 0 <= nx < W and 0 <= ny < H and not vis[ny][nx] and not m[ny][nx]:
                vis[ny][nx] = True
                pilha.append((nx, ny))
    n, maior, my = 0, 0, 0.5
    for y0 in range(H):
        for x0 in range(W):
            if m[y0][x0] or vis[y0][x0]:
                continue
            pilha, pts = [(x0, y0)], []
            vis[y0][x0] = True
            while pilha:
                x, y = pilha.pop()
                pts.append(y)
                for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                    if 0 <= nx < W and 0 <= ny < H and not vis[ny][nx] and not m[ny][nx]:
                        vis[ny][nx] = True
                        pilha.append((nx, ny))
            if len(pts) >= 2:
                n += 1
                if len(pts) > maior:
                    maior, my = len(pts), (sum(pts) / len(pts) - 1 + 0.5) / h
    return min(n, 2), my


def classes(gs):
    """Separa '/' e ',' pela altura; devolve lista com '/', ',', 'd' ou '?'."""
    if not gs:
        return []
    hs = sorted(g[3] for g in gs)
    H = hs[len(hs) // 2]
    tops = sorted(g[1] for g in gs if 0.75 * H < g[3] < 1.25 * H)
    topo = tops[len(tops) // 2] if tops else gs[0][1]
    out = []
    for g in gs:
        if g[3] * 4 >= H * 5:
            out.append("/")
        elif g[3] * 4 <= H * 3:
            out.append("," if (g[1] - topo) * 20 >= H * 9 else "?")
        else:
            out.append("d")
    return out


def distancia(g, asp, t, fu=None):
    """t = (c, aspecto, grade[, furos, furo_y]); fu = (furos, furo_y) do glifo. Igual ao ocr.c."""
    d = sum(abs(a - b) for a, b in zip(g, t[2])) / (SS * SS * GW * GH) + 0.5 * abs(asp - t[1])
    if fu is not None and len(t) > 3:
        if fu[0] != t[3]:
            d += 0.25
        elif fu[0] == 1:
            d += 0.5 * abs(fu[1] - t[4])
    return d


def le(px, w, x0, x1, oy, claro, modelos):
    gs = corta_sufixo(segmenta(px, w // 2 + x0, w // 2 + x1, oy + TOPO, oy + BASE + 1, claro))
    s, pior = "", 0.0
    for g, k in zip(gs, classes(gs)):
        if k != "d":
            s += k
            continue
        gr, asp = grade(g[2], g[3], g[4]), g[2] / g[3]
        fu = furos(g[2], g[3], g[4])
        d, c = min((distancia(gr, asp, t, fu), t[0]) for t in modelos)
        pior = max(pior, d)
        s += c
    return s, pior


def main():
    amostras = []
    for padrao, (honey, pollen) in AMOSTRAS.items():
        arq = os.path.relpath(glob.glob(os.path.join(RAIZ, "calibracao", padrao))[0],
                              os.path.join(RAIZ, "calibracao")).replace("\\", "/")
        im = Image.open(os.path.join(RAIZ, "calibracao", arq)).convert("RGB")
        w, _ = im.size
        px = im.load()
        for nome, (x0, x1), texto, claro in (("Honey", HONEY_X, honey, claro_amarelo),
                                              ("Pollen", POLLEN_X, pollen, claro_branco)):
            gs = corta_sufixo(segmenta(px, w // 2 + x0, w // 2 + x1, TOPO, BASE + 1, claro))
            ks = classes(gs)
            vis = "".join(k if k != "d" else "#" for k in ks)
            esperado = "".join(ch if ch in "/," else "#" for ch in texto)
            if vis != esperado:
                sys.exit(f"{arq} {nome}: separei '{vis}', esperava '{esperado}' ({texto})")
            for ch, g in zip(texto, gs):
                if ch.isdigit():
                    fu = furos(g[2], g[3], g[4])
                    amostras.append((arq, nome, ch, g[2] / g[3], grade(g[2], g[3], g[4]), g, fu))

    faltam = set("0123456789") - {a[2] for a in amostras}
    if faltam:
        sys.exit("faltam modelos de: " + " ".join(sorted(faltam)))

    # confere: cada print lido só com os modelos dos outros prints
    for arq in dict.fromkeys(a[0] for a in amostras):
        outros = [(a[2], a[3], a[4], a[6][0], a[6][1]) for a in amostras if a[0] != arq]
        erros, piores = 0, []
        for a in amostras:
            if a[0] != arq:
                continue
            ds = sorted((distancia(a[4], a[3], t, a[6]), t[0]) for t in outros)
            c = ds[0][1]
            seg = next(d for d, cc in ds if cc != c)
            piores.append((ds[0][0], seg))
            if c != a[2]:
                erros += 1
                print(f"  ERRO {arq} {a[1]}: '{a[2]}' lido como '{c}' ({ds[0][0]:.3f})")
        md = max(p[0] for p in piores)
        mg = min(p[1] - p[0] for p in piores)
        print(f"deixando {arq} de fora: {erros} erros, pior distância {md:.3f}, menor folga {mg:.3f}")

    # modelos repetidos (mesmo caractere, mesma grade) entram uma vez só
    vistos, unicos = set(), []
    for a in amostras:
        k = (a[2], tuple(a[4]))
        if k not in vistos:
            vistos.add(k)
            unicos.append(a)

    dest = os.path.join(RAIZ, "core", "digitos.h")
    with open(dest, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* GERADO por tools/extrai_digitos.py — não edite à mão.\n"
                " * Prints: " + ", ".join(AMOSTRAS) + "\n"
                f" * Cada modelo: dígito, largura/altura e a grade {GW}x{GH} normalizada\n"
                f" * (cada célula conta {SS}x{SS} amostras do miolo claro, 0..{SS * SS}). */\n")
        f.write(f"#define GRADE_W {GW}\n#define GRADE_H {GH}\n#define GRADE_SS {SS}\n")
        f.write("typedef struct { char c; float aspecto; unsigned char furos; float furo_y;"
                " unsigned char g[GRADE_W * GRADE_H]; } Modelo;\n\n")
        f.write("static const Modelo modelos[] = {\n")
        for a in unicos:
            f.write(f"    {{'{a[2]}', {a[3]:.4f}f, {a[6][0]}, {a[6][1]:.4f}f, {{")
            f.write(",".join(str(v) for v in a[4]))
            f.write(f"}}}},  /* {a[0]} {a[1]} */\n")
        f.write("};\n#define NMODELOS ((int)(sizeof modelos / sizeof *modelos))\n")
    print(f"{len(unicos)} modelos gravados em {dest}")


if __name__ == "__main__":
    main()
