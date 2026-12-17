-- convertido de Natro Macro (GPL-3.0): paths/gtf-spider.ahk
if (metodo == "cannon") then
  vai_rampa()
  vai_canhao()
  segura(E)
  segura(TRAS)
  espera(100)
  solta(E)
  espera(1075)
  aperta(ESPACO, 2)
  solta(TRAS)
  espera(300)
  aperta(ESPACO)
  aperta(GIRA_DIR, 4)
  espera(2000)
else
  vai_rampa()
  anda(67.5, TRAS, ESQUERDA)
  aperta(GIRA_DIR, 4)
  anda(31.5, FRENTE)
  anda(13, ESQUERDA, FRENTE)
end
