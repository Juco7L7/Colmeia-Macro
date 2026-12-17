-- convertido de Natro Macro (GPL-3.0): submacros_natro_macro.ahk, nm_Bugrun, linhas 15350-15365
-- entra na toca do King Beetle
anda(5, DIREITA)
segura(ESPACO)
espera(200)
solta(ESPACO)
anda(3, DIREITA)
anda(5, DIREITA, FRENTE)
for A_Index = 1, 2 do
  aperta_evento(GIRA_ESQ)
end
