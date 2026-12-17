-- convertido de Natro Macro (GPL-3.0): submacros_natro_macro.ahk, nm_Samovar, linhas 12669-12684
-- saque do Samovar
espera(2000)
anda(4, FRENTE, DIREITA)
anda(1, DIREITA)
for A_Index = 1, 3 do
  anda(6, TRAS)
  anda(1.25, ESQUERDA)
  anda(6, FRENTE)
  anda(1.25, ESQUERDA)
end
anda(6, TRAS)
