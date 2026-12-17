#!/usr/bin/env python3
"""Extrai os pacotes bss_wiki_imagens_*.zip (imagens dos artigos da wiki do BSS, baixadas
pelo navegador) em bss/<categoria>/ e grava bss/indice.json.

Categorias: campos, coletaveis (dispensers, clock, passes, Beesmas, shrine, sticker...),
bichos (bug run e bosses), itens, planters, tokens, buffs, abelhas, npcs, menus, outros.
Primeiro pelo nome do arquivo (Buff, Token, Planter, Menu...), senão pela maioria das
páginas da wiki que usam a imagem: cada página vota pela pasta dela, que vem de
bss_wiki_paginas.json (página -> grupo, gerado no navegador pelas categorias da wiki).

    python -I tools/separa_wiki.py [pasta com os zips e o bss_wiki_paginas.json]
"""
import json
import os
import re
import sys
import zipfile
from collections import Counter

AQUI = os.path.dirname(os.path.abspath(__file__))
DEST = os.path.join(os.path.dirname(AQUI), "bss")

POR_NOME = [
    (r"Menu|GUI|_UI\b|UI\.|Prompt|Interface", "menus"),
    (r"_?Buff\b|Buff[_.]", "buffs"),
    (r"Token", "tokens"),
    (r"Field_Icon|Patch_Icon|Forest_Icon", "campos"),
    (r"Planter", "planters"),
    (r"Dispenser|Wealth_Clock|Sticker|Shrine|_Pass\b|Pass_", "coletaveis"),
]

# página -> pasta (o nome da página decide antes do grupo dela)
POR_PAGINA = [
    (r"^Buffs & Debuffs$", "buffs"),
    (r"^Ability Tokens$", "tokens"),
    (r"Planter", "planters"),
    (r"Dispenser|Wealth Clock|Sticker|Wind Shrine|Pass$|Beesmas|Gift Box|Stockings|Samovar|"
     r"Feast|Candles|Wreath|Lid Art|Snow Machine|Honeystorm|Memory Match|Meteor|Ant Challenge|"
     r"Robo Bear Challenge|Stick Bug Challenge|Retro Swarm|Ornament|Nectar Condenser|Instant Converter", "coletaveis"),
]

# grupo da página (bss_wiki_paginas.json) -> pasta
GRUPO = {"bichos": "bichos", "abelhas": "abelhas", "npcs": "npcs", "itens": "itens",
         "equipamentos": "itens", "campos": "campos", "desafios": "coletaveis",
         "lugares": "outros", "mecanicas": "outros", "eventos": "outros"}


def pasta_pagina(p, pag):
    for pad, pasta in POR_PAGINA:
        if re.search(pad, p):
            return pasta
    return GRUPO.get(pag.get(p))


def pasta_de(item, pag):
    for pad, pasta in POR_NOME:
        if re.search(pad, item["nome"]):
            return pasta
    votos = Counter(v for v in (pasta_pagina(p, pag) for p in item["paginas"]) if v)
    for pasta, _ in votos.most_common():          # "outros" só ganha se nada mais tiver voto
        if pasta != "outros":
            return pasta
    return "outros"


def main():
    origem = sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser("~/Downloads")
    zips = sorted(f for f in os.listdir(origem) if re.match(r"bss_wiki_imagens_\d+\.zip$", f))
    manifesto, dados = None, {}
    for z in zips:
        with zipfile.ZipFile(os.path.join(origem, z)) as zf:
            for n in zf.namelist():
                if n == "manifesto.json":
                    manifesto = json.loads(zf.read(n))
                else:
                    dados[n.split("/", 1)[1]] = zf.read(n)
    if manifesto is None:
        raise SystemExit("manifesto.json não está em nenhum pacote")
    pag = {}
    arq_pag = os.path.join(origem, "bss_wiki_paginas.json")
    if os.path.exists(arq_pag):
        with open(arq_pag, encoding="utf-8") as f:
            pag = json.load(f)
    else:
        print("aviso: sem bss_wiki_paginas.json, separo só pelo nome")
    indice, cont, usados = {}, Counter(), set()
    for item in manifesto:
        b = dados.get(item["nome"])
        if b is None:
            continue
        pasta = pasta_de(item, pag)
        arq = re.sub(r'[<>:"/\\|?*\x00-\x1f]', "_", item["nome"])   # o Windows não aceita
        base, ext = os.path.splitext(arq)
        while f"{pasta}/{arq}".lower() in usados:                     # Bear.PNG x Bear.png
            base += "_"
            arq = base + ext
        usados.add(f"{pasta}/{arq}".lower())
        os.makedirs(os.path.join(DEST, pasta), exist_ok=True)
        with open(os.path.join(DEST, pasta, arq), "wb") as f:
            f.write(b)
        indice[item["nome"]] = {"arquivo": f"{pasta}/{arq}", "categoria": pasta,
                                "paginas": item["paginas"], "cats_wiki": item["cats"]}
        cont[pasta] += 1
    with open(os.path.join(DEST, "indice.json"), "w", encoding="utf-8") as f:
        json.dump(indice, f, ensure_ascii=False, indent=1)
    print(f"{sum(cont.values())} imagens de {len(zips)} pacotes em {DEST}")
    for p, n in cont.most_common():
        print(f"  {p:12s} {n}")


if __name__ == "__main__":
    main()
