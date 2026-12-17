-- convertido de Natro Macro (GPL-3.0): submacros_natro_macro.ahk, nm_Honeystorm, linhas 13118-13136
-- saque da Honeystorm (o Natro segura o clique da ferramenta durante)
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
