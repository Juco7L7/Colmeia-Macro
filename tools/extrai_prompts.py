#!/usr/bin/env python3
"""Gera core/prompts.h: o texto branco dos prompts/faixas azuis do topo do BSS.

Ficam no topo, centrados, e descem animados até a linha 62 (+offset_y, medido em
1366x697). Dois formatos:
  - prompt com tecla: tecla "E" clara em x -172..-115 de w/2 e caixa azul em -105..173
    (Claim Hive, Make Honey, Red Cannon...);
  - faixa sem tecla: caixa azul em -172..173 (ex.: "To Make Honey, Collect Pollen
    From Flower Fields", que aparece na própria hive com a mochila vazia).
O texto é sempre igual pro mesmo tipo: guardamos a máscara do texto branco (cortada
no retângulo do texto, posição relativa à caixa) e o C compara com ela.
Mesma máscara e mesmo topo do core/detecta.c: se mudar um, mude o outro.

    python -I tools/extrai_prompts.py
"""
import glob
import os
from PIL import Image

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.dirname(AQUI)

ALTURA = 58                      # linhas 62..119 da caixa
COM_TECLA = (-105, 173)          # x da caixa azul (relativo a w/2), prompt com tecla E
SEM_TECLA = (-172, 173)          # faixa sem tecla

# nome no C -> (print em calibracao/, tem tecla E)
AMOSTRAS = {
    "CLAIM_HIVE": ("loading/abertura1/027.png", True),
    "MAKE_HONEY": ("loading/abertura3/034.png", True),
    "FAIXA_COLETE_POLLEN": ("loading/abertura4/048.png", False),
    # a mesma faixa aparece com outra quebra de linha ("...Collect Pollen / From...")
    "FAIXA_COLETE_POLLEN2": ("loading/abertura4/049.png", False),
    "CANHAO": ("canhao_prompt.png", True),          # "Fire the Red Cannon"
    # "Harvest the <planter> Planter": só a palavra "Harvest" (a linha é centrada e o
    # nome muda, então o C procura a palavra em qualquer x da 1ª linha)
    "PLANTER": ("loading/abertura8/010.png", True, "palavra"),
    # "Send Trade Request to <nome>": só a 1ª linha (a 2ª muda com o jogador)
    "TRADE": ("loading/abertura1/026.png", True, True),
}


def branco(c, tecla=True):
    """Texto branco. A faixa sem tecla tem letra fina: aceita mais mistura com o azul.
    Igual a pr_branco() do detecta.c."""
    r, g, b = c[:3]
    if tecla:
        return min(r, g, b) >= 200 and max(r, g, b) - min(r, g, b) < 25
    return min(r, g, b) >= 185 and max(r, g, b) - min(r, g, b) < 50


def azulado(c):
    r, g, b = c[:3]
    return (b >= r + 30 and b >= 130) or branco(c)


def topo(px, cx):
    """Igual a topo_prompt() do detecta.c: 4 linhas seguidas azuis no lado direito."""
    seguidas = 0
    for y in range(40, 96):
        xs = range(cx + 120, cx + 168, 4)
        az = sum(azulado(px[x, y]) for x in xs)
        seguidas = seguidas + 1 if az * 10 >= len(xs) * 9 else 0
        if seguidas == 4:
            return y - 3
    raise SystemExit("caixa azul não encontrada")


def so_primeira_linha(pts):
    """Corta no primeiro vão de linhas vazias (texto de duas linhas)."""
    ys = sorted({p[1] for p in pts})
    fim = ys[0]
    for y in ys[1:]:
        if y > fim + 1:
            break
        fim = y
    return [p for p in pts if p[1] <= fim]


def so_primeira_palavra(pts):
    """1ª linha e, nela, só a 1ª palavra (entre letras o vão é <= 4 colunas, entre palavras 9-10)."""
    pts = so_primeira_linha(pts)
    xs = sorted({p[0] for p in pts})
    fim = xs[0]
    for x in xs[1:]:
        if x > fim + 7:
            break
        fim = x
    return [p for p in pts if p[0] <= fim]


def mascara(px, w, tecla, primeira=False):
    cx = w // 2
    t = topo(px, cx)
    x0r, x1r = COM_TECLA if tecla else SEM_TECLA
    xs = range(cx + x0r, cx + x1r)
    ys = range(t, t + ALTURA)
    pts = [(x - xs[0], y - t) for y in ys for x in xs if branco(px[x, y], tecla)]
    if primeira == "palavra":
        pts = so_primeira_palavra(pts)
    elif primeira:
        pts = so_primeira_linha(pts)
    x0, x1 = min(p[0] for p in pts), max(p[0] for p in pts)
    y0, y1 = min(p[1] for p in pts), max(p[1] for p in pts)
    m = [["0"] * (x1 - x0 + 1) for _ in range(y1 - y0 + 1)]
    for x, y in pts:
        m[y - y0][x - x0] = "1"
    return t, x0, y0, ["".join(r) for r in m]


MORTE = "loading/abertura5/023_*"     # com a tela vermelha (texto rosado)
MORTE2 = "loading/abertura7/030_*"    # sem a tela vermelha (texto branco)


def claro_morte(c):
    """Texto da faixa de morte. Igual a morte_claro() do detecta.c."""
    r, g, b = c[:3]
    return r >= 0xB0 and min(r, g, b) >= 0x78


def mascara_morte(px, W, H):
    pts = [(x, y) for y in range(H - 46, H - 27) for x in range(W - 330, W - 16) if claro_morte(px[x, y])]
    xs = sorted({p[0] for p in pts})
    fim, vaos = xs[0], 0
    for x in xs[1:]:                      # até o 2º vão grande: "You died!"
        if x > fim + 6:
            vaos += 1
            if vaos == 2:
                break
        fim = x
    pts = [p for p in pts if p[0] <= fim]
    x0, y0 = min(p[0] for p in pts), min(p[1] for p in pts)
    x1, y1 = max(p[0] for p in pts), max(p[1] for p in pts)
    m = [["0"] * (x1 - x0 + 1) for _ in range(y1 - y0 + 1)]
    for x, y in pts:
        m[y - y0][x - x0] = "1"
    return ["".join(r) for r in m]


def main():
    dest = os.path.join(RAIZ, "core", "prompts.h")
    with open(dest, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* GERADO por tools/extrai_prompts.py — não edite à mão.\n"
                " * Texto branco de cada prompt/faixa azul do topo: se tem tecla E, posição do\n"
                " * retângulo do texto dentro da caixa (x a partir da borda esquerda da caixa,\n"
                " * y a partir do topo da caixa), tamanho e bits. */\n")
        f.write("typedef struct { const char *nome; int tecla, x, y, w, h; const char *bits; } TextoPrompt;\n\n")
        for nome, (arq, tecla, *resto) in AMOSTRAS.items():
            im = Image.open(os.path.join(RAIZ, "calibracao", arq)).convert("RGB")
            t, x0, y0, m = mascara(im.load(), im.size[0], tecla, resto[0] if resto else False)
            print(f"{nome}: caixa na linha {t}, texto {len(m[0])}x{len(m)} em ({x0},{y0}) de {arq}")
            f.write(f"static const TextoPrompt {nome} = {{\"{nome}\", {int(tecla)}, {x0}, {y0}, {len(m[0])}, {len(m)},\n")
            for r in m:
                f.write(f'    "{r}"\n')
            f.write("};\n\n")
        # faixa de morte "You died! Your bees must recover at the hive." (canto de baixo à
        # direita): só o "You died!", texto claro (rosado com a tela vermelha da morte)
        for nome, arq in (("MORTE", MORTE), ("MORTE2", MORTE2)):
            im = Image.open(glob.glob(os.path.join(RAIZ, "calibracao", arq))[0]).convert("RGB")
            m = mascara_morte(im.load(), *im.size)
            print(f"{nome}: texto {len(m[0])}x{len(m)} de {arq}")
            f.write(f"/* \"You died!\" da faixa de morte (texto claro; começa em x = W-330) */\n")
            f.write(f"static const TextoPrompt {nome} = {{\"{nome}\", 0, 0, 0, {len(m[0])}, {len(m)},\n")
            for r in m:
                f.write(f'    "{r}"\n')
            f.write("};\n")
    print("gravado", dest)


if __name__ == "__main__":
    main()
