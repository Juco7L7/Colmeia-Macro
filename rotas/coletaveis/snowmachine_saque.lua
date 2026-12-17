-- convertido de Natro Macro (GPL-3.0): submacros_natro_macro.ahk, nm_Honeystorm, linhas 13087-13095, 13118-13136
-- Snow Machine: vai até a Honeystorm e faz o saque dela, sem E (= snowmachine_para_honeystorm + honeystorm_saque)
anda(18, ESQUERDA)
anda(7, DIREITA)
anda(11, FRENTE)
anda(2, ESQUERDA)
espera(1000)
anda(11, FRENTE)
for A_Index = 1, 2 do
  for A_Index = 1, 3 do
    anda(20, ESQUERDA)
    anda(3, FRENTE)
    anda(20, DIREITA)
    anda(3, FRENTE)
  end
  anda(1.5, FRENTE)
  for A_Index = 1, 3 do
    anda(20, ESQUERDA)
    anda(3, TRAS)
    anda(20, DIREITA)
    anda(3, TRAS)
  end
end
