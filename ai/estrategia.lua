-- estrategia.lua: conhecimento do AI Gather, escrito por nós.
-- Fonte: só o que é público na wiki do Bee Swarm Simulator. Edite à vontade.
-- As chaves dos pesos são pedaços do nome do ícone (minúsculo; '_' vira espaço):
-- "haste" casa com "Haste", "Haste Token" e "haste_3".
-- Este arquivo só pode devolver dados. Ele roda sem nenhuma biblioteca Lua.

return {
  -- perspectiva da câmera no campo (frações do quadro). Calibrar com o overlay.
  camera = {
    horizonte = 0.30,  -- y do horizonte; acima dele é ignorado
    pe        = 0.62,  -- y dos pés do personagem
    zp        = 6,     -- tiles da câmera até o personagem, no chão
    f         = 0.9,   -- foco horizontal (largura relativa)
  },
  passo_max   = 4,     -- tiles por passo antes de olhar de novo
  recentrar_s = 30,    -- volta pro centro (sprinkler) a cada N segundos
  raio        = 7,     -- raio do campo em tiles com tamanho M (escala com XS..XL)
  margem      = 0.85,  -- só persegue alvo até 85% do raio do campo
  conf_min    = 0.60,  -- confiança mínima pra perseguir

  -- peso base de cada token. 0 = ignora. A cor da hive soma o bônus dela.
  pesos = {
    ["inspire"] = 10, ["baby love"] = 9, ["token link"] = 8, ["melody"] = 7,
    ["glitter"] = 7, ["mark surge"] = 7, ["bomb sync"] = 6, ["triangulate"] = 6,
    ["map corruption"] = 6, ["mind hack"] = 6, ["haste"] = 5, ["focus"] = 5,
    ["boost"] = 5, ["bomb"] = 4, ["pollen mark"] = 4, ["honey mark"] = 4,
    ["fuzz"] = 4, ["balloon"] = 3, ["pollen haze"] = 3, ["tornado"] = 3,
    ["rain cloud"] = 3, ["summon frog"] = 3, ["honey"] = 2, ["treat"] = 2,
    ["ticket"] = 2, ["sprinkler"] = 0,
  },

  -- bônus por cor da hive (somado ao peso base)
  cores = {
    normal = {},
    red   = { ["red boost"] = 6, ["haste"] = 3, ["focus"] = 3, ["precis"] = 4,
              ["rage"] = 4, ["flame fuel"] = 4, ["inferno"] = 3, ["red bomb"] = 7 },
    blue  = { ["blue boost"] = 6, ["balloon"] = 4, ["bubble"] = 4, ["blue bomb"] = 7,
              ["pollen haze"] = 2, ["focus"] = 2 },
    white = { ["white boost"] = 6, ["buzz bomb"] = 7, ["baby love"] = 2, ["token link"] = 2,
              ["tornado"] = 2, ["haste"] = 2 },
  },

  -- buffs que o token renova. Quando a barra de buffs for lida (RECONHECIMENTO),
  -- o peso sobe se o buff tem poucas pilhas ou está acabando.
  renova = {
    ["haste"] = "Haste", ["focus"] = "Focus", ["melody"] = "Melody",
    ["inspire"] = "Inspire", ["baby love"] = "Baby Love", ["precis"] = "Precision",
    ["rage"] = "Rage", ["red boost"] = "Boost", ["blue boost"] = "Boost",
    ["white boost"] = "Boost",
  },
  pilhas_max = { Haste = 10, Focus = 10, Precision = 10, Rage = 5 },

  -- campos por cor (pra sugerir onde coletar depois de um boost)
  campos = {
    red   = { "rose", "strawberry", "mushroom", "pepper" },
    blue  = { "pine tree", "blue flower", "bamboo", "stump" },
    white = { "pumpkin", "pineapple", "sunflower", "dandelion", "spider", "coconut" },
  },
}
