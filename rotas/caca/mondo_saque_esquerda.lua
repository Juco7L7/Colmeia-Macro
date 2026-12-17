-- convertido de Natro Macro (GPL-3.0): submacros_natro_macro.ahk, nm_Mondo, linhas 16249, 16261
-- saque do Mondo pela esquerda (MondoLootDirection=Left): até 12 varreduras nm_loot(16, 5) alternando direita/esquerda; só começa uma nova até 45 s (a última pode passar); o Natro segura o clique
aperta(GIRA_ESQ)
anda(7.5, FRENTE, DIREITA)
anda(7.5, ESQUERDA)
local fim = agora() + 45000
local volta = 1
while agora() < fim and volta <= 12 do
  local lado = (volta % 2 == 1) and DIREITA or ESQUERDA
  for A_Index = 1, 5 do
    anda(16, FRENTE)
    anda(1.5, lado)
    anda(16, TRAS)
    anda(1.5, lado)
  end
  volta = volta + 1
end
