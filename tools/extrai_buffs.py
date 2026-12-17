#!/usr/bin/env python3
"""Gera core/buffs.h: dígitos do número "xN" dos ícones da barra de buffs do BSS.

A barra fica no topo à esquerda: ícones de 38x38 a partir de x=0, y=58..95 (+offset_y).
O número da pilha fica no canto de baixo à direita: miolo #F3F3F3 (o fundo do ícone é
#F0F0F0) com contorno escuro, sempre no mesmo lugar e na mesma fonte, então o traço do
miolo sai igual pixel a pixel e serve de modelo direto. Mesma máscara/segmentação do
detecta.c (buffs_*): se mudar um, mude o outro.

    python -I tools/extrai_buffs.py
"""
import os
import re
from PIL import Image

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.dirname(AQUI)

NUM_X0, NUM_X1 = 10, 38          # colunas do número dentro do ícone
NUM_Y0, NUM_Y1 = 78, 96          # linhas (+offset_y)

# (print em calibracao/, slot, texto do número) — o 1º glifo é o "x"
AMOSTRAS = [
    ("coleta/213112.png", 4, "x3"),   # Haste
    ("coleta/215423.png", 7, "x2"),   # Haste
    ("coleta/213112.png", 0, "x4"),   # fork
    ("coleta/213112.png", 1, "x12"),  # frasco
    ("loading/abertura5/090.png", 5, "x5"),   # Haste x5
    ("loading/abertura5/080.png", 8, "x6"),   # estrela x6
    ("loading/abertura9/093.png", 6, "x7"),   # Haste x7
]


def miolo(c):
    r, g, b = c[:3]
    return min(r, g, b) >= 0xF2 and max(r, g, b) - min(r, g, b) <= 8


def glifos(px, x0, oy=0):
    """Glifos do número, da esquerda pra direita: (coluna, máscara). Tolera 1 coluna vazia
    dentro do glifo. Igual a numero_buff() do detecta.c."""
    xs = range(x0 + NUM_X0, x0 + NUM_X1)
    ys = range(oy + NUM_Y0, oy + NUM_Y1)
    m = [[1 if miolo(px[x, y]) else 0 for x in xs] for y in ys]
    cols = [any(m[y][i] for y in range(len(ys))) for i in range(len(xs))]
    out, i = [], 0
    while i < len(xs):
        if not cols[i]:
            i += 1
            continue
        j = i
        while j < len(xs) and (cols[j] or (j + 1 < len(xs) and cols[j + 1])):
            j += 1
        sub = [r[i:j] for r in m]
        lin = [y for y in range(len(ys)) if any(sub[y])]
        out.append((i, sub[lin[0]:lin[-1] + 1]))
        i = j
    return out


# desenhos dos ícones (fora do canto do número): boneco cinza do Haste, notas da Melody
DESENHOS = [
    ("HASTE", "coleta/213112.png", 4, "cinza"),
    ("MELODY", "coleta/215408.png", 5, "preto"),
    ("URSO", "coleta/215013.png", 5, "escuro"),      # Bear Morph (Panda)
    ("URSO2", "loading/abertura9/093.png", 5, "escuro"),  # Bear Morph de óculos
    ("URSO3", "loading/abertura8/122.png", 3, "escuro"),  # Polar
    ("URSO4", "loading/abertura4/111.png", 4, "escuro"),  # marrom
]


def cor(c, tipo):
    """Igual a desenho_px() do detecta.c."""
    r, g, b = c[:3]
    mn, mx = min(r, g, b), max(r, g, b)
    if tipo == "cinza":
        return 0x6E <= mn and mx <= 0xB8 and mx - mn <= 12
    if tipo == "escuro":
        return r + g + b < 3 * 0x50
    return mx < 0x38 and mx - mn <= 12


def desenho(px, x0, tipo, oy=0):
    """Máscara 32x34 do ícone (x0+3.., y 60..93), canto do número zerado."""
    m = []
    for y in range(oy + 60, oy + 94):
        lin = ""
        for x in range(x0 + 3, x0 + 35):
            fora = x >= x0 + 16 and y >= oy + 79
            lin += "0" if fora else ("1" if cor(px[x, y], tipo) else "0")
        m.append(lin)
    return m


# faixas de 1 px do Natro (referencia/natro/lib_Walk.ahk, DetectMovespeed): cortes do
# desenho de cada ícone, por cor. Na barra nova continuam valendo na escala 1:1 (os ursos
# casam na última linha do ícone); o C procura em todas as linhas da barra.
NATRO = ["Oil", "Smoothie", "BearBrown", "BearBlack", "BearPanda", "BearPolar",
         "BearGummy", "BearScience", "BearMother"]


def faixas_natro():
    import base64
    import io
    src = open(os.path.join(RAIZ, "referencia", "natro", "lib_Walk.ahk"), encoding="utf-8-sig").read()
    out = {}
    for n in NATRO:
        m = re.search(r'bitmaps\["pBM' + n + r'"\] := Gdip_BitmapFromBase64\("([^"]+)"\)', src)
        im = Image.open(io.BytesIO(base64.b64decode(m.group(1)))).convert("RGB")
        out[n] = [im.getpixel((x, 0)) for x in range(im.size[0])]
    out["HastePlus"] = [(0xED, 0xDB, 0x4C)] * 20     # pBMHastePlus: 20x1 de 0xEDDB4C
    return out


def main():
    vistos = {}
    for arq, slot, texto in AMOSTRAS:
        im = Image.open(os.path.join(RAIZ, "calibracao", arq)).convert("RGB")
        gs = glifos(im.load(), 38 * slot)
        if len(gs) != len(texto):
            raise SystemExit(f"{arq} slot {slot}: {len(gs)} glifos, esperava '{texto}'")
        for ch, (_, sub) in zip(texto[1:], gs[1:]):
            vistos.setdefault(ch, sub)
    dest = os.path.join(RAIZ, "core", "buffs.h")
    with open(dest, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* GERADO por tools/extrai_buffs.py — não edite à mão.\n"
                " * Traço do miolo (#F3F3F3) dos dígitos do número \"xN\" dos ícones de buff. */\n")
        f.write("typedef struct { char c; int w, h; const char *bits; } DigBuff;\n\n")
        f.write("static const DigBuff dig_buff[] = {\n")
        for ch in sorted(vistos):
            sub = vistos[ch]
            f.write(f"    {{'{ch}', {len(sub[0])}, {len(sub)},\n")
            for r in sub:
                f.write('        "' + "".join(str(v) for v in r) + '"\n')
            f.write("    },\n")
        f.write("};\n#define NDIG_BUFF ((int)(sizeof dig_buff / sizeof *dig_buff))\n\n")
        f.write("/* desenho 32x34 do ícone (x+3.., y 60..93; canto do número zerado) */\n")
        for nome, arq, slot, tipo in DESENHOS:
            im = Image.open(os.path.join(RAIZ, "calibracao", arq)).convert("RGB")
            m = desenho(im.load(), 38 * slot, tipo)
            f.write(f"static const char DES_{nome}[] = /* {tipo}, {arq} slot {slot} */\n")
            for r in m:
                f.write(f'    "{r}"\n')
            f.write(";\n")
        f.write("\n/* faixas de 1 px do Natro (lib_Walk.ahk), 0xRRGGBB */\n")
        f.write("typedef struct { const char *nome; int n; const uint32_t *cor; } FaixaNatro;\n")
        fx = faixas_natro()
        for n, cores in fx.items():
            f.write(f"static const uint32_t FX_{n.upper()}[] = {{" +
                    ", ".join(f"0x{r:02X}{g:02X}{b:02X}" for r, g, b in cores) + "};\n")
        f.write("static const FaixaNatro faixas_natro[] = {\n")
        for n, cores in fx.items():
            f.write(f'    {{"{n}", {len(cores)}, FX_{n.upper()}}},\n')
        f.write("};\n#define NFAIXAS_NATRO ((int)(sizeof faixas_natro / sizeof *faixas_natro))\n")
    print("dígitos com modelo:", " ".join(sorted(vistos)), "->", dest)


if __name__ == "__main__":
    main()
