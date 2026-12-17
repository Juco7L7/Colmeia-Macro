-- convertido de Natro Macro (GPL-3.0): paths/gtf-blueflower.ahk
if (metodo == "cannon") then
  vai_rampa()
  vai_canhao()
  segura(E)
  espera(100)
  solta(E)
  segura(ESQUERDA)
  espera(675)
  aperta(ESPACO, 2)
  espera(2000)
  solta(ESQUERDA)
  espera(1250)
  aperta(ESPACO)
  aperta(GIRA_ESQ, 2)
  espera(1000)
else
  vai_rampa()
  anda(86.875, TRAS, ESQUERDA)
  anda(28, ESQUERDA)
  aperta(GIRA_ESQ, 2)
end
