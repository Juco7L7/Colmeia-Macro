-- convertido de Natro Macro (GPL-3.0): paths/gtc-stockings.ahk
if (metodo == "walk") then
  vai_rampa()
  anda(47.25, TRAS, ESQUERDA)
  anda(40.5, ESQUERDA)
  anda(8.5, TRAS)
  anda(43, ESQUERDA)
  anda(13, FRENTE)
else
  vai_rampa()
  vai_canhao()
  segura(E)
  espera(100)
  solta(E)
  segura(ESQUERDA)
  segura(FRENTE)
  espera(1180)
  aperta(ESPACO, 2)
  espera(4950)
  solta(FRENTE)
  solta(ESQUERDA)
  aperta(ESPACO)
  espera(1500)
end
