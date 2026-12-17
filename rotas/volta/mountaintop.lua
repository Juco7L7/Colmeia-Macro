-- convertido de Natro Macro (GPL-3.0): paths/wf-mountaintop.ahk
for A_Index = 1, 15 do
  anda(3, TRAS)
  anda(1, ESQUERDA)
end
anda(36, FRENTE, DIREITA)
anda(100, FRENTE)
anda(32, DIREITA)
anda(37, FRENTE)
local __sw = slot
if __sw == 3 then
  anda(2.7, TRAS)
else
  anda(1.5, TRAS)
  anda(35, DIREITA)
  anda(2.7, TRAS)
end
