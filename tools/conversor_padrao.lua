-- Conversor de padrões AHK (Natro Macro, AHK v2) -> Lua da Colmeia, para rodar
-- DENTRO do colmeia.exe (importar padrão). Porte fiel do tools/converter.py:
-- a saída tem que ser igual à dele, byte a byte (se mudar um, mude o outro).
-- Só usa string/table/math. O exe embute este arquivo (core/importar.rc).
--
-- Uso pelo C: o chunk devolve uma função converte(texto) -> lua | nil, erro.
-- O que não reconhecer devolve erro (o arquivo é recusado inteiro, nunca pela metade).

local TECLAS_VAR = {
  fwdkey = "FRENTE", backkey = "TRAS", leftkey = "ESQUERDA", rightkey = "DIREITA",
  rotleft = "GIRA_ESQ", rotright = "GIRA_DIR", rotup = "GIRA_CIMA", rotdown = "GIRA_BAIXO",
  zoomin = "ZOOM_IN", zoomout = "ZOOM_OUT",
  sc_e = "E", sc_space = "ESPACO", sc_lshift = "SHIFT",
  tcfbkey = "TC_FB", afcfbkey = "AFC_FB", tclrkey = "TC_LR", afclrkey = "AFC_LR",
}
local TECLAS_LIT = { space = "ESPACO", e = "E", shift = "SHIFT", lshift = "SHIFT",
  w = "FRENTE", a = "ESQUERDA", s = "TRAS", d = "DIREITA" }
local VARIAVEIS = { hiveslot = "slot", hivebees = "abelhas", movemethod = "metodo", a_index = "A_Index" }
local FUNCOES = { sqrt = "math.sqrt", max = "math.max", min = "math.min", abs = "math.abs",
  floor = "math.floor", ceil = "math.ceil", mod = "math.fmod", round = "round" }

local DEFINIDAS = {
  jump = {
    nome = "Jump",
    params = "movements*",
    corpo = {
      'dllcall("getsystemtimeasfiletime", "int64p", &jumped:=0)',
      'send "{" sc_space " down}"',
      "sleep 100",
      'send "{" sc_space " up}"',
      "for params in movements",
      "nm_walk(params*)",
      'dllcall("getsystemtimeasfiletime", "int64p", &current:=0)',
      "sleep max(1400-(current-jumped)//10000, -1)",
    },
    lua = {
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
    },
  },
}

-- ---------------------------------------------------------------- utilidades

local function nao(msg) error({ nao = msg }, 0) end

local function strip(s) return (s:gsub("^%s+", ""):gsub("%s+$", "")) end
local function lstrip(s) return (s:gsub("^%s+", "")) end
local function rstrip(s) return (s:gsub("%s+$", "")) end
local function comeca(s, p) return s:sub(1, #p) == p end
local function termina(s, p) return p == "" or s:sub(-#p) == p end

-- s começa com a palavra w (minúscula, sem diferenciar caixa) seguida de não-letra?
-- devolve o resto logo depois da palavra (sem cortar espaços), ou nil
local function palavra(s, w)
  if s:sub(1, #w):lower() ~= w then return nil end
  local prox = s:sub(#w + 1, #w + 1)
  if prox ~= "" and prox:match("[%w_]") then return nil end
  return s:sub(#w + 1)
end

local function sem_comentario(linha)
  local aspas = false
  for i = 1, #linha do
    local c = linha:sub(i, i)
    if c == '"' then
      aspas = not aspas
    elseif c == ";" and not aspas and (i == 1 or linha:sub(i - 1, i - 1):match("[ \t]")) then
      return linha:sub(1, i - 1)
    end
  end
  return linha
end

-- divide em vírgulas de nível 0 (fora de aspas, () e [])
local function divide_virgulas(s)
  local partes, nivel, aspas, atual = {}, 0, false, {}
  for i = 1, #s do
    local c = s:sub(i, i)
    local pula = false
    if c == '"' then
      aspas = not aspas
    elseif not aspas and (c == "(" or c == "[") then
      nivel = nivel + 1
    elseif not aspas and (c == ")" or c == "]") then
      nivel = nivel - 1
    elseif c == "," and not aspas and nivel == 0 then
      partes[#partes + 1] = strip(table.concat(atual))
      atual = {}
      pula = true
    end
    if not pula then atual[#atual + 1] = c end
  end
  local ultimo = table.concat(atual)
  if strip(ultimo) ~= "" then partes[#partes + 1] = strip(ultimo) end
  return partes
end

-- traduz uma expressão AHK para Lua
local function expr(s, condicao)
  local saida, i = {}, 1
  while i <= #s do
    local c = s:sub(i, i)
    if c == '"' then
      local j = s:find('"', i + 1, true)
      if not j then nao("aspas sem fim") end
      local lit = s:sub(i, j)
      saida[#saida + 1] = condicao and lit:lower() or lit
      i = j + 1
    else
      local nome = s:match("^[%a_][%w_]*", i)
      if nome then
        local low = nome:lower()
        local depois = lstrip(s:sub(i + #nome))
        local abre = comeca(depois, "(")
        if abre and FUNCOES[low] then
          saida[#saida + 1] = FUNCOES[low]
        elseif VARIAVEIS[low] then
          saida[#saida + 1] = VARIAVEIS[low]
        elseif TECLAS_VAR[low] then
          saida[#saida + 1] = TECLAS_VAR[low]
        elseif abre then
          nao("função '" .. nome .. "'")
        else
          saida[#saida + 1] = nome
        end
        i = i + #nome
      else
        local dois = s:sub(i, i + 1)
        if dois == "**" then saida[#saida + 1] = "^"; i = i + 2
        elseif dois == "&&" then saida[#saida + 1] = " and "; i = i + 2
        elseif dois == "||" then saida[#saida + 1] = " or "; i = i + 2
        elseif dois == "!=" then saida[#saida + 1] = "~="; i = i + 2
        elseif dois == "<=" or dois == ">=" or dois == "==" or dois == "//" then
          saida[#saida + 1] = dois; i = i + 2
        elseif c == "!" then saida[#saida + 1] = " not "; i = i + 1
        elseif c == "=" and condicao then saida[#saida + 1] = "=="; i = i + 1
        elseif c:match("[%[%]{}]") then nao("símbolo '" .. c .. "' em expressão")
        else saida[#saida + 1] = c; i = i + 1
        end
      end
    end
  end
  return strip((table.concat(saida):gsub("%s+", " ")))
end

local function args(s)
  local r = {}
  for _, a in ipairs(divide_virgulas(s)) do r[#r + 1] = expr(a) end
  return r
end

-- '"{" RotRight " 4}{e down}"' -> lista de chamadas Lua
local function monta_send(arg)
  arg = strip(arg)
  if comeca(arg, "(") and termina(arg, ")") then arg = strip(arg:sub(2, -2)) end
  local texto, i = {}, 1
  while i <= #arg do
    local c = arg:sub(i, i)
    if c == '"' then
      local j = arg:find('"', i + 1, true)
      if not j then nao("aspas sem fim") end
      texto[#texto + 1] = arg:sub(i + 1, j - 1)
      i = j + 1
    elseif c:match("%s") or c == "." then
      i = i + 1
    else
      local nome = arg:match("^[%a_][%w_]*", i)
      if not nome then nao("send estranho: " .. arg) end
      local low = nome:lower()
      if not TECLAS_VAR[low] then nao("tecla '" .. nome .. "'") end
      texto[#texto + 1] = "\0" .. TECLAS_VAR[low] .. "\0"
      i = i + #nome
    end
  end
  local chamadas = {}
  for grupo in table.concat(texto):gmatch("{([^{}]+)}") do
    local partes = {}
    for p in grupo:gmatch("%S+") do partes[#partes + 1] = p end
    if #partes == 0 then nao("send vazio: " .. arg) end
    local tecla = partes[1]
    if comeca(tecla, "\0") then
      tecla = tecla:gsub("^\0+", ""):gsub("\0+$", "")
    else
      local low = tecla:lower()
      tecla = TECLAS_LIT[low] or TECLAS_VAR[low]
      if not tecla then nao("tecla literal '" .. partes[1] .. "'") end
    end
    local acao = partes[2] and partes[2]:lower() or ""
    if acao == "down" then chamadas[#chamadas + 1] = "segura(" .. tecla .. ")"
    elseif acao == "up" then chamadas[#chamadas + 1] = "solta(" .. tecla .. ")"
    elseif acao == "" then chamadas[#chamadas + 1] = "aperta(" .. tecla .. ")"
    elseif acao:match("^%d+$") then chamadas[#chamadas + 1] = "aperta(" .. tecla .. ", " .. acao .. ")"
    else nao("ação de tecla '" .. acao .. "'")
    end
  end
  if #chamadas == 0 then nao("send vazio: " .. arg) end
  return chamadas
end

-- um comando simples (sem controle de fluxo) -> linhas Lua; t = tradutor
local function comando(s, t)
  s = strip(s)
  local low = s:lower()
  -- Send/SendInput: SendMode Input (script de caminhada do Natro): instantâneo, sem KeyDelay
  local resto = palavra(s, "sendinput") or palavra(s, "send")
  if resto then
    return monta_send(lstrip(resto))
  end
  -- SendEvent (Send do macro principal): o KeyDelay em vigor depois de cada tecla
  resto = palavra(s, "sendevent")
  if resto then
    local d, saida = t.atraso, {}
    for _, c in ipairs(monta_send(lstrip(resto))) do
      local tecla, n = c:match("^aperta%(([%w_]+), (%d+)%)$")
      if not tecla then tecla = c:match("^aperta%(([%w_]+)%)$") end
      if tecla and d == 10 then
        saida[#saida + 1] = "aperta_evento(" .. tecla .. (n and (", " .. n) or "") .. ")"
      elseif tecla then
        for _ = 1, tonumber(n or "1") do
          saida[#saida + 1] = "aperta(" .. tecla .. ")"
          if d > 0 then saida[#saida + 1] = "espera(" .. d .. ")" end
        end
      else
        saida[#saida + 1] = c
        if d > 0 then saida[#saida + 1] = "espera(" .. d .. ")" end
      end
    end
    return saida
  end
  resto = palavra(s, "setkeydelay")
  if resto then
    resto = lstrip(resto)
    local a = resto:gsub("%s+", ""):lower()
    local n = a:match("^(%d+)%+a_keydelay$")
    if n then
      t.atraso = t.atraso + math.tointeger(tonumber(n))
    elseif a:match("^%d+$") then
      t.atraso = math.tointeger(tonumber(a))
    elseif a ~= "a_keydelay" then
      nao("SetKeyDelay '" .. resto .. "'")
    end
    return { "-- SetKeyDelay " .. t.atraso .. " ms: só vale pro SendEvent (o Send das rotas é SendMode Input)" }
  end
  local nome, dentro = s:match("^([%a_][%w_]*)%s*%((.*)%)$")
  if nome and t.definidas[nome:lower()] then
    local lista = {}
    for _, a in ipairs(divide_virgulas(dentro)) do
      if not (comeca(a, "[") and termina(a, "]")) then nao("argumento de " .. nome .. ": " .. a) end
      lista[#lista + 1] = "{" .. table.concat(args(a:sub(2, -2)), ", ") .. "}"
    end
    return { DEFINIDAS[nome:lower()].nome .. "(" .. table.concat(lista, ", ") .. ")" }
  end
  local p1, p2 = low:match("^nm_walk%s*%(()" .. ".*" .. "()%)$")
  if p1 then
    return { "anda(" .. table.concat(args(s:sub(p1, p2 - 1)), ", ") .. ")" }
  end
  p1, p2 = low:match("^walk%s*%(()" .. ".*" .. "()%)$")
  if p1 then   -- Walk(tiles[, hasteCap]) -> caminha(tiles[, cap])
    return { "caminha(" .. table.concat(args(s:sub(p1, p2 - 1)), ", ") .. ")" }
  end
  p1, p2 = low:match("^nm_move%s*%(()" .. ".*" .. "()%)$")
  if p1 then   -- nm_Move(N*MoveSpeedFactor, k1[, k2]) -> move(N, k1[, k2])
    local a = divide_virgulas(s:sub(p1, p2 - 1))
    local n = a[1] and a[1]:match("^(.-)%s*%*%s*[Mm][Oo][Vv][Ee][Ss][Pp][Ee][Ee][Dd][Ff][Aa][Cc][Tt][Oo][Rr]$")
    if not n or n == "" or #a < 2 or #a > 3 then nao("nm_Move sem *MoveSpeedFactor: " .. s) end
    local r = { expr(n) }
    for k = 2, #a do r[#r + 1] = expr(a[k]) end
    return { "move(" .. table.concat(r, ", ") .. ")" }
  end
  p1, p2 = low:match("^hypersleep%s*%(()" .. ".*" .. "()%)$")
  if not p1 then p1, p2 = low:match("^sleep%s*%(()" .. ".*" .. "()%)$") end
  if not p1 then
    p1 = low:match("^sleep%s+()%S")
    if p1 then p2 = #s + 1 end
  end
  if p1 then
    return { "espera(" .. expr(s:sub(p1, p2 - 1)) .. ")" }
  end
  if low:match("^nm_gotoramp%s*%(%s*%)$") then return { "vai_rampa()" } end
  if low:match("^nm_gotocannon%s*%(%s*%)$") then return { "vai_canhao()" } end
  local var, valor = s:match("^([%a_][%w_]*)%s*:=%s*(.+)$")
  if var then
    return { (VARIAVEIS[var:lower()] or var) .. " = " .. expr(valor) }
  end
  nao("comando '" .. s .. "'")
end

-- ---------------------------------------------------------------- tradutor

local Tradutor = {}
Tradutor.__index = Tradutor

local function novo_tradutor()
  return setmetatable({ saida = {}, pilha = {}, if_pendente = false, atraso = 10, definidas = {} }, Tradutor)
end

function Tradutor:emite(linha, extra)
  self.saida[#self.saida + 1] = string.rep("  ", #self.pilha + (extra or 0)) .. linha
end

function Tradutor:topo() return self.pilha[#self.pilha] end

function Tradutor:fecha_topo()
  local b = table.remove(self.pilha)
  if b.tipo == "if" then
    self.if_pendente = true
    return false
  end
  if b.tipo == "switch" then
    if b.casos > 0 then self:emite("end") end
  else
    self:emite("end")
  end
  return true
end

function Tradutor:resolve_pendente()
  if self.if_pendente then
    self.if_pendente = false
    self:emite("end")
    self:terminou_comando()
  end
end

function Tradutor:terminou_comando()
  while #self.pilha > 0 and self:topo().chave == false do
    if not self:fecha_topo() then return end
  end
end

function Tradutor:abre(tipo, resto)
  resto = strip(resto)
  local chave
  if termina(resto, "{") then
    chave = true
  elseif resto == "" then
    chave = nil
  else
    nao("corpo na mesma linha: " .. resto)
  end
  self.pilha[#self.pilha + 1] = { tipo = tipo, chave = chave, casos = 0 }
end

local function separa_cond(resto)
  resto = strip(resto)
  if termina(resto, "{") then return strip(resto:sub(1, -2)), "{" end
  return resto, ""
end

local function cond(c)
  local lua = expr(c, true)
  if lua:find("==", 1, true) or lua:find("~=", 1, true) or lua:find("<", 1, true)
      or lua:find(">", 1, true) or lua:find("%f[%w_]and%f[^%w_]") or lua:find("%f[%w_]or%f[^%w_]")
      or lua:find("%f[%w_]not%f[^%w_]") then
    return lua
  end
  return "verdade(" .. lua .. ")"
end

function Tradutor:linha(s)
  s = strip(s)
  if s == "" then return end
  while comeca(s, "}") do
    self:resolve_pendente()
    if #self.pilha == 0 or self:topo().chave ~= true then nao("'}' sem bloco") end
    self:topo().chave = false
    if self:fecha_topo() then self:terminou_comando() end
    s = strip(s:sub(2))
  end
  if s == "" then return end

  if self.if_pendente then
    local depois_else = palavra(s, "else")
    if depois_else then
      self.if_pendente = false
      local depois_if = depois_else:match("^%s+(.*)$")
      depois_if = depois_if and palavra(depois_if, "if")
      if depois_if then
        local c, resto = separa_cond(lstrip(depois_if))
        self:emite("elseif " .. cond(c) .. " then")
        self:abre("if", resto)
      else
        self:emite("else")
        self:abre("else", s:sub(5))
      end
      return
    end
    self:resolve_pendente()
  end

  if s == "{" then
    if #self.pilha == 0 or self:topo().chave ~= nil then nao("'{' solto") end
    self:topo().chave = true
    return
  end

  if #self.pilha > 0 and self:topo().chave == nil then
    if self:topo().tipo == "switch" then nao("switch sem '{'") end
    self:topo().chave = false
  end

  local resto = palavra(s, "if")
  if resto then
    local c, r = separa_cond(lstrip(resto))
    self:emite("if " .. cond(c) .. " then")
    self:abre("if", r)
    return
  end
  resto = palavra(s, "loop")
  if resto then
    local corpo = strip(resto)
    local fim = termina(corpo, "{") and "{" or ""
    local vezes = fim ~= "" and strip(corpo:sub(1, -2)) or corpo
    if vezes == "" then nao("loop infinito") end
    self:emite("for A_Index = 1, " .. expr(vezes) .. " do")
    self:abre("loop", fim)
    return
  end
  resto = palavra(s, "switch")
  if resto then
    resto = strip(resto)
    local chave = termina(resto, "{")
    local valor = chave and strip(resto:sub(1, -2)) or resto
    if valor == "" then nao("switch sem valor") end
    self:emite("local __sw = " .. expr(valor))
    self.pilha[#self.pilha + 1] = { tipo = "switch", chave = chave or nil, casos = 0 }
    return
  end
  local topo = self:topo()
  if topo and topo.tipo == "switch" then
    local e_default, valores, depois
    local r = palavra(s, "case")
    if r then
      local dp = r:find(":", 1, true)
      if dp then valores, depois = r:sub(1, dp - 1), r:sub(dp + 1) end
    elseif s:sub(1, 7):lower() == "default" then
      local d = s:sub(8):match("^%s*:(.*)$")
      if d then e_default, depois = true, d end
    end
    if depois then
      depois = lstrip(depois)
      if e_default then
        self:emite(topo.casos > 0 and "else" or "if true then", -1)
      else
        local conds = {}
        for _, v in ipairs(divide_virgulas(valores)) do conds[#conds + 1] = "__sw == " .. expr(v) end
        self:emite((topo.casos > 0 and "elseif " or "if ") .. table.concat(conds, " or ") .. " then", -1)
      end
      topo.casos = topo.casos + 1
      if strip(depois) ~= "" then
        for _, l in ipairs(comando(depois, self)) do self:emite(l) end
      end
      return
    end
  end

  for _, parte in ipairs(divide_virgulas(s)) do
    for _, l in ipairs(comando(parte, self)) do self:emite(l) end
  end
  self:terminou_comando()
end

function Tradutor:fim()
  self:resolve_pendente()
  while #self.pilha > 0 do
    if self:topo().chave == true then nao("bloco aberto no fim do arquivo") end
    if not self:fecha_topo() then self:resolve_pendente() end
  end
  return self.saida
end

-- ---------------------------------------------------------------- funções definidas no arquivo

local PALAVRAS = { ["if"] = true, ["else"] = true, loop = true, ["while"] = true, ["for"] = true,
  switch = true, case = true, ["return"] = true }

local function chaves(linha)
  local n, aspas = 0, false
  for i = 1, #linha do
    local c = linha:sub(i, i)
    if c == '"' then aspas = not aspas
    elseif not aspas and c == "{" then n = n + 1
    elseif not aspas and c == "}" then n = n - 1
    end
  end
  return n
end

local function separa_definicoes(linhas)
  local resto, nomes, i = {}, {}, 1
  while i <= #linhas do
    local s = strip(linhas[i])
    local nome, params, abre = s:match("^([%a_][%w_]*)%s*%(([^()]*)%)%s*({?)$")
    local prox = ""
    for k = i + 1, #linhas do
      if strip(linhas[k]) ~= "" then prox = strip(linhas[k]); break end
    end
    if not nome or PALAVRAS[nome:lower()] or not (abre == "{" or prox == "{") then
      resto[#resto + 1] = linhas[i]
      i = i + 1
    else
      local corpo, saldo, j = {}, chaves(s), i + 1
      if abre ~= "{" then
        while strip(linhas[j]) == "" do j = j + 1 end
        saldo, j = 1, j + 1
      end
      while saldo > 0 do
        if j > #linhas then nao("função '" .. nome .. "' sem fim") end
        local l = strip(linhas[j])
        saldo = saldo + chaves(l)
        if saldo > 0 and l ~= "" then
          corpo[#corpo + 1] = l
        elseif saldo == 0 and l ~= "}" then
          nao("fim estranho da função '" .. nome .. "'")
        end
        j = j + 1
      end
      local conhecida = DEFINIDAS[nome:lower()]
      local ok = conhecida and conhecida.params == params:gsub("%s+", ""):lower() and #conhecida.corpo == #corpo
      if ok then
        for k, l in ipairs(corpo) do
          if conhecida.corpo[k] ~= l:gsub("%s+", " "):lower() then ok = false; break end
        end
      end
      if not ok then nao("função definida '" .. nome .. "' com corpo desconhecido") end
      nomes[#nomes + 1] = nome:lower()
      i = j
    end
  end
  return resto, nomes
end

-- ---------------------------------------------------------------- entrada

local function converte(texto)
  texto = texto:gsub("^\239\187\191", ""):gsub("\r\n", "\n"):gsub("\r", "\n")
  local t = novo_tradutor()
  local em_bloco, linhas = false, {}
  for bruta in (texto .. "\n"):gmatch("([^\n]*)\n") do
    local s = strip(bruta)
    if em_bloco then
      em_bloco = not s:find("*/", 1, true)
    elseif comeca(s, "/*") then
      em_bloco = not s:find("*/", 1, true)
    else
      linhas[#linhas + 1] = sem_comentario(bruta)
    end
  end
  local nomes
  linhas, nomes = separa_definicoes(linhas)
  for _, n in ipairs(nomes) do t.definidas[n] = true end
  for _, l in ipairs(linhas) do t:linha(l) end
  local saida = t:fim()
  local tudo = {}
  for _, n in ipairs(nomes) do
    for _, l in ipairs(DEFINIDAS[n].lua) do tudo[#tudo + 1] = l end
  end
  for _, l in ipairs(saida) do tudo[#tudo + 1] = l end
  return table.concat(tudo, "\n")
end

return function(texto)
  local ok, r = pcall(converte, texto)
  if ok then return r end
  if type(r) == "table" and r.nao then return nil, r.nao end
  return nil, "erro interno do conversor: " .. tostring(r)
end
