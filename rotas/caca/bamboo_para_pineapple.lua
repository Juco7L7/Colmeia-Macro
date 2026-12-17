-- convertido de Natro Macro (GPL-3.0): submacros_natro_macro.ahk, nm_Bugrun, linhas 14596-14616
-- Bamboo -> Pineapple (só metodo=walk), depois do bamboo_saque
if verdade((1)) then
  move(1000, FRENTE, DIREITA)
  move(8500, FRENTE)
  move(2500, ESQUERDA)
  move(5500, DIREITA)
else
  move(8000, FRENTE)
  move(4000, DIREITA)
end
-- SetKeyDelay 5 ms: só vale pro SendEvent (o Send das rotas é SendMode Input)
segura(FRENTE)
espera(5)
espera(200)
segura(ESPACO)
espera(5)
espera(100)
solta(ESPACO)
espera(5)
espera(800)
solta(FRENTE)
espera(5)
aperta(GIRA_ESQ, 2)
-- SetKeyDelay 10 ms: só vale pro SendEvent (o Send das rotas é SendMode Input)
move(14000, FRENTE)
