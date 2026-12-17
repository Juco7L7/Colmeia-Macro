#!/usr/bin/env python3
"""Extrai trechos de movimento puro de dentro do submacros_natro_macro.ahk do
Natro Macro (AHK v2, GPL-3.0): a caça do nm_Bugrun (bichos e bosses) para
rotas/caca/<nome>.lua e o saque dos coletáveis (nm_Feast, nm_Wreath...) para
rotas/coletaveis/<nome>_saque.lua.

uso: python tools/extrai_caca.py [pasta do Natro (padrão: referencia/natro)] [pasta da Colmeia]

No Natro esses trechos não são arquivos: ficam dentro do nm_Bugrun, em
submacros_natro_macro.ahk, como blocos `movement := ( ... )` (uma expressão
AHK que monta o código da caminhada) e chamadas soltas de nm_Move/nm_loot.
Aqui cada trecho é uma faixa de linhas conferida (a 1ª linha tem que bater com
o texto esperado; se o arquivo do Natro mudar, o trecho é pulado). As linhas
passam por uma reescrita pequena e depois pelo mesmo converte() do
tools/converter.py:

  movement := ( ... )               avaliado: texto + nm_Walk(...) + teclas;
                                    ternários com variável fixa escolhem um lado,
                                    com variável livre viram if/else no Lua
  nm_Move(N*MoveSpeedFactor, k...)  move(N, k...) (tempo fixo, fator round(18/movespeed,2),
                                    igual ao Natro; o runtime faz a conta)
  Send fora do movement             SendEvent -> aperta_evento (o macro principal é
                                    SendMode Event, KeyDelay 10; SetKeyDelay 5 vale)
  nm_gotoCannon() fora do movement  vai_canhao_principal() (o do macro principal,
                                    não o das rotas)
  ("lua", [...]) / ("confere", n, texto)  porte à mão / só confere a linha do Natro
  nm_loot(t, n, "lado"[, x])        loop n { t frente, 1.5 lado, t trás, 1.5 lado }
                                    (o 4º argumento só para cedo ao ver token link:
                                    aqui faz o padrão inteiro)
  DllCall("Sleep","UInt",N)         Sleep N
  DllCall("GetSystemTimeAsFileTime", "int64p", &s:=0) ... Sleep N-(t-s)//10000
                                    relógio: __relogio_s = agora() ... espera(N-(t-s))
  ("ahk", "Sleep 1000")             linha sintética no trecho (ex.: o resto da
                                    espera do Natro depois dos 3 s do extras.c)
  nm_createWalk/KeyWait/nm_endWalk, nm_setStatus, GetRobloxClientPos,
  SetKeyDelay 5 / PrevKeyDelay      removidos (não movem nada)

Qualquer outra coisa (detecção, cliques, contadores...) faz o trecho ser
pulado com o motivo, nunca convertido pela metade.
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import converter  # noqa: E402
from converter import NaoSuportado  # noqa: E402

ARQUIVO = "submacros_natro_macro.ahk"

# nome -> (descrição, [(linha inicial, linha final, 1ª linha esperada) | ("ahk", linha)],
#          variáveis fixas, cabeçalho Lua extra)
# Nome sem "/" vai pra rotas/caca/<nome>.lua; com "/" é relativo a rotas/.
# Variável fixa com valor str "var:<nome>" vira variável Lua livre com esse nome.
VOLTA = "var:volta_combate"
CAB_VOLTA = ["-- volta_combate: o A_Index do loop de combate do Natro (onde o personagem parou",
             "-- no quadrado de desvio: 1 frente, 2 +esquerda, 3 +trás, 0 de volta ao centro).",
             "-- Defina antes de rodar; sem definir vale 0 (parado no centro).",
             "volta_combate = volta_combate or 0"]
TRECHOS = {
    # ---- bug run, na ordem do Natro: spider -> strawberry -> mushroom -> clover ->
    #      blue flower -> bamboo -> pineapple -> pumpkin -> pine tree -> rose
    "spider_saque": ("saque da aranha (Spider Field)",
                     [(14008, 14022, "movement :=")], {}, []),
    "spider_para_strawberry": ("Spider -> Strawberry, depois do spider_saque (ladybugs)",
                               [(14031, 14040, "movement :=")], {"BugrunSpiderLoot": 1}, []),
    "spider_para_strawberry_sem_saque": ("Spider -> Strawberry, sem ter feito o spider_saque",
                                         [(14031, 14040, "movement :=")], {"BugrunSpiderLoot": 0}, []),
    "strawberry_saque": ("saque das joaninhas (Strawberry)",
                         [(14127, 14142, "movement :=")], {}, []),
    "strawberry_para_mushroom": ("Strawberry -> Mushroom (ladybugs), depois do strawberry_saque",
                                 [(14152, 14161, "movement :=")], {}, []),
    "mushroom_saque": ("saque das joaninhas (Mushroom)",
                       [(14237, 14246, "movement :=")], {}, []),
    "clover_saque": ("saque de joaninhas/rhino beetles (Clover)",
                     [(14338, 14358, "movement :=")], {}, []),
    "clover_para_blueflower": ("Clover -> Blue Flower (rhino beetles), depois do clover_saque",
                               [(14373, 14385, "Sleep 5000")], {}, []),
    "blueflower_saque": ("saque dos rhino beetles (Blue Flower)",
                         [(14462, 14471, "movement :=")], {}, []),
    "bamboo_saque": ("saque dos rhino beetles (Bamboo)",
                     [(14554, 14569, "movement :=")], {}, []),
    "bamboo_para_pineapple": ("Bamboo -> Pineapple (só metodo=walk), depois do bamboo_saque",
                              [(14596, 14616, "if(BugrunRhinoBeetlesLoot){")], {"BugrunRhinoBeetlesLoot": 1}, []),
    "bamboo_para_pineapple_sem_saque": ("Bamboo -> Pineapple (só metodo=walk), sem o bamboo_saque",
                                        [(14596, 14616, "if(BugrunRhinoBeetlesLoot){")],
                                        {"BugrunRhinoBeetlesLoot": 0}, []),
    "pineapple_saque": ("saque de rhino beetles/louva-a-deus (Pineapple)",
                        [(14711, 14712, "nm_Move(1000*MoveSpeedFactor, BackKey, RightKey)")], {}, []),
    "pumpkin_saque": ("saque do lobisomem (Pumpkin)",
                      [(14850, 14867, "movement :=")], {"i": VOLTA}, CAB_VOLTA),
    "pumpkin_para_pinetree": ("Pumpkin -> Pine Tree (louva-a-deus), depois do pumpkin_saque",
                              [(14886, 14887, "nm_Move(1500*MoveSpeedFactor, FwdKey, LeftKey)")], {}, []),
    "pinetree_saque": ("saque dos louva-a-deus (Pine Tree)",
                       [(14965, 14988, "movement :=")], {}, []),
    "pinetree_para_rose": ("Pine Tree -> Rose (só metodo=walk), depois do pinetree_saque",
                           [(15007, 15015, "loop 4 {")], {}, []),
    "rose_posicao": ("depois de rotas/rose.lua, pra onde os escorpiões aparecem",
                     [(15029, 15030, "nm_Move(1000*MoveSpeedFactor, BackKey)")], {}, []),
    "rose_saque": ("saque dos escorpiões (Rose)",
                   [(15147, 15165, "movement :=")], {"i": VOLTA}, CAB_VOLTA),
    # ---- bosses
    "tunnelbear_ida": ("colmeia -> túnel do Tunnel Bear (walk ou canhão, como no Natro, "
                       "que chama nm_gotoRamp duas vezes)",
                       [(15180, 15238, "nm_gotoRamp()")], {}, []),
    "tunnelbear_procura": ("no túnel, posição de procurar o Tunnel Bear",
                           [(15266, 15267, "nm_Move(6000*MoveSpeedFactor, BackKey)")], {}, []),
    "tunnelbear_saque": ("saque do Tunnel Bear",
                         [(15313, 15314, "nm_Move(12000*MoveSpeedFactor, FwdKey)")], {}, []),
    "kingbeetle_ida": ("depois de rotas/blueflower.lua, até a entrada da toca do King Beetle",
                       [(15330, 15334, "nm_Move(5000*MoveSpeedFactor, RightKey, FwdKey)")], {}, []),
    "kingbeetle_entra": ("entra na toca do King Beetle",
                         [(15350, 15365, "movement :=")], {}, []),
    "kingbeetle_saque": ("saque do King Beetle",
                         [(15468, 15468, 'nm_setStatus("Looting", "King Beetle"), nm_loot(13.5, 7, "right", 1)')],
                         {}, []),
    "stump_snail_ciclo": ("um ciclo do círculo em volta do Stump Snail (o Natro repete com Supreme Sprinkler)",
                          [(15510, 15525, "movement :=")], {}, []),
    "cococrab_saque": ("saque do Coco Crab",
                       [(16072, 16077, 'nm_loot(9, 4, "right")')], {}, []),
    # ---- saque dos coletáveis: o extras.c roda rotas/coletaveis/<nome>_saque.lua 3 s depois
    #      do E confirmado, partindo de onde o gtc-<nome> terminou. Onde o Natro espera mais
    #      que 3 s depois do E, o trecho começa com o resto da espera.
    "coletaveis/wreath_saque": ("saque do Honey Wreath (só o ;loot; o 'walk back' fica de fora)",
                                [("ahk", "Sleep 1000"), (12387, 12403, "movement :=")], {}, []),
    "coletaveis/stockings_saque": ("saque das Stockings (pulos cronometrados com agora())",
                                   [(12466, 12491, "movement :=")], {}, []),
    "coletaveis/feast_saque": ("saque do Beesmas Feast (gira a câmera 1x pra esquerda antes, como o Natro)",
                               [(12521, 12538, 'sendinput "{" RotLeft "}"')], {}, []),
    "coletaveis/candles_saque": ("saque das Candles",
                                 [("ahk", "Sleep 1000"), (12629, 12638, "movement :=")], {}, []),
    "coletaveis/samovar_saque": ("saque do Samovar",
                                 [("ahk", "Sleep 2000"), (12669, 12684, "movement :=")], {}, []),
    "coletaveis/lidart_saque": ("saque do Lid Art",
                                [("ahk", "Sleep 2000"), (12715, 12729, "movement :=")], {}, []),
    "coletaveis/honeystorm_saque": ("saque da Honeystorm (o Natro segura o clique da ferramenta durante)",
                                    [(13118, 13136, "movement :=")], {}, []),
    "coletaveis/snowmachine_para_honeystorm": ("da Snow Machine até a Honeystorm (pra apertar E nela)",
                                               [(13087, 13095, "movement :=")], {}, []),
    "coletaveis/snowmachine_saque": ("Snow Machine: vai até a Honeystorm e faz o saque dela, sem E "
                                     "(= snowmachine_para_honeystorm + honeystorm_saque)",
                                     [(13087, 13095, "movement :="), (13118, 13136, "movement :=")], {}, []),
    # ---- Commando Chick (nm_Bugrun): colmeia -> arena, a pé ou de canhão; o fim muda com a velocidade
    "commando_ida": ("colmeia -> arena do Commando Chick, movespeed >= 34 (walk ou canhão)",
                     [(15648, 15685, "nm_gotoRamp()"), (15732, 15771, "movement .=")], {}, []),
    "commando_ida_lento": ("colmeia -> arena do Commando Chick, movespeed < 34 (walk ou canhão)",
                           [(15648, 15685, "nm_gotoRamp()"), (15689, 15728, "movement .=")], {}, []),
    # ---- Mondo Chick (nm_Mondo)
    "mondo_posicao": ("depois de rotas/planters/mountaintop.lua: onde o Natro espera o Mondo (linha 16120)",
                      [("confere", 16120, 'nm_createWalk(nm_Walk(14, RightKey) "`nsend \'{" RotLeft "}\'")'),
                       ("ahk", "nm_Walk(14, RightKey)"), ("ahk", 'send "{" RotLeft "}"')], {}, []),
    "mondo_tag": ("ação Tag do Mondo: encosta nele e sai (depois espera ~25 s)",
                  [(16166, 16169, "nm_Move(2000*MoveSpeedFactor, LeftKey)")], {}, []),
    "mondo_saque_esquerda": ("saque do Mondo pela esquerda (MondoLootDirection=Left): até 12 varreduras "
                             "nm_loot(16, 5) alternando direita/esquerda; só começa uma nova até 45 s (a última pode passar); o Natro segura o clique",
                             [("confere", 16249, '" nm_Walk(7.5, %tc%Key)'),
                              ("ahk", 'send "{" RotLeft "}"'), ("ahk", "nm_Walk(7.5, FwdKey, RightKey)"),
                              ("ahk", "nm_Walk(7.5, LeftKey)"),
                              ("confere", 16261, 'nm_loot(16, 5, Mod(A_Index, 2) = 1 ? afc : tc)'),
                              ("lua", ["local fim = agora() + 45000",
                                       "local volta = 1",
                                       "while agora() < fim and volta <= 12 do",
                                       "  local lado = (volta % 2 == 1) and DIREITA or ESQUERDA",
                                       "  for A_Index = 1, 5 do",
                                       "    anda(16, FRENTE)", "    anda(1.5, lado)",
                                       "    anda(16, TRAS)", "    anda(1.5, lado)",
                                       "  end",
                                       "  volta = volta + 1",
                                       "end"])], {}, []),
    "mondo_saque_direita": ("saque do Mondo pela direita (MondoLootDirection=Right): até 12 varreduras "
                            "nm_loot(16, 5) alternando esquerda/direita; só começa uma nova até 45 s (a última pode passar); o Natro segura o clique",
                            [("confere", 16249, '" nm_Walk(7.5, %tc%Key)'),
                             ("ahk", 'send "{" RotLeft "}"'), ("ahk", "nm_Walk(7.5, FwdKey, RightKey)"),
                             ("ahk", "nm_Walk(7.5, RightKey)"),
                             ("confere", 16261, 'nm_loot(16, 5, Mod(A_Index, 2) = 1 ? afc : tc)'),
                             ("lua", ["local fim = agora() + 45000",
                                      "local volta = 1",
                                      "while agora() < fim and volta <= 12 do",
                                      "  local lado = (volta % 2 == 1) and ESQUERDA or DIREITA",
                                      "  for A_Index = 1, 5 do",
                                      "    anda(16, FRENTE)", "    anda(1.5, lado)",
                                      "    anda(16, TRAS)", "    anda(1.5, lado)",
                                      "  end",
                                      "  volta = volta + 1",
                                      "end"])], {}, []),
}

FUNCAO = {
    "coletaveis/wreath_saque": "nm_Wreath", "coletaveis/stockings_saque": "nm_Stockings",
    "coletaveis/feast_saque": "nm_Feast", "coletaveis/candles_saque": "nm_Candles",
    "coletaveis/samovar_saque": "nm_Samovar", "coletaveis/lidart_saque": "nm_LidArt",
    "coletaveis/honeystorm_saque": "nm_Honeystorm", "coletaveis/snowmachine_para_honeystorm": "nm_Honeystorm",
    "coletaveis/snowmachine_saque": "nm_Honeystorm",
    "mondo_posicao": "nm_Mondo", "mondo_tag": "nm_Mondo",
    "mondo_saque_esquerda": "nm_Mondo", "mondo_saque_direita": "nm_Mondo",
}


def alvo(destino, nome):
    """onde o trecho é gravado"""
    return destino / "rotas" / (nome + ".lua" if "/" in nome else f"caca/{nome}.lua")


def cabecalho(nome):
    desc, faixas, _f, _c = TRECHOS[nome]
    return (f"-- convertido de Natro Macro (GPL-3.0): {ARQUIVO}, {FUNCAO.get(nome, 'nm_Bugrun')}, "
            f"linhas {origem(faixas)}\n-- {desc}\n")


def origem(faixas):
    """'15648-15685, 15732-15771' (linhas sintéticas não contam)"""
    partes = []
    for f in faixas:
        if f[0] == "confere":
            partes.append(str(f[1]))
        elif f[0] not in ("ahk", "lua"):
            partes.append(f"{f[0]}-{f[1]}")
    return ", ".join(partes)


# o que ficou de fora, com o motivo (vai pro relatório)
FORA = {
    "Commando Chick (luta)": "laço com detecção (ChickFled.png); a ida está em commando_ida/_lento",
    "Mondo (Buff, Guid e Kill)": "esperas guiadas por detecção (barra de vida, mondo3.png, guiding star); "
                                 "a ida, o Tag e o saque estão em mondo_*",
    "coco crab (desvio)": "desvio cronometrado contra o crab (GetSystemTimeAsFileTime, ElapsedPatternTime)",
    "combate do lobisomem/escorpiões": "desvio guiado por detecção; cada passo é só "
                                       "nm_Move(1500*MoveSpeedFactor) = anda(6.75, FRENTE/ESQUERDA/TRAS/DIREITA) "
                                       "conforme A_Index mod 4 = 1/2/3/0",
    "King Beetle (depois de matar)": "reposicionamento escolhido pela detecção (king.png)",
    "Tunnel Bear (combate)": "anda pra trás enquanto a detecção (tunnelbear.png) mandar",
    "espera do Baby Love": "espera pela detecção do buff (blove.png)",
}


# ------------------------------------------------ avaliador de `movement := (...)`

TECLAS = set(converter.TECLAS_VAR)          # nomes de variáveis de tecla (minúsculos)


def le_string(s, i):
    """string AHK a partir de s[i] (aspas " ou '); devolve (conteúdo, fim)"""
    q, j, out = s[i], i + 1, ""
    while j < len(s):
        c = s[j]
        if c == "`" and j + 1 < len(s):
            out += {"n": "\n", "r": "", "t": "\t"}.get(s[j + 1], s[j + 1])
            j += 2
            continue
        if c == q:
            return out, j + 1
        out += c
        j += 1
    raise NaoSuportado("string sem fim")


def fecha(s, i):
    """índice depois do ')' que fecha o '(' em s[i], respeitando strings"""
    nivel, j = 0, i
    while j < len(s):
        c = s[j]
        if c in "\"'":
            _, j = le_string(s, j)
            continue
        if c == "(":
            nivel += 1
        elif c == ")":
            nivel -= 1
            if nivel == 0:
                return j + 1
        j += 1
    raise NaoSuportado("parêntese sem fim")


def topo(s, alvo):
    """posição de 'alvo' no nível 0 (fora de strings e parênteses), ou -1"""
    nivel, j = 0, 0
    while j < len(s):
        c = s[j]
        if c in "\"'":
            _, j = le_string(s, j)
            continue
        if c == "(":
            nivel += 1
        elif c == ")":
            nivel -= 1
        elif c == alvo and nivel == 0:
            return j
        j += 1
    return -1


def condicao(c, fixas):
    """True/False se der pra decidir com as variáveis fixas; senão o texto AHK (com as livres renomeadas)"""
    livre = False

    def troca(m):
        nonlocal livre
        nome = m.group(0)
        if nome.lower() == "mod":
            return nome
        if nome not in fixas:
            raise NaoSuportado(f"variável '{nome}' numa condição")
        v = fixas[nome]
        if isinstance(v, str) and v.startswith("var:"):
            livre = True
            return v[4:]
        return str(v)

    texto = re.sub(r"[A-Za-z_]\w*", troca, c)
    if livre:
        return texto
    py = texto.replace("||", " or ").replace("&&", " and ")
    py = re.sub(r"(?<![<>!=])=(?!=)", "==", py)
    py = re.sub(r"\bMod\(([^,()]+),([^()]+)\)", r"((\1)%(\2))", py, flags=re.I)
    if re.search(r"[A-Za-z_]", py.replace(" or ", "").replace(" and ", "")):
        raise NaoSuportado(f"condição estranha: {c}")
    return bool(eval(py, {"__builtins__": {}}))


def avalia(s, fixas):
    """expressão AHK que monta código -> código (teclas como \\x00Nome\\x00)"""
    out, i = "", 0
    while i < len(s):
        c = s[i]
        if c.isspace() or c == ".":
            i += 1
        elif c in "\"'":
            txt, i = le_string(s, i)
            out += txt
        elif c == "(":
            j = fecha(s, i)
            dentro = s[i + 1:j - 1]
            q = topo(dentro, "?")
            if q < 0:
                out += avalia(dentro, fixas)
            else:
                resto = dentro[q + 1:]
                d = topo(resto, ":")
                if d < 0:
                    raise NaoSuportado("ternário sem ':'")
                cond = condicao(dentro[:q].strip(), fixas)
                sim, nao = avalia(resto[:d], fixas), avalia(resto[d + 1:], fixas)
                if cond is True:
                    out += sim
                elif cond is False:
                    out += nao
                else:
                    out += f"\nif ({cond}) {{\n{sim}\n}} else {{\n{nao}\n}}\n"
            i = j
        else:
            m = re.match(r"[A-Za-z_]\w*", s[i:])
            if not m:
                raise NaoSuportado(f"símbolo '{c}' em movement")
            nome = m.group(0)
            i += len(nome)
            if s[i:i + 1] == "(":
                j = fecha(s, i)
                if nome.lower() != "nm_walk":
                    raise NaoSuportado(f"função '{nome}' em movement")
                argumentos = converter.divide_virgulas(s[i + 1:j - 1])
                for a in argumentos:
                    for v in re.findall(r"[A-Za-z_]\w*", a):
                        if v.lower() not in TECLAS and v.lower() != "hiveslot":
                            raise NaoSuportado(f"argumento de nm_Walk: {a}")
                out += f"nm_Walk({', '.join(argumentos)})"
                i = j
            elif nome.lower() in TECLAS:
                out += f"\x00{nome}\x00"
            elif nome in fixas and not str(fixas[nome]).startswith("var:"):
                out += str(fixas[nome])
            else:
                raise NaoSuportado(f"variável '{nome}' em movement")
    return out


def normaliza(codigo):
    """troca as teclas embutidas por concatenação e as strings '...' por "..." """
    out, aspas, i = "", None, 0
    while i < len(codigo):
        c = codigo[i]
        if c == "\x00":
            j = codigo.index("\x00", i + 1)
            nome = codigo[i + 1:j]
            out += f'" {nome} "' if aspas else nome
            i = j + 1
            continue
        if aspas is None and c in "\"'":
            aspas = c
            out += '"'
        elif aspas is not None and c == aspas:
            aspas = None
            out += '"'
        elif aspas == "'" and c == '"':
            raise NaoSuportado("aspas duplas dentro de '...'")
        else:
            out += c
        i += 1
    return out


# ------------------------------------------------ reescrita das linhas

DESCARTA = re.compile(r"(nm_createWalk|KeyWait|nm_endWalk|nm_setStatus|GetRobloxClientPos)\b|"
                      r"PrevKeyDelay\s*:=|BugRunField\s*:=", re.I)


def relogio(linha):
    """DllCall("GetSystemTimeAsFileTime", "int64p", &s:=0) -> __relogio_s := 0 (vira agora() no Lua);
    Sleep N-(t-s)//10000 -> Sleep N-(__relogio_t-__relogio_s)"""
    s = linha.strip()
    m = re.fullmatch(r'DllCall\(\s*"GetSystemTimeAsFileTime"\s*,\s*"int64p"\s*,\s*&(\w+)\s*:=\s*0\s*\)', s, re.I)
    if m:
        return f"__relogio_{m.group(1)} := 0"
    m = re.fullmatch(r"Sleep\s+(\d+)\s*-\s*\((\w+)\s*-\s*(\w+)\)\s*//\s*10000", s, re.I)
    if m:
        return f"Sleep {m.group(1)}-(__relogio_{m.group(2)}-__relogio_{m.group(3)})"
    return linha


def reescreve(linhas, fixas):
    """linhas do nm_Bugrun -> código no dialeto das rotas (o que o converte() aceita)"""
    out, i = [], 0
    while i < len(linhas):
        s = linhas[i].strip()
        i += 1
        if not s or s.startswith(";"):
            continue
        if re.fullmatch(r"movement\s*(:=|\.=)", s):      # .= só emenda mais código no fim
            if i >= len(linhas) or linhas[i].strip() != "(":
                raise NaoSuportado("movement := sem '('")
            j = i + 1
            while j < len(linhas) and linhas[j].strip() != ")":
                j += 1
            if j >= len(linhas):
                raise NaoSuportado("movement sem ')'")
            codigo = normaliza(avalia("\n".join(linhas[i + 1:j]), fixas))
            out += [relogio(l) for l in codigo.splitlines()]
            i = j + 1
            continue
        partes = []
        for p in converter.divide_virgulas(s) if "nm_setStatus" in s else [s]:
            if DESCARTA.match(p):
                continue
            # código do macro PRINCIPAL (fora dos blocos movement): SendMode Event, KeyDelay 10
            if re.match(r"send\b", p, re.I):                  # Send (não SendInput) -> SendEvent
                p = "SendEvent" + p[4:]
            if re.fullmatch(r"SetKeyDelay\s+PrevKeyDelay", p, re.I):
                p = "SetKeyDelay 10"
            if re.fullmatch(r"nm_gotoCannon\(\s*\)", p, re.I):  # o nm_gotoCannon do principal (~11534)
                p = "__canhao_principal := 0"
            m = re.fullmatch(r'DllCall\(\s*"Sleep"\s*,\s*"UInt"\s*,\s*(\d+)\s*\)', p, re.I)
            if m:
                p = f"Sleep {m.group(1)}"
            m = re.fullmatch(r'nm_loot\(\s*([\d.]+)\s*,\s*(\d+)\s*,\s*"(left|right)"\s*(,\s*\d+\s*)?\)', p, re.I)
            if m:
                lado = "LeftKey" if m.group(3).lower() == "left" else "RightKey"
                t = m.group(1)
                partes += [f"loop {m.group(2)} {{", f"nm_Walk({t}, FwdKey)", f"nm_Walk(1.5, {lado})",
                           f"nm_Walk({t}, BackKey)", f"nm_Walk(1.5, {lado})", "}"]
                continue
            for nome, v in fixas.items():
                if not (isinstance(v, str) and v.startswith("var:")):
                    p = re.sub(rf"\b{nome}\b", str(v), p)
            partes.append(p)
        out += partes
    return out


def extrai(fonte, nome):
    _desc, faixas, fixas, cab = TRECHOS[nome]
    lua, codigo = [], []

    def descarrega():
        if codigo:
            lua.extend(converter.converte("\n".join(codigo)))
            codigo.clear()

    for f in faixas:
        if f[0] == "ahk":
            codigo.append(f[1])
            continue
        if f[0] == "lua":          # porte à mão (o converter não tem while); vai como está
            descarrega()
            lua.extend(f[1])
            continue
        if f[0] == "confere":      # trecho escrito à mão: só confere que a linha do Natro é a mesma
            if fonte[f[1] - 1].strip() != f[2]:
                raise NaoSuportado(f"linha {f[1]} mudou (esperava '{f[2]}')")
            continue
        ini, fim, esperado = f
        if fonte[ini - 1].strip() != esperado:
            raise NaoSuportado(f"linha {ini} mudou (esperava '{esperado}')")
        codigo += reescreve(fonte[ini - 1:fim], fixas)
    descarrega()
    lua = [re.sub(r"^(\s*__relogio_\w+) = 0$", r"\1 = agora()", l) for l in lua]
    lua = [re.sub(r"^(\s*)__canhao_principal = 0$", r"\1vai_canhao_principal()", l) for l in lua]
    return cab + lua


def main():
    natro = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "referencia" / "natro"
    destino = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parent.parent
    fonte = (natro / ARQUIVO).read_text(encoding="utf-8-sig").splitlines()
    ok, falhas = 0, []
    for nome in TRECHOS:
        arq = alvo(destino, nome)
        try:
            linhas = extrai(fonte, nome)
        except (NaoSuportado, ValueError) as e:
            falhas.append(f"{nome}: {e}")
            if arq.exists():
                arq.unlink()
            continue
        arq.parent.mkdir(parents=True, exist_ok=True)
        arq.write_text(cabecalho(nome) + "\n".join(linhas) + "\n", encoding="utf-8")
        ok += 1
    print(f"extraídos: {ok}")
    for f in falhas:
        print("PULADO", f)


if __name__ == "__main__":
    main()
