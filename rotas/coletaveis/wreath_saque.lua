-- convertido de Natro Macro (GPL-3.0): submacros_natro_macro.ahk, nm_Wreath, linhas 12387-12403
-- saque do Honey Wreath (só o ;loot; o 'walk back' fica de fora)
espera(1000)
anda(1, TRAS)
anda(4.5, TRAS, ESQUERDA)
anda(1, ESQUERDA)
for A_Index = 1, 3 do
  anda(6, FRENTE)
  anda(1.25, DIREITA)
  anda(6, TRAS)
  anda(1.25, DIREITA)
end
anda(6, FRENTE)
