#!/usr/bin/env python3
"""Converte rotas e padrões do Natro Macro (AHK v2, GPL-3.0) para scripts Lua
da Colmeia.

uso: python tools/converter.py <pasta do NatroMacro> [pasta da Colmeia]
     (a pasta do Natro pode ser referencia/natro)

    paths/gtf-<campo>.ahk  -> rotas/<campo>.lua            ir pro campo
    paths/gtc-<nome>.ahk   -> rotas/coletaveis/<nome>.lua  coletáveis/dispensers
    paths/gtb-<cor>.ahk    -> rotas/boost/<cor>.lua        boosters
    paths/wf-<campo>.ahk   -> rotas/volta/<campo>.lua      voltar do campo pra colmeia
    paths/gtp-<campo>.ahk  -> rotas/planters/<campo>.lua   ir até o planter do campo
    paths/gtq-<npc>.ahk    -> rotas/quests/<npc>.lua       ir até o NPC de quest
    patterns/<nome>.ahk    -> padroes/<nome>.lua

Os nomes de saída são o nome do .ahk sem o prefixo, em minúsculas (estáveis:
outras partes da Colmeia chamam esses caminhos).

Só traduz o subconjunto que as rotas usam (send, nm_Walk, Walk[, hasteCap], Sleep,
if/else, loop, switch, atribuições, SetKeyDelay, e funções definidas no próprio
arquivo cujo corpo é conhecido, como o Jump() do gtc-nightmm), mais o que os
trechos do macro principal precisam (SendEvent, nm_Move(N*MoveSpeedFactor, ...)).
Send/SendInput é SendMode Input (as rotas rodam no script de caminhada do Natro,
sem SendMode): instantâneo, sem KeyDelay. O que não
reconhecer é listado e o arquivo é pulado (e uma saída antiga dele é apagada),
nunca convertido pela metade."""
import re
import sys
from pathlib import Path


class NaoSuportado(Exception):
    pass


TECLAS_VAR = {
    "fwdkey": "FRENTE", "backkey": "TRAS", "leftkey": "ESQUERDA", "rightkey": "DIREITA",
    "rotleft": "GIRA_ESQ", "rotright": "GIRA_DIR", "rotup": "GIRA_CIMA", "rotdown": "GIRA_BAIXO",
    "zoomin": "ZOOM_IN", "zoomout": "ZOOM_OUT",
    "sc_e": "E", "sc_space": "ESPACO", "sc_lshift": "SHIFT",
    "tcfbkey": "TC_FB", "afcfbkey": "AFC_FB", "tclrkey": "TC_LR", "afclrkey": "AFC_LR",
}
TECLAS_LIT = {"space": "ESPACO", "e": "E", "shift": "SHIFT", "lshift": "SHIFT",
              "w": "FRENTE", "a": "ESQUERDA", "s": "TRAS", "d": "DIREITA"}
VARIAVEIS = {"hiveslot": "slot", "hivebees": "abelhas", "movemethod": "metodo", "a_index": "A_Index"}
FUNCOES = {"sqrt": "math.sqrt", "max": "math.max", "min": "math.min", "abs": "math.abs",
           "floor": "math.floor", "ceil": "math.ceil", "mod": "math.fmod", "round": "round"}

# Funções que alguns .ahk definem no próprio arquivo. Só aceitamos a definição
# se o corpo (sem comentários, minúsculo, espaços normalizados) for exatamente o
# conhecido; aí emitimos a versão Lua no topo do arquivo gerado (o sandbox não
# tem require/dofile, então não dá pra ter um _comum.lua compartilhado).
DEFINIDAS = {
    "jump": {
        "nome": "Jump",
        "params": "movements*",
        "corpo": [
            'dllcall("getsystemtimeasfiletime", "int64p", &jumped:=0)',
            'send "{" sc_space " down}"',
            "sleep 100",
            'send "{" sc_space " up}"',
            "for params in movements",
            "nm_walk(params*)",
            'dllcall("getsystemtimeasfiletime", "int64p", &current:=0)',
            "sleep max(1400-(current-jumped)//10000, -1)",
        ],
        "lua": [
            "-- Jump() do Natro: pula, anda cada {tiles, tecla[, tecla]} no ar e espera",
            "-- completar 1400 ms desde o pulo (pulos na lua), medidos com agora() (ms).",
            "local function Jump(...)",
            "  local t0 = agora()",
            "  segura(ESPACO)",
            "  espera(100)",
            "  solta(ESPACO)",
            "  for _, m in ipairs({...}) do anda(table.unpack(m)) end",
            "  espera(math.max(1400 - (agora() - t0), 0))",
            "end",
            "",
        ],
    },
}


# ---------------------------------------------------------------- utilidades

def sem_comentario(linha):
    aspas = False
    for i, c in enumerate(linha):
        if c == '"':
            aspas = not aspas
        elif c == ";" and not aspas and (i == 0 or linha[i - 1] in " \t"):
            return linha[:i]
    return linha


def divide_virgulas(s):
    """divide em vírgulas de nível 0 (fora de aspas, () e [])"""
    partes, nivel, aspas, atual = [], 0, False, ""
    for c in s:
        if c == '"':
            aspas = not aspas
        elif not aspas and c in "([":
            nivel += 1
        elif not aspas and c in ")]":
            nivel -= 1
        elif c == "," and not aspas and nivel == 0:
            partes.append(atual.strip())
            atual = ""
            continue
        atual += c
    if atual.strip():
        partes.append(atual.strip())
    return partes


def expr(s, condicao=False):
    """traduz uma expressão AHK para Lua"""
    saida, i = "", 0
    while i < len(s):
        c = s[i]
        if c == '"':
            j = s.index('"', i + 1)
            lit = s[i:j + 1]
            saida += lit.lower() if condicao else lit
            i = j + 1
            continue
        m = re.match(r"[A-Za-z_]\w*", s[i:])
        if m:
            nome = m.group(0)
            low = nome.lower()
            depois = s[i + len(nome):].lstrip()
            if depois.startswith("(") and low in FUNCOES:
                saida += FUNCOES[low]
            elif low in VARIAVEIS:
                saida += VARIAVEIS[low]
            elif low in TECLAS_VAR:
                saida += TECLAS_VAR[low]
            elif depois.startswith("(") and low not in FUNCOES:
                raise NaoSuportado(f"função '{nome}'")
            else:
                saida += nome
            i += len(nome)
            continue
        dois = s[i:i + 2]
        if dois == "**":
            saida += "^"; i += 2; continue
        if dois == "&&":
            saida += " and "; i += 2; continue
        if dois == "||":
            saida += " or "; i += 2; continue
        if dois == "!=":
            saida += "~="; i += 2; continue
        if dois in ("<=", ">=", "==", "//"):
            saida += dois; i += 2; continue
        if c == "!":
            saida += " not "; i += 1; continue
        if c == "=" and condicao:
            saida += "=="; i += 1; continue
        if c in "[]{}":
            raise NaoSuportado(f"símbolo '{c}' em expressão")
        saida += c
        i += 1
    return re.sub(r"\s+", " ", saida).strip()


def monta_send(arg):
    """'"{" RotRight " 4}{e down}"' -> lista de chamadas Lua"""
    arg = arg.strip()
    if arg.startswith("(") and arg.endswith(")"):
        arg = arg[1:-1].strip()
    texto, i = "", 0
    while i < len(arg):
        c = arg[i]
        if c == '"':
            j = arg.index('"', i + 1)
            texto += arg[i + 1:j]
            i = j + 1
        elif c.isspace() or c == ".":
            i += 1
        else:
            m = re.match(r"[A-Za-z_]\w*", arg[i:])
            if not m:
                raise NaoSuportado(f"send estranho: {arg}")
            low = m.group(0).lower()
            if low not in TECLAS_VAR:
                raise NaoSuportado(f"tecla '{m.group(0)}'")
            texto += "\x00" + TECLAS_VAR[low] + "\x00"
            i += len(m.group(0))
    chamadas = []
    for grupo in re.findall(r"\{([^{}]+)\}", texto):
        partes = grupo.split()
        tecla = partes[0]
        if tecla.startswith("\x00"):
            tecla = tecla.strip("\x00")
        else:
            low = tecla.lower()
            tecla = TECLAS_LIT.get(low) or TECLAS_VAR.get(low)
            if not tecla:
                raise NaoSuportado(f"tecla literal '{partes[0]}'")
        acao = partes[1].lower() if len(partes) > 1 else ""
        if acao == "down":
            chamadas.append(f"segura({tecla})")
        elif acao == "up":
            chamadas.append(f"solta({tecla})")
        elif acao == "":
            chamadas.append(f"aperta({tecla})")
        elif acao.isdigit():
            chamadas.append(f"aperta({tecla}, {acao})")
        else:
            raise NaoSuportado(f"ação de tecla '{acao}'")
    if not chamadas:
        raise NaoSuportado(f"send vazio: {arg}")
    return chamadas


def args(s):
    return [expr(a) for a in divide_virgulas(s)]


def comando(s, t):
    """um comando simples (sem controle de fluxo) -> linhas Lua; t = Tradutor"""
    s = s.strip()
    low = s.lower()
    # Send/SendInput: as rotas e padrões rodam no script de caminhada do Natro, que
    # não define SendMode (v2 = Input): tecla instantânea e o SetKeyDelay não vale.
    m = re.match(r"(send|sendinput)\b\s*(.*)$", s, re.I)
    if m:
        return monta_send(m.group(2))
    # SendEvent (o Send do macro PRINCIPAL, SendMode Event): espera o KeyDelay em
    # vigor depois de cada tecla (padrão do AHK: 10 ms = aperta_evento)
    m = re.match(r"sendevent\b\s*(.*)$", s, re.I)
    if m:
        d, saida = t.atraso, []
        for c in monta_send(m.group(1)):
            m2 = re.fullmatch(r"aperta\((\w+)(?:, (\d+))?\)", c)
            if m2 and d == 10:
                saida.append(f"aperta_evento({m2.group(1)}{', ' + m2.group(2) if m2.group(2) else ''})")
            elif m2:
                for _ in range(int(m2.group(2) or 1)):
                    saida += [f"aperta({m2.group(1)})"] + ([f"espera({d})"] if d > 0 else [])
            else:
                saida += [c] + ([f"espera({d})"] if d > 0 else [])
        return saida
    m = re.match(r"setkeydelay\b\s*(.*)$", s, re.I)
    if m:
        a = re.sub(r"\s+", "", m.group(1)).lower()
        m2 = re.fullmatch(r"(\d+)\+a_keydelay", a)
        if m2:
            t.atraso += int(m2.group(1))
        elif re.fullmatch(r"\d+", a):
            t.atraso = int(a)
        elif a != "a_keydelay":
            raise NaoSuportado(f"SetKeyDelay '{m.group(1)}'")
        return [f"-- SetKeyDelay {t.atraso} ms: só vale pro SendEvent (o Send das rotas é SendMode Input)"]
    m = re.match(r"([A-Za-z_]\w*)\s*\((.*)\)$", s)
    if m and m.group(1).lower() in t.definidas:
        lista = []
        for a in divide_virgulas(m.group(2)):
            if not (a.startswith("[") and a.endswith("]")):
                raise NaoSuportado(f"argumento de {m.group(1)}: {a}")
            lista.append("{" + ", ".join(args(a[1:-1])) + "}")
        return [f"{DEFINIDAS[m.group(1).lower()]['nome']}({', '.join(lista)})"]
    m = re.match(r"nm_walk\s*\((.*)\)$", s, re.I)
    if m:
        a = args(m.group(1))
        return [f"anda({', '.join(a)})"]
    m = re.match(r"walk\s*\((.*)\)$", s, re.I)
    if m:   # Walk(tiles[, hasteCap]) -> caminha(tiles[, cap])
        return [f"caminha({', '.join(args(m.group(1)))})"]
    m = re.match(r"nm_move\s*\((.*)\)$", s, re.I)
    if m:   # nm_Move(N*MoveSpeedFactor, k1[, k2]) do macro principal -> move(N, k1[, k2])
        a = divide_virgulas(m.group(1))
        m2 = re.fullmatch(r"(.+?)\s*\*\s*MoveSpeedFactor", a[0] if a else "", re.I)
        if not m2 or not 2 <= len(a) <= 3:
            raise NaoSuportado(f"nm_Move sem *MoveSpeedFactor: {s}")
        return [f"move({', '.join([expr(m2.group(1))] + [expr(x) for x in a[1:]])})"]
    m = re.match(r"(hypersleep|sleep)\s*\((.*)\)$", s, re.I) or re.match(r"(sleep)\s+(.+)$", s, re.I)
    if m:
        return [f"espera({expr(m.group(2))})"]
    if re.fullmatch(r"nm_gotoramp\s*\(\s*\)", low):
        return ["vai_rampa()"]
    if re.fullmatch(r"nm_gotocannon\s*\(\s*\)", low):
        return ["vai_canhao()"]
    m = re.match(r"([A-Za-z_]\w*)\s*:=\s*(.+)$", s)
    if m:
        nome = VARIAVEIS.get(m.group(1).lower(), m.group(1))
        return [f"{nome} = {expr(m.group(2))}"]
    raise NaoSuportado(f"comando '{s}'")


# ---------------------------------------------------------------- tradutor

class Tradutor:
    def __init__(self):
        self.saida = []
        self.pilha = []          # dicts: tipo, chave (True/False/None)
        self.if_pendente = False  # um 'if' fechou; esperando ver se vem 'else'
        self.atraso = 10          # KeyDelay em vigor (padrão do AHK); só o SendEvent usa
        self.definidas = set()    # funções conhecidas definidas no arquivo

    def emite(self, linha, extra=0):
        self.saida.append("  " * (len(self.pilha) + extra) + linha)

    # -- fechar blocos
    def fecha_topo(self):
        b = self.pilha.pop()
        if b["tipo"] == "if":
            self.if_pendente = True   # decide no próximo comando
            return False
        if b["tipo"] == "switch":
            if b["casos"]:
                self.emite("end")
        else:
            self.emite("end")
        return True

    def resolve_pendente(self):
        if self.if_pendente:
            self.if_pendente = False
            self.emite("end")
            self.terminou_comando()

    def terminou_comando(self):
        while self.pilha and self.pilha[-1]["chave"] is False:
            if not self.fecha_topo():
                return

    def abre(self, tipo, resto):
        resto = resto.strip()
        if resto.endswith("{"):
            chave = True
        elif resto == "":
            chave = None          # decide na próxima linha: '{' ou um comando só
        else:
            raise NaoSuportado(f"corpo na mesma linha: {resto}")
        self.pilha.append({"tipo": tipo, "chave": chave, "casos": 0})

    # -- linha
    def linha(self, s):
        s = s.strip()
        if not s:
            return
        while s.startswith("}"):
            self.resolve_pendente()
            if not self.pilha or self.pilha[-1]["chave"] is not True:
                raise NaoSuportado("'}' sem bloco")
            self.pilha[-1]["chave"] = False   # já fechou a chave; fecha_topo trata
            fechou = self.fecha_topo()
            if fechou:
                self.terminou_comando()
            s = s[1:].strip()
        if not s:
            return

        low = s.lower()
        if self.if_pendente:
            if re.match(r"else\b", low):
                self.if_pendente = False
                m = re.match(r"else\s+if\b\s*(.*)$", s, re.I)
                if m:
                    cond, resto = self.separa_cond(m.group(1))
                    self.emite(f"elseif {self.cond(cond)} then")
                    self.abre("if", resto)
                else:
                    self.emite("else")
                    self.abre("else", s[4:])
                return
            self.resolve_pendente()

        if s == "{":
            if not self.pilha or self.pilha[-1]["chave"] is not None:
                raise NaoSuportado("'{' solto")
            self.pilha[-1]["chave"] = True
            return

        if self.pilha and self.pilha[-1]["chave"] is None:
            if self.pilha[-1]["tipo"] == "switch":
                raise NaoSuportado("switch sem '{'")
            self.pilha[-1]["chave"] = False   # corpo de um comando só

        m = re.match(r"if\b\s*(.*)$", s, re.I)
        if m:
            cond, resto = self.separa_cond(m.group(1))
            self.emite(f"if {self.cond(cond)} then")
            self.abre("if", resto)
            return
        m = re.match(r"loop\b\s*(.*)$", s, re.I)
        if m:
            corpo = m.group(1).strip()
            fim = "{" if corpo.endswith("{") else ""
            vezes = corpo[:-1].strip() if fim else corpo
            if not vezes:
                raise NaoSuportado("loop infinito")
            self.emite(f"for A_Index = 1, {expr(vezes)} do")
            self.abre("loop", fim)
            return
        m = re.match(r"switch\b\s*(.*?)\s*(\{?)$", s, re.I)
        if m:
            if not m.group(1):
                raise NaoSuportado("switch sem valor")
            self.emite(f"local __sw = {expr(m.group(1))}")
            # '{' na mesma linha ou na próxima (estilo dos wf-*.ahk)
            self.pilha.append({"tipo": "switch", "chave": True if m.group(2) else None, "casos": 0})
            return
        m = re.match(r"(case\b\s*(.*?)|default\s*):\s*(.*)$", s, re.I)
        if m and self.pilha and self.pilha[-1]["tipo"] == "switch":
            sw = self.pilha[-1]
            if m.group(1).lower().startswith("default"):
                self.emite("else" if sw["casos"] else "if true then", -1)
            else:
                conds = " or ".join(f"__sw == {expr(v)}" for v in divide_virgulas(m.group(2)))
                self.emite(("elseif " if sw["casos"] else "if ") + conds + " then", -1)
            sw["casos"] += 1
            if m.group(3).strip():
                for l in comando(m.group(3), self):
                    self.emite(l)
            return

        for parte in divide_virgulas(s):
            for l in comando(parte, self):
                self.emite(l)
        self.terminou_comando()

    @staticmethod
    def separa_cond(resto):
        resto = resto.strip()
        if resto.endswith("{"):
            return resto[:-1].strip(), "{"
        return resto, ""

    @staticmethod
    def cond(c):
        """em Lua 0 é verdadeiro; no AHK não. Variável solta vira verdade(x)."""
        lua = expr(c, True)
        if re.search(r"==|~=|<|>|\band\b|\bor\b|\bnot\b", lua):
            return lua
        return f"verdade({lua})"

    def fim(self):
        self.resolve_pendente()
        while self.pilha:
            b = self.pilha[-1]
            if b["chave"] is True:
                raise NaoSuportado("bloco aberto no fim do arquivo")
            if not self.fecha_topo():
                self.resolve_pendente()
        return self.saida


PALAVRAS = {"if", "else", "loop", "while", "for", "switch", "case", "return"}


def chaves(linha):
    """saldo de '{' menos '}' fora de aspas"""
    n, aspas = 0, False
    for c in linha:
        if c == '"':
            aspas = not aspas
        elif not aspas and c == "{":
            n += 1
        elif not aspas and c == "}":
            n -= 1
    return n


def separa_definicoes(linhas):
    """tira do código as definições de função 'Nome(params) {...}' e confere
    cada uma contra DEFINIDAS. Devolve (código restante, nomes definidos)."""
    resto, nomes, i = [], [], 0
    while i < len(linhas):
        s = linhas[i].strip()
        m = re.fullmatch(r"([A-Za-z_]\w*)\s*\(([^()]*)\)\s*(\{?)", s)
        prox = next((l.strip() for l in linhas[i + 1:] if l.strip()), "")
        if not m or m.group(1).lower() in PALAVRAS or not (m.group(3) or prox == "{"):
            resto.append(linhas[i])
            i += 1
            continue
        nome = m.group(1).lower()
        corpo, saldo, j = [], chaves(s), i + 1
        if not m.group(3):          # '{' na linha seguinte
            while not linhas[j].strip():
                j += 1
            saldo, j = 1, j + 1
        while saldo > 0:
            if j >= len(linhas):
                raise NaoSuportado(f"função '{m.group(1)}' sem fim")
            l = linhas[j].strip()
            saldo += chaves(l)
            if saldo > 0 and l:
                corpo.append(l)
            elif saldo == 0 and l != "}":
                raise NaoSuportado(f"fim estranho da função '{m.group(1)}'")
            j += 1
        conhecida = DEFINIDAS.get(nome)
        normal = [re.sub(r"\s+", " ", l).lower() for l in corpo]
        if not conhecida or conhecida["params"] != re.sub(r"\s+", "", m.group(2)).lower() \
                or conhecida["corpo"] != normal:
            raise NaoSuportado(f"função definida '{m.group(1)}' com corpo desconhecido")
        nomes.append(nome)
        i = j
    return resto, nomes


def converte(texto):
    t = Tradutor()
    em_bloco = False
    linhas = []
    for bruta in texto.lstrip("﻿").splitlines():
        s = bruta.strip()
        if em_bloco:
            em_bloco = "*/" not in s
            continue
        if s.startswith("/*"):
            em_bloco = "*/" not in s
            continue
        linhas.append(sem_comentario(bruta))
    linhas, nomes = separa_definicoes(linhas)
    t.definidas = set(nomes)
    for l in linhas:
        t.linha(l)
    saida = t.fim()
    topo = [l for n in nomes for l in DEFINIDAS[n]["lua"]]
    return topo + saida


# prefixo em paths/ -> subpasta de rotas/ ("" = a própria rotas/)
TIPOS = [("gtf-", ""), ("gtc-", "coletaveis"), ("gtb-", "boost"), ("wf-", "volta"),
         ("gtp-", "planters"), ("gtq-", "quests")]


def trabalhos(natro, destino):
    """lista (origem .ahk, alvo .lua) na ordem de conversão"""
    lista = []
    for prefixo, sub in TIPOS:
        pasta = destino / "rotas" / sub if sub else destino / "rotas"
        for p in sorted((natro / "paths").glob(prefixo + "*.ahk")):
            nome = p.stem[len(prefixo):]
            # gtf mantém o nome de sempre; os novos vão em minúsculas
            lista.append((p, pasta / ((nome.lower() if sub else nome) + ".lua")))
    lista += [(p, destino / "padroes" / (p.stem + ".lua")) for p in sorted((natro / "patterns").glob("*.ahk"))]
    return lista


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    natro = Path(sys.argv[1])
    destino = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parent.parent
    ok, falhas = 0, []
    for origem, alvo in trabalhos(natro, destino):
        try:
            linhas = converte(origem.read_text(encoding="utf-8-sig"))
        except (NaoSuportado, ValueError) as e:
            falhas.append(f"{origem.parent.name}/{origem.name}: {e}")
            if alvo.exists():
                alvo.unlink()     # nada de versão velha/meia de um arquivo pulado
            continue
        alvo.parent.mkdir(parents=True, exist_ok=True)
        cab = f"-- convertido de Natro Macro (GPL-3.0): {origem.parent.name}/{origem.name}\n"
        alvo.write_text(cab + "\n".join(linhas) + "\n", encoding="utf-8")
        ok += 1
    print(f"convertidos: {ok}")
    for f in falhas:
        print("PULADO", f)


if __name__ == "__main__":
    main()
