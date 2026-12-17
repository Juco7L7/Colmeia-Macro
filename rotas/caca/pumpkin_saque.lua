-- convertido de Natro Macro (GPL-3.0): submacros_natro_macro.ahk, nm_Bugrun, linhas 14850-14867
-- saque do lobisomem (Pumpkin)
-- volta_combate: o A_Index do loop de combate do Natro (onde o personagem parou
-- no quadrado de desvio: 1 frente, 2 +esquerda, 3 +trás, 0 de volta ao centro).
-- Defina antes de rodar; sem definir vale 0 (parado no centro).
volta_combate = volta_combate or 0
if (((math.fmod(volta_combate, 4) == 1) or (math.fmod(volta_combate, 4) == 2))) then
  anda(4.5, TRAS)
else
  anda(4.5, FRENTE)
end
if (((math.fmod(volta_combate, 4) == 0) or (math.fmod(volta_combate, 4) == 1))) then
  anda(4.5, ESQUERDA)
else
  anda(4.5, DIREITA)
end
anda(4, TRAS)
anda(6, TRAS, ESQUERDA)
for A_Index = 1, 4 do
  anda(14, FRENTE)
  anda(1.5, DIREITA)
  anda(14, TRAS)
  anda(1.5, DIREITA)
end
anda(14, FRENTE)
