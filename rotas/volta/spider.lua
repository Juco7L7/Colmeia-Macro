-- convertido de Natro Macro (GPL-3.0): paths/wf-spider.ahk
anda(22.5, FRENTE)
anda(27, ESQUERDA)
aperta(GIRA_ESQ, 4)
anda(64, FRENTE)
anda(5.5, FRENTE, DIREITA)
anda(36, FRENTE)
local __sw = slot
if __sw == 3 then
  anda(2.7, TRAS)
else
  anda(1.5, TRAS)
  anda(35, DIREITA)
  anda(2.7, TRAS)
end
