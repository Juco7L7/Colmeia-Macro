-- convertido de Natro Macro (GPL-3.0): submacros_natro_macro.ahk, nm_Bugrun, linhas 15007-15015
-- Pine Tree -> Rose (só metodo=walk), depois do pinetree_saque
for A_Index = 1, 4 do
  aperta_evento(GIRA_ESQ)
end
move(4000, DIREITA)
move(2000, ESQUERDA)
move(17500, FRENTE)
for A_Index = 1, 2 do
  aperta_evento(GIRA_DIR)
end
