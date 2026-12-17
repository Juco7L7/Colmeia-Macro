-- convertido de Natro Macro (GPL-3.0): patterns/Fork.ahk
CForkGap = 0.75
CForkDiagonal = CForkGap*math.sqrt(2)
CForkLength = (40-CForkGap*16-CForkDiagonal*4)/6
if verdade((facingcorner)) then
  segura(FRENTE)
  caminha(1.5, 10)
  solta(FRENTE)
end
segura(TC_LR)
segura(AFC_FB)
caminha(CForkDiagonal*2)
solta(AFC_FB)
caminha(((reps-1)*4+2)*CForkGap)
segura(TC_FB)
caminha(CForkDiagonal*2)
solta(TC_LR)
for A_Index = 1, reps do
  caminha(CForkLength * size, 99)
  solta(TC_FB)
  segura(AFC_LR)
  caminha(CForkGap*2)
  solta(AFC_LR)
  segura(AFC_FB)
  caminha(CForkLength * size, 99)
  solta(AFC_FB)
  segura(AFC_LR)
  caminha(CForkGap*2)
  solta(AFC_LR)
  segura(TC_FB)
end
caminha(CForkLength * size, 99)
solta(TC_FB)
segura(AFC_LR)
caminha(CForkGap*2)
solta(AFC_LR)
segura(AFC_FB)
caminha(CForkLength * size, 99)
solta(AFC_FB)
