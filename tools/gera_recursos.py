#!/usr/bin/env python3
"""Gera os recursos embutidos no colmeia.exe:
  core/abelha.bgra   a abelha da barra de cima (ui/assets/abelha_original.png), 1:1,
                     BGRA pré-multiplicado, cabeçalho w,h int32
  core/colmeia.ico   ícone do app: quadrado de cantos arredondados com o rosto da abelha
                     (ui/assets/rosto_original.png), 16 a 256 px
  ui/assets/icone_app.png  o mesmo ícone em 256 px, pra conferir
O rosto não é redesenhado: cada pixel vira "quanto puxa do fundo pro laranja", esse mapa
é ampliado, uma smoothstep estreita alisa a borda e a redução final faz o antisserrilhado.
Rodar de novo só se a arte mudar. Precisa de Pillow e numpy."""
import struct
from pathlib import Path

import numpy as np
from PIL import Image

BASE = Path(__file__).resolve().parent.parent
ASSETS = BASE / "ui/assets"

# ---------------------------------------------------------------- abelha do topo
im = Image.open(ASSETS / "abelha_original.png").convert("RGBA")
im = im.crop(im.getchannel("A").getbbox())          # só tira a borda vazia
dados = bytearray(struct.pack("<ii", im.width, im.height))
for r, g, b, a in im.getdata():
    dados += bytes((b * a // 255, g * a // 255, r * a // 255, a))
(BASE / "core/abelha.bgra").write_bytes(dados)

# ---------------------------------------------------------------- ícone do app
FUNDO = np.array([0x12, 0x1E, 0x28], float)
ROSTO = np.array([0x9C, 0x37, 0x20], float)
LADO = 1024          # resolução de trabalho
RAIO = 0.22          # canto arredondado, fração do lado
MARGEM = 1.42        # lado do quadrado / maior medida do rosto

px = np.asarray(Image.open(ASSETS / "rosto_original.png").convert("RGB"), float)
d = ROSTO - FUNDO
t = np.clip(((px - FUNDO) @ d) / (d @ d), 0, 1)       # 0 = fundo, 1 = rosto
t[-1, :] = np.minimum(t[-1, :], t[-2, :])              # a última linha do png é borda suja

ys, xs = np.where(t > 0.5)
# centro: média entre o meio da caixa do rosto e o centro de massa (a boca pesa mais)
gy, gx = np.mgrid[:t.shape[0], :t.shape[1]] + 0.5
cx = ((xs.min() + xs.max() + 1) / 2 + (t * gx).sum() / t.sum()) / 2
cy = ((ys.min() + ys.max() + 1) / 2 + (t * gy).sum() / t.sum()) / 2
lado0 = max(xs.max() - xs.min() + 1, ys.max() - ys.min() + 1) * MARGEM
k = LADO / lado0                                        # ampliação
mapa = Image.fromarray(t.astype(np.float32), "F").resize(
    (round(t.shape[1] * k), round(t.shape[0] * k)), Image.Resampling.BICUBIC)
quadro = np.zeros((LADO, LADO), np.float32)            # completa o quadrado com fundo
DESCE = 0.04         # empurra o rosto um pouco pra baixo (fração do lado)
ox, oy = round(LADO / 2 - cx * k), round(LADO / 2 - cy * k + DESCE * LADO)
m = np.asarray(mapa)
x0, y0 = max(ox, 0), max(oy, 0)
x1, y1 = min(ox + m.shape[1], LADO), min(oy + m.shape[0], LADO)
quadro[y0:y1, x0:x1] = m[y0 - oy:y1 - oy, x0 - ox:x1 - ox]

e0, e1 = 0.40, 0.60                                     # smoothstep estreita = borda lisa
s = np.clip((quadro - e0) / (e1 - e0), 0, 1)
s = s * s * (3 - 2 * s)
rgb = FUNDO + s[..., None] * d

# máscara do quadrado arredondado com supersampling 4x
SS = 4
n = LADO * SS
r = RAIO * n
c = np.arange(n) + 0.5
dx = np.maximum(np.maximum(r - c, c - (n - r)), 0)
dist = np.hypot(dx[None, :], dx[:, None])
mascara = (dist <= r).astype(np.float32).reshape(LADO, SS, LADO, SS).mean((1, 3))

rgba = np.dstack([rgb, mascara[..., None] * 255]).round().clip(0, 255).astype(np.uint8)
grande = Image.fromarray(rgba, "RGBA")
TAM = (16, 20, 24, 32, 40, 48, 64, 96, 128, 256)
quadros = {t_: grande.resize((t_, t_), Image.Resampling.LANCZOS) for t_ in TAM}
quadros[256].save(BASE / "core/colmeia.ico", sizes=[(t_, t_) for t_ in TAM],
                  append_images=[quadros[t_] for t_ in TAM if t_ != 256])
quadros[256].save(ASSETS / "icone_app.png")

# mapa pro tema: 256x256, por pixel (t, alfa); a janela pinta fundo + t·(destaque − fundo)
tm = Image.fromarray((s * 255).round().astype(np.uint8), "L").resize((256, 256), Image.Resampling.LANCZOS)
al = Image.fromarray((mascara * 255).round().astype(np.uint8), "L").resize((256, 256), Image.Resampling.LANCZOS)
mapa_tema = bytearray(struct.pack("<ii", 256, 256))
for a_, b_ in zip(tm.tobytes(), al.tobytes()):
    mapa_tema += bytes((a_, b_))
(BASE / "core/rosto.tmap").write_bytes(mapa_tema)

# logo nova (ui/assets/wordmark_colmeia.png), reduzida pra 64 px de altura, BGRA pré-multiplicado
wm = Image.open(ASSETS / "wordmark_colmeia.png").convert("RGBA")
wm = wm.crop(wm.getchannel("A").getbbox())
wm = wm.resize((round(wm.width * 64 / wm.height), 64), Image.Resampling.LANCZOS)
dados = bytearray(struct.pack("<ii", wm.width, wm.height))
for r, g, b, a in wm.getdata():
    dados += bytes((b * a // 255, g * a // 255, r * a // 255, a))
(BASE / "core/wordmark.bgra").write_bytes(dados)

# ícones oficiais (wiki do BSS, salvos pelo usuário / extraídos em calibracao/wiki):
#  - campos -> ui/assets/campos/<campo>.png
#  - coletáveis, bichos, bosses, planters e itens -> ui/assets/icones/<chave>.png, quando existirem
# core/icones.bin: int32 n; por ícone: nome[32], int32 w, int32 h, BGRA pré-multiplicado (máx. 72 px)
import re as _re
CAMPOS_WIKI = {"sunflower": "Sunflower_Field", "dandelion": "Dandelion_Field", "mushroom": "Mushroom_Field",
               "blueflower": "Blue_Flower_Field", "clover": "Clover_Field", "strawberry": "Strawberry_Field",
               "spider": "Spider_Field", "bamboo": "Bamboo_Field", "pineapple": "Pineapple_Patch",
               "stump": "Stump_Field", "cactus": "Cactus_Field", "pumpkin": "Pumpkin_Patch",
               "pinetree": "Pine_Tree_Forest", "rose": "Rose_Field", "mountaintop": "Mountain_Top_Field",
               "coconut": "Coconut_Field", "pepper": "Pepper_Patch", "ant": "Ant_Field"}
# chave = nome do jogo em minúsculas, só letras e números (é assim que a janela procura)
QUERO = ["wealthclock", "honeydispenser", "treatdispenser", "blueberrydispenser", "strawberrydispenser",
         "coconutdispenser", "gluedispenser", "royaljellydispenser", "antpassdispenser", "antpass",
         "robopassdispenser", "robopass", "honeystorm", "stickerprinter", "stickerstack", "windshrine",
         "antchallenge", "ladybug", "rhinobeetle", "spider", "mantis", "scorpion", "werewolf",
         "stumpsnail", "tunnelbear", "kingbeetle", "coconutcrab", "commandochick", "mondochick", "viciousbee",
         "planter", "paperplanter", "plasticplanter", "fielddice", "glitter", "microconverter", "enzymes",
         "bluefieldbooster", "redfieldbooster", "fieldbooster", "mountaintopfieldbooster", "honey", "ticket"]
def _chave(nome):
    return _re.sub(r"[^a-z0-9]", "", nome.lower())
# pasta dos assets do BSS (bss/, por categoria, extraída pela RECONHECIMENTO);
# enquanto ela não existir, usa o que o usuário salvou em calibracao/wiki
WIKI = BASE / "bss" if (BASE / "bss").exists() else BASE / "calibracao/wiki"
ICONE_CAMPO = {_chave(w + "_Icon"): arq for arq, w in CAMPOS_WIKI.items()}
# apelidos: o nome do arquivo na wiki varia; o primeiro que for ícone (fundo transparente) ganha
APELIDOS = {
    "wealthclock": ["wealthclock", "wealthclockbuff"], "treatdispenser": ["treatdispenser", "treatdispenser1"],
    "mantis": ["transparentmantis", "mantis"], "werewolf": ["werewolfbss", "werewolf", "transparentwerewolf"],
    "mondochick": ["mondochicktransparent", "mondochick"], "commandochick": ["transparentcommandochick", "commandochick"],
    "spider": ["transparentspider", "spider", "spiderbss"], "kingbeetle": ["transparentkingbeetle"],   # King_Beetle.png da wiki não é o bicho
    "tunnelbear": ["tunnelbear", "transparenttunnelbear"], "stumpsnail": ["stumpsnail", "transparentstumpsnail"],
    "coconutcrab": ["coconutcrab", "transparentcoconutcrab"], "viciousbee": ["viciousbee"],
    "bluefieldbooster": ["bluefieldbooster", "bluefieldbooster2022"], "fieldbooster": ["fieldbooster"],
    "stickerprinter": ["stickerprinter"], "stickerstack": ["stickerstack"], "windshrine": ["windshrine"],
}
indice = {}
if WIKI.exists():
    for f in WIKI.rglob("*"):
        if f.is_file() and f.suffix.lower() in (".png", ".gif", ".webp"):
            indice.setdefault(_chave(f.stem), []).append(f)
campos_achados = {arq: indice[k][0] for k, arq in ICONE_CAMPO.items() if k in indice}

def _e_icone(f):
    try:
        im_ = Image.open(f)
        w_, h_ = im_.size
        if min(w_, h_) < 20 or max(w_, h_) > 700 or max(w_, h_) > 1.7 * min(w_, h_):
            return 0
        al_ = np.asarray(im_.convert("RGBA").getchannel("A"))
        return w_ * h_ if (al_ < 10).mean() >= 0.05 else 0     # print de tela não tem fundo transparente
    except Exception:
        return 0

# escolhas fixas (conferidas a olho). Regra do usuário: sem o objeto, usa o ITEM (Blueberry pro Blueberry
# Dispenser etc.); foto sem fundo transparente entra recortada num quadrado arredondado
FORCAR = {
    "antchallenge": ["bss/coletaveis/Antchallengeinfo.png", "calibracao/wiki/Antchallengeinfo.png"],
    "windshrine": ["bss/outros/WindShrine.png", "calibracao/wiki/WindShrine.png"],
    "kingbeetle": ["bss/itens/King_Beetle_Amulet.png"],
    "wealthclock": ["bss/buffs/Wealth_Clock_Buff.png"],
    "honeydispenser": ["bss/coletaveis/Honey_Dispenser.png"],
    "treatdispenser": ["bss/itens/Treat.png"],
    "blueberrydispenser": ["bss/itens/Blueberry.png"],
    "strawberrydispenser": ["bss/itens/Strawberry.png"],
    "royaljellydispenser": ["bss/itens/Royal_Jelly.png"],
    "coconutdispenser": ["bss/itens/Coconut.png"],
    "stumpsnail": ["bss/bichos/Stump_Snail_GeplagtesSkelett.png"],
    "coconutcrab": ["bss/bichos/Coconut_Crab_GeplagtesSkelett.png"],
    "spider": ["bss/bichos/Transparent_spider.png"],
    "stickerprinter": ["bss/coletaveis/Smiley_Sticker.png"],
    "stickerstack": ["bss/buffs/Sticker_Stack_Buff.png"],
    "bluefieldbooster": ["bss/campos/BlueFieldBooster2022.png"],
    "redfieldbooster": ["bss/campos/RedBooster.jpg"],
    "mountaintopbooster": ["bss/campos/FieldBooster.png"],
    "planter": ["bss/planters/Paper_Planter.png"],
    "blackbear": ["bss/npcs/Black.png"],
    "brownbear": ["bss/npcs/Brown.png"],
    "polarbear": ["bss/npcs/Polar.png"],
    "spiritbear": ["bss/outros/Spirit_bear333.png"],
    "motherbear": ["bss/npcs/MotherBearTrans.png"],
    "sciencebear": ["bss/npcs/Science.png"],
    "pandabear": ["bss/npcs/Panda.png"],
    "dapperbear": ["bss/npcs/DapperBearHD.png"],
    "onett": ["bss/npcs/OnettNPC.png"],
    "gummybear": ["bss/npcs/Hivesticker_glowering_gummy_bear.png"],
    "stickbug": ["bss/bichos/Stick_Bug.png"],
    "beebear": ["bss/npcs/Bee_Bear.png"],
    "honeybee": ["bss/abelhas/Honey_Bee.png"],
    "buckobee": ["bss/abelhas/Bucko_Bee.png"],
    "rileybee": ["bss/abelhas/Riley_Bee.png"],
}
QUERO = sorted(set(QUERO) | set(FORCAR))
achados = {}
for k, caminhos in FORCAR.items():
    for c in caminhos:
        if (BASE / c).exists():
            achados[k] = (BASE / c, 0)
            break
for k in QUERO:
    if k in achados:
        continue
    for apel in APELIDOS.get(k, [k]):
        cands = [(_e_icone(f), f) for f in indice.get(apel, [])]
        cands = [c for c in cands if c[0]]
        if cands:
            achados[k] = (max(cands, key=lambda c: c[0])[1], 0)
            break
(ASSETS / "campos").mkdir(exist_ok=True)
(ASSETS / "icones").mkdir(exist_ok=True)
fontes = []
for arq, wiki in CAMPOS_WIKI.items():
    orig, dest = campos_achados.get(arq), ASSETS / "campos" / (arq + ".png")
    if orig:
        dest.write_bytes(orig.read_bytes())
    if dest.exists():
        fontes.append((arq, dest))
for k, (f, _) in sorted(achados.items()):
    dest = ASSETS / "icones" / (k + ".png")
    dest.write_bytes(f.read_bytes())
for dest in sorted((ASSETS / "icones").glob("*.png")):
    fontes.append((dest.stem, dest))
def _dilata(m, r):
    """max-filter em disco de raio r (em px), só com numpy"""
    out = m.copy()
    ri = int(np.ceil(r))
    for dy in range(-ri, ri + 1):
        for dx in range(-ri, ri + 1):
            if dx * dx + dy * dy > r * r:
                continue
            sh = np.roll(np.roll(m, dy, 0), dx, 1)
            np.maximum(out, sh, out=out)
    return out

def quadrado(ic):
    """foto sem fundo transparente -> recorte quadrado arredondado; com fundo -> centraliza num quadrado"""
    al = np.asarray(ic.getchannel("A"))
    if (al < 10).mean() < 0.05:
        L = min(ic.size)
        ic = ic.crop(((ic.width - L) // 2, (ic.height - L) // 2, (ic.width - L) // 2 + L, (ic.height - L) // 2 + L))
        ic = ic.resize((256, 256), Image.Resampling.LANCZOS)
        SS = 4
        n, r = 256 * SS, 0.22 * 256 * SS
        c = np.arange(n) + 0.5
        dx = np.maximum(np.maximum(r - c, c - (n - r)), 0)
        m = (np.hypot(dx[None, :], dx[:, None]) <= r).astype(np.float32).reshape(256, SS, 256, SS).mean((1, 3))
        a = np.asarray(ic, dtype=np.float32)
        a[..., 3] = a[..., 3] * m
        return Image.fromarray(a.round().clip(0, 255).astype(np.uint8), "RGBA")
    bb = ic.getchannel("A").point(lambda v: 255 if v > 10 else 0).getbbox()
    if bb:
        ic = ic.crop(bb)
    L = max(ic.size)
    q = Image.new("RGBA", (L, L), (0, 0, 0, 0))
    q.paste(ic, ((L - ic.width) // 2, (L - ic.height) // 2))
    return q

def adesivo(ic, lado=72):
    """Estilo adesivo neutro: o anel teal da arte vira branco, contorno branco ~2 px e fio preto ~1 px
    (55%) por fora, na escala em que a UI desenha (~44 px). Feito em 4x pra sair antisserrilhado."""
    ic = quadrado(ic)
    ic.thumbnail((lado - 8, lado - 8), Image.Resampling.LANCZOS)
    a = np.asarray(ic, dtype=np.float32) / 255.0
    rgb, al = a[..., :3], a[..., 3]
    # anel teal perto da borda -> branco (mantém o desenho de dentro)
    r_, g_, b_ = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    teal = np.clip((np.minimum(g_, b_) - r_ - 0.14) / 0.18, 0, 1) * (np.abs(g_ - b_) < 0.22)
    perto = _dilata((al < 0.25).astype(np.float32), 4.5) > 0
    peso = teal * perto
    rgb = rgb * (1 - peso[..., None]) + peso[..., None] * 1.0
    # tela maior com margem, em 4x
    SS, M = 4, 4
    W, H = ic.width + 2 * M, ic.height + 2 * M
    base = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    meio = Image.fromarray((np.dstack([rgb, al]) * 255).round().clip(0, 255).astype(np.uint8), "RGBA")
    base.paste(meio, (M, M))
    grande = base.resize((W * SS, H * SS), Image.Resampling.LANCZOS)
    g = np.asarray(grande, dtype=np.float32) / 255.0
    forma = (g[..., 3] > 0.5).astype(np.float32)
    k = lado / 44.0                                   # px da tela (96 dpi) -> px desta imagem
    branco = _dilata(forma, 2.0 * k * SS)
    preto = _dilata(branco, 1.0 * k * SS)
    # compõe: fio preto 55% < branco < desenho
    out = np.zeros_like(g)
    out[..., 3] = preto * 0.55
    wa = branco
    out[..., :3] = out[..., :3] * (1 - wa[..., None]) + wa[..., None] * 1.0
    out[..., 3] = wa + out[..., 3] * (1 - wa)
    da = g[..., 3]
    cor = g[..., :3] * da[..., None] + out[..., :3] * out[..., 3:4] * (1 - da[..., None])
    alf = da + out[..., 3] * (1 - da)
    cor = np.where(alf[..., None] > 0, cor / np.maximum(alf[..., None], 1e-6), 0)
    res = Image.fromarray((np.dstack([cor, alf]) * 255).round().clip(0, 255).astype(np.uint8), "RGBA")
    return res.resize((W, H), Image.Resampling.LANCZOS)

pacote = bytearray()
for nome_ic, dest in fontes:
    ic = adesivo(Image.open(dest).convert("RGBA"))
    pacote += nome_ic.encode()[:31].ljust(32, b"\0") + struct.pack("<ii", ic.width, ic.height)
    for r, g, b, a in ic.getdata():
        pacote += bytes((b * a // 255, g * a // 255, r * a // 255, a))
(BASE / "core/icones.bin").write_bytes(struct.pack("<i", len(fontes)) + pacote)
print("ícones embutidos:", len(fontes), "(campos + %d da wiki), lidos de" % (len(fontes) - len(CAMPOS_WIKI)), WIKI.name)
old = BASE / "core/campos.bin"
if old.exists():
    old.unlink()

print("ok: abelha", im.size, "· ícone", TAM)
