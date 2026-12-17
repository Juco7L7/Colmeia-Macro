# Paridade com o Natro Macro

O mapa do que falta pra Colmeia fazer tudo o que o Natro faz. Fonte: a GUI e as funções `nm_*` de
`referencia/natro/submacros_natro_macro.ahk`, agrupadas pelas abas do Natro. O status foi conferido no
código (`core/*.c`, `rotas/`, `padroes/`) em 2026-12-11.

Contagem: **34 ✅ · 18 🟡 · 43 ❌**

✅ feito · 🟡 parcial (o porquê vem na linha) · ❌ falta
Donos: **REC** = RECONHECIMENTO · **EXE** = EXECUÇÃO · **FUN** = FUNÇÕES · **UI** · **AI** · **FER** = FERRAMENTAS

> A AI não tem item atribuído aqui: não achei o escopo dela documentado. Quem coordena pode
> remanejar o que for de "decidir sozinho" (prioridades, quests, Memory Match).

## Gather (Coleta)
| | recurso do Natro | dono | na Colmeia |
|---|---|---|---|
| ✅ | Até 3 campos em rotação (FieldName1-3) | EXE/UI | até 5 (`MAX_CAMPOS`), reordena arrastando |
| ✅ | Rota até o campo (gtf-*), a pé e de canhão | FER/EXE | `rotas/<campo>.lua` (17); `vai_canhao()` real |
| ✅ | Padrão por campo (Pattern) | EXE/UI | `padroes/` (12 do Natro) + prévia na UI |
| ✅ | Importar padrões de fora (patterns/*.ahk) | FER/UI | `padrao_importar_ahk` no exe (sem Python) |
| ✅ | Tamanho do padrão (XS-XL) e Reps | EXE/UI | `tamanho`, `reps` |
| ✅ | Inverter frente/trás e esquerda/direita | EXE/UI | `inverter_fb`, `inverter_lr` |
| 🟡 | Shift-lock durante o padrão (FieldPatternShift) | EXE/UI | não liga o shift-lock; só tem `canto` (de frente pro canto) |
| ✅ | Girar câmera ao chegar (FieldRotateDirection/Times) | EXE/UI | `girar` (±n), desfeito na volta |
| ✅ | Até X minutos / até mochila X% (Until Mins/Pack%) | EXE/REC | `minutos`, `mochila` + leitura da mochila |
| 🟡 | Volta pra hive: Walk ou Reset (FieldReturnType) | EXE/UI | sempre anda se existir `rotas/volta/<campo>`; sem escolha por campo |
| ✅ | Local e distância do sprinkler (FieldSprinklerLoc/Dist) | EXE/UI | `sprinkler_local`, `sprinkler_dist`, 3x3 na UI |
| 🟡 | Compensar deriva (FieldDriftCheck, nm_fieldDriftCompensation) | EXE/REC | `corrigir_deriva` + `sprinkler_na_tela`; só faz sentido com Supreme |
| ❌ | Copiar/colar ajustes de um campo pro outro (Copy/Paste) | UI | só "novo preset a partir do atual" |
| 🟡 | Padrões de fábrica por campo (FieldDefaults, Reset Field Defaults) | UI/EXE | `viagem_padrao()`; presets inteiros sim, "reset do campo" não |
| ✅ | Segurar o clique (ferramenta) durante a coleta | EXE | `in_mouse(1)` na coleta |

## Collect/Kill → Collect (Coletáveis)
| | recurso do Natro | dono | na Colmeia |
|---|---|---|---|
| ✅ | Wealth Clock | FUN | `EX_CLOCK` + `rotas/coletaveis/clock` |
| ✅ | Dispensers: Honey, Treat, Blueberry, Strawberry, Coconut, Glue, Royal Jelly | FUN | `EX_*DIS` + rotas |
| 🟡 | Ant Pass (pegar/comprar e jogar Ant Challenge: AntPassAction, AntPassBuy, nm_Ant) | FUN/REC | só pega no dispenser; não compra nem joga |
| ✅ | Robo Pass | FUN | `EX_ROBOPASS` |
| ✅ | Honeystorm | FUN | `EX_HONEYSTORM` + `honeystorm_saque` |
| 🟡 | Mondo Chick: buff/matar/loot (MondoBuffCheck, MondoAction, nm_Mondo) | FUN/REC | só evita o Mountain Top nos min 0-15; rotas `caca/mondo_posicao`, `mondo_tag`, `mondo_saque_esquerda/direita` prontas |
| 🟡 | Memory Match: Normal/Night/Mega/Extreme/Winter (+ resolver: nm_SolveMemoryMatch) | FUN/REC | rotas prontas (`coletaveis/*mm`); falta ler e resolver as cartas |
| ✅ | Beesmas: Stockings, Wreath, Feast, Gingerbread, Snow Machine, Candles, Samovar, Lid Art | FUN | `EX_*` + `*_saque` (Gingerbread não tem saque no Natro) |
| 🟡 | Beesmas: Gummy Beacon, Robo Party De-level | FUN | rotas só de canhão; depende do `vai_canhao` no jogo |
| ❌ | Beesmas: deixar interromper a coleta (BeesmasGatherInterruptCheck) | FUN/EXE | — |
| ❌ | Blender (itens, quantidade, repetir: nm_Blender) | FUN/REC/UI | rota `coletaveis/blender` pronta; falta o menu do Blender |
| ❌ | Daily Honey LB (screenshot do placar: nm_HoneyLB) | FUN | rota `coletaveis/honeylb` pronta |
| ❌ | Sticker Printer (ovo: nm_StickerPrinter) | FUN/REC | rota `coletaveis/stickerprinter` pronta |

## Collect/Kill → Kill (Caça)
| | recurso do Natro | dono | na Colmeia |
|---|---|---|---|
| 🟡 | Bug Run: matar Ladybugs, Rhinos, Spider, Mantis, Scorpions, Werewolf | FUN/REC | `EX_CACA_*`; luta por tempo (`extras_bicho_vivo` sem detecção) |
| 🟡 | Bug Run: saque de cada bicho (Bugrun*Loot) | FUN | `rotas/caca/*_saque` prontas; o extras.c ainda não usa |
| ❌ | Bug Run: ir encadeado entre campos sem reset | FUN | trechos `*_para_*` prontos em `rotas/caca/` |
| ❌ | Tempo de respawn dos monstros (MonsterRespawnTime %) | FUN/UI | cooldowns fixos |
| ❌ | Interromper a coleta pra caçar (BugrunInterruptCheck) | FUN/EXE | — |
| ❌ | Stingers / Vicious Bee (achar, matar, campos, Daily Bonus: nm_ViciousBee/locateVB/killVB) | FUN/REC | card "Vicious Bee" na UI, sem lógica |
| ❌ | King Beetle (+ Baby Love, amuleto) | FUN/REC | `rotas/caca/kingbeetle_*` prontas |
| ❌ | Tunnel Bear (+ Baby Love) | FUN/REC | `rotas/caca/tunnelbear_*` prontas |
| ❌ | Coco Crab | FUN/REC | só `cococrab_saque`; o desvio é cronometrado |
| ❌ | Stump Snail (HP, tempo, amuleto de concha) | FUN/REC | `stump_snail_ciclo` pronto |
| ❌ | Commando Chick (nível, HP, tempo) | FUN/REC | `rotas/caca/commando_ida` (>= 34) e `commando_ida_lento` (< 34) prontas |
| ❌ | Prompt de amuleto (guardar/trocar: nm_AmuletPrompt) | REC/FUN | — |

## Boost
| | recurso do Natro | dono | na Colmeia |
|---|---|---|---|
| ✅ | Field Boosters Blue/Red/Mountain na ordem + "Separate By" minutos | FUN | `EX_BOOST_*`, `boost_espaco_min` |
| ❌ | Boost Chaser: coletar no campo impulsionado (BoostChaserCheck, nm_fieldBoostCheck) | FUN/REC | — |
| ✅ | Hotbar 1-7 por tempo com "quando" (Always/Gathering/At Hive) | FUN/UI | `hotbar[7]`, `QUANDO_*` |
| 🟡 | Hotbar: os outros "quando" do Natro (Attacking, Snowflake, GatherStart, Microconverter...) | FUN | só os 3 principais + Glitter/Micro/Enzymes à parte |
| ✅ | Glitter, Micro-Converter, Enzymes durante a coleta | FUN | `glitter`, `micro`, `enzimas` |
| ❌ | Auto Field Boost (dados/glitter no campo: nm_AutoFieldBoost, AFB*) | FUN/REC | — |
| 🟡 | Wind Shrine (doar itens, quantidade, repetir: nm_ShrineRotation) | FUN/REC/UI | rota `coletaveis/windshrine` pronta; falta o menu |
| ❌ | Sticker Stack (timer, item, skins: nm_StickerStack) | FUN/REC | rota `coletaveis/stickerstack` pronta |

## Quests
| | recurso do Natro | dono | na Colmeia |
|---|---|---|---|
| 🟡 | Polar, Honey, Black, Brown, Bucko, Riley (pegar, fazer, entregar) | FUN/REC | rotas `rotas/quests/*` prontas; card na UI com "depende de ler as quests" |
| ❌ | Ler o progresso da quest (nm_*QuestProg) | REC | — |
| ❌ | Gather Limit / To Hive By / Quest Boost / interromper a coleta | FUN/UI | — |

## Planters
| | recurso do Natro | dono | na Colmeia |
|---|---|---|---|
| ✅ | Modo manual: vagas, campo, tecla, horas | FUN/UI | 3 vagas (`PlanterVaga`) |
| ✅ | Rota até o planter de cada campo (gtp-*) | FER | `rotas/planters/` (17) |
| ❌ | Planters+ automático pelo néctar (presets, prioridade, % mínimo) | FUN/REC | UI diz "em breve" (falta ler o néctar) |
| ❌ | Quais planters o jogador tem (Plastic...Ticket), máx planters, campos permitidos | UI/FUN | — |
| ❌ | Colher quando cheio / intervalo automático / converter mochila cheia / coletar o loot | FUN | — |
| ❌ | Detecção do planter no campo (nm_PlanterDetection) | REC | `PROMPT_PLANTER` existe; falta o resto |

## Status
| | recurso do Natro | dono | na Colmeia |
|---|---|---|---|
| ✅ | Log de status na janela | UI | log ao vivo + `logs\colmeia_AAAA-MM-DD.log` |
| ❌ | Log invertido (StatusLogReverse) | UI | — |
| 🟡 | Estatísticas total/sessão (+ reset) | UI/FUN | só o relatório periódico do webhook (honey/h, viagens) |
| ✅ | Discord webhook: eventos, erros, @menção, prints, relatório | FUN | `webhook.c` |
| ❌ | Discord bot (comandos remotos, ss por comando) | FUN | só webhook de mão única |

## Settings (Ajustes)
| | recurso do Natro | dono | na Colmeia |
|---|---|---|---|
| ✅ | Tema da GUI | UI | escuro/claro + cor de destaque (`tema.ini`) |
| ❌ | Sempre no topo / transparência da janela | UI | só a janelinha mini fica no topo |
| ✅ | Hive slot (1-6) e número de abelhas | EXE/UI | `hive`, `hive_slots` |
| 🟡 | Claim Method (como pegar a hive) | EXE | um método só (o "old system" do Natro) |
| 🟡 | Resetar/presets de config (Reset All, import config) | UI | presets pela barra de baixo; a seção Presets dos Ajustes é "em breve" |
| ❌ | Key Delay extra (ms) | EXE | — |
| ✅ | Servidor privado + entrar sozinho | EXE | `servidor` (link, linkCode, share link), `abrir_jogo` |
| ✅ | Reconectar se cair | EXE/REC | `reconectar` + `desconectado()` |
| ❌ | Reconexão diária (a cada X h a partir de HH:MM UTC) | EXE | — |
| ❌ | Fallback pro servidor público / servidores de fallback 1-3 | EXE | — |
| ❌ | Detectar Roblox web vs UWP (Microsoft Store) | EXE | só o RobloxPlayerBeta |
| ✅ | Movespeed sem haste + correção por buffs (NewWalk) | EXE/REC | `velocidade` + `velocidade_agora()` / `buffs_velocidade()` |
| ✅ | Move Method: walk/cannon | EXE | `metodo` + `vai_canhao()` |
| ✅ | Tipo de sprinkler (Basic...Supreme) | EXE | `sprinkler_tipo`, `sprinkler_slot` |
| ❌ | Convert Balloon (Always / a cada X min / Never) | EXE/REC | — |
| 🟡 | Desligar uso da ferramenta (DisableToolUse) | EXE | o clique é sempre segurado |
| ➖ | Release channel / auto-update | — | fora do escopo (exe local) |

## Misc / Advanced (Ferramentas)
| | recurso do Natro | dono | na Colmeia |
|---|---|---|---|
| ✅ | Atalhos Iniciar/Pausar/Parar (Change Hotkeys) | UI | F1/F2/F3 (aba Atalhos) |
| ✅ | Diagnóstico das detecções / print do jogo | UI/REC | aba Ferramentas + `colmeia captura`/`diag` |
| ❌ | Prioridade do loop principal (Main Loop Priority List) | UI/EXE | seção "Prioridade" existe como "em breve"; ordem fixa do Natro |
| ❌ | Auto-Clicker | UI/EXE | — |
| ❌ | Gifted Basic Bee Auto-Hatcher | FUN/REC | — |
| ❌ | Bitterberry Auto-Feeder | FUN/REC | — |
| ❌ | Auto-Jelly (mutador) | FUN/REC | — |
| ❌ | Exportar lista de abelhas da hive | REC/FER | — |
| ❌ | Editor de FPS do Roblox | FER | — |
| ➖ | Calculadoras BSS (Google Sheets), Report Bug/Suggestions, Créditos do Natro | UI | links; opcional |
| ❌ | Auto-Start Manager (abrir com o Windows) | UI | — |
| 🟡 | Night Detection + anúncio no Discord | REC/FUN | `noite()` só loga; sem anúncio |
| ❌ | Anunciar Guiding Star | REC/FUN | — |
| ❌ | Debug: prints de depuração pro Discord / esconder erros | FUN | — |
| ✅ | Testar rotas (Test1/Test2, repetir, infinito) | FER | `colmeia simular` + `tools/valida_rotas.py` |

## Rotas e padrões (o que a FERRAMENTAS gera do Natro)
| | recurso do Natro | dono | na Colmeia |
|---|---|---|---|
| ✅ | paths/gtf, gtc, gtb, wf, gtp, gtq + patterns | FER | 130 arquivos; 0 pulados (`tools/relatorio_rotas.md`) |
| ✅ | Trechos de movimento do nm_Bugrun/nm_Mondo e saques dos coletáveis | FER | `rotas/caca/` (33) + `coletaveis/*_saque` (9) |
| ❌ | Desvio do Coco Crab | FER | cronometrado contra o bicho |
