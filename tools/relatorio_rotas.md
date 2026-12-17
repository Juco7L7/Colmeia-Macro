# Relatório das rotas convertidas

Gerado por `python tools/valida_rotas.py` depois de `python tools/converter.py referencia/natro .` e `python tools/extrai_caca.py`.
Fonte: Natro Macro (GPL-3.0), `referencia/natro/`. Cada .lua gerado começa com o cabeçalho de origem.

Simulação: `build/ferramentas.exe simular` com a config do simulador (tamanho=1.00 reps=2 hive=1 velocidade=32.20),
com metodo=walk forçado na base. O tempo é o simulado da variante base: só soma esperas e caminhadas
(tiles × 4000 / velocidade), não é cronômetro do jogo.
Variantes: rotas que usam `slot`/`vai_rampa` rodam também com slot 2..6; as que usam `abelhas`
com abelhas=10; as que usam `metodo` com metodo=cannon; as de caça com `volta_combate` com 1..3.
O `vai_canhao()` é o de verdade: no simulador ele faz o pulo até o canhão e assume que o prompt
apareceu (a detecção em si só roda no jogo).

## Resumo

- convertidos: 145 de 145; pulados: 0
- simulações: 640 rodadas, 0 falha(s)
- usam o canhão mesmo com metodo=walk (no Natro não têm caminho a pé): `rotas/coletaveis/gummybeacon.lua`, `rotas/coletaveis/rbpdelevel.lua`, `rotas/coletaveis/royaljellydis.lua`
- .lua no disco diferente do que o converter/extrator gera agora: nenhum

## Ir pro campo — `rotas/`

| arquivo | origem | tempo (s) | variantes | obs |
|---|---|---:|---|---|
| `rotas/bamboo.lua` | paths/gtf-bamboo.ahk | 17.73 | 6/6 ok | canhão: 7.35 s |
| `rotas/blueflower.lua` | paths/gtf-blueflower.ahk | 15.54 | 6/6 ok | canhão: 6.83 s |
| `rotas/cactus.lua` | paths/gtf-cactus.ahk | 31.80 | 6/6 ok | canhão: 6.97 s |
| `rotas/clover.lua` | paths/gtf-clover.ahk | 17.88 | 6/6 ok | canhão: 8.27 s |
| `rotas/coconut.lua` | paths/gtf-coconut.ahk | 16.42 | 5/5 ok |  |
| `rotas/dandelion.lua` | paths/gtf-dandelion.ahk | 7.85 | 5/5 ok |  |
| `rotas/mountaintop.lua` | paths/gtf-mountaintop.ahk | 57.89 | 6/6 ok | canhão: 5.57 s |
| `rotas/mushroom.lua` | paths/gtf-mushroom.ahk | 9.65 | 5/5 ok |  |
| `rotas/pepper.lua` | paths/gtf-pepper.ahk | 25.17 | 5/5 ok |  |
| `rotas/pineapple.lua` | paths/gtf-pineapple.ahk | 32.57 | 6/6 ok | canhão: 9.65 s |
| `rotas/pinetree.lua` | paths/gtf-pinetree.ahk | 33.26 | 6/6 ok | canhão: 9.83 s |
| `rotas/pumpkin.lua` | paths/gtf-pumpkin.ahk | 32.64 | 6/6 ok | canhão: 8.15 s |
| `rotas/rose.lua` | paths/gtf-rose.ahk | 41.16 | 6/6 ok | canhão: 7.53 s |
| `rotas/spider.lua` | paths/gtf-spider.ahk | 15.18 | 6/6 ok | canhão: 5.28 s |
| `rotas/strawberry.lua` | paths/gtf-strawberry.ahk | 19.34 | 6/6 ok | canhão: 6.30 s |
| `rotas/stump.lua` | paths/gtf-stump.ahk | 37.54 | 6/6 ok | canhão: 10.05 s |
| `rotas/sunflower.lua` | paths/gtf-sunflower.ahk | 6.83 | 5/5 ok |  |

## Coletáveis — `rotas/coletaveis/`

| arquivo | origem | tempo (s) | variantes | obs |
|---|---|---:|---|---|
| `rotas/coletaveis/antpass.lua` | paths/gtc-antpass.ahk | 28.80 | — |  |
| `rotas/coletaveis/blender.lua` | paths/gtc-blender.ahk | 43.48 | 6/6 ok | canhão: 20.92 s |
| `rotas/coletaveis/blueberrydis.lua` | paths/gtc-blueberrydis.ahk | 21.17 | 6/6 ok | canhão: 13.43 s |
| `rotas/coletaveis/candles.lua` | paths/gtc-candles.ahk | 13.66 | 5/5 ok |  |
| `rotas/coletaveis/clock.lua` | paths/gtc-clock.ahk | 36.76 | 6/6 ok | canhão: 14.07 s |
| `rotas/coletaveis/coconutdis.lua` | paths/gtc-coconutdis.ahk | 19.78 | 5/5 ok |  |
| `rotas/coletaveis/extrememm.lua` | paths/gtc-extrememm.ahk | 21.49 | 5/5 ok |  |
| `rotas/coletaveis/feast.lua` | paths/gtc-feast.ahk | 53.35 | 6/6 ok | canhão: 9.19 s |
| `rotas/coletaveis/gingerbread.lua` | paths/gtc-gingerbread.ahk | 10.53 | 5/5 ok |  |
| `rotas/coletaveis/gluedis.lua` | paths/gtc-gluedis.ahk | 53.16 | 6/6 ok | canhão: 14.99 s |
| `rotas/coletaveis/gummybeacon.lua` | paths/gtc-gummybeacon.ahk | 8.57 | 5/5 ok | só canhão |
| `rotas/coletaveis/honeydis.lua` | paths/gtc-honeydis.ahk | 8.72 | 5/5 ok |  |
| `rotas/coletaveis/honeylb.lua` | paths/gtc-honeylb.ahk | 6.12 | 5/5 ok |  |
| `rotas/coletaveis/honeystorm.lua` | paths/gtc-honeystorm.ahk | 20.43 | 6/6 ok | canhão: 14.30 s |
| `rotas/coletaveis/lidart.lua` | paths/gtc-lidart.ahk | 75.32 | 6/6 ok | canhão: 22.11 s |
| `rotas/coletaveis/megamm.lua` | paths/gtc-megamm.ahk | 41.32 | 6/6 ok | canhão: 18.77 s |
| `rotas/coletaveis/nightmm.lua` | paths/gtc-nightmm.ahk | 96.91 | 6/6 ok | canhão: 43.70 s; usa Jump() com agora() |
| `rotas/coletaveis/normalmm.lua` | paths/gtc-normalmm.ahk | 35.70 | 6/6 ok | canhão: 14.59 s |
| `rotas/coletaveis/rbpdelevel.lua` | paths/gtc-rbpdelevel.ahk | 12.12 | 5/5 ok | só canhão |
| `rotas/coletaveis/robopass.lua` | paths/gtc-robopass.ahk | 72.16 | 6/6 ok | canhão: 18.95 s |
| `rotas/coletaveis/royaljellydis.lua` | paths/gtc-royaljellydis.ahk | 10.52 | 5/5 ok | só canhão |
| `rotas/coletaveis/samovar.lua` | paths/gtc-samovar.ahk | 47.08 | 6/6 ok | canhão: 19.19 s |
| `rotas/coletaveis/snowmachine.lua` | paths/gtc-snowmachine.ahk | 32.16 | 6/6 ok | canhão: 9.50 s |
| `rotas/coletaveis/stickerprinter.lua` | paths/gtc-stickerPrinter.ahk | 62.67 | 6/6 ok | canhão: 10.13 s |
| `rotas/coletaveis/stickerstack.lua` | paths/gtc-stickerstack.ahk | 50.66 | 6/6 ok | canhão: 18.87 s |
| `rotas/coletaveis/stockings.lua` | paths/gtc-stockings.ahk | 20.18 | 6/6 ok | canhão: 9.53 s |
| `rotas/coletaveis/strawberrydis.lua` | paths/gtc-strawberrydis.ahk | 10.92 | 6/6 ok |  |
| `rotas/coletaveis/treatdis.lua` | paths/gtc-treatdis.ahk | 30.47 | 6/6 ok | canhão: 7.14 s |
| `rotas/coletaveis/windshrine.lua` | paths/gtc-WindShrine.ahk | 30.25 | 5/5 ok |  |
| `rotas/coletaveis/wintermm.lua` | paths/gtc-wintermm.ahk | 47.17 | 6/6 ok | canhão: 14.09 s |
| `rotas/coletaveis/wreath.lua` | paths/gtc-wreath.ahk | 4.51 | 5/5 ok |  |
| `rotas/coletaveis/wreath_saque.lua` | nm_Wreath 12387-12403 | 7.96 | — | saque do Honey Wreath (só o ;loot; o 'walk back' fica de fora) |
| `rotas/coletaveis/stockings_saque.lua` | nm_Stockings 12466-12491 | 5.74 | — | saque das Stockings (pulos cronometrados com agora()) |
| `rotas/coletaveis/feast_saque.lua` | nm_Feast 12521-12538 | 4.35 | — | saque do Beesmas Feast (gira a câmera 1x pra esquerda antes, como o Natro) |
| `rotas/coletaveis/candles_saque.lua` | nm_Candles 12629-12638 | 3.48 | — | saque das Candles |
| `rotas/coletaveis/samovar_saque.lua` | nm_Samovar 12669-12684 | 8.77 | — | saque do Samovar |
| `rotas/coletaveis/lidart_saque.lua` | nm_LidArt 12715-12729 | 5.79 | — | saque do Lid Art |
| `rotas/coletaveis/honeystorm_saque.lua` | nm_Honeystorm 13118-13136 | 70.31 | — | saque da Honeystorm (o Natro segura o clique da ferramenta durante) |
| `rotas/coletaveis/snowmachine_para_honeystorm.lua` | nm_Honeystorm 13087-13095 | 5.72 | — | da Snow Machine até a Honeystorm (pra apertar E nela) |
| `rotas/coletaveis/snowmachine_saque.lua` | nm_Honeystorm 13087-13095, 13118-13136 | 76.03 | — | Snow Machine: vai até a Honeystorm e faz o saque dela, sem E (= snowmachine_para_honeystorm + honeystorm_saque) |

## Boosters — `rotas/boost/`

| arquivo | origem | tempo (s) | variantes | obs |
|---|---|---:|---|---|
| `rotas/boost/blue.lua` | paths/gtb-blue.ahk | 30.27 | 6/6 ok | canhão: 23.98 s |
| `rotas/boost/mountain.lua` | paths/gtb-mountain.ahk | 67.37 | 6/6 ok | canhão: 9.93 s |
| `rotas/boost/red.lua` | paths/gtb-red.ahk | 49.12 | 6/6 ok | canhão: 14.78 s |

## Voltar do campo — `rotas/volta/`

| arquivo | origem | tempo (s) | variantes | obs |
|---|---|---:|---|---|
| `rotas/volta/bamboo.lua` | paths/wf-bamboo.ahk | 31.44 | — |  |
| `rotas/volta/blueflower.lua` | paths/wf-blueflower.ahk | 24.36 | — |  |
| `rotas/volta/cactus.lua` | paths/wf-cactus.ahk | 33.10 | 5/5 ok |  |
| `rotas/volta/clover.lua` | paths/wf-clover.ahk | 22.88 | 5/5 ok |  |
| `rotas/volta/coconut.lua` | paths/wf-coconut.ahk | 16.91 | — |  |
| `rotas/volta/dandelion.lua` | paths/wf-dandelion.ahk | 15.24 | — |  |
| `rotas/volta/mountaintop.lua` | paths/wf-mountaintop.ahk | 37.79 | 5/5 ok |  |
| `rotas/volta/mushroom.lua` | paths/wf-mushroom.ahk | 20.27 | 5/5 ok |  |
| `rotas/volta/pepper.lua` | paths/wf-pepper.ahk | 26.55 | — |  |
| `rotas/volta/pineapple.lua` | paths/wf-pineapple.ahk | 31.60 | 6/6 ok |  |
| `rotas/volta/pinetree.lua` | paths/wf-pinetree.ahk | 39.78 | 7/7 ok | canhão: 30.14 s |
| `rotas/volta/pumpkin.lua` | paths/wf-pumpkin.ahk | 31.24 | 5/5 ok |  |
| `rotas/volta/rose.lua` | paths/wf-rose.ahk | 26.36 | — |  |
| `rotas/volta/spider.lua` | paths/wf-spider.ahk | 24.12 | 5/5 ok |  |
| `rotas/volta/strawberry.lua` | paths/wf-strawberry.ahk | 24.87 | 5/5 ok |  |
| `rotas/volta/stump.lua` | paths/wf-stump.ahk | 33.03 | 6/6 ok |  |
| `rotas/volta/sunflower.lua` | paths/wf-sunflower.ahk | 14.09 | — |  |

## Planters — `rotas/planters/`

| arquivo | origem | tempo (s) | variantes | obs |
|---|---|---:|---|---|
| `rotas/planters/bamboo.lua` | paths/gtp-bamboo.ahk | 24.19 | 6/6 ok | canhão: 15.03 s |
| `rotas/planters/blueflower.lua` | paths/gtp-blueflower.ahk | 23.79 | 6/6 ok | canhão: 14.26 s |
| `rotas/planters/cactus.lua` | paths/gtp-cactus.ahk | 36.09 | 6/6 ok | canhão: 15.44 s |
| `rotas/planters/clover.lua` | paths/gtp-clover.ahk | 23.47 | 6/6 ok | canhão: 12.84 s |
| `rotas/planters/coconut.lua` | paths/gtp-coconut.ahk | 15.49 | 5/5 ok |  |
| `rotas/planters/dandelion.lua` | paths/gtp-dandelion.ahk | 14.31 | 5/5 ok |  |
| `rotas/planters/mountaintop.lua` | paths/gtp-mountaintop.ahk | 58.91 | 6/6 ok | canhão: 4.65 s |
| `rotas/planters/mushroom.lua` | paths/gtp-mushroom.ahk | 14.81 | 5/5 ok |  |
| `rotas/planters/pepper.lua` | paths/gtp-pepper.ahk | 30.83 | 5/5 ok |  |
| `rotas/planters/pineapple.lua` | paths/gtp-pineapple.ahk | 35.68 | 7/7 ok | canhão: 13.25 s |
| `rotas/planters/pinetree.lua` | paths/gtp-pinetree.ahk | 39.13 | 6/6 ok | canhão: 15.60 s |
| `rotas/planters/pumpkin.lua` | paths/gtp-pumpkin.ahk | 36.99 | 6/6 ok | canhão: 15.81 s |
| `rotas/planters/rose.lua` | paths/gtp-rose.ahk | 44.77 | 6/6 ok | canhão: 12.16 s |
| `rotas/planters/spider.lua` | paths/gtp-spider.ahk | 20.15 | 6/6 ok | canhão: 10.84 s |
| `rotas/planters/strawberry.lua` | paths/gtp-strawberry.ahk | 22.85 | 6/6 ok | canhão: 11.79 s |
| `rotas/planters/stump.lua` | paths/gtp-stump.ahk | 42.51 | 7/7 ok | canhão: 9.85 s |
| `rotas/planters/sunflower.lua` | paths/gtp-sunflower.ahk | 9.09 | 5/5 ok |  |

## Quests (NPCs) — `rotas/quests/`

| arquivo | origem | tempo (s) | variantes | obs |
|---|---|---:|---|---|
| `rotas/quests/black.lua` | paths/gtq-black.ahk | 5.68 | 5/5 ok |  |
| `rotas/quests/brown.lua` | paths/gtq-brown.ahk | 22.94 | 6/6 ok | canhão: 15.50 s |
| `rotas/quests/bucko.lua` | paths/gtq-bucko.ahk | 32.01 | 6/6 ok | canhão: 25.66 s |
| `rotas/quests/honey.lua` | paths/gtq-honey.ahk | 44.58 | 6/6 ok | canhão: 14.28 s |
| `rotas/quests/polar.lua` | paths/gtq-polar.ahk | 52.12 | 6/6 ok | canhão: 9.38 s |
| `rotas/quests/riley.lua` | paths/gtq-riley.ahk | 19.01 | 5/5 ok |  |

## Caça (nm_Bugrun) — `rotas/caca/`

| arquivo | origem | tempo (s) | variantes | obs |
|---|---|---:|---|---|
| `rotas/caca/spider_saque.lua` | nm_Bugrun 14008-14022 | 8.94 | — | saque da aranha (Spider Field) |
| `rotas/caca/spider_para_strawberry.lua` | nm_Bugrun 14031-14040 | 3.73 | — | Spider -> Strawberry, depois do spider_saque (ladybugs) |
| `rotas/caca/spider_para_strawberry_sem_saque.lua` | nm_Bugrun 14031-14040 | 4.84 | — | Spider -> Strawberry, sem ter feito o spider_saque |
| `rotas/caca/strawberry_saque.lua` | nm_Bugrun 14127-14142 | 10.68 | — | saque das joaninhas (Strawberry) |
| `rotas/caca/strawberry_para_mushroom.lua` | nm_Bugrun 14152-14161 | 5.47 | — | Strawberry -> Mushroom (ladybugs), depois do strawberry_saque |
| `rotas/caca/mushroom_saque.lua` | nm_Bugrun 14237-14246 | 11.30 | — | saque das joaninhas (Mushroom) |
| `rotas/caca/clover_saque.lua` | nm_Bugrun 14338-14358 | 10.75 | — | saque de joaninhas/rhino beetles (Clover) |
| `rotas/caca/clover_para_blueflower.lua` | nm_Bugrun 14373-14385 | 8.98 | — | Clover -> Blue Flower (rhino beetles), depois do clover_saque |
| `rotas/caca/blueflower_saque.lua` | nm_Bugrun 14462-14471 | 7.95 | — | saque dos rhino beetles (Blue Flower) |
| `rotas/caca/bamboo_saque.lua` | nm_Bugrun 14554-14569 | 13.23 | — | saque dos rhino beetles (Bamboo) |
| `rotas/caca/bamboo_para_pineapple.lua` | nm_Bugrun 14596-14616 | 18.82 | — | Bamboo -> Pineapple (só metodo=walk), depois do bamboo_saque |
| `rotas/caca/bamboo_para_pineapple_sem_saque.lua` | nm_Bugrun 14596-14616 | 15.71 | — | Bamboo -> Pineapple (só metodo=walk), sem o bamboo_saque |
| `rotas/caca/pineapple_saque.lua` | nm_Bugrun 14711-14712 | 19.21 | — | saque de rhino beetles/louva-a-deus (Pineapple) |
| `rotas/caca/pumpkin_saque.lua` | nm_Bugrun 14850-14867 | 19.50 | 3/3 ok | saque do lobisomem (Pumpkin) |
| `rotas/caca/pumpkin_para_pinetree.lua` | nm_Bugrun 14886-14887 | 4.23 | — | Pumpkin -> Pine Tree (louva-a-deus), depois do pumpkin_saque |
| `rotas/caca/pinetree_saque.lua` | nm_Bugrun 14965-14988 | 22.48 | — | saque dos louva-a-deus (Pine Tree) |
| `rotas/caca/pinetree_para_rose.lua` | nm_Bugrun 15007-15015 | 13.25 | — | Pine Tree -> Rose (só metodo=walk), depois do pinetree_saque |
| `rotas/caca/rose_posicao.lua` | nm_Bugrun 15029-15030 | 1.42 | — | depois de rotas/rose.lua, pra onde os escorpiões aparecem |
| `rotas/caca/rose_saque.lua` | nm_Bugrun 15147-15165 | 22.73 | 3/3 ok | saque dos escorpiões (Rose) |
| `rotas/caca/tunnelbear_ida.lua` | nm_Bugrun 15180-15238 | 50.63 | 6/6 ok | colmeia -> túnel do Tunnel Bear (walk ou canhão, como no Natro, que chama nm_gotoRamp duas vezes); canhão: 19.14 s |
| `rotas/caca/tunnelbear_procura.lua` | nm_Bugrun 15266-15267 | 3.69 | — | no túnel, posição de procurar o Tunnel Bear |
| `rotas/caca/tunnelbear_saque.lua` | nm_Bugrun 15313-15314 | 16.82 | — | saque do Tunnel Bear |
| `rotas/caca/kingbeetle_ida.lua` | nm_Bugrun 15330-15334 | 6.09 | — | depois de rotas/blueflower.lua, até a entrada da toca do King Beetle |
| `rotas/caca/kingbeetle_entra.lua` | nm_Bugrun 15350-15365 | 1.83 | — | entra na toca do King Beetle |
| `rotas/caca/kingbeetle_saque.lua` | nm_Bugrun 15468-15468 | 26.09 | — | saque do King Beetle |
| `rotas/caca/stump_snail_ciclo.lua` | nm_Bugrun 15510-15525 | 4.97 | — | um ciclo do círculo em volta do Stump Snail (o Natro repete com Supreme Sprinkler) |
| `rotas/caca/cococrab_saque.lua` | nm_Bugrun 16072-16077 | 62.61 | — | saque do Coco Crab |
| `rotas/caca/commando_ida.lua` | nm_Bugrun 15648-15685, 15732-15771 | 40.87 | 6/6 ok | colmeia -> arena do Commando Chick, movespeed >= 34 (walk ou canhão); canhão: 31.21 s |
| `rotas/caca/commando_ida_lento.lua` | nm_Bugrun 15648-15685, 15689-15728 | 41.36 | 6/6 ok | colmeia -> arena do Commando Chick, movespeed < 34 (walk ou canhão); canhão: 31.70 s |
| `rotas/caca/mondo_posicao.lua` | nm_Mondo 16120 | 1.74 | — | depois de rotas/planters/mountaintop.lua: onde o Natro espera o Mondo (linha 16120) |
| `rotas/caca/mondo_tag.lua` | nm_Mondo 16166-16169 | 4.80 | — | ação Tag do Mondo: encosta nele e sai (depois espera ~25 s) |
| `rotas/caca/mondo_saque_esquerda.lua` | nm_Mondo 16249, 16261 | 67.08 | — | saque do Mondo pela esquerda (MondoLootDirection=Left): até 12 varreduras nm_loot(16, 5) alternando direita/esquerda; só começa uma nova até 45 s (a última pode passar); o Natro segura o clique |
| `rotas/caca/mondo_saque_direita.lua` | nm_Mondo 16249, 16261 | 67.08 | — | saque do Mondo pela direita (MondoLootDirection=Right): até 12 varreduras nm_loot(16, 5) alternando esquerda/direita; só começa uma nova até 45 s (a última pode passar); o Natro segura o clique |

## Padrões — `padroes/`

| arquivo | origem | tempo (s) | variantes | obs |
|---|---|---:|---|---|
| `padroes/Auryn.lua` | patterns/Auryn.ahk | 30.70 | — |  |
| `padroes/CornerXSnake.lua` | patterns/CornerXSnake.ahk | 17.97 | — |  |
| `padroes/Diamonds.lua` | patterns/Diamonds.ahk | 6.46 | — |  |
| `padroes/e_lol.lua` | patterns/e_lol.ahk | 9.01 | — |  |
| `padroes/Fork.lua` | patterns/Fork.ahk | 4.97 | — |  |
| `padroes/Lines.lua` | patterns/Lines.ahk | 11.93 | — |  |
| `padroes/Slimline.lua` | patterns/Slimline.ahk | 2.00 | — |  |
| `padroes/Snake.lua` | patterns/Snake.ahk | 11.93 | — |  |
| `padroes/Squares.lua` | patterns/Squares.ahk | 6.46 | — |  |
| `padroes/Stationary.lua` | patterns/Stationary.ahk | 10.00 | — |  |
| `padroes/SuperCat.lua` | patterns/SuperCat.ahk | 16.10 | — |  |
| `padroes/XSnake.lua` | patterns/XSnake.ahk | 28.49 | — |  |

### Caça: o que ficou de fora

- **Commando Chick (luta)**: laço com detecção (ChickFled.png); a ida está em commando_ida/_lento
- **Mondo (Buff, Guid e Kill)**: esperas guiadas por detecção (barra de vida, mondo3.png, guiding star); a ida, o Tag e o saque estão em mondo_*
- **coco crab (desvio)**: desvio cronometrado contra o crab (GetSystemTimeAsFileTime, ElapsedPatternTime)
- **combate do lobisomem/escorpiões**: desvio guiado por detecção; cada passo é só nm_Move(1500*MoveSpeedFactor) = anda(6.75, FRENTE/ESQUERDA/TRAS/DIREITA) conforme A_Index mod 4 = 1/2/3/0
- **King Beetle (depois de matar)**: reposicionamento escolhido pela detecção (king.png)
- **Tunnel Bear (combate)**: anda pra trás enquanto a detecção (tunnelbear.png) mandar
- **espera do Baby Love**: espera pela detecção do buff (blove.png)

### Caça: como encaixar

Ordem do Natro no bug run: `rotas/spider.lua` → (mata) → `spider_saque` → `spider_para_strawberry` (ou `_sem_saque`) → (mata) → `strawberry_saque` → `strawberry_para_mushroom` → (mata) → `mushroom_saque`; `rotas/clover.lua` → (mata) → `clover_saque` → `clover_para_blueflower` → (mata) → `blueflower_saque`; `rotas/bamboo.lua` → (mata) → `bamboo_saque` → `bamboo_para_pineapple` (ou `_sem_saque`, só walk) → (mata) → `pineapple_saque`; `rotas/pumpkin.lua` → (mata) → `pumpkin_saque` → `pumpkin_para_pinetree` → (mata) → `pinetree_saque` → `pinetree_para_rose` (só walk) → (mata) → `rose_saque`. Sem vir encadeado, o Natro reseta e usa a rota do campo (`rotas/rose.lua` + `rose_posicao` no caso da rose).

Bosses: `tunnelbear_ida` (da colmeia) → confirma o túnel → `tunnelbear_procura` → (mata) → `tunnelbear_saque`. `rotas/blueflower.lua` → `kingbeetle_ida` → (Baby Love opcional) → `kingbeetle_entra` → (mata) → `kingbeetle_saque`. Stump Snail: `rotas/stump.lua` e, com Supreme Sprinkler, `stump_snail_ciclo` em repetição. Coco Crab: `cococrab_saque` depois de matar.

`pumpkin_saque` e `rose_saque` começam com um ajuste que depende de onde o desvio do combate parou (`volta_combate` = A_Index do loop de combate; sem definir, 0 = no centro).

## Notas da conversão

- Nomes: o do .ahk sem o prefixo (`gtc-`, `gtb-`, `wf-`, `gtp-`, `gtq-`), em minúsculas (`gtc-WindShrine` → `windshrine.lua`, `gtc-stickerPrinter` → `stickerprinter.lua`). As rotas de campo (`gtf-`) e os padrões mantêm os nomes de sempre. Os de caça têm nomes fixos na tabela `TRECHOS` do `tools/extrai_caca.py`.
- `switch HiveSlot` com a `{` na linha de baixo (wf-*, gtc-snowmachine) vira `if/elseif` sobre `slot`.
- `Jump([tiles, tecla...], ...)` (só no gtc-nightmm): a definição no fim do .ahk é conferida linha a linha contra o corpo conhecido e vira uma `local function Jump(...)` no topo do .lua (o sandbox não tem `require`, então não há `_comum.lua`). Ela espera completar 1400 ms desde o pulo medindo com `agora()`, igual ao Natro.
- Send/SendInput das rotas e padrões é instantâneo: o script de caminhada do Natro não define SendMode (v2 = Input), então o `SetKeyDelay` do wf-pinetree não vale ali (vira só comentário). `Walk(x, hasteCap)` vira `caminha(x, cap)` (Fork, SuperCat).
- Caça (código do macro PRINCIPAL, SendMode Event): `nm_Move(N*MoveSpeedFactor, ...)` vira `move(N, ...)` (tempo fixo, igual ao Natro); `Send` vira `aperta_evento` (KeyDelay 10; o `SetKeyDelay 5` do bamboo vale); `nm_gotoCannon()` vira `vai_canhao_principal()` (Tunnel Bear, Commando); dentro dos blocos `movement` continua o dialeto das rotas; `nm_loot(t, n, lado)` vira o laço de varredura (sem parar cedo no token link); variável fixa no trecho (ex.: `BugrunRhinoBeetlesLoot`) vira 1/0 e gera as versões com/sem saque.
- Funções definidas no .ahk com corpo desconhecido, SetKeyDelay de forma estranha, `switch` sem `{`, trecho de caça cuja 1ª linha mudou etc. pulam o arquivo inteiro e apagam a saída antiga dele.
- As rotas `volta/` saem do campo e terminam na colmeia; o ponto de partida é o do Natro (fim do padrão / canto do campo). As `planters/` levam da colmeia até o planter do campo; as `quests/` até o NPC.
- Saque dos coletáveis (`rotas/coletaveis/<nome>_saque.lua`): o trecho de loot logo depois do E em nm_Wreath/nm_Stockings/nm_Feast/nm_Candles/nm_Samovar/nm_LidArt/nm_Honeystorm. O extras.c roda 3 s depois do E; onde o Natro espera mais (Wreath/Candles 4 s, Samovar/Lid Art 5 s), o trecho começa com o resto. O `feast_saque` gira a câmera 1x pra esquerda e não desfaz (o Natro também não). Na Honeystorm o Natro segura o clique da ferramenta durante a varredura (não está no .lua). Snow Machine: `snowmachine_saque` = `snowmachine_para_honeystorm` + `honeystorm_saque` (sem o E da Honeystorm no meio; pra apertar, rode os dois separados). Gingerbread não tem saque no Natro (só o E e 3 s de espera). O 'walk back' do Wreath ficou de fora.
