/* Colmeia — núcleo do macro de Bee Swarm Simulator.
 * Só simula teclado/mouse e lê pixels da tela. Sem rede, sem injeção. */
#ifndef COLMEIA_H
#define COLMEIA_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>

/* ---- scancodes (layout físico, igual ao Natro) ---- */
#define SC_W       0x11
#define SC_A       0x1E
#define SC_S       0x1F
#define SC_D       0x20
#define SC_E       0x12
#define SC_R       0x13
#define SC_I       0x17   /* zoom in  */
#define SC_O       0x18   /* zoom out */
#define SC_VIRGULA 0x33   /* gira câmera p/ esquerda */
#define SC_PONTO   0x34   /* gira câmera p/ direita  */
#define SC_ESPACO  0x39
#define SC_SHIFT   0x2A
#define SC_ESC     0x01
#define SC_ENTER   0x1C
#define SC_PGUP    0x149  /* câmera p/ cima  (estendida) */
#define SC_PGDN    0x151  /* câmera p/ baixo (estendida) */

#define PLACE_BSS "1537690962"

/* uma parada da rotação: cada viagem vai pro próximo campo da lista */
typedef struct {
    char   campo[64];       /* arquivo em rotas/ sem .lua   */
    char   padrao[64];      /* arquivo em padroes/ sem .lua */
    double tamanho;         /* XS=0.25 S=0.5 M=1 L=1.5 XL=2 */
    int    reps;
    int    minutos;         /* tempo máximo no campo        */
    int    mochila;         /* % pra voltar                 */
    int    girar;           /* >0 direita, <0 esquerda      */
    int    inverter_fb, inverter_lr, canto;
    int    sprinkler_local; /* SPK_* : onde pôr o sprinkler no campo (Natro FieldSprinklerLoc) */
    int    sprinkler_dist;  /* 1-10: distância do centro até o local (Natro FieldSprinklerDist) */
} Viagem;

/* local do sprinkler no campo (direcional 3x3 da UI) */
enum { SPK_CENTRO, SPK_CIMA, SPK_BAIXO, SPK_ESQ, SPK_DIR,
       SPK_CIMA_ESQ, SPK_CIMA_DIR, SPK_BAIXO_ESQ, SPK_BAIXO_DIR };
/* tipo de sprinkler (quantos coloca: basic 1, silver 2, golden 3, diamond 4, supreme 1) */
enum { SPK_NENHUM, SPK_BASIC, SPK_SILVER, SPK_GOLDEN, SPK_DIAMOND, SPK_SUPREME };

#define MAX_CAMPOS 5

/* extras.c — sessão FUNÇÕES (hotbar, coletáveis, boosters e afins do Natro).
 * Só ela muda esta struct; a UI edita os campos, o macro só repassa. */
#define EXTRAS_SLOTS 7                 /* teclas 1..7 da hotbar */

/* quando um slot da hotbar é apertado */
enum { QUANDO_SEMPRE = 0, QUANDO_COLETANDO = 1, QUANDO_HIVE = 2 };

/* coletáveis e boosters, na ordem em que o macro faz (igual ao Natro).
 * Nome, rota e cooldown de cada um estão em EXTRAS_TAREFAS (seção FUNÇÕES). */
enum {
    EX_CLOCK,          /* Wealth Clock          — 1h  */
    EX_HONEYDIS,       /* Honey Dispenser       — 1h  */
    EX_TREATDIS,       /* Treat Dispenser       — 1h  */
    EX_BLUEBERRYDIS,   /* Blueberry Dispenser   — 4h  */
    EX_STRAWBERRYDIS,  /* Strawberry Dispenser  — 4h  */
    EX_COCONUTDIS,     /* Coconut Dispenser     — 4h  */
    EX_GLUEDIS,        /* Glue Dispenser        — 22h */
    EX_ROYALJELLYDIS,  /* Royal Jelly Dispenser — 22h */
    EX_ANTPASS,        /* Ant Pass Dispenser    — 2h  */
    EX_ROBOPASS,       /* Robo Pass Dispenser   — 22h */
    EX_BOOST_BLUE,     /* Blue Field Booster    — 45min */
    EX_BOOST_RED,      /* Red Field Booster     — 45min */
    EX_BOOST_MOUNTAIN, /* Mountain Top Booster  — 45min */
    EX_CACA_LADYBUG,   /* Ladybugs: strawberry, mushroom, clover             — 5min  */
    EX_CACA_RHINO,     /* Rhino Beetles: blueflower, clover, bamboo, pineapple — 5min */
    EX_CACA_SPIDER,    /* Spider: spider                                     — 30min */
    EX_CACA_MANTIS,    /* Mantis: pineapple, pinetree                        — 20min */
    EX_CACA_SCORPION,  /* Scorpions: rose                                    — 20min */
    EX_CACA_WEREWOLF,  /* Werewolf: pumpkin                                  — 60min */
    EX_HONEYSTORM,     /* Honeystorm            — 4h  */
    EX_STOCKINGS,      /* Beesmas: Stockings    — 1h  */
    EX_WREATH,         /* Beesmas: Honey Wreath — 30min */
    EX_FEAST,          /* Beesmas: Feast        — 1h30 */
    EX_GINGERBREAD,    /* Beesmas: Gingerbread House — 2h */
    EX_SNOWMACHINE,    /* Beesmas: Snow Machine — 2h  */
    EX_CANDLES,        /* Beesmas: Candles      — 4h  */
    EX_SAMOVAR,        /* Beesmas: Samovar      — 6h  */
    EX_LIDART,         /* Beesmas: Lid Art      — 8h  */
    EX_GUMMYBEACON,    /* Beesmas: Gummy Beacon — 8h (rota só de canhão) */
    EX_RBPDELEVEL,     /* Beesmas: Robo Bear Party Delevel — 3h (rota só de canhão) */
    EX_BOSS_KINGBEETLE,/* King Beetle (toca da Blue Flower) — 24h */
    EX_BOSS_TUNNELBEAR,/* Tunnel Bear                       — 48h */
    EX_BOSS_SNAIL,     /* Stump Snail (Stump Field)         — 4 dias */
    EX_BOSS_COCOCRAB,  /* Coconut Crab (Coconut Field)      — 1,5 dia (experimental: desvio sem detecção) */
    EX_HONEYLB,        /* Daily Honey LB: vai até o placar e manda o print no webhook (4h UTC) */
    EX_BOSS_COMMANDO,  /* Commando Chick                    — 30min */
    EX_MONDO,          /* Mondo Chick: minutos 0-14 (UTC) de cada hora, buff ou matar */
    EX_ANTCHALLENGE,   /* Ant Pass + Ant Challenge          — 2h  */
    EX_SHRINE,         /* Wind Shrine: doar um item         — 1h  (menu: precisa do RECONHECIMENTO) */
    EX_STICKERPRINTER, /* Sticker Printer: imprimir com ovo — 1h  (menu: precisa do RECONHECIMENTO) */
    EX_STICKERSTACK,   /* Sticker Stack: empilhar sticker/tickets — stack_intervalo_s (menu) */
    EX_VICIOUS,        /* Vicious Bee (stinger hunt): à noite, procura nos campos */
    EX_NTAREFAS
};
#define EX_PRIMEIRO_BOOST EX_BOOST_BLUE
#define EX_PRIMEIRO_CACA  EX_CACA_LADYBUG

/* tipo de cada tarefa (ExtraTarefa.tipo) */
enum { TIPO_COLETAVEL = 0, TIPO_BOOST = 1, TIPO_CACA = 2, TIPO_BOSS = 3, TIPO_FOTO = 4, TIPO_ESPECIAL = 5 };

/* campos da Vicious Bee (Extras.vicious_campos, bits) — os do Natro, com o mínimo de abelhas */
enum { VB_PEPPER = 1, VB_MOUNTAINTOP = 2, VB_ROSE = 4, VB_CACTUS = 8, VB_SPIDER = 16, VB_CLOVER = 32 };

#define EXTRAS_PLANTERS 3              /* vagas de planter manual */

/* um slot da hotbar usado por tempo */
typedef struct {
    int ligado;        /* 1 = o macro aperta a tecla deste slot          */
    int intervalo_s;   /* segundos entre um uso e outro (5-86400)        */
    int quando;        /* QUANDO_SEMPRE / QUANDO_COLETANDO / QUANDO_HIVE */
} HotbarSlot;

/* item da hotbar com regra própria (glitter, micro-converter, enzymes) */
typedef struct {
    int slot;          /* tecla 1-7 onde o item está; 0 = desligado */
    int intervalo_s;   /* segundos entre um uso e outro             */
} ItemTempo;

/* planter manual (modo manual do Natro): coloca pela hotbar e colhe com E */
typedef struct {
    char   campo[32];  /* campo, nome da rota (ex. "clover", "pinetree"); "" = vaga desligada */
    int    slot;       /* tecla 1-7 onde está o planter; 0 = vaga desligada        */
    double horas;      /* horas até colher (0.25-24)                               */
} PlanterVaga;

/* webhook do Discord (webhook.c). Só manda pra https://discord.com/api/webhooks/...
 * ou https://discordapp.com/api/webhooks/...; URL vazia = nenhuma conexão. */
typedef struct {
    char url[256];          /* URL do webhook ("" = desligado); nunca vai pro log   */
    char mencao_id[24];     /* ID numérico do Discord pra @menção em erro crítico  */
    int  status;            /* 1 = iniciou/parou/pausou/campo/voltou/convertendo   */
    int  coletaveis;        /* 1 = coletável, booster, planter e caça              */
    int  erros;             /* 1 = erros e avisos                                  */
    int  mencionar;         /* 1 = @menção no erro crítico (precisa do mencao_id)   */
    int  print_eventos;     /* 1 = anexa print da tela nos eventos que pedem       */
    int  print_min;         /* minutos entre prints da tela (0 = sem print periódico) */
    int  relatorio_min;     /* minutos entre relatórios de estatística (0 = sem)  */
    int  atualizacao_min;   /* minutos entre atualizações de Honey/Pollen/campo (0 = sem; padrão 5) */
    int  inicio;            /* 1 = relatório de início (config da sessão) quando o macro começa */
    int  relatorio_imagem;  /* 1 = o relatório vem em imagem (gráficos estilo StatMonitor do Natro) */
} Webhook;

typedef struct {
    HotbarSlot hotbar[EXTRAS_SLOTS];  /* hotbar[0] = tecla 1 ... hotbar[6] = tecla 7     */
    int  tarefa[EX_NTAREFAS];         /* 1 = ligado: coletável, booster ou caça (bug run) */
    int  caca_segundos[EX_NTAREFAS];  /* caça/boss: segundos de luta (índices EX_CACA_* e EX_BOSS_*) */
    PlanterVaga planter[EXTRAS_PLANTERS];
    int  mondo_evitar;                /* 1 = não vai pro Mountain Top nos minutos 0-15 de cada hora */
    int  boost_espaco_min;            /* minutos mínimos entre dois boosters (Natro: 15) */
    ItemTempo glitter;                /* usado durante a coleta (padrão: a cada 15 min)  */
    ItemTempo micro;                  /* Micro-Converter durante a coleta                */
    int  micro_mochila;               /* usa o micro quando a mochila passar disto (%); 0 = só por tempo */
    ItemTempo enzimas;                /* Enzymes durante a coleta (padrão: a cada 10 min) */
    Webhook webhook;                  /* Discord (chaves webhook_* no [extras])          */
    /* boost (precisa do extras_boost_campo do RECONHECIMENTO) */
    int  boost_chaser;                /* 1 = depois do booster, coleta 15 min no campo que ganhou o boost */
    int  afb_ligado;                  /* Auto Field Boost: renova o boost do campo da coleta */
    int  afb_dice_slot;               /* tecla do Field Dice (0 = não usa)                 */
    int  afb_glitter_slot;            /* tecla do Glitter (0 = não usa)                    */
    int  afb_renovar_s;               /* renova quando faltar menos que isto (s; padrão 150) */
    int  afb_dice_max, afb_glitter_max; /* limite de usos por execução (0 = sem limite)    */
    /* especiais */
    int  mondo_acao;                  /* 0 = ficar perto pelo buff, 1 = matar, 2 = tag (encostar) */
    int  ant_sprinkler_slot;          /* Ant Challenge: tecla do sprinkler (Natro: 1; 0 = não põe) */
    int  printer_ovo;                 /* Sticker Printer: 0 basic, 1 silver, 2 gold, 3 diamond, 4 mythic */
    int  stack_item;                  /* Sticker Stack: 0 = sticker, 1 = tickets           */
    int  stack_intervalo_s;           /* Sticker Stack: segundos entre usos (Natro: 900)   */
    char shrine_item[32];             /* Wind Shrine: item a doar (nome do jogo, ex. "Blueberry") */
    int  shrine_qtd;                  /* Wind Shrine: quantidade                           */
    int  vicious_campos;              /* Vicious Bee: bits VB_* dos campos a procurar      */
    int  vicious_diario;              /* 1 = só uma Vicious por dia (bônus diário, 22h)    */
    int  vicious_trocar;              /* 1 = troca de servidor procurando noite (precisa da EXECUÇÃO) */
    int  vicious_max_trocas;          /* trocas por caçada (padrão 5)                      */
} Extras;

typedef struct {
    Viagem campos[MAX_CAMPOS];
    int    ncampos;
    char   metodo[16];      /* "walk" ou "cannon"                  */
    double velocidade;      /* movespeed sem buffs                 */
    int    hive;            /* qual hive do servidor (1-6)         */
    int    hive_slots;      /* vagas de abelha da hive (1-50)      */
    int    offset_y;
    int    espera_reset_ms;
    int    max_conversao_s;
    int    abrir_jogo;      /* abre o Bee Swarm se não estiver aberto */
    char   servidor[300];   /* link de servidor privado (opcional)    */
    int    reconectar;      /* 1 = se o Roblox cair/fechar, reabre e retoma */
    int    corrigir_deriva; /* 1 = volta pro sprinkler entre voltas do padrão (Natro FieldDriftCheck) */
    int    abrir_navegador; /* 1 = abre o jogo pelo link https no navegador (RunBrowser do Natro); 0 = roblox:// */
    int    sprinkler_tipo;  /* SPK_NENHUM..SPK_SUPREME                      */
    int    sprinkler_slot;  /* tecla 1-7 do sprinkler na hotbar (Natro: 1)  */
    char   preset[64];      /* nome do preset ativo (a UI gerencia presets\) */
    Extras extras;          /* bloco [extras] do config.ini           */
} Config;

extern Config cfg;                    /* o que o macro está usando */
extern char   g_base[MAX_PATH], g_conf[MAX_PATH];
extern volatile LONG g_parar;         /* F3: para tudo                 */
extern volatile LONG g_pausa;         /* F2: segura até continuar      */
extern volatile LONG g_interromper;   /* monitor: acaba a coleta atual */

/* por thread: a prévia de padrão da UI roda em seco sem mexer no macro */
typedef struct { double t; int sc; int desce; } Evento;
extern _Thread_local int     g_seco;
extern _Thread_local double  g_tempo_sim;
extern _Thread_local Evento *g_grav;
extern _Thread_local int     g_ngrav, g_maxgrav;
extern _Thread_local const Viagem *g_viagem;

/* main.c */
void LOG(const char *fmt, ...);
int  salvar_captura(char *nome, size_t n);

/* config.c */
void cfg_padrao(Config *c);
void viagem_padrao(Viagem *v, const char *campo);
int  cfg_carregar(Config *c, const char *arquivo);
int  cfg_salvar(const Config *c, const char *arquivo);
int  cfg_url_servidor(const Config *c, char *url, size_t n);

/* input.c */
typedef int (*Monitor)(void);
void   in_iniciar(void);
double agora_ms(void);
int    dormir(double ms);              /* 0 = interrompido */
void   in_monitor(Monitor m);
void   in_segura(int sc);
void   in_solta(int sc);
int    in_aperta(int sc, int n);       /* 0 = interrompido */
int    in_anda(double tiles, int k1, int k2);
void   in_mouse(int apertado);
void   in_mouse_mover(int x, int y);   /* coords do cliente */
void   in_solta_tudo(void);
const char *nome_tecla(int sc);

/* tela.c */
typedef struct { int w, h; uint32_t *px; } Img;   /* 0x00RRGGBB */
HWND     rbx_janela(void);
int      rbx_cliente(RECT *r);
int      rbx_em_foco(void);
int      rbx_ativar(void);
int      tela_capturar(Img *img, int x, int y, int w, int h);
void     img_liberar(Img *img);
int      img_salvar_bmp(const Img *img, const char *arquivo);
uint32_t tela_pixel(int x, int y);
const char *tela_metodo(void);         /* RECONHECIMENTO: "PrintWindow..." (lê o Roblox coberto) ou "BitBlt..." */

/* detecta.c — sessão RECONHECIMENTO (só ela mexe aqui e em detecta.c / ocr.c) */
int  mochila_ler(uint32_t *cor);       /* % da mochila (0-100); -1 = não reconheceu */
int  mochila_filtrada(void);
void mochila_zerar_filtro(void);
int  hud_carregado(void);              /* 1 = HUD do BSS visível agora: Pollen "a/b" e Honey lidos por OCR, sem "Loading..." */
int  colmeia_contagem(int *limite);    /* almofada branca da hive em milésimos; >= *limite = câmera de frente pra hive */
int  colmeia_alinhar(void);            /* câmera de costas pra hive: 1 = confirmado, 2 = lado provável, 0 = não (câmera como estava) */
/* RECONHECIMENTO: novas declarações aqui */
/* leva 2 (combinado pelo coordenador; esboços em deteccoes2.c até a RECONHECIMENTO implementar) */
int  canhao_na_frente(void);           /* 1 = prompt do Red Cannon visível (dá pra disparar com E) */
int  prompt_claim_hive(void);          /* 1 = prompt de pegar hive (Claim Hive) visível */
int  desconectado(void);               /* 1 = tela de desconexão/erro do Roblox */
int  noite(void);                      /* 1 = é noite no BSS */
/* barra de buffs (topo à esquerda) pra calcular a movespeed, como o DetectMovespeed do Natro.
 * Campos -1 = "não sei" (ainda sem print real do ícone). */
typedef struct {
    int haste;        /* pilhas de Haste 0..10 (modelos de 1..7 e 10); -1 = tem Haste mas não li (8, 9) */
    int coconut;      /* 1 = Coconut Haste (2º ícone de boneco correndo, regra do Natro; não visto ao vivo) */
    int haste_mais;   /* Haste+ (Royal Jelly Dispenser, x2 por 1 min): 1/0, faixa 0xEDDB4C do Natro (sem amostra no jogo novo) */
    int urso;         /* Bear Morph: 1/0 (faixas dos 7 ursos do Natro + modelos; Panda/Polar/Science/marrom conferidos) */
    int oleo;         /* Oil: 1/0, faixa do Natro (sem amostra no jogo novo) */
    int smoothie;     /* Super Smoothie: 1/0, faixa do Natro (sem amostra no jogo novo); tira o Oil */
    int melody;       /* 1 = tem Melody (não conta como Haste) */
    int icones;       /* quantos ícones de Haste achou */
} BuffsVel;
int  buffs_velocidade(BuffsVel *b);    /* lê só a faixa dos buffs (1 captura); 0 = sem janela */
int  buffs_velocidade_img(const Img *img, int offset_y, BuffsVel *b);
int  bicho_vivo(int qual);             /* barra de vida de bicho/boss (#1FE744/#6B131A): 1 = vivo, 0 = não, -1 = sem janela; pro extras_bicho_vivo */
int  barra_vida_img(const Img *img, int x0, int x1, int y0, int *bx, int *by);
int  morreu_img(const Img *img, int offset_y, double *nota);   /* faixa "You died!" numa imagem do cliente (morreu() é da seção EXECUÇÃO) */
int  na_hive(void);                   /* 1 = na PRÓPRIA hive: prompt "Make Honey" ou faixa "To Make Honey, Collect Pollen..." */
#define PROMPT_CLAIM_HIVE   1
#define PROMPT_CANHAO       2
#define PROMPT_MAKE_HONEY   3
#define PROMPT_FAIXA_COLETE 4          /* "To Make Honey, Collect Pollen From Flower Fields" (sem tecla E) */
#define PROMPT_TRADE        5          /* "Send Trade Request to <jogador>": NUNCA apertar E */
#define PROMPT_PLANTER      6          /* "Harvest the <planter> Planter" (palavra "Harvest" em qualquer x) */
int  prompt_e_objeto(int qual);        /* 1 = prompt E na tela que não é trade/Claim Hive/Make Honey (pro extras_prompt_ok) */
int  prompt_e_objeto_img(const Img *img, int offset_y);
int  prompt_e_img(const Img *img, int offset_y);         /* qualquer prompt com tecla E */
int  prompt_img(const Img *img, int offset_y, int qual, double *iou);  /* prompt/faixa azul do topo numa imagem do cliente */
int  jogo_pronto(void);               /* 1 = HUD inteiro (Pollen+Honey por OCR) estável há 3 s; chame em loop */
void jogo_pronto_zerar(void);          /* antes de começar a esperar o jogo */
int  hud_img(const Img *img, int offset_y, long long *pollen_max);  /* hud_carregado numa imagem do cliente inteiro */
int  tela_loading_img(const Img *img, int offset_y);    /* 1 = tela azul "Loading..." do BSS por cima */
int  ocr_claro_amarelo(uint32_t c);
int  ocr_honey(long long *honey);
int  ocr_honey_img(const Img *tela, int offset_y, long long *honey);
int  pollen_valores(long long *atual, long long *max);   /* números do Pollen (OCR); 0 = não leu */
int  hud_caixa_img(const Img *img, int offset_y);        /* moldura da caixa do Pollen numa imagem do cliente */
int  colmeia_medir(const Img *img, int offset_y, int *limite);  /* colmeia_contagem numa imagem do cliente */
/* lado da câmera em relação à própria hive (use depois do reset, com na_hive() = 1):
 * +1 = de frente (almofada branca embaixo), -1 = de costas (chão laranja colado), 0 = não sei;
 * *conf = confiança 0..1 */
int  colmeia_lado(double *conf);
int  colmeia_lado_img(const Img *img, int offset_y, double *conf);
void colmeia_vista_img(const Img *img, int offset_y, double *branco, double *laranja);
/* ocr.c — texto "atual/máximo" do Pollen; txt recebe o que foi lido ("?" = caractere desconhecido) */
int  ocr_claro(uint32_t c);
int  ocr_linha(const Img *img, int topo, char *out, int n);
int  ocr_fracao(const char *s, long long *atual, long long *max);
int  ocr_pollen(long long *atual, long long *max, char *txt, int ntxt);
int  ocr_pollen_img(const Img *tela, int offset_y, long long *atual, long long *max, char *txt, int ntxt);

/* script.c */
int  script_uma_vez(const char *arquivo);
int  script_repetir(const char *arquivo);

/* macro.c / input.c / script.c / config.c — sessão EXECUÇÃO */
/* EXECUÇÃO: novas declarações aqui */
extern volatile LONG  g_perdeu_foco;   /* 1 = o último stop foi por perda de foco */
void   in_soltar_agora(void);          /* qualquer thread: solta já o que o macro apertou de verdade */
extern volatile LONG  g_caiu;          /* janela do Roblox sumiu / desconectou: dormir() devolve 0 até reconectar */
int    macro_resetar(void);            /* reset + alinha a câmera (usado pelo vai_canhao); 0 = interrompido */
int    script_uma_vez_metodo(const char *arquivo, const char *metodo);  /* força metodo (walk) numa rota */
#define SCRIPT_CANHAO_FALHOU (-2)      /* script_uma_vez: vai_canhao falhou nas 10 tentativas */
/* Walk() do Natro (input.c): distância integrada relendo a velocidade com os buffs da tela
 * (buffs_velocidade() da RECONHECIMENTO) */
double velocidade_agora(void);         /* studs/s pela fórmula do DetectMovespeed do Natro; 0 = sem janela (usar a fixa) */
int    in_toque(int sc, int n);        /* send "{tecla N}" do Natro (SendMode Input): N apertos instantâneos; 0 = interrompido */
int    in_tiles_cap(double tiles, int haste_cap);  /* Walk(n, hasteCap) do Natro */
int    morreu(void);                   /* RECONHECIMENTO: 1 = tela "You Died" (youDied do Natro); esboço 0 no deteccoes2.c */
int    algo_aberto(int *x, int *y);    /* RECONHECIMENTO: 1 = menu/janela aberta (inventário, quest log, diálogo, Yes/No, loja, janela com X…); x,y = onde clicar pra fechar (cliente) */
int    script_repetir_com(const char *arquivo, int (*entre)(int volta, double ms));  /* entre: depois de cada volta; 0 = parar */
int    script_medir_padrao(const char *arquivo, double *ms, double *larg, double *alt); /* seco: duração e retângulo (tiles) */
int    sprinkler_na_tela(int *x, int *y);  /* RECONHECIMENTO (nm_LocateSprinkler): sprinkler mais perto do centro, coords do cliente; 1 = achou */
int    in_tiles(double tiles);         /* espera o tempo de andar 'tiles' (teclas já seguradas); 0 = interrompido */
const char *spk_local_nome(int local); /* SPK_CENTRO.. -> "centro", "cima_esquerda"... (nome no config.ini) */
const char *spk_tipo_nome(int tipo);   /* SPK_NENHUM.. -> "nenhum", "basic"... */
extern volatile int   g_ciclo;
extern volatile int   g_viagem_idx;
extern const char *volatile g_fase;
extern volatile double g_inicio_ms, g_coleta_inicio_ms;
int  macro_iniciar(void);
void macro_parar(void);
void macro_pausar(void);               /* alterna pausa */
int  macro_rodando(void);
void macro_encerrar(void);

/* extras.c — sessão FUNÇÕES (interface fixa; ligações já feitas em config.c e macro.c) */
void extras_padrao(Extras *e);
int  extras_chave(Extras *e, const char *k, const char *v);  /* chave do bloco [extras]; 1 = usou */
void extras_salvar(FILE *f, const Extras *e);                /* escreve as chaves do bloco [extras] */
int  extras_na_hive(const Extras *e);  /* depois de converter: roda o que venceu; 0 = interrompido */
void extras_tick(const Extras *e);     /* ~1x por segundo durante a coleta (hotbar etc.) */
/* FUNÇÕES: novas declarações aqui */
/* webhook.c — Discord numa thread própria: nunca trava quem chama.
 * Tipos (cor do embed e qual liga/desliga vale):
 *   WH_STATUS/WH_COLETA/WH_CONVERTE → webhook.status
 *   WH_SUCESSO/WH_PLANTER/WH_CACA   → webhook.coletaveis
 *   WH_AVISO/WH_ERRO/WH_CRITICO     → webhook.erros (CRITICO: @menção se ligado) */
enum { WH_STATUS, WH_COLETA, WH_CONVERTE, WH_SUCESSO, WH_PLANTER, WH_CACA, WH_AVISO, WH_ERRO, WH_CRITICO };
void webhook_evento(const char *texto, int com_print);              /* = WH_STATUS */
void webhook_eventof(int tipo, int com_print, const char *fmt, ...); /* printf; com_print só se print_eventos */
int  webhook_testar(const Webhook *w);  /* botão "Testar": NULL = cfg; 1 = foi pra fila (resultado no log) */
int  webhook_url_valida(const char *url);  /* 1 = começa com um dos prefixos do Discord */
/* contadores da sessão pro relatório em imagem (StatMonitor) */
enum { ST_COLETAVEIS, ST_PLANTERS, ST_CACAS, ST_BOSSES, ST_CONVERSOES, ST_MORTES, ST_DESCONEXOES, ST_N };
void webhook_conta(int st);             /* +1 no contador (qualquer thread) */
void webhook_iniciar(void);             /* sobe a thread (print/relatório periódicos) se a URL do cfg for válida */
void webhook_padrao(Webhook *w);
int  webhook_chave(Webhook *w, const char *k, const char *v);
void webhook_salvar(FILE *f, const Webhook *w);
typedef struct {
    const char *chave;     /* chave no [extras] do config.ini, ex. "clock"      */
    const char *nome;      /* nome do jogo, pra UI e log, ex. "Wealth Clock"    */
    const char *rota;      /* rotas/<rota>.lua, ex. "coletaveis/clock"; NULL na caça */
    int         cooldown_s;
    int         tipo;      /* TIPO_COLETAVEL / TIPO_BOOST / TIPO_CACA           */
    const char *campos;    /* caça: campos que visita, separados por espaço     */
} ExtraTarefa;
extern const ExtraTarefa EXTRAS_TAREFAS[EX_NTAREFAS];
long long extras_falta_s(int tarefa);   /* segundos até vencer de novo; 0 = pronto */
int  extras_rota_existe(int tarefa);    /* 1 = o(s) .lua da rota existe(m) */
int  extras_tecla_slot(int slot);       /* slot 1-7 -> scancode da tecla do número */
/* planter: 0 = vaga vazia, 1 = plantado (campo onde está e segundos até colher) */
int  extras_planter_estado(int vaga, char *campo, size_t n, long long *falta_s);
/* Mondo Chick: 1 = não ir pra esse campo agora (Mountain Top nos minutos 0-15) */
int  extras_campo_proibido(const char *campo);
/* gancho pro RECONHECIMENTO: 1 = bicho vivo na tela, 0 = morreu, -1 = não sei.
 * NULL (padrão) = a caça luta só pelo tempo. */
extern int (*extras_bicho_vivo)(int qual);   /* qual = EX_CACA_* / EX_BOSS_* (ou -1 = qualquer bicho) */
/* gancho pro RECONHECIMENTO: 1 = o prompt certo está na tela AGORA (com E).
 * qual = índice da tarefa (EX_CLOCK, EX_HONEYDIS, EX_BOOST_BLUE...) ou EX_PROMPT_PLANTER.
 * NULL (padrão) = sem detecção: o extras NUNCA aperta E (um E perto de outro
 * jogador abre "Send Trade Request"); coletáveis, boosters e colheita ficam desligados. */
#define EX_PROMPT_PLANTER 100
extern int (*extras_prompt_ok)(int qual);
/* ganchos da leva 5 (NULL = a função que depende dele fica desligada, com aviso no log):
 * boost do campo: 1 = tem boost (multiplicador e segundos que faltam), 0 = não tem, -1 = não sei */
extern int (*extras_boost_campo)(const char *campo, int *mult, int *seg);
/* menus: acha o elemento na tela; x,y = centro em coordenadas do cliente. 1 = achou, 0 = não, -1 = não sei */
enum { MENU_SIM,               /* botão "Yes" dos prompts de confirmação           */
       MENU_PRINTER_CD,        /* Sticker Printer em cooldown                      */
       MENU_PRINTER_OK,        /* Sticker Printer: ovo escolhido (botão confirmar) */
       MENU_STACK_STICKER,     /* Sticker Stack: um sticker comum no inventário    */
       MENU_SHRINE_ITEM,       /* Wind Shrine: o item `nome` na lista de doação    */
       MENU_AMULETO_MANTER };  /* prompt de amuleto: botão "Keep Old"              */
extern int (*extras_menu_achar)(int qual, const char *nome, int *x, int *y);
/* Vicious Bee no chat: 1 = apareceu, 2 = morreu, 0 = nada, -1 = não sei */
extern int (*extras_vicious)(void);
/* Token Link na tela (o nm_loot do Natro para o saque cedo quando vê): 1 = viu, 0 = não, -1 = não sei */
extern int (*extras_token_link)(void);
/* EXECUÇÃO: troca de servidor (sai, entra em outro e volta pra hive); 1 = ok */
extern int (*extras_trocar_servidor)(void);
/* boost chaser: campo pra coletar agora (o que ganhou o boost), ou NULL. Pra EXECUÇÃO
 * chamar ao escolher o campo da rotação (como o extras_campo_proibido) */
const char *extras_campo_forcado(void);

/* importar.c — sessão FERRAMENTAS: importar padrão .ahk (Natro/comunidade) no app.
 * padrao_importar_ahk: lê arquivo_ahk (caminho UTF-8 ou ANSI), converte com o
 * conversor embutido (tools/conversor_padrao.lua), roda uma simulação seca e só então
 * grava padroes\<nome>.lua (SUBSTITUI se já existir: pergunte antes com padrao_existe).
 * 1 = ok; 0 = recusado, com o motivo em erro (UTF-8). Não aperta tecla nenhuma.
 * Usa g_seco/g_grav da thread que chamar (salva e restaura).
 * nome fora de padrao_nome_ok (espaço, acento, ponto...) é recusado: limpe antes. */
#define COLMEIA_IMPORTAR_AHK 1
int   padrao_importar_ahk(const char *arquivo_ahk, const char *nome, char *erro, int n);
int   padrao_nome_ok(const char *nome);   /* letras, números, _ e -, 1 a 60 */
int   padrao_existe(const char *nome);    /* já existe padroes\<nome>.lua? */
char *padrao_converter_ahk(const char *texto, size_t n, char *erro, int ne);  /* só converte; free() no resultado */

/* ui.c — sessão UI */
/* UI: novas declarações aqui */
#define WM_COLMEIA_LOG (WM_APP + 10)   /* lParam = char* (malloc), UTF-8 */
extern HWND g_janela;
int ui_rodar(void);

/* ai/ai.c — sessão AI (AI Gather). Só lê pixels. */
typedef struct { int x, y, r; int tipo; float conf; } AiAlvo;  /* coords do cliente; tipo -1 = desconhecido */
int         ai_detectar(const Img *img, AiAlvo *out, int max);  /* quadro inteiro do cliente; devolve quantos */
const char *ai_nome(int tipo);       /* nome do token (arquivo em ai/tokens/ sem _N.bmp) */
int         ai_recarregar(void);     /* relê os .bmp de ai/tokens/; devolve nº de modelos */
int         ai_gravar(int ligar);    /* 1 liga, 0 desliga, -1 só consulta; devolve se está gravando */
int         ai_overlay(int ligar);   /* overlay de depuração (quadradinho + nome); mesmo esquema */
/* gather.c: laço do AI Gather, no lugar do script_repetir quando v->padrao começa
 * com "AI Gather" ("AI Gather", "AI Gather Red/Blue/White"). Sai com 0 quando o
 * monitor da coleta interrompe (tempo/mochila/F3), igual ao padrão normal. */
int         ai_gather_rodar(const Viagem *v);

#endif
