-- convertido de Natro Macro (GPL-3.0): patterns/Snake.ahk
for A_Index = 1, reps do
  segura(TC_LR)
  caminha(11 * size)
  solta(TC_LR)
  segura(TC_FB)
  caminha(1)
  solta(TC_FB)
  segura(AFC_LR)
  caminha(11 * size)
  solta(AFC_LR)
  segura(TC_FB)
  caminha(1)
  solta(TC_FB)
end
for A_Index = 1, reps do
  segura(TC_LR)
  caminha(11 * size)
  solta(TC_LR)
  segura(AFC_FB)
  caminha(1)
  solta(AFC_FB)
  segura(AFC_LR)
  caminha(11 * size)
  solta(AFC_LR)
  segura(AFC_FB)
  caminha(1)
  solta(AFC_FB)
end
