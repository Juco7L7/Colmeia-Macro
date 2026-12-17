-- convertido de Natro Macro (GPL-3.0): patterns/Lines.ahk
for A_Index = 1, reps do
  segura(TC_FB)
  caminha(11 * size)
  solta(TC_FB)
  segura(TC_LR)
  caminha(1)
  solta(TC_LR)
  segura(AFC_FB)
  caminha(11 * size)
  solta(AFC_FB)
  segura(TC_LR)
  caminha(1)
  solta(TC_LR)
end
for A_Index = 1, reps do
  segura(TC_FB)
  caminha(11 * size)
  solta(TC_FB)
  segura(AFC_LR)
  caminha(1)
  solta(AFC_LR)
  segura(AFC_FB)
  caminha(11 * size)
  solta(AFC_FB)
  segura(AFC_LR)
  caminha(1)
  solta(AFC_LR)
end
