-- convertido de Natro Macro (GPL-3.0): paths/wf-pumpkin.ahk
anda(9, DIREITA)
aperta(GIRA_ESQ, 4)
anda(9, TRAS)
segura(TRAS)
segura(ESQUERDA)
espera(2000)
segura(ESPACO)
espera(200)
solta(ESPACO)
espera(2000)
solta(TRAS)
solta(ESQUERDA)
anda(36, FRENTE)
anda(4.5, FRENTE, DIREITA)
anda(4.5, FRENTE, ESQUERDA)
anda(27, FRENTE)
anda(3, FRENTE, ESQUERDA)
anda(85.5, FRENTE)
local __sw = slot
if __sw == 3 then
  anda(2.7, TRAS)
else
  anda(1.5, TRAS)
  anda(35, DIREITA)
  anda(2.7, TRAS)
end
