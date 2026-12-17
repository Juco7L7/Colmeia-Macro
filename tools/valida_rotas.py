#!/usr/bin/env python3
"""Valida as rotas e padrões convertidos e escreve tools/relatorio_rotas.md.

uso: python tools/valida_rotas.py [pasta do Natro (padrão: referencia/natro)]

1. Confere o converter: o que converte e o que é pulado (com o motivo), e se o
   .lua no disco é igual ao que o converter gera agora.
   O mesmo pros trechos de caça (tools/extrai_caca.py -> rotas/caca/).
2. Roda cada .lua de rotas/ (e subpastas) e padroes/ em
   `build/ferramentas.exe simular`, que tem que terminar "Fim: ok".
   Rotas que usam slot/metodo/abelhas/volta_combate rodam também em variantes
   (slot 2..6, metodo=cannon, abelhas=10, volta_combate=1..3) pra exercitar
   todos os ramos. No simulador o vai_canhao() faz o pulo até o canhão e
   assume que o prompt apareceu. O tempo do relatório é o da variante base (config padrão do
   simulador: build/config.ini, ou os padrões do config.c se não existir).

O simulador escreve direto no console (CONOUT$), então este script se reabre
num console escondido e lê o texto do buffer do console depois de cada rodada.
Não aperta tecla nenhuma.
"""
import ctypes
import json
import re
import subprocess
import sys
import tempfile
from ctypes import wintypes
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
EXE = RAIZ / "build" / "ferramentas.exe"
sys.path.insert(0, str(Path(__file__).resolve().parent))
import converter  # noqa: E402
import extrai_caca  # noqa: E402

# variantes: (nome, linhas Lua antes do arquivo, palavras que fazem a variante valer)
VARIANTES = [
    ("slot=2", "slot = 2", ("slot", "vai_rampa")),
    ("slot=3", "slot = 3", ("slot", "vai_rampa")),
    ("slot=4", "slot = 4", ("slot", "vai_rampa")),
    ("slot=5", "slot = 5", ("slot", "vai_rampa")),
    ("slot=6", "slot = 6", ("slot", "vai_rampa")),
    ("abelhas=10", "abelhas = 10", ("abelhas",)),
    ("canhão", 'metodo = "cannon"', ("metodo",)),
    ("volta=1", "volta_combate = 1", ("volta_combate",)),
    ("volta=2", "volta_combate = 2", ("volta_combate",)),
    ("volta=3", "volta_combate = 3", ("volta_combate",)),
]


# ------------------------------------------------ lado de dentro do console

class COORD(ctypes.Structure):
    _fields_ = [("X", ctypes.c_short), ("Y", ctypes.c_short)]


class SMALL_RECT(ctypes.Structure):
    _fields_ = [("Left", ctypes.c_short), ("Top", ctypes.c_short),
                ("Right", ctypes.c_short), ("Bottom", ctypes.c_short)]


class CSBI(ctypes.Structure):
    _fields_ = [("dwSize", COORD), ("dwCursorPosition", COORD), ("wAttributes", wintypes.WORD),
                ("srWindow", SMALL_RECT), ("dwMaximumWindowSize", COORD)]


def dentro_do_console(lista_json, saida_json):
    k = ctypes.windll.kernel32
    k.CreateFileW.restype = wintypes.HANDLE
    k.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, ctypes.c_void_p,
                              wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE]
    k.SetConsoleScreenBufferSize.argtypes = [wintypes.HANDLE, COORD]
    k.SetConsoleCursorPosition.argtypes = [wintypes.HANDLE, COORD]
    k.FillConsoleOutputCharacterW.argtypes = [wintypes.HANDLE, wintypes.WCHAR, wintypes.DWORD, COORD,
                                              ctypes.POINTER(wintypes.DWORD)]
    k.ReadConsoleOutputCharacterW.argtypes = [wintypes.HANDLE, wintypes.LPWSTR, wintypes.DWORD, COORD,
                                              ctypes.POINTER(wintypes.DWORD)]
    k.GetConsoleScreenBufferInfo.argtypes = [wintypes.HANDLE, ctypes.POINTER(CSBI)]
    h = k.CreateFileW("CONOUT$", 0xC0000000, 3, None, 3, 0, None)
    LARG, ALT = 300, 9999
    k.SetConsoleScreenBufferSize(h, COORD(LARG, ALT))
    n = wintypes.DWORD()

    def limpa():
        k.FillConsoleOutputCharacterW(h, " ", LARG * ALT, COORD(0, 0), ctypes.byref(n))
        k.SetConsoleCursorPosition(h, COORD(0, 0))

    def le():
        info = CSBI()
        k.GetConsoleScreenBufferInfo(h, ctypes.byref(info))
        larg, linhas = info.dwSize.X, info.dwCursorPosition.Y + 1
        buf = ctypes.create_unicode_buffer(larg * linhas)
        k.ReadConsoleOutputCharacterW(h, buf, larg * linhas, COORD(0, 0), ctypes.byref(n))
        texto = buf[:n.value]
        return [texto[i:i + larg].rstrip() for i in range(0, len(texto), larg)]

    resultados = []
    for arquivo in json.loads(Path(lista_json).read_text(encoding="utf-8")):
        limpa()
        try:
            cod = subprocess.run([str(EXE), "simular", arquivo], timeout=120).returncode
        except subprocess.TimeoutExpired:
            cod = -1
        resultados.append({"arquivo": arquivo, "codigo": cod, "saida": le()})
    Path(saida_json).write_text(json.dumps(resultados, ensure_ascii=False), encoding="utf-8")


# ------------------------------------------------ lado de fora

def simula(arquivos, tmp):
    """roda cada arquivo no simulador; devolve {arquivo: {ok, tempo, erro, presas}}"""
    lista, saida = tmp / "lista.json", tmp / "saida.json"
    lista.write_text(json.dumps([str(a) for a in arquivos], ensure_ascii=False), encoding="utf-8")
    si = subprocess.STARTUPINFO()
    si.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    si.wShowWindow = 0
    subprocess.run([sys.executable, "-I", __file__, "--dentro", str(lista), str(saida)],
                   creationflags=subprocess.CREATE_NEW_CONSOLE, startupinfo=si, check=True)
    res = {}
    for r in json.loads(saida.read_text(encoding="utf-8")):
        texto = "\n".join(r["saida"])
        fim = re.search(r"Fim: (\w+), tempo total ([\d.]+)s", texto)
        erro = re.search(r"erro no script: (.*)|não consegui carregar .*", texto)
        presas = set()
        for m in re.finditer(r"\] (segura|solta) +(\S+)", texto):
            (presas.add if m.group(1) == "segura" else presas.discard)(m.group(2))
        res[r["arquivo"]] = {
            "ok": bool(fim) and fim.group(1) == "ok" and r["codigo"] == 0,
            "tempo": float(fim.group(2)) if fim else None,
            "erro": erro.group(0).strip() if erro else (None if fim else f"sem 'Fim:' (código {r['codigo']})"),
            "presas": sorted(presas),
            "cabecalho": next((l for l in r["saida"] if "Simulando" in l), ""),
            "canhao": "assume que o canhão apareceu" in texto,
        }
    return res


def rel(p):
    return p.relative_to(RAIZ).as_posix()


SECOES = [
    ("Ir pro campo — `rotas/`", lambda a: a.parent == RAIZ / "rotas"),
    ("Coletáveis — `rotas/coletaveis/`", lambda a: a.parent.name == "coletaveis"),
    ("Boosters — `rotas/boost/`", lambda a: a.parent.name == "boost"),
    ("Voltar do campo — `rotas/volta/`", lambda a: a.parent.name == "volta"),
    ("Planters — `rotas/planters/`", lambda a: a.parent.name == "planters"),
    ("Quests (NPCs) — `rotas/quests/`", lambda a: a.parent.name == "quests"),
    ("Caça (nm_Bugrun) — `rotas/caca/`", lambda a: a.parent.name == "caca"),
    ("Padrões — `padroes/`", lambda a: a.parent.name == "padroes"),
]


def main():
    natro = Path(sys.argv[1]) if len(sys.argv) > 1 else RAIZ / "referencia" / "natro"
    if not EXE.exists():
        sys.exit(f"falta {EXE} (compile com OUT=build/ferramentas.exe sh build.sh)")

    # 1. converter e extrator: o que sai, o que é pulado, e se o disco bate
    conv = []   # dicts: fonte, alvo, motivo (None = convertido), igual
    for origem, alvo in converter.trabalhos(natro, RAIZ):
        fonte = f"{origem.parent.name}/{origem.name}"
        try:
            linhas = converter.converte(origem.read_text(encoding="utf-8-sig"))
        except (converter.NaoSuportado, ValueError) as e:
            conv.append({"fonte": fonte, "alvo": alvo, "motivo": str(e), "igual": None})
            continue
        esperado = f"-- convertido de Natro Macro (GPL-3.0): {fonte}\n" + "\n".join(linhas) + "\n"
        conv.append({"fonte": fonte, "alvo": alvo, "motivo": None,
                     "igual": alvo.exists() and alvo.read_text(encoding="utf-8") == esperado})
    fonte_bug = (natro / extrai_caca.ARQUIVO).read_text(encoding="utf-8-sig").splitlines()
    for nome, (desc, faixas, _f, _c) in extrai_caca.TRECHOS.items():
        alvo = extrai_caca.alvo(RAIZ, nome)
        faixa = extrai_caca.origem(faixas)
        fonte = f"{extrai_caca.FUNCAO.get(nome, 'nm_Bugrun')} {faixa}"
        try:
            linhas = extrai_caca.extrai(fonte_bug, nome)
        except (converter.NaoSuportado, ValueError) as e:
            conv.append({"fonte": fonte, "alvo": alvo, "motivo": str(e), "igual": None})
            continue
        esperado = extrai_caca.cabecalho(nome) + "\n".join(linhas) + "\n"
        conv.append({"fonte": fonte, "alvo": alvo, "motivo": None, "desc": desc,
                     "igual": alvo.exists() and alvo.read_text(encoding="utf-8") == esperado})

    # 2. simulação
    alvos = [c["alvo"] for c in conv if c["motivo"] is None and c["alvo"].exists()]
    with tempfile.TemporaryDirectory() as t:
        tmp = Path(t)
        rodadas, chaves = [], []
        for a in alvos:
            texto = a.read_text(encoding="utf-8")
            if a.parent.name == "padroes":
                rodadas.append(a)
                chaves.append((a, "base"))
                continue
            # base sempre a pé, seja qual for o metodo do build/config.ini
            b = tmp / f"b{len(rodadas)}.lua"
            b.write_text('metodo = "walk"\n' + texto, encoding="utf-8")
            rodadas.append(b)
            chaves.append((a, "base"))
            codigo = "\n".join(l for l in texto.splitlines() if not l.lstrip().startswith("--"))
            for nome, prefixo, gatilhos in VARIANTES:
                if any(g in codigo for g in gatilhos):
                    v = tmp / f"v{len(rodadas)}.lua"
                    v.write_text(prefixo + "\n" + texto, encoding="utf-8")
                    rodadas.append(v)
                    chaves.append((a, nome))
        sim = simula(rodadas, tmp)
    por_alvo = {}
    for arq, (alvo, nome) in zip(rodadas, chaves):
        por_alvo.setdefault(alvo, {})[nome] = sim.get(str(arq), {"ok": False, "erro": "não rodou"})

    # 3. relatório
    cab_sim = next((r["cabecalho"] for v in por_alvo.values() for r in v.values() if r.get("cabecalho")), "")
    m = re.search(r"\((.*)\)", cab_sim)
    total_ok = sum(1 for c in conv if c["motivo"] is None)
    falhas_sim = [(a, n, r) for a, v in por_alvo.items() for n, r in v.items() if not r["ok"]]
    so_canhao = [a for a, v in por_alvo.items() if v["base"].get("canhao")]
    diferentes = [c["alvo"] for c in conv if c["motivo"] is None and not c["igual"]]

    md = ["# Relatório das rotas convertidas", "",
          "Gerado por `python tools/valida_rotas.py` depois de `python tools/converter.py referencia/natro .` "
          "e `python tools/extrai_caca.py`.",
          "Fonte: Natro Macro (GPL-3.0), `referencia/natro/`. Cada .lua gerado começa com o cabeçalho de origem.",
          "",
          f"Simulação: `build/ferramentas.exe simular` com a config do simulador ({m.group(1) if m else '?'}),",
          "com metodo=walk forçado na base. O tempo é o simulado da variante base: só soma esperas e caminhadas",
          "(tiles × 4000 / velocidade), não é cronômetro do jogo.",
          "Variantes: rotas que usam `slot`/`vai_rampa` rodam também com slot 2..6; as que usam `abelhas`",
          "com abelhas=10; as que usam `metodo` com metodo=cannon; as de caça com `volta_combate` com 1..3.",
          "O `vai_canhao()` é o de verdade: no simulador ele faz o pulo até o canhão e assume que o prompt",
          "apareceu (a detecção em si só roda no jogo).", ""]
    md += ["## Resumo", "",
           f"- convertidos: {total_ok} de {len(conv)}; pulados: {len(conv) - total_ok}",
           f"- simulações: {sum(len(v) for v in por_alvo.values())} rodadas, {len(falhas_sim)} falha(s)",
           f"- usam o canhão mesmo com metodo=walk (no Natro não têm caminho a pé): "
           f"{', '.join(f'`{rel(a)}`' for a in so_canhao) or 'nenhuma'}",
           f"- .lua no disco diferente do que o converter/extrator gera agora: "
           f"{', '.join(rel(a) for a in diferentes) if diferentes else 'nenhum'}", ""]

    for titulo, filtro in SECOES:
        itens = [c for c in conv if filtro(c["alvo"])]
        caca = "caca" in titulo.lower() or "caça" in titulo.lower()
        md += [f"## {titulo}", "", "| arquivo | origem | tempo (s) | variantes | obs |", "|---|---|---:|---|---|"]
        for c in itens:
            alvo = c["alvo"]
            if c["motivo"]:
                md.append(f"| — | {c['fonte']} | — | — | **PULADO**: {c['motivo']} |")
                continue
            v = por_alvo.get(alvo, {})
            base = v.get("base", {})
            tempo = f"{base['tempo']:.2f}" if base.get("ok") else "—"
            extras = [n for n in v if n != "base"]
            ok_ext = [n for n in extras if v[n]["ok"]]
            variantes = f"{len(ok_ext)}/{len(extras)} ok" if extras else "—"
            obs = [c["desc"]] if c.get("desc") else []
            if not base.get("ok"):
                obs.append(f"**FALHOU**: {base.get('erro')}")
            for n in extras:
                if not v[n]["ok"]:
                    obs.append(f"**{n} falhou**: {v[n].get('erro')}")
            if base.get("canhao"):
                obs.append("só canhão")
            elif "canhão" in v and v["canhão"].get("tempo") is not None:
                obs.append(f"canhão: {v['canhão']['tempo']:.2f} s")
            presas = base.get("presas") or []
            if presas:
                obs.append(f"tecla presa no fim: {', '.join(presas)}")
            texto = alvo.read_text(encoding="utf-8")
            if "local function Jump" in texto:
                obs.append("usa Jump() com agora()")
            md.append(f"| `{rel(alvo)}` | {c['fonte']} | {tempo} | {variantes} | {'; '.join(obs)} |")
        md.append("")

    md += ["### Caça: o que ficou de fora", ""]
    md += [f"- **{k}**: {v}" for k, v in extrai_caca.FORA.items()]
    md += ["", "### Caça: como encaixar", "",
           "Ordem do Natro no bug run: `rotas/spider.lua` → (mata) → `spider_saque` → `spider_para_strawberry` "
           "(ou `_sem_saque`) → (mata) → `strawberry_saque` → `strawberry_para_mushroom` → (mata) → "
           "`mushroom_saque`; `rotas/clover.lua` → (mata) → `clover_saque` → `clover_para_blueflower` → (mata) → "
           "`blueflower_saque`; `rotas/bamboo.lua` → (mata) → `bamboo_saque` → `bamboo_para_pineapple` "
           "(ou `_sem_saque`, só walk) → (mata) → `pineapple_saque`; `rotas/pumpkin.lua` → (mata) → "
           "`pumpkin_saque` → `pumpkin_para_pinetree` → (mata) → `pinetree_saque` → `pinetree_para_rose` (só walk) "
           "→ (mata) → `rose_saque`. Sem vir encadeado, o Natro reseta e usa a rota do campo "
           "(`rotas/rose.lua` + `rose_posicao` no caso da rose).",
           "",
           "Bosses: `tunnelbear_ida` (da colmeia) → confirma o túnel → `tunnelbear_procura` → (mata) → "
           "`tunnelbear_saque`. `rotas/blueflower.lua` → `kingbeetle_ida` → (Baby Love opcional) → "
           "`kingbeetle_entra` → (mata) → `kingbeetle_saque`. Stump Snail: `rotas/stump.lua` e, com Supreme "
           "Sprinkler, `stump_snail_ciclo` em repetição. Coco Crab: `cococrab_saque` depois de matar.",
           "",
           "`pumpkin_saque` e `rose_saque` começam com um ajuste que depende de onde o desvio do combate parou "
           "(`volta_combate` = A_Index do loop de combate; sem definir, 0 = no centro).", ""]

    md += ["## Notas da conversão", "",
           "- Nomes: o do .ahk sem o prefixo (`gtc-`, `gtb-`, `wf-`, `gtp-`, `gtq-`), em minúsculas "
           "(`gtc-WindShrine` → `windshrine.lua`, `gtc-stickerPrinter` → `stickerprinter.lua`). "
           "As rotas de campo (`gtf-`) e os padrões mantêm os nomes de sempre. Os de caça têm nomes "
           "fixos na tabela `TRECHOS` do `tools/extrai_caca.py`.",
           "- `switch HiveSlot` com a `{` na linha de baixo (wf-*, gtc-snowmachine) vira `if/elseif` sobre `slot`.",
           "- `Jump([tiles, tecla...], ...)` (só no gtc-nightmm): a definição no fim do .ahk é conferida "
           "linha a linha contra o corpo conhecido e vira uma `local function Jump(...)` no topo do .lua "
           "(o sandbox não tem `require`, então não há `_comum.lua`). Ela espera completar 1400 ms desde "
           "o pulo medindo com `agora()`, igual ao Natro.",
           "- Send/SendInput das rotas e padrões é instantâneo: o script de caminhada do Natro não define "
           "SendMode (v2 = Input), então o `SetKeyDelay` do wf-pinetree não vale ali (vira só comentário). "
           "`Walk(x, hasteCap)` vira `caminha(x, cap)` (Fork, SuperCat).",
           "- Caça (código do macro PRINCIPAL, SendMode Event): `nm_Move(N*MoveSpeedFactor, ...)` vira "
           "`move(N, ...)` (tempo fixo, igual ao Natro); `Send` vira `aperta_evento` (KeyDelay 10; o "
           "`SetKeyDelay 5` do bamboo vale); `nm_gotoCannon()` vira `vai_canhao_principal()` (Tunnel Bear, "
           "Commando); dentro dos blocos `movement` continua o dialeto das rotas; `nm_loot(t, n, lado)` vira "
           "o laço de varredura (sem parar cedo no token link); variável fixa no trecho (ex.: "
           "`BugrunRhinoBeetlesLoot`) vira 1/0 e gera as versões com/sem saque.",
           "- Funções definidas no .ahk com corpo desconhecido, SetKeyDelay de forma estranha, "
           "`switch` sem `{`, trecho de caça cuja 1ª linha mudou etc. pulam o arquivo inteiro e apagam a "
           "saída antiga dele.",
           "- As rotas `volta/` saem do campo e terminam na colmeia; o ponto de partida é o do Natro "
           "(fim do padrão / canto do campo). As `planters/` levam da colmeia até o planter do campo; "
           "as `quests/` até o NPC.",
           "- Saque dos coletáveis (`rotas/coletaveis/<nome>_saque.lua`): o trecho de loot logo depois do E "
           "em nm_Wreath/nm_Stockings/nm_Feast/nm_Candles/nm_Samovar/nm_LidArt/nm_Honeystorm. O extras.c roda "
           "3 s depois do E; onde o Natro espera mais (Wreath/Candles 4 s, Samovar/Lid Art 5 s), o trecho começa "
           "com o resto. O `feast_saque` gira a câmera 1x pra esquerda e não desfaz (o Natro também não). "
           "Na Honeystorm o Natro segura o clique da ferramenta durante a varredura (não está no .lua). "
           "Snow Machine: `snowmachine_saque` = `snowmachine_para_honeystorm` + `honeystorm_saque` (sem o E da "
           "Honeystorm no meio; pra apertar, rode os dois separados). Gingerbread não tem saque no Natro "
           "(só o E e 3 s de espera). O 'walk back' do Wreath ficou de fora.", ""]

    saida = RAIZ / "tools" / "relatorio_rotas.md"
    saida.write_text("\n".join(md), encoding="utf-8")
    print(f"convertidos {total_ok}/{len(conv)}, falhas de simulação: {len(falhas_sim)}, "
          f"só canhão: {len(so_canhao)}, diferentes do converter: {len(diferentes)}")
    for a, n, r in falhas_sim:
        print("FALHA", rel(a), n, r.get("erro"))
    print("relatório:", rel(saida))


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--dentro":
        dentro_do_console(sys.argv[2], sys.argv[3])
    else:
        main()
