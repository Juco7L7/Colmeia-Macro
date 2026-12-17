# AI Gather da Colmeia: plano (etapa 1)

Tudo local: nada de GPT, nuvem ou LLM. Um LLM por quadro levaria segundos, e aqui cada quadro precisa sair em milissegundos.

## 1. Detecção: começar pelo clássico
- Os tokens e boosts do BSS são ícones redondos, de cor forte, sempre virados pra câmera. Isso dá pra achar sem treinar nada.
- O quadro vem do `tela_capturar` e roda em meia resolução (683x348). O caminho é este:
  1. Máscara de "cor que não é campo": tira grama, flores e abelhas conhecidas, com faixas HSV por campo.
  2. Blobs (componentes conexos), filtrados por tamanho e redondeza.
  3. Cada blob é comparado com uma biblioteca de ícones (`ai/tokens/*.bmp`, 24x24, NCC em cinza mais histograma de cor) e sai com nome e confiança.
- Prioridade numa tabela Lua (`ai/prioridades.lua`, ele pode editar). As variantes mudam só os pesos:
  - **Normal**: tudo vale; os raros/fortes (Inspire, Baby Love, bombs, Token Link, Glitter, Haste/Focus/Melody) vêm primeiro.
  - **Blue Team**: Blue Boost, Blue Bomb, bolhas e Inspire em cima.
  - **Red Team**: Red Boost, Red Bomb, chamas e Inspire em cima.
  - **White Team**: Field Boost, Bomb/Bomb+, Baby Love, Token Link e Inspire em cima.
- **Quando valeria treinar um detector** (YOLO nano → ONNX): se o clássico errar mais de ~15% (confundir com flor, perder token coberto por abelha ou bolha, ou falhar em algum campo/horário). Aí treinar com os mesmos dados gravados. Dá pra rodar com `onnxruntime.dll` (C API) ou em C puro (modelo pequeno, uns 2-3 mil linhas, mais lento).

## 2. Dados
- A ferramenta tem um modo **Gravar**, que só lê a tela: enquanto ele coleta normal, salva 1 quadro a cada 0,5 s em `ai/dados/`. São ~3600 quadros em 30 min, ~1 GB em BMP (ou PNG, menor).
- Pro clássico bastam 5 a 20 recortes de cada token. Uma telinha de recorte clica no ícone e salva o 24x24.
- Pro YOLO: ~1500 a 3000 quadros rotulados, de vários campos e horários. O treino (Python/ultralytics) fica fora do exe e é bem mais pesado. Só se precisar.

## 3. Controle (tela → WASD)
- No campo, a câmera fica como a rota + o `girar` deixaram (depois do reset ela olha pra hive). Não importa qual: no Roblox o WASD é relativo à câmera, e a câmera não gira durante a coleta. Então o token em (x,y) na tela vira um passo no chão no referencial da câmera:
  - x fora do centro → A/D;
  - y acima dos pés → W (abaixo → S);
  - a distância vem de y, por uma tabela perspectiva calibrada uma vez por campo.
- **Posição estimada** (dead reckoning): soma tempo × velocidade de cada tecla. Os limites do campo saem da rota mais `v->tamanho`. Alvo fora do retângulo é ignorado.
- **Âncora**: o sprinkler fica no local que a Viagem já define (`sprinkler_local`/`dist`). Quando ele aparece na tela, a posição é zerada por ele. A cada ~30 s, ou se a estimativa passar do limite, o macro volta pro centro e realinha.
- **Sem token na tela**: roda 1 rep curta de um padrão normal (o `v->padrao` reserva, padrão Snake) pra não parar de coletar pólen.
- Tempo e mochila: o `ai_gather_rodar` faz **um ciclo** (~10-15 s) e retorna. O laço do `coletar()` continua checando `minutos` e `mochila_ler` como hoje.

## 4. Integração
- Arquivos novos: `ai/ai.c` e `ai/tokens/`. No `core/colmeia.h` entra só uma seção `/* AI */`:
  `int ai_gather_rodar(const Viagem *v);` (0 = ok, -1 = erro, que cai no padrão normal) e `int ai_gravar(int ligar);`
- **EXECUÇÃO**: em `coletar()`, se `v->padrao` começar com `"AI Gather"`, chama `ai_gather_rodar(v)` no lugar do `script_repetir`.
- **UI**: o seletor de padrão ganha 4 itens fixos no topo: `AI Gather`, `AI Gather Blue`, `AI Gather Red` e `AI Gather White`. Não são arquivos, é só o texto gravado em `v->padrao`. Também um botão "Gravar dados p/ AI" nos extras.
- **build.sh**: soma `ai/ai.c`. Sem DLL nova no caminho clássico.

## 4b. Estratégia por cor da hive (aprovada; vem depois do detector)
- O conhecimento fica em `ai/estrategia.lua`, escrito por nós e só com o que é público (wiki do BSS). Pra cada cor (Red, Blue, White, Normal) ele diz quais boosts/buffs contam, o peso de cada um e os campos dela.
- **Barra de buffs**: lê os ícones ativos e as pilhas no topo, com a detecção pedida ao RECONHECIMENTO.
- **Prioridade dinâmica**: peso do token = base da cor × falta do buff (pilhas baixas ou acabando ganham peso).
- **Onde coletar**: depois de um boost, sugere o campo (cor certa, field boost ativo, melhor rendimento com os buffs atuais). A EXECUÇÃO decide se troca na rotação.
- Nada de Revolution Macro: nem engenharia reversa, nem baixar, nem rodar.

**Ordem**:
1. Detector clássico + Gravar, que junta recortes enquanto você coleta.
2. Andar até os tokens.
3. Estratégia.

## 5. Custo
| | Clássico | YOLO nano (ONNX) |
|---|---|---|
| Tempo/quadro | ~5-10 ms + 20 ms de captura → **25-30 FPS**, 1 núcleo | CPU ~20-40 ms (15-20 FPS); com GPU (DirectML) <10 ms |
| Exe extra | ~50-100 KB, mais os ícones (~200 KB) | ~12 MB de `onnxruntime.dll` (DirectML ~+20 MB) e modelo de 6-12 MB |
| Treino | nenhum | horas de rótulo; GPU ajuda muito |

Pros movimentos 5 FPS já bastam, então o clássico sobra em qualquer PC.

**Requisito**: tem que rodar liso **só na CPU** em qualquer PC, até em notebook fraco com vídeo integrado.
- A GPU (DirectML: NVIDIA, AMD ou Intel) é bônus automático quando existir.
- Nada de CUDA.
- A RTX 4060 do usuário só serve pro **treino**.

## 6. Mudança de rumo: YOLO desde já
1. **Ícones da wiki do BSS**: `ai/tokens/` com um PNG por token e `ai/tokens.json` (nome, cor, categoria). Mostro quantos arquivos e o tamanho antes de baixar.
2. **Dados sintéticos**:
   - os ícones são colados (escala, rotação leve, brilho, desfoque, oclusão) em fundos reais: `calibracao\coleta\` e o modo Gravar;
   - as caixas YOLO já saem prontas;
   - depois, refino com alguns quadros reais conferidos.
3. **Treino e execução**: YOLO nano (entrada 320-416) treinado na 4060 e exportado pra ONNX. No exe ele roda com o onnxruntime: CPU por padrão, DirectML se houver GPU.
   - **Licença**: o ultralytics é AGPL-3.0. Combina com o nosso GPL-3.0 (que vem das rotas do Natro), mas o código precisa continuar aberto.
   - Python, torch e ultralytics ocupam alguns GB. Peço OK antes de instalar.
4. **Overlay de depuração**: uma janela transparente, sempre por cima e que deixa o clique passar, sobre o Roblox. Ela desenha um quadradinho com o nome em cada detecção e liga/desliga na UI.
   O clássico fica como reserva enquanto o modelo não chega.

## Perguntas pro usuário
1. Você tem placa de vídeo? Qual? (Só importa se um dia formos pro YOLO.)
2. Topa começar pelo clássico e só treinar se ele errar muito?
3. A prioridade de cada variante está boa, ou quer mudar algo na lista?
