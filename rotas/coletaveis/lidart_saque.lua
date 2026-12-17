-- convertido de Natro Macro (GPL-3.0): submacros_natro_macro.ahk, nm_LidArt, linhas 12715-12729
-- saque do Lid Art
espera(2000)
anda(3, FRENTE, DIREITA)
for A_Index = 1, 2 do
  anda(4.5, TRAS)
  anda(1.25, ESQUERDA)
  anda(4.5, FRENTE)
  anda(1.25, ESQUERDA)
end
anda(4.5, TRAS)
