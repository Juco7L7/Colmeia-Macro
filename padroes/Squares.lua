-- convertido de Natro Macro (GPL-3.0): patterns/Squares.ahk
for A_Index = 1, reps do
  segura(TC_FB)
  caminha(5 * size + A_Index)
  solta(TC_FB)
  segura(TC_LR)
  caminha(5 * size + A_Index)
  solta(TC_LR)
  segura(AFC_FB)
  caminha(5 * size + A_Index)
  solta(AFC_FB)
  segura(AFC_LR)
  caminha(5 * size + A_Index)
  solta(AFC_LR)
end
