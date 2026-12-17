-- convertido de Natro Macro (GPL-3.0): submacros_natro_macro.ahk, nm_Bugrun, linhas 15147-15165
-- saque dos escorpiões (Rose)
-- volta_combate: o A_Index do loop de combate do Natro (onde o personagem parou
-- no quadrado de desvio: 1 frente, 2 +esquerda, 3 +trás, 0 de volta ao centro).
-- Defina antes de rodar; sem definir vale 0 (parado no centro).
volta_combate = volta_combate or 0
if (((math.fmod(volta_combate, 4) == 1) or (math.fmod(volta_combate, 4) == 2))) then
  anda(4.5, FRENTE)
else
  anda(4.5, TRAS)
end
if (((math.fmod(volta_combate, 4) == 0) or (math.fmod(volta_combate, 4) == 1))) then
  anda(4.5, DIREITA)
else
  anda(4.5, ESQUERDA)
end
anda(2, FRENTE)
anda(10, FRENTE, ESQUERDA)
for A_Index = 1, 4 do
  anda(16, TRAS)
  anda(1.5, DIREITA)
  anda(16, FRENTE)
  anda(1.5, DIREITA)
end
anda(16, TRAS)
anda(6, FRENTE, ESQUERDA)
