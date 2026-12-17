-- convertido de Natro Macro (GPL-3.0): submacros_natro_macro.ahk, nm_Feast, linhas 12521-12538
-- saque do Beesmas Feast (gira a câmera 1x pra esquerda antes, como o Natro)
aperta(GIRA_ESQ)
anda(3, FRENTE, DIREITA)
anda(1, DIREITA)
for A_Index = 1, 2 do
  anda(5, TRAS)
  anda(1.5, ESQUERDA)
  anda(5, FRENTE)
  anda(1.5, ESQUERDA)
end
anda(5, TRAS)
