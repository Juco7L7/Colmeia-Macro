/* ui.c — janela da Colmeia: Win32 + GDI+ em C, tudo desenhado à mão.
 * Layout no estilo do Revolution Macro: abas em cima, trilho de ícones à esquerda, barra de baixo
 * em duas linhas. Nome, ícone e arte são nossos.
 * Temas: modo escuro/claro e cor de destaque, salvos em tema.ini (só esta janela lê e grava).
 * Só a lista de padrões e as caixas de digitar são controles do Windows. */
#include "colmeia.h"
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <uxtheme.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <propidl.h>
#include <gdiplus.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define CR(h)    RGB(((h) >> 16) & 255, ((h) >> 8) & 255, (h) & 255)
#define AR(h, a) ((ARGB)(((unsigned)(a) << 24) | ((h) & 0xFFFFFF)))

/* ------------------------------------------------ tema */
/* a Colmeia é só escura (decisão do usuário): uma paleta só, e a cor de destaque vem do tema */
typedef struct { unsigned fundo, cartao, cartao2, borda, campo, texto, fraco, apagado, log, log_txt; } Paleta;
static const Paleta ESCURO = {0x1B1B1E, 0x26262A, 0x303035, 0x3A3A41, 0x1E1E22, 0xEAEAED, 0xA4A4AD,
                              0x5F5F69, 0x18181B, 0xC9CBD0};
static Paleta P;
static unsigned DEST, DEST_ESC, DEST_TXT;
#define K_FUNDO    P.fundo
#define K_CARTAO   P.cartao
#define K_CARTAO2  P.cartao2
#define K_BORDA    P.borda
#define K_CAMPO    P.campo
#define K_TEXTO    P.texto
#define K_FRACO    P.fraco
#define K_APAGADO  P.apagado
#define K_LOG      P.log
#define K_DESTAQUE DEST
#define K_DEST_ESC DEST_ESC
enum { K_VERDE = 0x3CC47C, K_AMARELO = 0xE9A92E, K_BRANCO = 0xFFFFFF, K_PERIGO = 0xE5484D, K_ROSTO_FUNDO = 0x121E28 };

typedef struct { const wchar_t *nome; unsigned cor; } Tema;
static const Tema TEMAS[] = {
    {L"Revolution", 0x2D7FF9}, {L"Abelha", 0xF35433}, {L"Vermelho", 0xE5383B}, {L"Verde", 0x2FB86E},
    {L"Roxo", 0x8B5CF6},       {L"Rosa", 0xEC4899},   {L"Ciano", 0x14B8C8},    {L"Amarelo", 0xF2B33D},
};
#define NTEMAS ((int)(sizeof TEMAS / sizeof *TEMAS))
#define TEMA_PERSONALIZADO 99
static int tema_idx, minimizar_ao_iniciar, abertura = 1;
static unsigned tema_cor = 0x2D7FF9;

static unsigned mix(unsigned a, unsigned b, double t)
{
    unsigned r = 0;
    for (int s = 0; s <= 16; s += 8) {
        double x = ((a >> s) & 255) * (1 - t) + ((b >> s) & 255) * t;
        r |= (unsigned)(x < 0 ? 0 : x > 255 ? 255 : x + 0.5) << s;
    }
    return r;
}
static double lum(unsigned c)
{
    return (0.2126 * ((c >> 16) & 255) + 0.7152 * ((c >> 8) & 255) + 0.0722 * (c & 255)) / 255;
}

/* ------------------------------------------------ medidas (pixels lógicos, 96 dpi) */
static double g_larg = 860, g_alt = 600;   /* área útil atual (cresce em tela cheia) */
#define LARG_MIN 860
#define ALT_MIN  600
#define LARG g_larg
#define ALT  g_alt
#define ABA_H 40
#define PAINEL_X 8
#define PAINEL_Y 40
#define PAINEL_W (LARG - 16)
#define PAINEL_FIM (ALT - 106)
#define MX 72                    /* conteúdo com trilho  */
#define MW (LARG - 94)
#define MY 54
#define MFIM (ALT - 118)
#define CX 22                    /* conteúdo sem trilho  */
#define CW (LARG - 44)
#define BASE1_Y (ALT - 98)
#define BASE2_Y (ALT - 50)

/* ------------------------------------------------ campos do jogo */
typedef struct { const char *arq; const wchar_t *nome; int zona; unsigned cor; const wchar_t *ico; } InfoCampo;
static const InfoCampo CAMPOS[] = {
    {"sunflower",  L"Sunflower",    0, 0xF2C531, L"\U0001F33B"},
    {"dandelion",  L"Dandelion",    0, 0xF4E7A1, L"\U0001F33C"},
    {"mushroom",   L"Mushroom",     0, 0xE0533F, L"\U0001F344"},
    {"blueflower", L"Blue Flower",  0, 0x5A8EF0, L"❀"},
    {"clover",     L"Clover",       0, 0x4CB860, L"\U0001F340"},
    {"strawberry", L"Strawberry",   1, 0xE8414F, L"\U0001F353"},
    {"spider",     L"Spider",       1, 0xB4ABA4, L"\U0001F577"},
    {"bamboo",     L"Bamboo",       1, 0x72C15E, L"\U0001F38B"},
    {"pineapple",  L"Pineapple",    2, 0xE9B93C, L"\U0001F34D"},
    {"stump",      L"Stump",        2, 0xA9825B, L"\U0001F333"},
    {"cactus",     L"Cactus",       3, 0x5DAA4E, L"\U0001F335"},
    {"pumpkin",    L"Pumpkin",      3, 0xEC8A33, L"\U0001F383"},
    {"pinetree",   L"Pine Tree",    3, 0x34A57D, L"\U0001F332"},
    {"rose",       L"Rose",         3, 0xE03A52, L"\U0001F339"},
    {"mountaintop",L"Mountain Top", 4, 0xA9C2D3, L"\U0001F3D4"},
    {"coconut",    L"Coconut",      4, 0xB08A63, L"\U0001F965"},
    {"pepper",     L"Pepper",       4, 0xE5432F, L"\U0001F336"},
};
#define NCAMPOS ((int)(sizeof CAMPOS / sizeof *CAMPOS))
static const wchar_t *ZONAS[] = {L"Zona inicial", L"Zona 5 abelhas", L"Zona 10 abelhas", L"Zona 15 abelhas", L"Zona 35 abelhas"};

static const InfoCampo *info(const char *arq)
{
    for (int i = 0; i < NCAMPOS; i++)
        if (!_stricmp(CAMPOS[i].arq, arq)) return &CAMPOS[i];
    static InfoCampo desconhecido = {"", L"?", 0, 0x8DAEB7, L"?"};
    return &desconhecido;
}

/* ------------------------------------------------ estado */
enum { AB_COLETA, AB_COLETAVEIS, AB_PLANTERS, AB_STATUS, AB_FERRAMENTAS, AB_AJUSTES, N_ABAS };
enum { SEC_MACRO, SEC_APARENCIA, SEC_JOGO, SEC_PRIORIDADE, SEC_REDE, SEC_PRESETS, SEC_CREDITOS, N_SEC };

HWND g_janela;
static Config ed;                       /* o que a janela edita (vai pro config.ini) */
static Viagem sim;                      /* Ferramentas > Simular */
static int aba, sub[N_ABAS], editando = -1, ed_aba, seletor, busca, aj_sec, aj_tab[N_SEC];
static int arrastando, arrasta_linha = -1, carregando, avisou_rodando, minimizar_pend, planter_sel;
static int st_canhao, st_claim, st_caiu, st_noite;
static int mudou_rodando;               /* salvou com o macro rodando: vale na próxima viagem */
#define WM_BANDEJA (WM_APP + 20)
enum { ID_ABRIR = 101, ID_PAUSAR, ID_PARAR, ID_SAIR, ID_INICIAR };
static NOTIFYICONDATAW bandeja;
static UINT msg_barra_criada;
static HWND h_mini;
static int avisou_bandeja;
#define MAX_PRESETS 32
static wchar_t presets_nome[MAX_PRESETS][64];
static int npresets, apagar_conf = -1;
static void desenha_presets(double y);
static void botao_txt(double x, double y, double w, const wchar_t *rot, int id, int arg, int tipo);
static void bandeja_icone(DWORD acao);
static void preset_passo(int dir);
static void preset_ativo(wchar_t *w, size_t n);
static wchar_t busca_txt[48];
static double escala = 1.0;
static int st_roblox, st_mochila = -1, st_hive, st_hive_lim, st_pol_ok;
static long long st_pol, st_pol_max;
static uint32_t st_cor = 0xFFFFFFFF;
static RECT st_janela;
static char ultimo_print[MAX_PATH];

static HWND h_padrao, h_log, h_abelhas, h_veloc, h_servidor, h_preset_nome, h_padrao_novo, h_wh_url, h_wh_mencao, h_shrine_item;
static void lista_padroes(void);
static void desenha_padroes(void);
static void pinta_icones(void);
static void desenha_logo(double cx, double cy, double tam, int alfa);
static void desenha_wordmark_colmeia(double cx, double cy, double larg, int alfa);
static void desenha_abelha_vetor(double cx, double cy, double tam, double asa, int alfa, int dir);
static HFONT f_aba, f_aba_b, f_h1, f_h2, f_txt, f_peq, f_mini, f_mini_b, f_secao, f_grande, f_num,
             f_ico, f_ico_p, f_ico_m, f_ico_g, f_emoji, f_emoji_p, f_emoji_g, f_mono, f_btn;
static HFONT f_secao_n, f_aba_n, f_num_n;      /* estilo Colmeia (Segoe UI Black) */
static HBRUSH b_campo, b_log;

/* arte embutida (recolorida pelo tema) */
static const uint8_t *rosto_mapa;       /* rosto.tmap: w,h e (t, alfa) por pixel */
static uint32_t *rosto_px;
static GpBitmap *rosto;                 /* ícone 256 na cor do tema */
static HICON ico_grande, ico_peq;
static const uint8_t *abelha_src;       /* abelha.bgra original (pré-multiplicada) */
static uint8_t *abelha_px;
static GpBitmap *abelha;
static int abelha_w, abelha_h;
static const uint8_t *wordmark_src;     /* wordmark.bgra original (pré-multiplicada) */
static uint8_t *wordmark_px;
static GpBitmap *wordmark;
static int wordmark_w, wordmark_h;

typedef struct { char arq[64]; wchar_t nome[64]; } Item;
static Item padroes[64];
static int npadroes;

/* prévia do padrão */
static GpPointF trilha[6000];
static int ntrilha;
static double previa_ms;
static char previa_chave[700];
static char previa_forcada[MAX_PATH + 16];   /* "arquivo#versão": prévia do editor de padrão */

/* animação de abertura: abelha vetorial 3D voando reto e abrindo o macro */
static int intro_ativo = 1;
static ULONGLONG intro_ini;

static int D(double v) { return (int)floor(v * escala + 0.5); }
static float S(double v) { return (float)(v * escala); }

/* ------------------------------------------------ alvos de clique */
enum { A_NADA, A_FECHA_POP, A_RODA, A_ABA, A_SUB, A_MAIS, A_BUSCA, A_BUSCA_IR, A_EDITAR, A_CONCLUIDO,
       A_APAGAR, A_ALCA, A_SUBIR, A_DESCER, A_ESCOLHE, A_TROCAR, A_INFINITO, A_PASSO, A_SLIDER,
       A_CHAVE, A_INICIAR, A_PAUSAR, A_PARAR, A_SECAO, A_AJ_TAB, A_ED_TAB, A_PRINT, A_PASTA, A_HIVE,
       A_QUANDO, A_CANTO3, A_TEMA, A_AJUDA, A_CONTA, A_ENFEITE, A_METODO, A_PL_CAMPO,
       A_PRESET_ANT, A_PRESET_PROX, A_PRESET_NOVO, A_PRESET_SALVAR_COMO, A_PRESET_USAR, A_PRESET_RENOMEAR,
       A_PRESET_DUPLICAR, A_PRESET_APAGAR, A_SPK_TIPO, A_SPK_LOCAL, A_IMPORTAR, A_IR_PADROES, A_PD_ADD,
       A_PD_DEL, A_PD_SALVAR, A_WH_TESTAR, A_PRINTER_OVO, A_STACK_ITEM, A_MONDO_ACAO, A_VB_CAMPO };
enum { S_REPS, S_MINUTOS, S_GIRAR, S_ESPERA, S_CONVERSAO, S_OFFSET, S_BOOST_ESPACO, S_TAMANHO,
       S_SIM_TAM, S_SIM_REPS, S_SPK_DIST, S_SPK_SLOT,
       S_CACA_SEG,                                  /* + bug run 0..5 */
       S_PL_SLOT = S_CACA_SEG + 6, S_PL_HORAS = S_PL_SLOT + EXTRAS_PLANTERS,
       S_HB_INT = S_PL_HORAS + EXTRAS_PLANTERS,                                    /* + slot 0..6 */
       S_IT_SLOT = S_HB_INT + EXTRAS_SLOTS, S_IT_INT = S_IT_SLOT + 3,
       S_PD_DIR = S_IT_INT + 3, S_PD_TILES = S_PD_DIR + 16, S_WH_PRINT = S_PD_TILES + 16, S_WH_REL, S_WH_ATU, S_BOSS_SEG, S_ANT_SLOT = S_BOSS_SEG + 5, S_ANT_SEG, S_SHRINE_QTD, S_STACK_INT,
       S_MONDO_SEG, S_VB_MAX, S_AFB_DICE, S_AFB_GLIT, S_AFB_REN, S_AFB_DMAX, S_AFB_GMAX };   /* + boss 0..3 */   /* + passo 0..15 do editor de padrão */   /* + item 0..2 */
enum { T_INV_FB, T_INV_LR, T_CANTO, T_ABRIR, T_MINIMIZAR, T_RECONECTAR, T_MONDO, T_TAREFA = 100, T_HOTBAR = 200, T_PLANTER = 300, T_WEBHOOK = 400, T_AI_OVERLAY = 500, T_AI_GRAVAR, T_ABERTURA, T_CHASER, T_AFB, T_VB_DIARIO, T_VB_TROCAR };

typedef struct { RECT r; int id, arg; } Alvo;
static Alvo alvos[500];
static int nalvos, hov_id = -1, hov_arg = -1;

static void alvo(double x, double y, double w, double h, int id, int arg)
{
    if (nalvos < 500) alvos[nalvos++] = (Alvo){{D(x), D(y), D(x + w), D(y + h)}, id, arg};
}
static int sobre(int id, int arg) { return hov_id == id && hov_arg == arg; }

/* hover suave: o alvo sob o mouse acende em ~100 ms e o anterior apaga; o clique dá um "aperto" */
static int ant_id = -1, ant_arg = -1, prs_id = -1, prs_arg = -1, chave_arg = -1;
static double luz_hov = 1, luz_ant;
static ULONGLONG prs_t, chave_t;
static double suave(double t) { return t <= 0 ? 0 : t >= 1 ? 1 : t * t * (3 - 2 * t); }
static double luz(int id, int arg)
{
    if (hov_id == id && hov_arg == arg) return suave(luz_hov);
    if (ant_id == id && ant_arg == arg) return suave(luz_ant);
    return 0;
}
static double aperto(int id, int arg)
{
    if (prs_id != id || prs_arg != arg) return 0;
    double t = (GetTickCount64() - prs_t) / 180.0;
    return t < 1 ? 1 - t : 0;
}
static Alvo *acha(int x, int y)
{
    POINT p = {x, y};
    for (int i = nalvos - 1; i >= 0; i--)
        if (PtInRect(&alvos[i].r, p)) return &alvos[i];
    return NULL;
}

/* dicas: aparecem quando o mouse para em cima do alvo (o "?" e os botões do trilho) */
typedef struct { int id, arg; const wchar_t *t; } Dica;
static Dica dicas[96];
static int ndicas;
static void dica(int id, int arg, const wchar_t *t)
{
    if (ndicas < 96) dicas[ndicas++] = (Dica){id, arg, t};
}

/* ------------------------------------------------ desenho */
static GpGraphics *G;
static HDC DC;

static void caminho_ret(GpPath *p, float X, float Y, float W, float H, float R, int so_topo)
{
    if (R * 2 > W) R = W / 2;
    if (R * 2 > H) R = H / 2;
    if (R < 0.5f) { GdipAddPathRectangle(p, X, Y, W, H); return; }
    float d = R * 2;
    GdipAddPathArc(p, X, Y, d, d, 180, 90);
    GdipAddPathArc(p, X + W - d, Y, d, d, 270, 90);
    if (so_topo) {
        GdipAddPathLine(p, X + W, Y + R, X + W, Y + H);
        GdipAddPathLine(p, X + W, Y + H, X, Y + H);
    } else {
        GdipAddPathArc(p, X + W - d, Y + H - d, d, d, 0, 90);
        GdipAddPathArc(p, X, Y + H - d, d, d, 90, 90);
    }
    GdipClosePathFigure(p);
}

static void preenche(GpPath *p, ARGB fundo, ARGB borda, double esp)
{
    if (fundo >> 24) {
        GpSolidFill *b;
        GdipCreateSolidFill(fundo, &b);
        GdipFillPath(G, (GpBrush *)b, p);
        GdipDeleteBrush((GpBrush *)b);
    }
    if (borda >> 24) {
        GpPen *pe;
        GdipCreatePen1(borda, S(esp), UnitPixel, &pe);
        GdipDrawPath(G, pe, p);
        GdipDeletePen(pe);
    }
}

static void ret(double x, double y, double w, double h, double r, ARGB fundo, ARGB borda)
{
    GpPath *p;
    GdipCreatePath(FillModeAlternate, &p);
    caminho_ret(p, S(x), S(y), S(w), S(h), S(r), 0);
    preenche(p, fundo, borda, 1);
    GdipDeletePath(p);
}

static void ret_topo(double x, double y, double w, double h, double r, ARGB fundo)
{
    GpPath *p;
    GdipCreatePath(FillModeAlternate, &p);
    caminho_ret(p, S(x), S(y), S(w), S(h), S(r), 1);
    preenche(p, fundo, 0, 1);
    GdipDeletePath(p);
}

static void tracejado(double x, double y, double w, double h, double r, ARGB cor)
{
    GpPath *p;
    GdipCreatePath(FillModeAlternate, &p);
    caminho_ret(p, S(x), S(y), S(w), S(h), S(r), 0);
    GpPen *pe;
    GdipCreatePen1(cor, S(1.5), UnitPixel, &pe);
    GdipSetPenDashStyle(pe, DashStyleDash);
    GdipDrawPath(G, pe, p);
    GdipDeletePen(pe);
    GdipDeletePath(p);
}

static void bola(double cx, double cy, double r, ARGB cor)
{
    GpSolidFill *b;
    GdipCreateSolidFill(cor, &b);
    GdipFillEllipse(G, (GpBrush *)b, S(cx - r), S(cy - r), S(r * 2), S(r * 2));
    GdipDeleteBrush((GpBrush *)b);
}

static void aro(double cx, double cy, double r, double esp, ARGB cor)
{
    GpPen *p;
    GdipCreatePen1(cor, S(esp), UnitPixel, &p);
    GdipDrawEllipse(G, p, S(cx - r), S(cy - r), S(r * 2), S(r * 2));
    GdipDeletePen(p);
}

static void arco(double cx, double cy, double r, double esp, double ini, double varre, ARGB cor)
{
    GpPen *p;
    GdipCreatePen1(cor, S(esp), UnitPixel, &p);
    GdipSetPenStartCap(p, LineCapRound);
    GdipSetPenEndCap(p, LineCapRound);
    GdipDrawArc(G, p, S(cx - r), S(cy - r), S(r * 2), S(r * 2), (float)ini, (float)varre);
    GdipDeletePen(p);
}

static void linha(double x1, double y1, double x2, double y2, ARGB cor)
{
    GpPen *p;
    GdipCreatePen1(cor, S(1), UnitPixel, &p);
    GdipDrawLine(G, p, S(x1), S(y1), S(x2), S(y2));
    GdipDeletePen(p);
}

static void txt(HFONT f, unsigned cor, double x, double y, double w, double h, const wchar_t *t, UINT fl)
{
    GdipFlush(G, FlushIntentionSync);
    RECT r = {D(x), D(y), D(x + w), D(y + h)};
    SelectObject(DC, f);
    SetTextColor(DC, CR(cor));
    DrawTextW(DC, t, -1, &r, fl | DT_SINGLELINE | DT_NOPREFIX);
}

static double largura(HFONT f, const wchar_t *t)
{
    SIZE s;
    SelectObject(DC, f);
    GetTextExtentPoint32W(DC, t, (int)wcslen(t), &s);
    return s.cx / escala;
}

/* ======== estilo Colmeia: adesivo (contorno branco + fio preto + sombra curta), favo e pingos de lava.
 * Tirado da abertura, da wordmark e das logos de adesivo do usuário. Liga com estilo=1 no tema.ini
 * (ou COLMEIA_ESTILO=novo); desligado, tudo desenha como antes. */
static int estilo_novo = 1;

static void caminho_hex(GpPath *p, double cx, double cy, double r)
{
    GpPointF pt[6];
    for (int i = 0; i < 6; i++) {
        double a = (-90 + 60 * i) * M_PI / 180;
        pt[i] = (GpPointF){S(cx + cos(a) * r), S(cy + sin(a) * r)};
    }
    GdipAddPathPolygon(p, pt, 6);
}

static void contorno_adesivo(GpPath *p, double branco, int alfa)
{
    if (branco <= 0) return;
    GpPen *pe;
    GdipCreatePen1(AR(0x000000, alfa * 150 / 255), S(branco + 2.2), UnitPixel, &pe);
    GdipSetPenLineJoin(pe, LineJoinRound);
    GdipDrawPath(G, pe, p);
    GdipDeletePen(pe);
    GdipCreatePen1(AR(0xFFFFFF, alfa), S(branco), UnitPixel, &pe);
    GdipSetPenLineJoin(pe, LineJoinRound);
    GdipDrawPath(G, pe, p);
    GdipDeletePen(pe);
}

/* retângulo-adesivo: sombra curta embaixo, recheio e contorno branco com fio preto */
static void adesivo_ret(double x, double y, double w, double h, double r, ARGB fundo, double branco, double sombra, int alfa)
{
    GpPath *p;
    if (sombra > 0) {
        GdipCreatePath(FillModeAlternate, &p);
        caminho_ret(p, S(x), S(y + sombra), S(w), S(h), S(r), 0);
        preenche(p, AR(0x000000, 120), 0, 1);
        GdipDeletePath(p);
    }
    GdipCreatePath(FillModeAlternate, &p);
    caminho_ret(p, S(x), S(y), S(w), S(h), S(r), 0);
    preenche(p, fundo, 0, 1);
    contorno_adesivo(p, branco, alfa);
    GdipDeletePath(p);
}

static void adesivo_hex(double cx, double cy, double r, ARGB fundo, double branco, double sombra, int alfa)
{
    GpPath *p;
    if (sombra > 0) {
        GdipCreatePath(FillModeAlternate, &p);
        caminho_hex(p, cx, cy + sombra, r);
        preenche(p, AR(0x000000, 120), 0, 1);
        GdipDeletePath(p);
    }
    GdipCreatePath(FillModeAlternate, &p);
    caminho_hex(p, cx, cy, r);
    preenche(p, fundo, 0, 1);
    contorno_adesivo(p, branco, alfa);
    GdipDeletePath(p);
}

/* cartão do estilo novo: sombra curta, recheio e um fio claro (escuro no tema claro) */
static void cartao_n(double x, double y, double w, double h, double r, unsigned fundo, unsigned borda, int alfa_borda)
{
    ret(x, y + 3, w, h, r, AR(0x000000, 90), 0);
    ret(x, y, w, h, r, AR(fundo, 255), AR(borda, alfa_borda));
}
#define BORDA_N 0xFFFFFF
#define BORDA_N_A 26

/* favo alongado (hexágono com pontas nos lados), pros botões com texto */
static void caminho_favo(GpPath *p, double x, double y, double w, double h)
{
    double k = h * 0.34;
    GpPointF pt[6] = {{S(x), S(y + h / 2)}, {S(x + k), S(y)}, {S(x + w - k), S(y)},
                      {S(x + w), S(y + h / 2)}, {S(x + w - k), S(y + h)}, {S(x + k), S(y + h)}};
    GdipAddPathPolygon(p, pt, 6);
}

static void adesivo_favo(double x, double y, double w, double h, ARGB fundo, double branco, double sombra, int alfa)
{
    GpPath *p;
    if (sombra > 0) {
        GdipCreatePath(FillModeAlternate, &p);
        caminho_favo(p, x, y + sombra, w, h);
        preenche(p, AR(0x000000, 120), 0, 1);
        GdipDeletePath(p);
    }
    GdipCreatePath(FillModeAlternate, &p);
    caminho_favo(p, x, y, w, h);
    preenche(p, fundo, 0, 1);
    contorno_adesivo(p, branco, alfa);
    GdipDeletePath(p);
}

/* textura de favo bem leve */
static void favo(double x, double y, double w, double h)
{
    GdipSetClipRect(G, S(x), S(y), S(w), S(h), CombineModeReplace);
    GpPen *pe;
    GdipCreatePen1(AR(K_TEXTO, 9), S(1), UnitPixel, &pe);
    double r = 22, dx = r * sqrt(3), dy = r * 1.5;
    for (int lin = 0; y + lin * dy - r < y + h; lin++)
        for (int col = -1; x + col * dx - r < x + w; col++) {
            double cx = x + col * dx + (lin % 2) * dx / 2, cy = y + lin * dy;
            GpPath *p;
            GdipCreatePath(FillModeAlternate, &p);
            caminho_hex(p, cx, cy, r);
            GdipDrawPath(G, pe, p);
            GdipDeletePath(p);
        }
    GdipDeletePen(pe);
    GdipResetClip(G);
}

static void secao_titulo(double x, double y, const wchar_t *t)
{
    if (estilo_novo) {
        txt(f_secao_n, K_TEXTO, x, y, 420, 18, t, DT_VCENTER);
        return;
    }
    GdipFlush(G, FlushIntentionSync);
    SetTextCharacterExtra(DC, D(1.1));
    txt(f_secao, K_DESTAQUE, x, y, 420, 18, t, DT_VCENTER);
    SetTextCharacterExtra(DC, 0);
}

static void v_poly(const GpPointF *pts, int n, ARGB fundo, ARGB borda, double esp)
{
    if (fundo >> 24) {
        GpSolidFill *b;
        GdipCreateSolidFill(fundo, &b);
        GdipFillPolygon(G, (GpBrush *)b, pts, n, FillModeAlternate);
        GdipDeleteBrush((GpBrush *)b);
    }
    if (borda >> 24) {
        GpPen *pe;
        GdipCreatePen1(borda, S(esp), UnitPixel, &pe);
        GdipSetPenLineJoin(pe, LineJoinRound);
        GdipDrawPolygon(G, pe, pts, n);
        GdipDeletePen(pe);
    }
}

static void v_linha(double x1, double y1, double x2, double y2, double esp, ARGB cor)
{
    GpPen *pe;
    GdipCreatePen1(cor, S(esp), UnitPixel, &pe);
    GdipSetPenStartCap(pe, LineCapRound);
    GdipSetPenEndCap(pe, LineCapRound);
    GdipDrawLine(G, pe, S(x1), S(y1), S(x2), S(y2));
    GdipDeletePen(pe);
}

/* ícones vetoriais próprios para todos os 17 campos do jogo */
static void desenha_icone_campo(double cx, double cy, double r, const InfoCampo *c, int apagado)
{
    int a = apagado ? 110 : 255;
    unsigned cor = apagado ? K_APAGADO : c->cor;
    unsigned esc = mix(cor, 0x000000, 0.35);
    unsigned cla = mix(cor, 0xFFFFFF, 0.45);
    unsigned verde = apagado ? K_APAGADO : 0x5CC86A;
    double k = r * 0.62;
    const char *id = c->arq;

    if (!strcmp(id, "sunflower")) {
        for (int i = 0; i < 8; i++) {
            double ang = i * M_PI / 4.0;
            bola(cx + cos(ang) * k * 0.56, cy + sin(ang) * k * 0.56, k * 0.28, AR(cor, a));
        }
        bola(cx, cy, k * 0.42, AR(0x3B2314, a));
        bola(cx - k * 0.12, cy - k * 0.12, k * 0.14, AR(0x6E4528, a));
    } else if (!strcmp(id, "dandelion")) {
        v_linha(cx, cy + k * 0.85, cx, cy - k * 0.05, k * 0.16, AR(verde, a));
        bola(cx, cy - k * 0.18, k * 0.56, AR(cor, (a * 75) / 255));
        for (int i = 0; i < 8; i++) {
            double ang = i * M_PI / 4.0;
            v_linha(cx, cy - k * 0.18, cx + cos(ang) * k * 0.52, cy - k * 0.18 + sin(ang) * k * 0.52, k * 0.09, AR(0xFFFFFF, a));
        }
        bola(cx, cy - k * 0.18, k * 0.22, AR(cor, a));
    } else if (!strcmp(id, "mushroom")) {
        ret(cx - k * 0.22, cy + k * 0.05, k * 0.44, k * 0.68, k * 0.14, AR(0xF3E6D3, a), AR(0xB9A58D, a));
        GpPointF ch[5] = {
            {S(cx - k * 0.78), S(cy + k * 0.14)}, {S(cx - k * 0.55), S(cy - k * 0.52)},
            {S(cx),            S(cy - k * 0.74)}, {S(cx + k * 0.55), S(cy - k * 0.52)},
            {S(cx + k * 0.78), S(cy + k * 0.14)},
        };
        v_poly(ch, 5, AR(cor, a), AR(esc, a), k * 0.10);
        bola(cx - k * 0.30, cy - k * 0.24, k * 0.14, AR(0xFFFFFF, a));
        bola(cx + k * 0.28, cy - k * 0.14, k * 0.12, AR(0xFFFFFF, a));
        bola(cx + k * 0.02, cy - k * 0.46, k * 0.10, AR(0xFFFFFF, a));
    } else if (!strcmp(id, "blueflower")) {
        for (int i = 0; i < 5; i++) {
            double ang = -M_PI / 2.0 + i * 2.0 * M_PI / 5.0;
            bola(cx + cos(ang) * k * 0.45, cy + sin(ang) * k * 0.45, k * 0.34, AR(cor, a));
        }
        bola(cx, cy, k * 0.28, AR(cla, a));
        bola(cx, cy, k * 0.14, AR(0xFFE07D, a));
    } else if (!strcmp(id, "clover")) {
        v_linha(cx, cy + k * 0.15, cx - k * 0.14, cy + k * 0.82, k * 0.15, AR(esc, a));
        double d = k * 0.35;
        bola(cx - d, cy - d, k * 0.32, AR(cor, a));
        bola(cx + d, cy - d, k * 0.32, AR(cor, a));
        bola(cx - d, cy + d * 0.7, k * 0.32, AR(cor, a));
        bola(cx + d, cy + d * 0.7, k * 0.32, AR(cor, a));
        bola(cx, cy - k * 0.05, k * 0.14, AR(cla, a));
    } else if (!strcmp(id, "strawberry")) {
        GpPointF f[6] = {
            {S(cx - k * 0.56), S(cy - k * 0.28)}, {S(cx), S(cy - k * 0.40)},
            {S(cx + k * 0.56), S(cy - k * 0.28)}, {S(cx + k * 0.44), S(cy + k * 0.34)},
            {S(cx),            S(cy + k * 0.76)}, {S(cx - k * 0.44), S(cy + k * 0.34)},
        };
        v_poly(f, 6, AR(cor, a), AR(esc, a), k * 0.10);
        GpPointF fl[5] = {
            {S(cx - k * 0.44), S(cy - k * 0.36)}, {S(cx - k * 0.18), S(cy - k * 0.64)},
            {S(cx),            S(cy - k * 0.42)}, {S(cx + k * 0.18), S(cy - k * 0.64)},
            {S(cx + k * 0.44), S(cy - k * 0.36)},
        };
        v_poly(fl, 5, AR(verde, a), 0, 0);
        bola(cx - k * 0.18, cy + k * 0.02, k * 0.07, AR(0xFFE699, a));
        bola(cx + k * 0.18, cy + k * 0.02, k * 0.07, AR(0xFFE699, a));
        bola(cx,            cy + k * 0.32, k * 0.07, AR(0xFFE699, a));
    } else if (!strcmp(id, "spider")) {
        for (int s = -1; s <= 1; s += 2) {
            v_linha(cx + s * k * 0.25, cy - k * 0.10, cx + s * k * 0.74, cy - k * 0.38, k * 0.12, AR(cor, a));
            v_linha(cx + s * k * 0.28, cy + k * 0.08, cx + s * k * 0.80, cy + k * 0.05, k * 0.12, AR(cor, a));
            v_linha(cx + s * k * 0.24, cy + k * 0.25, cx + s * k * 0.68, cy + k * 0.56, k * 0.12, AR(cor, a));
        }
        bola(cx, cy - k * 0.24, k * 0.32, AR(0x2B2F36, a));
        bola(cx, cy + k * 0.22, k * 0.38, AR(0x1E2228, a));
        bola(cx - k * 0.12, cy + k * 0.28, k * 0.09, AR(0xE8414F, a));
        bola(cx + k * 0.12, cy + k * 0.28, k * 0.09, AR(0xE8414F, a));
    } else if (!strcmp(id, "bamboo")) {
        for (int i = -1; i <= 1; i += 2) {
            double bx = cx + i * k * 0.28;
            ret(bx - k * 0.13, cy - k * 0.72, k * 0.26, k * 1.44, k * 0.06, AR(cor, a), AR(esc, a));
            v_linha(bx - k * 0.15, cy - k * 0.22, bx + k * 0.15, cy - k * 0.22, k * 0.10, AR(cla, a));
            v_linha(bx - k * 0.15, cy + k * 0.24, bx + k * 0.15, cy + k * 0.24, k * 0.10, AR(cla, a));
        }
        GpPointF f1[3] = {{S(cx + k * 0.40), S(cy - k * 0.34)}, {S(cx + k * 0.82), S(cy - k * 0.56)}, {S(cx + k * 0.55), S(cy - k * 0.16)}};
        v_poly(f1, 3, AR(cla, a), 0, 0);
    } else if (!strcmp(id, "pineapple")) {
        GpPointF cr[5] = {
            {S(cx - k * 0.36), S(cy - k * 0.32)}, {S(cx - k * 0.24), S(cy - k * 0.82)},
            {S(cx),            S(cy - k * 0.52)}, {S(cx + k * 0.24), S(cy - k * 0.82)},
            {S(cx + k * 0.36), S(cy - k * 0.32)},
        };
        v_poly(cr, 5, AR(verde, a), 0, 0);
        ret(cx - k * 0.46, cy - k * 0.36, k * 0.92, k * 1.12, k * 0.42, AR(cor, a), AR(esc, a));
        v_linha(cx - k * 0.24, cy - k * 0.14, cx + k * 0.24, cy + k * 0.42, k * 0.08, AR(esc, a));
        v_linha(cx + k * 0.24, cy - k * 0.14, cx - k * 0.24, cy + k * 0.42, k * 0.08, AR(esc, a));
    } else if (!strcmp(id, "stump")) {
        ret(cx - k * 0.52, cy - k * 0.24, k * 1.04, k * 0.90, k * 0.16, AR(esc, a), AR(0x523B26, a));
        GpSolidFill *b;
        GdipCreateSolidFill(AR(cla, a), &b);
        GdipFillEllipse(G, (GpBrush *)b, S(cx - k * 0.54), S(cy - k * 0.46), S(k * 1.08), S(k * 0.48));
        GdipDeleteBrush((GpBrush *)b);
        aro(cx, cy - k * 0.22, k * 0.22, k * 0.08, AR(esc, a));
    } else if (!strcmp(id, "cactus")) {
        ret(cx - k * 0.20, cy - k * 0.72, k * 0.40, k * 1.44, k * 0.20, AR(cor, a), AR(esc, a));
        ret(cx - k * 0.62, cy - k * 0.34, k * 0.26, k * 0.56, k * 0.13, AR(cor, a), AR(esc, a));
        ret(cx - k * 0.50, cy + k * 0.04, k * 0.34, k * 0.22, k * 0.08, AR(cor, a), 0);
        ret(cx + k * 0.36, cy - k * 0.48, k * 0.26, k * 0.56, k * 0.13, AR(cor, a), AR(esc, a));
        ret(cx + k * 0.16, cy - k * 0.10, k * 0.34, k * 0.22, k * 0.08, AR(cor, a), 0);
    } else if (!strcmp(id, "pumpkin")) {
        ret(cx - k * 0.12, cy - k * 0.76, k * 0.24, k * 0.34, k * 0.08, AR(verde, a), 0);
        bola(cx - k * 0.30, cy + k * 0.08, k * 0.46, AR(esc, a));
        bola(cx + k * 0.30, cy + k * 0.08, k * 0.46, AR(esc, a));
        bola(cx,            cy + k * 0.08, k * 0.48, AR(cor, a));
        bola(cx - k * 0.10, cy - k * 0.05, k * 0.18, AR(cla, a));
    } else if (!strcmp(id, "pinetree")) {
        ret(cx - k * 0.14, cy + k * 0.34, k * 0.28, k * 0.42, k * 0.06, AR(0x7A5230, a), 0);
        GpPointF t1[3] = {{S(cx), S(cy - k * 0.78)}, {S(cx - k * 0.56), S(cy - k * 0.10)}, {S(cx + k * 0.56), S(cy - k * 0.10)}};
        GpPointF t2[3] = {{S(cx), S(cy - k * 0.42)}, {S(cx - k * 0.72), S(cy + k * 0.40)}, {S(cx + k * 0.72), S(cy + k * 0.40)}};
        v_poly(t2, 3, AR(esc, a), 0, 0);
        v_poly(t1, 3, AR(cor, a), 0, 0);
    } else if (!strcmp(id, "rose")) {
        v_linha(cx, cy + k * 0.20, cx, cy + k * 0.80, k * 0.15, AR(verde, a));
        GpPointF fl[3] = {{S(cx), S(cy + k * 0.55)}, {S(cx + k * 0.56), S(cy + k * 0.28)}, {S(cx + k * 0.26), S(cy + k * 0.64)}};
        v_poly(fl, 3, AR(verde, a), 0, 0);
        bola(cx, cy - k * 0.16, k * 0.50, AR(cor, a));
        aro(cx, cy - k * 0.18, k * 0.28, k * 0.12, AR(esc, a));
        bola(cx, cy - k * 0.18, k * 0.15, AR(cla, a));
    } else if (!strcmp(id, "mountaintop")) {
        GpPointF m1[3] = {{S(cx - k * 0.80), S(cy + k * 0.60)}, {S(cx - k * 0.14), S(cy - k * 0.66)}, {S(cx + k * 0.54), S(cy + k * 0.60)}};
        GpPointF m2[3] = {{S(cx - k * 0.10), S(cy + k * 0.60)}, {S(cx + k * 0.36), S(cy - k * 0.34)}, {S(cx + k * 0.82), S(cy + k * 0.60)}};
        GpPointF nv[3] = {{S(cx - k * 0.36), S(cy - k * 0.24)}, {S(cx - k * 0.14), S(cy - k * 0.66)}, {S(cx + k * 0.10), S(cy - k * 0.24)}};
        v_poly(m2, 3, AR(esc, a), 0, 0);
        v_poly(m1, 3, AR(cor, a), 0, 0);
        v_poly(nv, 3, AR(0xFFFFFF, a), 0, 0);
    } else if (!strcmp(id, "coconut")) {
        bola(cx, cy + k * 0.04, k * 0.62, AR(cor, a));
        bola(cx - k * 0.16, cy - k * 0.14, k * 0.10, AR(esc, a));
        bola(cx + k * 0.14, cy - k * 0.12, k * 0.10, AR(esc, a));
        bola(cx - k * 0.02, cy + k * 0.10, k * 0.10, AR(esc, a));
    } else { /* pepper */
        GpPointF pp[5] = {
            {S(cx - k * 0.26), S(cy - k * 0.44)}, {S(cx + k * 0.30), S(cy - k * 0.34)},
            {S(cx + k * 0.48), S(cy + k * 0.26)}, {S(cx + k * 0.04), S(cy + k * 0.74)},
            {S(cx - k * 0.36), S(cy + k * 0.12)},
        };
        v_poly(pp, 5, AR(cor, a), AR(esc, a), k * 0.10);
        v_linha(cx, cy - k * 0.40, cx + k * 0.22, cy - k * 0.72, k * 0.15, AR(verde, a));
    }
}

/* selo do campo: quadrado arredondado escuro no estilo da logo, com borda e ícone vetorial */
/* ícones oficiais (wiki do BSS): campos, coletáveis, bichos, itens. Recurso 6 (icones.bin).
 * O contorno teal da arte do jogo é trocado pela cor do tema (pinta_icones); o resto fica igual. */
typedef struct { char nome[32]; int w, h; const uint8_t *src; uint8_t *px; GpBitmap *bmp; } Icone;
static Icone icones[128];
static int nicones;

static GpBitmap *icone(const char *nome)
{
    for (int i = 0; i < nicones; i++)
        if (!strcmp(icones[i].nome, nome)) return icones[i].bmp;
    return NULL;
}

/* procura pelo nome do jogo ("Wealth Clock" -> "wealthclock"), com e sem "s" e "dispenser" no fim */
static GpBitmap *icone_nome(const char *utf8)
{
    char k[64];
    size_t j = 0;
    for (const char *c = utf8; *c && j + 1 < sizeof k; c++) {
        char ch = *c;
        if (ch >= 'A' && ch <= 'Z') ch += 32;
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) k[j++] = ch;
    }
    k[j] = 0;
    GpBitmap *b = icone(k);
    if (!b && j > 1 && k[j - 1] == 's') { k[j - 1] = 0; b = icone(k); k[j - 1] = 's'; }
    if (!b && j > 9 && !strcmp(k + j - 9, "dispenser")) { k[j - 9] = 0; b = icone(k); }
    return b;
}

static GpBitmap *icone_w(const wchar_t *nome)
{
    char u[96];
    WideCharToMultiByte(CP_UTF8, 0, nome, -1, u, sizeof u, NULL, NULL);
    return icone_nome(u);
}

static void desenha_imagem_alfa(GpBitmap *b, double x, double y, double w, double h, double alfa)
{
    if (!b) return;
    GdipSetInterpolationMode(G, InterpolationModeHighQualityBicubic);
    if (alfa >= 1) { GdipDrawImageRect(G, (GpImage *)b, S(x), S(y), S(w), S(h)); return; }
    UINT iw = 0, ih = 0;
    GdipGetImageWidth((GpImage *)b, &iw);
    GdipGetImageHeight((GpImage *)b, &ih);
    GpImageAttributes *ia;
    GdipCreateImageAttributes(&ia);
    ColorMatrix cm = {{{1,0,0,0,0}, {0,1,0,0,0}, {0,0,1,0,0}, {0,0,0,(float)alfa,0}, {0,0,0,0,1}}};
    GdipSetImageAttributesColorMatrix(ia, ColorAdjustTypeDefault, TRUE, &cm, NULL, ColorMatrixFlagsDefault);
    GdipDrawImageRectRect(G, (GpImage *)b, S(x), S(y), S(w), S(h), 0, 0, (float)iw, (float)ih, UnitPixel, ia, NULL, NULL);
    GdipDisposeImageAttributes(ia);
}

/* logo com o estado na cor do tema: anel e brilho suaves por fora (selecionado ou mouse em cima) */
static void logo_estado(GpBitmap *ic, double x, double y, double t, double alfa, double estado)
{
    if (estado > 0) {
        double cx = x + t / 2, cy = y + t / 2;
        bola(cx, cy, t / 2 + 6, AR(K_DESTAQUE, (int)(34 * estado)));
        aro(cx, cy, t / 2 + 3, 2, AR(K_DESTAQUE, (int)(210 * estado)));
    }
    if (estilo_novo) {
        float cx = S(x + t / 2), cy = S(y + t / 2);
        GdipTranslateWorldTransform(G, cx, cy, MatrixOrderPrepend);
        GdipRotateWorldTransform(G, -5, MatrixOrderPrepend);
        GdipTranslateWorldTransform(G, -cx, -cy, MatrixOrderPrepend);
        desenha_imagem_alfa(ic, x, y, t, t, alfa);
        GdipResetWorldTransform(G);
        return;
    }
    desenha_imagem_alfa(ic, x, y, t, t, alfa);
}

static void selo(double cx, double cy, double r, const InfoCampo *c, int destaque, int apagado)
{
    GpBitmap *ic = icone(c->arq);
    if (ic) {                                              /* ícone oficial: ele é a logo do campo */
        double t = r * 2.3;
        logo_estado(ic, cx - t / 2, cy - t / 2, t, apagado ? 0.4 : 1, destaque ? 1 : 0);
        return;
    }
    double tam = r * 1.92;
    unsigned cor = apagado ? K_APAGADO : c->cor;
    unsigned fundo = mix(K_ROSTO_FUNDO, cor, apagado ? 0.04 : 0.13);
    unsigned borda = destaque ? K_DESTAQUE : cor;
    ret(cx - tam / 2, cy - tam / 2, tam, tam, tam * 0.28,
        AR(fundo, apagado ? 150 : 255),
        AR(borda, destaque ? 255 : (apagado ? 75 : 195)));
    desenha_icone_campo(cx, cy, r, c, apagado);
}

static void botao_redondo(double x, double y, double d, const wchar_t *ico, int id, int arg, int cheio)
{
    double l = luz(id, arg), r = d / 2 - aperto(id, arg) * 1.5, cx = x + d / 2, cy = y + d / 2;
    if (estilo_novo) {
        if (cheio) adesivo_hex(cx, cy, r + 1.5, AR(mix(K_DESTAQUE, K_DEST_ESC, l), 255), 1.6, 2, 255);
        else adesivo_hex(cx, cy, r + 1.5, AR(mix(K_CARTAO2, K_BORDA, l), 255), 1.0, 1.5, (int)(60 + 140 * l));
    } else if (cheio) {
        if (l > 0) bola(cx, cy, r + 3 * l, AR(K_DESTAQUE, (int)(45 * l)));
        bola(cx, cy, r, AR(mix(K_DESTAQUE, K_DEST_ESC, l), 255));
        aro(cx, cy, r - 0.8, 1.2, AR(mix(K_DESTAQUE, 0xFFFFFF, 0.35), 140));
    } else {
        bola(cx, cy, r, AR(mix(K_CARTAO2, K_BORDA, l), 255));
        aro(cx, cy, r - 0.6, 1.2, AR(mix(K_BORDA, K_DESTAQUE, l), 255));
    }
    txt(f_ico_p, cheio ? DEST_TXT : mix(K_FRACO, K_TEXTO, l), x, y, d, d, ico, DT_CENTER | DT_VCENTER);
    alvo(x, y, d, d, id, arg);
}

static void interruptor(double x, double y, int on, int arg)
{
    double l = luz(A_CHAVE, arg), e = 1;
    if (chave_arg == arg) e = suave((GetTickCount64() - chave_t) / 150.0);   /* a bolinha desliza */
    double pos = on ? e : 1 - e;
    if (estilo_novo)
        adesivo_ret(x, y, 42, 24, 12, AR(mix(mix(K_CAMPO, K_BORDA, l), K_DESTAQUE, pos), 255), 1.6, 2, (int)(110 + 145 * pos));
    else
        ret(x, y, 42, 24, 12, AR(mix(mix(K_CAMPO, K_BORDA, l), K_DESTAQUE, pos), 255),
            AR(mix(mix(K_BORDA, K_DESTAQUE, l), mix(K_DESTAQUE, 0xFFFFFF, 0.30), pos), 255));
    double kx = x + 12 + 18 * pos;
    if (estilo_novo) {
        bola(kx, y + 13, 8.4, AR(0x000000, 60));
        bola(kx, y + 12, 8.2 + 0.7 * l, AR(pos > 0.5 ? 0xFFFFFF : mix(K_FRACO, 0xFFFFFF, 0.3), 255));
        aro(kx, y + 12, 8.2 + 0.7 * l, 1, AR(0x000000, 90));
        alvo(x, y, 42, 24, A_CHAVE, arg);
        return;
    }
    bola(kx, y + 12, 8.2 + 0.7 * l, AR(mix(K_FRACO, DEST_TXT, pos), 255));
    bola(kx - 2.0, y + 10.0, 2.2, AR(0xFFFFFF, (int)(40 + 50 * pos)));
    alvo(x, y, 42, 24, A_CHAVE, arg);
}

static void interruptor_off(double x, double y)
{
    ret(x, y, 42, 24, 12, AR(K_CAMPO, 255), AR(K_BORDA, 255));
    bola(x + 12, y + 12, 8, AR(K_APAGADO, 255));
}

/* caixa com valor e as setinhas ↑↓ do lado (a roda do mouse também muda) */
static void spinner(double x, double y, double w, const wchar_t *valor, int s)
{
    ret(x, y, w, 30, estilo_novo ? 10 : 7, AR(K_CAMPO, 255), AR(estilo_novo ? BORDA_N : K_BORDA, estilo_novo ? BORDA_N_A + 20 : 255));
    txt(f_txt, K_TEXTO, x + 10, y, w - 34, 30, valor, DT_VCENTER | DT_END_ELLIPSIS);
    alvo(x, y, w - 22, 30, A_RODA, s);
    linha(x + w - 22, y + 5, x + w - 22, y + 25, AR(K_BORDA, 255));
    for (int dir = 1; dir >= 0; dir--) {
        double by = dir ? y + 2 : y + 15;
        int h = sobre(A_PASSO, s * 2 + dir);
        if (h) ret(x + w - 20, by, 18, 13, 4, AR(K_BORDA, 255), 0);
        txt(f_ico_m, h ? K_TEXTO : K_FRACO, x + w - 20, by, 18, 13, dir ? L"\uE70E" : L"\uE70D", DT_CENTER | DT_VCENTER);
        alvo(x + w - 21, by, 20, 13, A_PASSO, s * 2 + dir);
    }
}

static void segmentado(double x, double y, double wseg, const wchar_t **rot, int n, int sel, int id, int desab_de)
{
    ret(x, y, wseg * n + 6, 30, estilo_novo ? 15 : 8, AR(K_CAMPO, 255), AR(estilo_novo ? BORDA_N : K_BORDA, estilo_novo ? BORDA_N_A + 20 : 255));
    for (int i = 0; i < n; i++) {
        double sx = x + 3 + i * wseg;
        int desab = desab_de >= 0 && i >= desab_de;
        if (i == sel && estilo_novo) adesivo_ret(sx, y + 3, wseg, 24, 12, AR(K_DESTAQUE, 255), 1.4, 2, 255);
        else if (i == sel) ret(sx, y + 3, wseg, 24, 6, AR(K_DESTAQUE, 255), 0);
        else if (!desab && sobre(id, i)) ret(sx, y + 3, wseg, 24, 6, AR(K_BORDA, 255), 0);
        txt(i == sel ? f_h2 : f_txt, i == sel ? DEST_TXT : (desab ? K_APAGADO : K_FRACO),
            sx, y, wseg, 30, rot[i], DT_CENTER | DT_VCENTER);
        if (!desab) alvo(sx, y, wseg, 30, id, i);
    }
}

static void caixa_texto(double x, double y, double w)  /* fundo das caixas nativas */
{
    ret(x, y, w, 30, estilo_novo ? 10 : 7, AR(K_CAMPO, 255), AR(estilo_novo ? BORDA_N : K_BORDA, estilo_novo ? BORDA_N_A + 20 : 255));
}

/* "?" redondo; a explicação aparece ao parar o mouse em cima */
static void ajuda(double x, double y, const wchar_t *t)
{
    int i = ndicas;
    int h = sobre(A_AJUDA, i);
    aro(x + 8, y + 8, 7.5, 1.2, AR(h ? K_DESTAQUE : K_APAGADO, 255));
    txt(f_mini_b, h ? K_DESTAQUE : K_FRACO, x, y, 16, 16, L"?", DT_CENTER | DT_VCENTER);
    alvo(x, y, 16, 16, A_AJUDA, i);
    dica(A_AJUDA, i, t);
}

static void rotulo(double x, double y, double h, const wchar_t *t, const wchar_t *expl)
{
    txt(f_txt, K_TEXTO, x, y, 400, h, t, DT_VCENTER);
    if (expl) ajuda(x + largura(f_txt, t) + 8, y + h / 2 - 8, expl);
}

static void seta(double cx, double cy, double graus, ARGB cor)
{
    double a = graus * M_PI / 180, dx = cos(a), dy = sin(a);
    GpPen *p;
    GdipCreatePen1(cor, S(1.7), UnitPixel, &p);
    GdipSetPenStartCap(p, LineCapRound);
    GdipSetPenEndCap(p, LineCapRound);
    float tx = S(cx + dx * 6), ty = S(cy + dy * 6);
    GdipDrawLine(G, p, S(cx - dx * 6), S(cy - dy * 6), tx, ty);
    for (int l = -1; l <= 1; l += 2) {
        double b = a + M_PI + l * 0.75;
        GdipDrawLine(G, p, tx, ty, tx + S(cos(b) * 5), ty + S(sin(b) * 5));
    }
    GdipDeletePen(p);
}

static void selo_breve(double x, double y)
{
    if (estilo_novo) adesivo_ret(x, y, 72, 20, 10, AR(mix(K_CARTAO2, K_AMARELO, 0.22), 255), 1.2, 1.5, 160);
    else ret(x, y, 72, 20, 10, AR(K_AMARELO, 34), AR(K_AMARELO, 110));
    txt(f_mini, K_AMARELO, x, y, 72, 20, L"em breve", DT_CENTER | DT_VCENTER);
}

/* ------------------------------------------------ prévia do padrão */
static void calcula_previa(const Viagem *v)
{
    char chave[700];
    snprintf(chave, sizeof chave, "%s|%s|%g|%d|%d|%d|%d", previa_forcada, v->padrao, v->tamanho, v->reps,
             v->inverter_fb, v->inverter_lr, v->canto);
    if (!strcmp(chave, previa_chave)) return;
    snprintf(previa_chave, sizeof previa_chave, "%s", chave);

    static Evento ev[20000];
    char arq[MAX_PATH];
    if (previa_forcada[0]) {
        snprintf(arq, sizeof arq, "%s", previa_forcada);
        char *h = strrchr(arq, '#');
        if (h) *h = 0;
    } else {
        snprintf(arq, sizeof arq, "%s\\padroes\\%s.lua", g_base, v->padrao);
    }
    g_seco = 1; g_tempo_sim = 0;
    g_grav = ev; g_ngrav = 0; g_maxgrav = 20000;
    g_viagem = v;
    script_uma_vez(arq);
    g_grav = NULL; g_seco = 0;
    previa_ms = g_tempo_sim;

    int w = 0, a = 0, s = 0, d = 0;
    double x = 0, y = 0, t = 0;
    ntrilha = 0;
    trilha[ntrilha++] = (GpPointF){0, 0};
    for (int i = 0; i < g_ngrav && ntrilha < 6000; i++) {
        double dt = ev[i].t - t, dx = d - a, dy = w - s, n = sqrt(dx * dx + dy * dy);
        if (n > 0 && dt > 0) {
            x += dx / n * dt; y += dy / n * dt;
            trilha[ntrilha++] = (GpPointF){(float)x, (float)y};
        }
        t = ev[i].t;
        int sc = ev[i].sc, on = ev[i].desce;
        if (sc == SC_W) w = on; else if (sc == SC_S) s = on;
        else if (sc == SC_A) a = on; else if (sc == SC_D) d = on;
    }
}

static void desenha_previa(double x, double y, double w, double h)
{
    if (ntrilha < 2) {
        txt(f_peq, K_FRACO, x, y, w, h, L"sem movimento pra mostrar", DT_CENTER | DT_VCENTER);
        return;
    }
    float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
    for (int i = 0; i < ntrilha; i++) {
        if (trilha[i].X < minx) minx = trilha[i].X;
        if (trilha[i].X > maxx) maxx = trilha[i].X;
        if (trilha[i].Y < miny) miny = trilha[i].Y;
        if (trilha[i].Y > maxy) maxy = trilha[i].Y;
    }
    double bw = maxx - minx, bh = maxy - miny;
    if (bw < 1) bw = 1;
    if (bh < 1) bh = 1;
    double esc = fmin((w - 24) / bw, (h - 24) / bh);
    double ox = x + (w - bw * esc) / 2, oy = y + (h - bh * esc) / 2;
    static GpPointF tela[6000];
    for (int i = 0; i < ntrilha; i++)
        tela[i] = (GpPointF){S(ox + (trilha[i].X - minx) * esc), S(oy + (maxy - trilha[i].Y) * esc)};
    GpPen *p;
    GdipCreatePen1(AR(K_DESTAQUE, 230), S(2), UnitPixel, &p);
    GdipSetPenLineJoin(p, LineJoinRound);
    GdipSetPenStartCap(p, LineCapRound);
    GdipSetPenEndCap(p, LineCapRound);
    GdipDrawLines(G, p, tela, ntrilha);
    GdipDeletePen(p);
    bola(tela[0].X / escala, tela[0].Y / escala, 5, AR(K_VERDE, 255));
    bola(tela[ntrilha - 1].X / escala, tela[ntrilha - 1].Y / escala, 4, AR(K_TEXTO, 255));
}

static void caixa_previa(const Viagem *v, double x, double y, double w, double h)
{
    if (!previa_forcada[0] && !strncmp(v->padrao, "AI Gather", 9)) {
        ret(x, y, w, h, 10, AR(K_CAMPO, 255), AR(K_BORDA, 255));
        secao_titulo(x + 14, y + 10, L"PRÉVIA DO PADRÃO");
        txt(f_ico_g, K_DESTAQUE, x, y + h / 2 - 40, w, 30, L"\uE7B3", DT_CENTER | DT_VCENTER);
        txt(f_h2, K_TEXTO, x, y + h / 2 - 8, w, 22, L"AI Gather", DT_CENTER | DT_VCENTER);
        txt(f_peq, K_FRACO, x + 12, y + h / 2 + 14, w - 24, 20, L"sem trilha fixa: anda atrás dos tokens que a AI vê", DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS);
        return;
    }
    calcula_previa(v);
    ret(x, y, w, h, 10, AR(K_CAMPO, 255), AR(K_BORDA, 255));
    secao_titulo(x + 14, y + 10, L"PRÉVIA DO PADRÃO");
    wchar_t s[64];
    swprintf(s, 64, L"≈ %.0f s por volta", previa_ms / 1000);
    txt(f_peq, K_FRACO, x + 14, y + 10, w - 28, 18, s, DT_VCENTER | DT_RIGHT);
    desenha_previa(x + 10, y + 34, w - 20, h - 42);
}

/* ------------------------------------------------ textos */
static void fmt_tempo(wchar_t *s, size_t n, int seg)
{
    if (seg < 0) seg = 0;
    if (seg >= 3600) swprintf(s, n, L"%d:%02d:%02d", seg / 3600, seg / 60 % 60, seg % 60);
    else swprintf(s, n, L"%02d:%02d", seg / 60, seg % 60);
}

/* segundos -> "30 s", "15 min", "1h", "1h30" */
static void fmt_int(wchar_t *s, size_t n, int seg)
{
    if (seg <= 0) swprintf(s, n, L"—");
    else if (seg < 60) swprintf(s, n, L"%d s", seg);
    else if (seg < 3600) swprintf(s, n, seg % 60 ? L"%dm%02d" : L"%d min", seg / 60, seg % 60);
    else if (seg % 3600 == 0) swprintf(s, n, L"%dh", seg / 3600);
    else swprintf(s, n, L"%dh%02d", seg / 3600, seg / 60 % 60);
}

static void fmt_num(wchar_t *s, size_t n, long long v)   /* 1234567 -> 1.234.567 */
{
    wchar_t t[32];
    swprintf(t, 32, L"%lld", v < 0 ? 0 : v);
    int len = (int)wcslen(t), k = 0;
    for (int i = 0; i < len && k + 2 < (int)n; i++) {
        if (i && (len - i) % 3 == 0) s[k++] = L'.';
        s[k++] = t[i];
    }
    s[k] = 0;
}

#define SEM_LIMITE 600                  /* minutos: o ∞ guarda o máximo (10 h) */
static const wchar_t *TAM_LONGO[] = {L"XS  (0,25×)", L"S  (0,5×)", L"M  (1×)", L"L  (1,5×)", L"XL  (2×)"};
static const double TAM_VAL[] = {0.25, 0.5, 1, 1.5, 2};
static int tam_idx(double t)
{
    for (int i = 0; i < 5; i++) if (fabs(t - TAM_VAL[i]) < 0.01) return i;
    return 2;
}

static const wchar_t *txt_girar(int g, wchar_t *s, size_t n)
{
    if (g == 0) swprintf(s, n, L"não gira");
    else swprintf(s, n, L"%d × %ls", abs(g), g > 0 ? L"direita" : L"esquerda");
    return s;
}

static void cartao(double x, double y, double w, double h, const wchar_t *titulo)
{
    if (estilo_novo) cartao_n(x, y, w, h, 14, K_CARTAO2, BORDA_N, BORDA_N_A);
    else ret(x, y, w, h, 12, AR(K_CARTAO2, 255), AR(K_BORDA, 255));
    if (titulo) secao_titulo(x + 16, y + 12, titulo);
}

static void nota(double x, double y, double w, const wchar_t *t)
{
    if (estilo_novo) cartao_n(x, y, w, 40, 14, mix(K_CARTAO, K_CARTAO2, 0.5), BORDA_N, BORDA_N_A);
    else ret(x, y, w, 40, 10, AR(K_CARTAO2, 150), AR(K_BORDA, 255));
    txt(f_ico_p, K_FRACO, x + 14, y, 20, 40, L"\uE946", DT_VCENTER);
    txt(f_peq, K_FRACO, x + 40, y, w - 52, 40, t, DT_VCENTER | DT_END_ELLIPSIS);
}

/* ------------------------------------------------ abas e trilho */
static const wchar_t *ABA_NOME[N_ABAS] = {L"Coleta", L"Coletáveis", L"Planters", L"Status", L"Ferramentas", L"Ajustes"};
static const wchar_t *ABA_ICO[N_ABAS] = {L"\uE7E6", L"\uE7B8", L"\uEC0A", L"\uE9D9", L"\uE90F", L"\uE713"};

static void desenha_abas(void)
{
    desenha_wordmark_colmeia(PAINEL_X + 68, 22, 124, 255);
    double x = PAINEL_X + 140;
    for (int i = 0; i < N_ABAS; i++) {
        double w = 14 + 16 + 8 + largura(aba == i ? f_aba_b : f_aba, ABA_NOME[i]) + 16;
        int sel = aba == i, h = sobre(A_ABA, i);
        if (estilo_novo) {
            if (sel) adesivo_ret(x, 7, w, 28, 14, AR(K_DESTAQUE, 255), 2.0, 3, 255);
            else if (luz(A_ABA, i) > 0) ret(x, 7, w, 28, 14, AR(K_CARTAO, (int)(200 * luz(A_ABA, i))), 0);
            txt(f_ico_p, sel ? DEST_TXT : (h ? K_TEXTO : K_FRACO), x + 14, 7, 16, 28, ABA_ICO[i], DT_CENTER | DT_VCENTER);
            txt(sel ? f_aba_n : f_aba, sel ? DEST_TXT : (h ? K_TEXTO : K_FRACO), x + 38, 7, w - 38, 28, ABA_NOME[i], DT_VCENTER);
            alvo(x, 6, w, ABA_H - 6, A_ABA, i);
            x += w + 2;
            continue;
        }
        if (sel) {
            ret_topo(x, 6, w, ABA_H - 6 + 2, 8, AR(K_CARTAO, 255));
            ret(x, ABA_H - 2, w, 14, 0, AR(K_CARTAO, 255), 0);   /* cola na borda do painel */
        } else if (luz(A_ABA, i) > 0) {
            ret_topo(x, 6, w, ABA_H - 6, 8, AR(K_CARTAO, (int)(120 * luz(A_ABA, i))));
        }
        txt(f_ico_p, sel ? K_DESTAQUE : (h ? K_TEXTO : K_FRACO), x + 14, 6, 16, ABA_H - 6, ABA_ICO[i], DT_CENTER | DT_VCENTER);
        txt(sel ? f_aba_b : f_aba, sel || h ? K_TEXTO : K_FRACO, x + 38, 6, w - 38, ABA_H - 6, ABA_NOME[i], DT_VCENTER);
        alvo(x, 6, w, ABA_H - 6, A_ABA, i);
        x += w + 2;
    }
    double cx = LARG - PAINEL_X - 15, cy = 22;
    int h = sobre(A_BUSCA, 0) || busca;
    bola(cx, cy, 14, AR(h ? K_DEST_ESC : K_DESTAQUE, 255));
    aro(cx, cy, 13.3, 1.2, AR(mix(K_DESTAQUE, 0xFFFFFF, 0.35), 140));
    aro(cx - 1.5, cy - 1.5, 4.8, 1.8, AR(DEST_TXT, 255));
    v_linha(cx + 2.0, cy + 2.0, cx + 6.2, cy + 6.2, 2.0, AR(DEST_TXT, 255));
    alvo(cx - 14, cy - 14, 28, 28, A_BUSCA, 0);
    dica(A_BUSCA, 0, L"Buscar uma opção");
}

typedef struct { const wchar_t *ico, *nome; } Trilho;

static void desenha_trilho(const Trilho *t, int n, int mais)
{
    linha(MX - 12, MY, MX - 12, MFIM, AR(K_BORDA, 255));
    for (int i = 0; i < n; i++) {
        double cx = PAINEL_X + 31, cy = MY + 18 + i * 46;
        int sel = sub[aba] == i;
        double l = luz(A_SUB, i);
        if (estilo_novo) {
            double rr = 20 - aperto(A_SUB, i) * 1.5;
            if (sel) adesivo_hex(cx, cy, rr, AR(K_DESTAQUE, 255), 2.0, 3, 255);
            else adesivo_hex(cx, cy, rr, AR(mix(K_CARTAO2, K_BORDA, l), 255), 1.2, 2, (int)(60 + 120 * l));
        } else {
            bola(cx, cy, 18 - aperto(A_SUB, i) * 1.5, AR(sel ? K_DESTAQUE : mix(K_CARTAO2, K_BORDA, l), 255));
            if (!sel) aro(cx, cy, 17.5, 1, AR(mix(K_BORDA, K_DESTAQUE, l * 0.7), 255));
        }
        txt(f_ico, sel ? DEST_TXT : mix(K_FRACO, K_TEXTO, l), cx - 18, cy - 18, 36, 36, t[i].ico, DT_CENTER | DT_VCENTER);
        alvo(cx - 18, cy - 18, 36, 36, A_SUB, i);
        dica(A_SUB, i, t[i].nome);
    }
    if (mais) {
        double cx = PAINEL_X + 31, cy = PAINEL_FIM - 34;
        double l = luz(A_MAIS, 0), r = 21 - aperto(A_MAIS, 0) * 2, b = 7.5 + 1.5 * l;
        if (l > 0) bola(cx, cy, r + 4 * l, AR(K_DESTAQUE, (int)(45 * l)));
        if (estilo_novo) adesivo_hex(cx, cy, r + 3, AR(mix(K_DESTAQUE, K_DEST_ESC, l), 255), 2.4, 4, 255);
        else {
            bola(cx, cy, r, AR(mix(K_DESTAQUE, K_DEST_ESC, l), 255));
            aro(cx, cy, r - 0.8, 1.4, AR(mix(K_DESTAQUE, 0xFFFFFF, 0.35), 150));
        }
        v_linha(cx - b, cy, cx + b, cy, 2.6, AR(DEST_TXT, 255));
        v_linha(cx, cy - b, cx, cy + b, 2.6, AR(DEST_TXT, 255));
        alvo(cx - 21, cy - 21, 42, 42, A_MAIS, 0);
        dica(A_MAIS, 0, L"Adicionar campo");
    }
}

/* ------------------------------------------------ barra de baixo */
static void bloco(double x, double y, double w, double h, const wchar_t *rot, double wrot)
{
    if (estilo_novo) cartao_n(x, y, w, h, 12, K_CARTAO, BORDA_N, BORDA_N_A);
    else ret(x, y, w, h, 10, AR(K_CARTAO, 255), AR(K_BORDA, 255));
    txt(estilo_novo ? f_aba_n : f_h2, K_TEXTO, x + 14, y, wrot, h, rot, DT_VCENTER);
    linha(x + wrot + 22, y + 10, x + wrot + 22, y + h - 10, AR(K_BORDA, 255));
}

/* tipo_ico: 0 = play, 1 = pause, 2 = stop */
static void botao_base(double x, double y, double w, int tipo_ico, const wchar_t *rot, const wchar_t *tecla, int id, int ativo)
{
    double l = ativo ? luz(id, 0) : 0, enc = aperto(id, 0) * 1.6;
    unsigned fundo = ativo ? mix(K_DESTAQUE, K_DEST_ESC, l) : mix(K_DESTAQUE, K_FUNDO, 0.62);
    unsigned borda = ativo ? mix(K_DESTAQUE, 0xFFFFFF, 0.30 + 0.15 * l) : K_BORDA;
    unsigned cor = ativo ? DEST_TXT : mix(DEST_TXT, K_FUNDO, 0.45);
    if (estilo_novo) {
        if (l > 0) adesivo_favo(x - 4, y - 3, w + 8, 48, AR(K_DESTAQUE, (int)(45 * l)), 0, 0, 0);
        adesivo_favo(x, y + enc, w, 42, AR(fundo, 255), ativo ? 2.2 : 1.2, ativo ? 4 - enc * 1.5 : 2, ativo ? 255 : 80);
    } else {
        if (l > 0) ret(x - 2, y - 2, w + 4, 46, 13, AR(K_DESTAQUE, (int)(50 * l)), 0);    /* brilho em volta */
        ret(x + enc, y + enc, w - 2 * enc, 42 - 2 * enc, 11, AR(fundo, 255), AR(borda, ativo ? 180 : 120));
    }
    double ix = x + (estilo_novo ? 28 : 22), iy = y + 21;
    if (tipo_ico == 0) {                     /* play anda um tiquinho pra frente */
        ix += 2.5 * l;
        GpPointF tri[3] = {{S(ix - 4.5), S(iy - 6.0)}, {S(ix + 6.0), S(iy)}, {S(ix - 4.5), S(iy + 6.0)}};
        v_poly(tri, 3, AR(cor, 255), 0, 0);
    } else if (tipo_ico == 1) {              /* pausa: as barras se afastam */
        ret(ix - 5.0 - 0.8 * l, iy - 5.5, 3.4, 11.0, 1.5, AR(cor, 255), 0);
        ret(ix + 1.6 + 0.8 * l, iy - 5.5, 3.4, 11.0, 1.5, AR(cor, 255), 0);
    } else {                                 /* parar: o quadrado arredonda */
        ret(ix - 5.2, iy - 5.2, 10.4, 10.4, 2.4 + 2.0 * l, AR(cor, 255), 0);
    }
    txt(estilo_novo ? f_aba_n : f_btn, cor, x + (estilo_novo ? 42 : 38), y, w - 74, 42, rot, DT_VCENTER);
    txt(f_peq, cor, x, y, w - (estilo_novo ? 20 : 12), 42, tecla, DT_VCENTER | DT_RIGHT);
    if (ativo) alvo(x, y, w, 42, id, 0);
}

static void desenha_base(void)
{
    int rod = macro_rodando();
    wchar_t s[160], fase[64];
    double sw = LARG - 2 * PAINEL_X;
    bloco(PAINEL_X, BASE1_Y, sw, 40, L"Status", 50);
    MultiByteToWideChar(CP_UTF8, 0, rod ? g_fase : "Pronto", -1, fase, 64);
    if (rod && cfg.ncampos > 0) {
        const InfoCampo *c = info(cfg.campos[g_viagem_idx % cfg.ncampos].campo);
        swprintf(s, 160, L"%ls: %ls", fase, c->nome);
    } else {
        wcscpy(s, fase);
    }
    int aviso = rod && mudou_rodando;
    txt(f_txt, rod ? (g_pausa ? K_AMARELO : K_TEXTO) : K_FRACO, PAINEL_X + 86, BASE1_Y, aviso ? sw - 302 : sw - 102, 40, s, DT_VCENTER | DT_END_ELLIPSIS);
    if (aviso) txt(f_peq, K_FRACO, PAINEL_X + sw - 212, BASE1_Y, 198, 40, L"mudanças valem na próxima viagem", DT_VCENTER | DT_RIGHT);

    botao_base(PAINEL_X, BASE2_Y, 132, 0, L"Iniciar", L"F1", A_INICIAR, !rod);
    botao_base(PAINEL_X + 138, BASE2_Y, 132, g_pausa ? 0 : 1, g_pausa ? L"Seguir" : L"Pausar", L"F2", A_PAUSAR, rod);
    botao_base(PAINEL_X + 276, BASE2_Y, 132, 2, L"Parar", L"F3", A_PARAR, rod);

    /* preset na segunda linha, no lugar da antiga "Conta" */
    double px = PAINEL_X + 416, pw = LARG - PAINEL_X - px;
    bloco(px, BASE2_Y, pw, 42, L"Preset", 50);
    wchar_t pn[64];
    preset_ativo(pn, 64);
    txt(f_txt, K_TEXTO, px + 86, BASE2_Y, pw - 160, 42, pn, DT_VCENTER | DT_END_ELLIPSIS);
    for (int d = 0; d < 2; d++) {
        double bx = px + pw - (d ? 34 : 62);
        int ok = npresets > 1, id = d ? A_PRESET_PROX : A_PRESET_ANT;
        double l = ok ? luz(id, 0) : 0;
        if (l > 0) ret(bx - 2, BASE2_Y + 9, 26, 24, 6, AR(K_BORDA, (int)(255 * l)), 0);
        txt(f_ico_p, ok ? mix(K_FRACO, K_TEXTO, l) : K_APAGADO, bx + (d ? 1.5 : -1.5) * l, BASE2_Y, 22, 42,
            d ? L"\uE76C" : L"\uE76B", DT_CENTER | DT_VCENTER);
        if (ok) alvo(bx - 2, BASE2_Y + 9, 26, 24, id, 0);
    }
    alvo(px, BASE2_Y, pw - 70, 42, A_SECAO, SEC_PRESETS);
    dica(A_SECAO, SEC_PRESETS, L"Gerenciar presets");
}

/* ------------------------------------------------ Coleta: lista e editor */
#define LIN_H 54
#define LIN_GAP 8
#define ED_H 318
static double lin_y[MAX_CAMPOS];
static int lin_vis[MAX_CAMPOS];
static double sl_x, sl_w;               /* slider da mochila */

static void layout_linhas(void)
{
    int ini = 0;
    if (editando >= 0) {
        int cabem = (int)((MFIM - MY - ED_H) / (LIN_H + LIN_GAP));
        ini = editando - cabem < 0 ? 0 : editando - cabem;
    }
    double y = MY;
    for (int i = 0; i < MAX_CAMPOS; i++) {
        lin_vis[i] = 0;
        if (i >= ed.ncampos || i < ini) continue;
        double h = i == editando ? ED_H : LIN_H;
        if (y + h > MFIM + 0.5) continue;
        lin_y[i] = y;
        lin_vis[i] = 1;
        y += h + LIN_GAP;
    }
}

static void alca(double x, double y, int i)     /* ⠿: arrasta pra reordenar */
{
    int h = sobre(A_ALCA, i) || arrasta_linha == i;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 2; c++)
            bola(x + 5 + c * 6, y + 9 + r * 6, 1.7, AR(h ? K_TEXTO : K_APAGADO, 255));
    alvo(x - 2, y, 20, 30, A_ALCA, i);
    dica(A_ALCA, i, L"Arraste pra mudar a ordem");
}

static void tempo_linha(const Viagem *v, int ativo, wchar_t *s, size_t n, double *fr)
{
    int resta = v->minutos * 60;
    *fr = -1;
    if (ativo && g_coleta_inicio_ms > 0) {
        double f = (agora_ms() - g_coleta_inicio_ms) / (v->minutos * 60000.0);
        *fr = f > 1 ? 1 : f;
        resta = (int)(v->minutos * 60 - (agora_ms() - g_coleta_inicio_ms) / 1000);
    }
    if (v->minutos >= SEM_LIMITE && *fr < 0) swprintf(s, n, L"∞");
    else fmt_tempo(s, n, resta);
}

static void desenha_linha(int i)
{
    const Viagem *v = &ed.campos[i];
    const InfoCampo *c = info(v->campo);
    double y = lin_y[i];
    int rod = macro_rodando(), ativo = rod && g_viagem_idx == i && i < cfg.ncampos;
    int h = sobre(A_EDITAR, i) || arrasta_linha == i;
    if (estilo_novo)
        cartao_n(MX, y, MW, LIN_H, 16, h ? mix(K_CARTAO2, K_BORDA, 0.6) : K_CARTAO2,
                 ativo || arrasta_linha == i ? K_DESTAQUE : BORDA_N, ativo || arrasta_linha == i ? 255 : BORDA_N_A);
    else
        ret(MX, y, MW, LIN_H, 12, AR(h ? K_BORDA : K_CARTAO2, 255), AR(ativo || arrasta_linha == i ? K_DESTAQUE : K_BORDA, 255));
    alvo(MX, y, MW, LIN_H, A_EDITAR, i);

    double cx = MX + 28, cy = y + LIN_H / 2, fr;
    wchar_t t[32], s[128], pad[64];
    tempo_linha(v, ativo, t, 32, &fr);
    arco(cx, cy, 14, 3.5, 0, 360, AR(K_CAMPO, 255));
    if (fr >= 0) arco(cx, cy, 14, 3.5, -90, 360 * fr, AR(K_DESTAQUE, 255));
    else if (ativo) arco(cx, cy, 14, 3.5, fmod(agora_ms() / 4, 360), 80, AR(K_DESTAQUE, 255));
    swprintf(s, 8, L"%d", i + 1);
    txt(f_peq, ativo ? K_TEXTO : K_FRACO, cx - 14, cy - 14, 28, 28, s, DT_CENTER | DT_VCENTER);

    MultiByteToWideChar(CP_UTF8, 0, v->padrao, -1, pad, 64);
    swprintf(s, 128, L"%ls - %ls", t, pad);
    txt(estilo_novo ? f_num_n : f_num, K_TEXTO, MX + 54, y, 300, LIN_H, s, DT_VCENTER | DT_END_ELLIPSIS);

    double dx = MX + MW;
    alca(dx - 28, y + 12, i);
    botao_redondo(dx - 66, y + 12, 30, L"\uE70F", A_EDITAR, i, 0);
    selo(dx - 104, cy, estilo_novo ? 24 : 21, c, 0, 0);
    txt(estilo_novo ? f_aba_n : f_h2, K_TEXTO, dx - 350, y, 210, LIN_H, c->nome, DT_VCENTER | DT_RIGHT);
}

static const int SPK_LOCAL[9] = {SPK_CIMA_ESQ, SPK_CIMA, SPK_CIMA_DIR, SPK_ESQ, SPK_CENTRO, SPK_DIR,
                                 SPK_BAIXO_ESQ, SPK_BAIXO, SPK_BAIXO_DIR};
static const wchar_t *SPK_NOME[] = {
    [SPK_CENTRO] = L"no centro do campo", [SPK_CIMA] = L"em cima", [SPK_BAIXO] = L"embaixo",
    [SPK_ESQ] = L"à esquerda", [SPK_DIR] = L"à direita", [SPK_CIMA_ESQ] = L"em cima, à esquerda",
    [SPK_CIMA_DIR] = L"em cima, à direita", [SPK_BAIXO_ESQ] = L"embaixo, à esquerda", [SPK_BAIXO_DIR] = L"embaixo, à direita",
};

static void desenha_editor(int i)
{
    Viagem *v = &ed.campos[i];
    const InfoCampo *c = info(v->campo);
    double y0 = lin_y[i], dx = MX + MW;
    wchar_t s[64];
    if (estilo_novo) cartao_n(MX, y0, MW, ED_H, 16, K_CARTAO2, K_DESTAQUE, 230);
    else ret(MX, y0, MW, ED_H, 12, AR(K_CARTAO2, 255), AR(K_DESTAQUE, 200));

    /* cabeçalho = a própria linha */
    double hy = y0 + 12;
    if (v->minutos >= SEM_LIMITE) wcscpy(s, L"∞");
    else swprintf(s, 64, L"%02d:%02d:00", v->minutos / 60, v->minutos % 60);
    spinner(MX + 14, hy, 108, s, S_MINUTOS);
    {
        int on = v->minutos >= SEM_LIMITE, h = sobre(A_INFINITO, 0);
        bola(MX + 145, hy + 15, 15, AR(on ? K_DESTAQUE : (h ? K_BORDA : K_CAMPO), 255));
        if (!on) aro(MX + 145, hy + 15, 14.5, 1, AR(K_BORDA, 255));
        txt(f_h2, on ? DEST_TXT : K_FRACO, MX + 130, hy - 1, 30, 30, L"∞", DT_CENTER | DT_VCENTER);
        alvo(MX + 130, hy, 30, 30, A_INFINITO, 0);
        dica(A_INFINITO, 0, L"Sem limite de tempo: volta só pela mochila");
    }
    caixa_texto(MX + 170, hy, 200);                   /* combo nativo por cima */
    botao_redondo(MX + 378, hy, 30, L"\uE8B5", A_IMPORTAR, 0, 0);
    dica(A_IMPORTAR, 0, L"Importar padrão (.lua, ou .ahk do Natro)");
    botao_redondo(MX + 414, hy, 30, L"\uE710", A_IR_PADROES, 0, 0);
    dica(A_IR_PADROES, 0, L"Criar um padrão novo");
    alca(dx - 28, hy, i);
    botao_redondo(dx - 66, hy, 30, L"\uE73E", A_CONCLUIDO, 0, 1);
    dica(A_CONCLUIDO, 0, L"Concluído");
    botao_redondo(dx - 102, hy, 30, L"\uE74D", A_APAGAR, i, 0);
    dica(A_APAGAR, i, L"Tirar este campo da rotação");
    selo(dx - 140, hy + 15, 21, c, sobre(A_TROCAR, 0), 0);
    alvo(dx - 162, hy - 6, 44, 42, A_TROCAR, 0);
    dica(A_TROCAR, 0, L"Trocar campo");
    txt(f_h2, K_TEXTO, dx - 380, y0, 210, LIN_H, c->nome, DT_VCENTER | DT_RIGHT);
    linha(MX + 12, y0 + LIN_H, dx - 12, y0 + LIN_H, AR(K_BORDA, 255));

    /* mochila e retorno */
    double ry = y0 + 66;
    rotulo(MX + 16, ry, 30, L"Mochila máxima", L"Volta pra hive quando a mochila passar disso.");
    swprintf(s, 64, L"%d%%", v->mochila);
    txt(f_h2, K_TEXTO, MX + 164, ry, 44, 30, s, DT_VCENTER | DT_RIGHT);
    sl_x = MX + 222; sl_w = 180;
    ret(sl_x, ry + 12, sl_w, 6, 3, AR(K_CAMPO, 255), AR(K_BORDA, 255));
    ret(sl_x, ry + 12, sl_w * v->mochila / 100.0, 6, 3, AR(K_DESTAQUE, 255), 0);
    bola(sl_x + sl_w * v->mochila / 100.0, ry + 15, 8, AR(K_DESTAQUE, 255));
    bola(sl_x + sl_w * v->mochila / 100.0, ry + 15, 3.5, AR(DEST_TXT, 255));
    alvo(sl_x - 8, ry, sl_w + 16, 30, A_SLIDER, 0);
    rotulo(MX + 432, ry, 30, L"Retorno", L"Como volta pra hive: andando (o reset chega depois).");
    ret(MX + 516, ry, 34, 30, 8, AR(K_DESTAQUE, 255), 0);
    txt(f_ico_p, DEST_TXT, MX + 516, ry, 34, 30, L"\uE805", DT_CENTER | DT_VCENTER);
    ret(MX + 554, ry, 34, 30, 8, AR(K_CAMPO, 255), AR(K_BORDA, 255));
    txt(f_ico_p, K_APAGADO, MX + 554, ry, 34, 30, L"\uE72C", DT_CENTER | DT_VCENTER);
    alvo(MX + 554, ry, 34, 30, A_ENFEITE, 1);
    dica(A_ENFEITE, 1, L"Reset: em breve");

    /* abas do editor */
    static const wchar_t *abas[] = {L"Tamanho", L"Sprinkler", L"Misc"};
    segmentado(MX + 16, y0 + 110, 92, abas, 3, ed_aba, A_ED_TAB, -1);
    double cy = y0 + 154;
    if (ed_aba == 0) {
        rotulo(MX + 16, cy, 30, L"Tamanho", L"Multiplica o tamanho do padrão: XS 0,25× até XL 2×.");
        spinner(MX + 190, cy, 140, TAM_LONGO[tam_idx(v->tamanho)], S_TAMANHO);
        rotulo(MX + 16, cy + 42, 30, L"Repetições", L"Quantas vezes o padrão roda seguido.");
        swprintf(s, 64, L"%d", v->reps);
        spinner(MX + 190, cy + 42, 140, s, S_REPS);
        rotulo(MX + 16, cy + 84, 30, L"Girar câmera", L"Gira a câmera ao chegar no campo (teclas , e .).");
        spinner(MX + 190, cy + 84, 140, txt_girar(v->girar, s, 64), S_GIRAR);
    } else if (ed_aba == 1) {
        /* direcional 3x3: onde pôr o sprinkler no campo; o círculo do meio é o centro */
        static const double angulo[9] = {225, 270, 315, 180, 0, 0, 135, 90, 45};
        for (int k = 0; k < 9; k++) {
            int r = k / 3, cc = k % 3;
            double bx = MX + 16 + cc * 36, by = cy + r * 36 - 6;
            int sel = v->sprinkler_local == SPK_LOCAL[k], h = sobre(A_SPK_LOCAL, k);
            ret(bx, by, 32, 32, 8, AR(sel ? K_DESTAQUE : (h ? K_BORDA : K_CAMPO), 255), AR(sel ? K_DESTAQUE : K_BORDA, 255));
            if (k == 4) aro(bx + 16, by + 16, 7, 2, AR(sel ? DEST_TXT : K_TEXTO, 255));
            else seta(bx + 16, by + 16, angulo[k], AR(sel ? DEST_TXT : K_TEXTO, 255));
            alvo(bx, by, 32, 32, A_SPK_LOCAL, k);
        }
        int lk = v->sprinkler_local >= 0 && v->sprinkler_local <= SPK_BAIXO_DIR ? v->sprinkler_local : 0;
        txt(f_h2, K_TEXTO, MX + 136, cy - 4, 250, 22, L"Sprinkler", DT_VCENTER);
        txt(f_peq, ed.sprinkler_tipo == SPK_NENHUM ? K_AMARELO : K_FRACO, MX + 136, cy + 16, 260, 18,
            ed.sprinkler_tipo == SPK_NENHUM ? L"sem sprinkler: escolha o tipo em Opções" : SPK_NOME[lk], DT_VCENTER);
        rotulo(MX + 136, cy + 44, 30, L"Distância", L"Do centro do campo até o lugar do sprinkler (1 a 10).");
        swprintf(s, 64, L"%d", v->sprinkler_dist);
        spinner(MX + 250, cy + 44, 90, s, S_SPK_DIST);
        botao_redondo(MX + 412, cy - 6, 30, L"\uE7A7", A_PASSO, S_GIRAR * 2 + 0, 0);
        botao_redondo(MX + 412, cy + 32, 30, L"\uE7AD", A_PASSO, S_GIRAR * 2 + 1, 0);
        dica(A_PASSO, S_GIRAR * 2, L"Girar câmera pra esquerda");
        dica(A_PASSO, S_GIRAR * 2 + 1, L"Girar câmera pra direita");
        txt(f_peq, K_FRACO, MX + 392, cy + 66, 70, 30, txt_girar(v->girar, s, 64), DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS);
    } else {
        static const wchar_t *nomes[] = {L"Inverter frente/trás", L"Inverter esquerda/direita", L"Virado pro canto"};
        static const wchar_t *expl[] = {L"Troca W e S no padrão.", L"Troca A e D no padrão.", L"Padrão feito de frente pro canto do campo."};
        int vals[] = {v->inverter_fb, v->inverter_lr, v->canto};
        for (int k = 0; k < 3; k++) {
            rotulo(MX + 16, cy + k * 42, 30, nomes[k], expl[k]);
            interruptor(MX + 400, cy + k * 42 + 3, vals[k], k);
        }
    }
    caixa_previa(v, MX + 466, y0 + 66 + 44, MW - 466 - 14, ED_H - 110 - 14);
}

static void desenha_campos(void)
{
    layout_linhas();
    if (!ed.ncampos) {
        tracejado(MX, MY, MW, 120, 12, AR(K_BORDA, 255));
        txt(f_txt, K_FRACO, MX, MY, MW, 120, L"Nenhum campo. Clique no + pra adicionar.", DT_CENTER | DT_VCENTER);
        return;
    }
    for (int i = 0; i < ed.ncampos; i++) {
        if (!lin_vis[i]) continue;
        if (i == editando) desenha_editor(i); else desenha_linha(i);
    }
}

static void desenha_ordem(void)
{
    secao_titulo(MX, MY, L"ORDEM DA ROTAÇÃO");
    txt(f_peq, K_FRACO, MX, MY, MW, 18, L"cada viagem vai pro próximo campo da lista", DT_VCENTER | DT_RIGHT);
    for (int i = 0; i < ed.ncampos; i++) {
        double y = MY + 28 + i * 52;
        const InfoCampo *c = info(ed.campos[i].campo);
        if (estilo_novo) cartao_n(MX, y, MW, 44, 14, K_CARTAO2, BORDA_N, BORDA_N_A);
        else ret(MX, y, MW, 44, 10, AR(K_CARTAO2, 255), AR(K_BORDA, 255));
        bola(MX + 24, y + 22, 12, AR(K_DESTAQUE, 255));
        wchar_t s[8];
        swprintf(s, 8, L"%d", i + 1);
        txt(f_h2, DEST_TXT, MX + 12, y + 10, 24, 24, s, DT_CENTER | DT_VCENTER);
        selo(MX + 64, y + 22, 16, c, 0, 0);
        txt(f_h2, K_TEXTO, MX + 90, y, 300, 44, c->nome, DT_VCENTER);
        if (i > 0) botao_redondo(MX + MW - 78, y + 8, 28, L"\uE70E", A_SUBIR, i, 0);
        if (i < ed.ncampos - 1) botao_redondo(MX + MW - 42, y + 8, 28, L"\uE70D", A_DESCER, i, 0);
    }
    nota(MX, MFIM - 40, MW, L"Também dá pra reordenar arrastando os pontinhos ⠿ na lista de campos.");
}

static void desenha_opcoes(void)
{
    secao_titulo(MX, MY, L"OPÇÕES DA COLETA");
    double y = MY + 30;
    cartao(MX, y, MW, 280, NULL);
    for (int k = 1; k < 5; k++) linha(MX + 16, y + k * 54 + 2, MX + MW - 16, y + k * 54 + 2, AR(K_BORDA, 255));
    static const wchar_t *met[] = {L"Andando", L"Canhão"};
    rotulo(MX + 16, y + 14, 30, L"Ir pros campos", L"Andando pelas rotas ou pelo Red Cannon (mais rápido nos campos de cima).");
    segmentado(MX + MW - 16 - 206, y + 14, 100, met, 2, !_stricmp(ed.metodo, "cannon"), A_METODO, -1);
    rotulo(MX + 16, y + 68, 30, L"Movespeed", L"Velocidade sem buffs, como aparece na aba Stats do jogo.");
    caixa_texto(MX + MW - 16 - 140, y + 68, 140);
    rotulo(MX + 16, y + 122, 30, L"Conversão máxima", L"Tempo limite convertendo o pólen na hive.");
    wchar_t s[32];
    swprintf(s, 32, L"%d s", ed.max_conversao_s);
    spinner(MX + MW - 16 - 140, y + 122, 140, s, S_CONVERSAO);
    static const wchar_t *tipos[] = {L"Nenhum", L"Basic", L"Silver", L"Golden", L"Diamond", L"Supreme"};
    rotulo(MX + 16, y + 176, 30, L"Sprinkler", L"O sprinkler que você tem. O lugar no campo fica no editor de cada campo (aba Sprinkler).");
    int tp = ed.sprinkler_tipo < 0 || ed.sprinkler_tipo > SPK_SUPREME ? 0 : ed.sprinkler_tipo;
    segmentado(MX + MW - 16 - (6 * 78 + 6), y + 176, 78, tipos, 6, tp, A_SPK_TIPO, -1);
    rotulo(MX + 16, y + 230, 30, L"Tecla do sprinkler", L"Slot da hotbar onde está o sprinkler (1 a 7).");
    swprintf(s, 32, L"%d", ed.sprinkler_slot);
    spinner(MX + MW - 16 - 140, y + 230, 140, s, S_SPK_SLOT);
}

static void desenha_seletor(void)
{
    GpSolidFill *b;
    GdipCreateSolidFill(AR(0x000000, 120), &b);
    GdipFillRectangle(G, (GpBrush *)b, 0, 0, S(LARG), S(ALT));
    GdipDeleteBrush((GpBrush *)b);
    alvo(0, 0, LARG, ALT, A_FECHA_POP, 0);

    double w = 560, h = 62 + 5 * 74, x = MX + (MW - w) / 2, y = 50;
    ret(x + 2, y + 4, w, h, 14, AR(0x000000, 60), 0);
    if (estilo_novo) adesivo_ret(x, y, w, h, 18, AR(K_CARTAO, 255), 2.0, 0, 200);
    else ret(x, y, w, h, 14, AR(K_CARTAO, 255), AR(K_BORDA, 255));
    alvo(x, y, w, h, A_NADA, 0);
    wchar_t titulo[48];
    if (seletor == 3) swprintf(titulo, 48, L"Campo do planter %d", planter_sel + 1);
    else wcscpy(titulo, seletor == 1 ? L"Adicionar campo" : L"Trocar campo");
    txt(f_h2, K_TEXTO, x + 20, y + 12, 300, 30, titulo, DT_VCENTER);
    botao_redondo(x + w - 44, y + 12, 28, L"\uE711", A_FECHA_POP, 1, 0);

    const char *atual = seletor == 2 && editando >= 0 ? ed.campos[editando].campo
                      : seletor == 3 ? ed.extras.planter[planter_sel].campo : "";
    for (int z = 0; z < 5; z++) {
        double zy = y + 54 + z * 74;
        if (z) linha(x + 16, zy - 4, x + w - 16, zy - 4, AR(K_BORDA, 255));
        txt(f_peq, K_FRACO, x + 20, zy, 110, 66, ZONAS[z], DT_VCENTER);
        int n = 0;
        for (int i = 0; i < NCAMPOS; i++) {
            if (CAMPOS[i].zona != z) continue;
            double tx = x + 130 + n++ * 84;
            int hv = sobre(A_ESCOLHE, i), sel = !_stricmp(CAMPOS[i].arq, atual);
            if (hv) ret(tx, zy, 80, 66, 10, AR(K_CARTAO2, 255), 0);
            selo(tx + 40, zy + 24, 21, &CAMPOS[i], sel || hv, 0);
            txt(f_mini, hv || sel ? K_TEXTO : K_FRACO, tx - 4, zy + 48, 88, 16, CAMPOS[i].nome, DT_CENTER | DT_VCENTER);
            alvo(tx, zy, 80, 66, A_ESCOLHE, i);
        }
    }
}

/* ------------------------------------------------ Coletáveis (Coletáveis, Boost, Caça, Quests) */
typedef struct { const wchar_t *nome, *sub, *ico; unsigned cor; } Card;

static void cartao_func(double x, double y, double w, double h, const Card *c, int *liga, int arg)
{
    int on = liga && *liga, hv = liga && sobre(A_CHAVE, arg);
    if (estilo_novo) cartao_n(x, y, w, h, 14, hv ? mix(K_CARTAO2, K_BORDA, 0.6) : K_CARTAO2, on ? K_DESTAQUE : BORDA_N, on ? 255 : BORDA_N_A);
    else ret(x, y, w, h, 12, AR(hv ? K_BORDA : K_CARTAO2, 255), AR(on ? K_DESTAQUE : K_BORDA, on ? 200 : 255));
    double t = estilo_novo ? 42 : 38, ty = y + (h - t) / 2;
    GpBitmap *ic = icone_w(c->nome);
    if (ic) logo_estado(ic, x + 10, ty - 2, t + 4, liga ? 1 : 0.45, liga ? luz(A_CHAVE, arg) : 0);
    else {
        ret(x + 12, ty, t, t, 10, AR(c->cor, liga ? 40 : 20), AR(c->cor, liga ? 110 : 55));
        txt(f_emoji_p, liga ? c->cor : K_APAGADO, x + 12, ty, t, t, c->ico, DT_CENTER | DT_VCENTER);
    }
    txt(estilo_novo ? f_aba_n : f_h2, liga ? K_TEXTO : K_FRACO, x + 62, y + h / 2 - 20, w - 122, 20, c->nome, DT_VCENTER | DT_END_ELLIPSIS);
    txt(f_peq, liga ? K_FRACO : K_APAGADO, x + 60, y + h / 2, w - 120, 18, c->sub, DT_VCENTER | DT_END_ELLIPSIS);
    if (liga) {
        alvo(x, y, w, h, A_CHAVE, arg);
        interruptor(x + w - 54, y + (h - 24) / 2, *liga, arg);
    } else {
        interruptor_off(x + w - 54, y + (h - 24) / 2);
    }
}

static double grade(double x0, double w0, double y, const Card *c, int n, int cols, double h, int *liga, int arg0)
{
    double w = (w0 - 10 * (cols - 1)) / cols;
    for (int i = 0; i < n; i++)
        cartao_func(x0 + (i % cols) * (w + 10), y + (i / cols) * (h + 8), w, h, &c[i],
                    liga ? &liga[i] : NULL, arg0 + i);
    return y + ((n + cols - 1) / cols) * (h + 8);
}

static void cabecalho(double x, double w, double y, const wchar_t *titulo, const wchar_t *expl, int breve)
{
    secao_titulo(x, y, titulo);
    double fim = x + w;
    if (breve) { selo_breve(fim - 72, y - 1); fim -= 82; }
    if (expl) txt(f_peq, K_FRACO, x, y, fim - x, 18, expl, DT_VCENTER | DT_RIGHT);
}

static const Card COLETAVEIS[EX_PRIMEIRO_BOOST] = {
    [EX_CLOCK]         = {L"Wealth Clock",          L"a cada 1h",  L"⏰",     0xF2C531},
    [EX_HONEYDIS]      = {L"Honey Dispenser",       L"a cada 1h",  L"\U0001F36F", 0xF2B33D},
    [EX_TREATDIS]      = {L"Treat Dispenser",       L"a cada 1h",  L"\U0001F36A", 0xD9A066},
    [EX_BLUEBERRYDIS]  = {L"Blueberry Dispenser",   L"a cada 4h",  L"\U0001FAD0", 0x5A8EF0},
    [EX_STRAWBERRYDIS] = {L"Strawberry Dispenser",  L"a cada 4h",  L"\U0001F353", 0xE8414F},
    [EX_COCONUTDIS]    = {L"Coconut Dispenser",     L"a cada 4h",  L"\U0001F965", 0xB08A63},
    [EX_GLUEDIS]       = {L"Glue Dispenser",        L"a cada 22h", L"\U0001F9F4", 0xB58CE8},
    [EX_ROYALJELLYDIS] = {L"Royal Jelly Dispenser", L"a cada 22h", L"\U0001F48E", 0xD873E8},
    [EX_ANTPASS]       = {L"Ant Pass Dispenser",    L"a cada 2h",  L"\U0001F41C", 0xE0533F},
    [EX_ROBOPASS]      = {L"Robo Pass Dispenser",   L"a cada 22h", L"\U0001F916", 0xA9C2D3},
};

static void desenha_coletaveis(void)
{
    cabecalho(MX, MW, MY, L"DISPENSERS E COLETÁVEIS", L"ligue os que você já liberou no jogo", 0);
    double y = grade(MX, MW, MY + 26, COLETAVEIS, EX_PRIMEIRO_BOOST, 2, 54, ed.extras.tarefa, T_TAREFA);
    nota(MX, y + 2, MW, L"Depois de converter na hive, o macro busca cada um que já venceu o tempo, na ordem do Natro.");
}

static const Card BOOSTERS[3] = {
    {L"Blue Field Booster",   L"a cada 45 min", L"", 0x5A8EF0},
    {L"Red Field Booster",    L"a cada 45 min", L"", 0xE8414F},
    {L"Mountain Top Booster", L"a cada 45 min", L"", 0xA9C2D3},
};
static const wchar_t *QUANDO_ROT[] = {L"Sempre", L"Coletando", L"Na hive"};

/* um slot ligado na hotbar e também num item (glitter/micro/enzimas) é apertado duas vezes */
static const wchar_t *item_no_slot(int slot)
{
    if (slot <= 0) return NULL;
    if (ed.extras.glitter.slot == slot) return L"Glitter";
    if (ed.extras.micro.slot == slot) return L"Micro-Converter";
    if (ed.extras.enzimas.slot == slot) return L"Enzymes";
    return NULL;
}

static void desenha_hotbar(void)
{
    wchar_t s[64];
    double wl = MW;
    cartao(MX, MY, wl, MFIM - MY, L"HOTBAR");
    ajuda(MX + 82, MY + 13, L"Aperta a tecla do slot de tempos em tempos. O chip escolhe quando: sempre, só coletando ou só na hive.");
    for (int i = 0; i < EXTRAS_SLOTS; i++) {
        HotbarSlot *hb = &ed.extras.hotbar[i];
        double y = MY + 40 + i * 54;
        if (i) linha(MX + 14, y - 6, MX + wl - 14, y - 6, AR(K_BORDA, 255));
        ret(MX + 14, y + 7, 28, 28, 8, AR(hb->ligado ? K_DESTAQUE : K_CAMPO, 255), hb->ligado ? 0 : AR(K_BORDA, 255));
        swprintf(s, 64, L"%d", i + 1);
        txt(f_h2, hb->ligado ? DEST_TXT : K_FRACO, MX + 14, y + 7, 28, 28, s, DT_CENTER | DT_VCENTER);
        int q = hb->quando < 0 || hb->quando > 2 ? 0 : hb->quando, hq = sobre(A_QUANDO, i);
        ret(MX + 52, y + 8, 92, 26, 13, AR(hq ? K_BORDA : K_CAMPO, 255), AR(K_BORDA, 255));
        txt(f_peq, hq ? K_TEXTO : K_FRACO, MX + 52, y + 8, 92, 26, QUANDO_ROT[q], DT_CENTER | DT_VCENTER);
        alvo(MX + 52, y + 8, 92, 26, A_QUANDO, i);
        fmt_int(s, 64, hb->intervalo_s);
        spinner(MX + 154, y + 6, 120, s, S_HB_INT + i);
        const wchar_t *dup = hb->ligado ? item_no_slot(i + 1) : NULL;
        if (dup) {
            static wchar_t avisos[EXTRAS_SLOTS][120];
            swprintf(avisos[i], 120, L"A tecla %d também está no %ls: ela vai ser apertada duas vezes. Desligue uma das duas.", i + 1, dup);
            int ha = sobre(A_ENFEITE, 10 + i);
            bola(MX + 296, y + 21, 11, AR(K_AMARELO, ha ? 70 : 40));
            txt(f_ico_p, K_AMARELO, MX + 285, y + 10, 22, 22, L"\uE7BA", DT_CENTER | DT_VCENTER);
            alvo(MX + 285, y + 10, 22, 22, A_ENFEITE, 10 + i);
            dica(A_ENFEITE, 10 + i, avisos[i]);
            ret(MX + 14, y + 7, 28, 28, 8, 0, AR(K_AMARELO, 255));
        }
        interruptor(MX + wl - 14 - 42, y + 9, hb->ligado, T_HOTBAR + i);
    }
}

/* ------------------------------------------------ Boost (boosters, boost chaser, Auto Field Boost, itens) */
static void linha_rot(double x, double y, double w, const wchar_t *rot, const wchar_t *expl)
{
    rotulo(x, y, 30, rot, expl);
    (void)w;
}

static void desenha_boost(void)
{
    wchar_t s[64];
    double w = (MW - 12) / 2.0, xl = MX, xr = MX + w + 12;

    cartao(xl, MY, w, 236, L"FIELD BOOSTERS");
    for (int j = 0; j < 3; j++) {
        double y = MY + 36 + j * 38;
        int k = EX_PRIMEIRO_BOOST + j, on = ed.extras.tarefa[k];
        GpBitmap *ib = icone_w(BOOSTERS[j].nome);
        if (ib) desenha_imagem_alfa(ib, xl + 12, y + 3, 24, 24, on ? 1 : 0.5);
        else bola(xl + 22, y + 15, 6, AR(BOOSTERS[j].cor, on ? 255 : 110));
        txt(f_txt, on ? K_TEXTO : K_FRACO, xl + 44, y, 180, 30, BOOSTERS[j].nome, DT_VCENTER);
        txt(f_peq, K_FRACO, xl + 220, y, w - 220 - 66, 30, L"45 min", DT_VCENTER | DT_RIGHT);
        interruptor(xl + w - 16 - 42, y + 3, on, T_TAREFA + k);
    }
    linha(xl + 14, MY + 152, xl + w - 14, MY + 152, AR(K_BORDA, 255));
    linha_rot(xl + 16, MY + 158, w, L"Espaço entre boosters", L"Tempo mínimo entre um booster e outro.");
    swprintf(s, 64, L"%d min", ed.extras.boost_espaco_min);
    spinner(xl + w - 16 - 110, MY + 158, 110, s, S_BOOST_ESPACO);
    linha_rot(xl + 16, MY + 196, w, L"Boost chaser", L"Depois do booster, coleta 15 min no campo que ganhou o boost.");
    interruptor(xl + w - 16 - 42, MY + 199, ed.extras.boost_chaser, T_CHASER);

    double y0 = MY + 246;
    cartao(xl, y0, w, MFIM - y0, L"ITENS DURANTE A COLETA");
    txt(f_mini, K_FRACO, xl + w - 16 - 104 - 8 - 70, y0 + 12, 70, 18, L"TECLA", DT_CENTER | DT_VCENTER);
    txt(f_mini, K_FRACO, xl + w - 16 - 104, y0 + 12, 104, 18, L"A CADA", DT_CENTER | DT_VCENTER);
    static const wchar_t *nomes[] = {L"Glitter", L"Micro-Converter", L"Enzymes"};
    ItemTempo *it[] = {&ed.extras.glitter, &ed.extras.micro, &ed.extras.enzimas};
    for (int j = 0; j < 3; j++) {
        double y = y0 + 34 + j * 46;
        if (j) linha(xl + 14, y - 4, xl + w - 14, y - 4, AR(K_BORDA, 255));
        GpBitmap *ii = icone_w(nomes[j]);
        if (ii) desenha_imagem_alfa(ii, xl + w - 16 - 104 - 8 - 70 - 34, y + 6, 26, 26, it[j]->slot ? 1 : 0.5);
        txt(f_h2, it[j]->slot ? K_TEXTO : K_FRACO, xl + 16, y, 120, 22, nomes[j], DT_VCENTER | DT_END_ELLIPSIS);
        int dup = it[j]->slot > 0 && ed.extras.hotbar[it[j]->slot - 1].ligado;
        txt(f_peq, dup ? K_AMARELO : K_FRACO, xl + 16, y + 20, 140, 18,
            dup ? L"também na hotbar!" : it[j]->slot ? L"ligado" : L"desligado", DT_VCENTER);
        if (it[j]->slot) swprintf(s, 64, L"%d", it[j]->slot); else wcscpy(s, L"—");
        spinner(xl + w - 16 - 104 - 8 - 70, y + 5, 70, s, S_IT_SLOT + j);
        fmt_int(s, 64, it[j]->intervalo_s);
        spinner(xl + w - 16 - 104, y + 5, 104, s, S_IT_INT + j);
    }

    cartao(xr, MY, w, 346, L"AUTO FIELD BOOST");
    linha_rot(xr + 16, MY + 36, w, L"Manter o boost do campo", L"Renova o boost do campo da coleta com Field Dice e Glitter antes de acabar.");
    interruptor(xr + w - 16 - 42, MY + 39, ed.extras.afb_ligado, T_AFB);
    linha(xr + 14, MY + 74, xr + w - 14, MY + 74, AR(K_BORDA, 255));
    static const wchar_t *rot[] = {L"Field Dice na tecla", L"Glitter na tecla", L"Renovar faltando", L"Máx. de dados", L"Máx. de glitter"};
    static const wchar_t *expl[] = {L"Tecla da hotbar com o Field Dice (— = não usa).", L"Tecla da hotbar com o Glitter (— = não usa).",
                                    L"Renova quando faltar menos que isso pro boost acabar.",
                                    L"Limite de dados por execução (sem limite = 0).", L"Limite de glitter por execução (sem limite = 0)."};
    int vals[] = {ed.extras.afb_dice_slot, ed.extras.afb_glitter_slot, ed.extras.afb_renovar_s, ed.extras.afb_dice_max, ed.extras.afb_glitter_max};
    for (int k = 0; k < 5; k++) {
        double y = MY + 84 + k * 42;
        linha_rot(xr + 16, y, w, rot[k], expl[k]);
        if (k == 2) fmt_int(s, 64, vals[k]);
        else if (k < 2) { if (vals[k]) swprintf(s, 64, L"%d", vals[k]); else wcscpy(s, L"—"); }
        else { if (vals[k]) swprintf(s, 64, L"%d", vals[k]); else wcscpy(s, L"sem limite"); }
        spinner(xr + w - 16 - 110, y, 110, s, S_AFB_DICE + k);
    }
    int sem_item = ed.extras.afb_ligado && !ed.extras.afb_dice_slot && !ed.extras.afb_glitter_slot;
    nota(xr + 12, MY + 296, w - 24, sem_item ? L"Ligado, mas sem dado nem glitter: escolha uma tecla."
                                            : L"Espera a detecção de boost (RECONHECIMENTO).");
}

/* ------------------------------------------------ Especiais (Ant Challenge, Shrine, Sticker, Mondo, Vicious) */
static double card_esp(double x, double y, double w, double h, int k, const wchar_t *ico, unsigned cor,
                       const wchar_t *sub, int aviso)
{
    int on = ed.extras.tarefa[k];
    if (estilo_novo) cartao_n(x, y, w, h, 16, K_CARTAO2, on ? K_DESTAQUE : BORDA_N, on ? 255 : BORDA_N_A);
    else ret(x, y, w, h, 12, AR(K_CARTAO2, 255), AR(on ? K_DESTAQUE : K_BORDA, on ? 200 : 255));
    GpBitmap *ic = icone_nome(EXTRAS_TAREFAS[k].nome);
    if (ic) desenha_imagem_alfa(ic, x + 10, y + 8, 30, 30, 1);
    else {
        ret(x + 10, y + 8, 30, 30, 8, AR(cor, 40), AR(cor, 110));
        txt(f_emoji_p, cor, x + 10, y + 8, 30, 30, ico, DT_CENTER | DT_VCENTER);
    }
    wchar_t nome[64];
    MultiByteToWideChar(CP_UTF8, 0, EXTRAS_TAREFAS[k].nome, -1, nome, 64);
    txt(f_h2, on ? K_TEXTO : K_FRACO, x + 48, y + 5, w - 112, 20, nome, DT_VCENTER | DT_END_ELLIPSIS);
    txt(f_peq, aviso ? K_AMARELO : K_FRACO, x + 48, y + 24, w - 112, 18, sub, DT_VCENTER | DT_END_ELLIPSIS);
    interruptor(x + w - 54, y + 11, on, T_TAREFA + k);
    linha(x + 12, y + 46, x + w - 12, y + 46, AR(K_BORDA, 255));
    return y + 52;
}

static void desenha_especiais(void)
{
    wchar_t s[64], cd[32], sub[96];
    double w = (MW - 12) / 2.0, xl = MX, xr = MX + w + 12, y;

    cabecalho(xl, w, MY, L"EVENTOS E MÁQUINAS", NULL, 0);
    /* Ant Challenge */
    fmt_int(cd, 32, EXTRAS_TAREFAS[EX_ANTCHALLENGE].cooldown_s);
    swprintf(sub, 96, L"a cada %ls (gasta um Ant Pass)", cd);
    y = card_esp(xl, MY + 24, w, 88, EX_ANTCHALLENGE, L"\U0001F41C", 0xE0533F, sub, 0);
    txt(f_peq, K_FRACO, xl + 16, y, 110, 30, L"Sprinkler na tecla", DT_VCENTER);
    if (ed.extras.ant_sprinkler_slot) swprintf(s, 64, L"%d", ed.extras.ant_sprinkler_slot); else wcscpy(s, L"—");
    spinner(xl + 124, y, 76, s, S_ANT_SLOT);
    txt(f_peq, K_FRACO, xl + 210, y, 44, 30, L"Tempo", DT_VCENTER);
    fmt_int(s, 64, ed.extras.caca_segundos[EX_ANTCHALLENGE]);
    spinner(xl + w - 16 - 100, y, 100, s, S_ANT_SEG);

    /* Wind Shrine */
    fmt_int(cd, 32, EXTRAS_TAREFAS[EX_SHRINE].cooldown_s);
    swprintf(sub, 96, L"a cada %ls · espera a detecção de menu", cd);
    y = card_esp(xl, MY + 120, w, 88, EX_SHRINE, L"\U0001F32C", 0x8DAEB7, sub, 1);
    caixa_texto(xl + 16, y, 200);                         /* item (caixa nativa por cima) */
    txt(f_peq, K_FRACO, xl + 226, y, 30, 30, L"Qtd", DT_VCENTER);
    swprintf(s, 64, L"%d", ed.extras.shrine_qtd);
    spinner(xl + w - 16 - 100, y, 100, s, S_SHRINE_QTD);

    /* Sticker Printer */
    fmt_int(cd, 32, EXTRAS_TAREFAS[EX_STICKERPRINTER].cooldown_s);
    swprintf(sub, 96, L"a cada %ls · espera a detecção de menu", cd);
    y = card_esp(xl, MY + 216, w, 88, EX_STICKERPRINTER, L"\U0001F5A8", 0xB58CE8, sub, 1);
    static const wchar_t *ovos[] = {L"Basic", L"Silver", L"Gold", L"Diamond", L"Mythic"};
    int ov = ed.extras.printer_ovo < 0 || ed.extras.printer_ovo > 4 ? 0 : ed.extras.printer_ovo;
    segmentado(xl + 16, y, (w - 38) / 5, ovos, 5, ov, A_PRINTER_OVO, -1);

    /* Sticker Stack */
    y = card_esp(xl, MY + 312, w, 88, EX_STICKERSTACK, L"\U0001F4DA", 0xF2B33D, L"espera a detecção de menu", 1);
    static const wchar_t *itens[] = {L"Sticker", L"Tickets"};
    segmentado(xl + 16, y, 84, itens, 2, ed.extras.stack_item ? 1 : 0, A_STACK_ITEM, -1);
    txt(f_peq, K_FRACO, xl + 200, y, 50, 30, L"a cada", DT_VCENTER);
    fmt_int(s, 64, ed.extras.stack_intervalo_s);
    spinner(xl + w - 16 - 100, y, 100, s, S_STACK_INT);

    cabecalho(xr, w, MY, L"BICHOS ESPECIAIS", NULL, 0);
    /* Mondo Chick */
    y = card_esp(xr, MY + 24, w, 88, EX_MONDO, L"\U0001F425", 0xF2C531, L"minutos 0 a 13 de cada hora (UTC)", 0);
    static const wchar_t *acoes[] = {L"Pelo buff", L"Matar"};
    segmentado(xr + 16, y, 92, acoes, 2, ed.extras.mondo_acao ? 1 : 0, A_MONDO_ACAO, -1);
    txt(f_peq, K_FRACO, xr + 216, y, 40, 30, L"máx.", DT_VCENTER);
    fmt_int(s, 64, ed.extras.caca_segundos[EX_MONDO]);
    spinner(xr + w - 16 - 100, y, 100, s, S_MONDO_SEG);

    /* Vicious Bee */
    y = card_esp(xr, MY + 120, w, 170, EX_VICIOUS, L"\U0001F41D", 0x8DAEB7, L"à noite, procura nos campos marcados", 0);
    static const wchar_t *vb[] = {L"Pepper", L"Mt Top", L"Rose", L"Cactus", L"Spider", L"Clover"};
    double cw = (w - 32 - 5 * 6) / 6.0;
    for (int b = 0; b < 6; b++) {
        int on = (ed.extras.vicious_campos >> b) & 1;
        double cx = xr + 16 + b * (cw + 6), l = luz(A_VB_CAMPO, b);
        ret(cx, y + 2, cw, 26, 13, AR(on ? K_DESTAQUE : mix(K_CAMPO, K_BORDA, l), 255), AR(on ? K_DESTAQUE : K_BORDA, 255));
        txt(f_peq, on ? DEST_TXT : K_FRACO, cx, y + 2, cw, 26, vb[b], DT_CENTER | DT_VCENTER);
        alvo(cx, y + 2, cw, 26, A_VB_CAMPO, b);
    }
    linha_rot(xr + 16, y + 38, w, L"Só uma por dia", L"Pega o bônus diário (22h) e para.");
    interruptor(xr + w - 16 - 42, y + 41, ed.extras.vicious_diario, T_VB_DIARIO);
    linha_rot(xr + 16, y + 76, w, L"Trocar de servidor", L"Troca de servidor procurando noite (precisa da EXECUÇÃO). O número é o máximo de trocas por caçada.");
    swprintf(s, 64, L"%d", ed.extras.vicious_max_trocas);
    spinner(xr + w - 16 - 42 - 10 - 76, y + 76, 76, s, S_VB_MAX);
    interruptor(xr + w - 16 - 42, y + 79, ed.extras.vicious_trocar, T_VB_TROCAR);

    nota(xr, MY + 300, w, L"Shrine, Printer e Stack esperam a detecção de menu.");
}


static const Card BOSSES[] = {
    {L"Stump Snail",    L"Stump Field",           L"\U0001F40C", 0xA9825B},
    {L"King Beetle",    L"King Beetle's Lair",    L"\U0001F451", 0xF2C531},
    {L"Tunnel Bear",    L"Tunnel Bear's Lair",    L"\U0001F43B", 0xB08A63},
    {L"Coconut Crab",   L"Coconut Field",         L"\U0001F980", 0xE5432F},
    {L"Commando Chick", L"Commando Chick's Lair", L"\U0001F424", 0xF2C531},
    {L"Vicious Bee",    L"quando aparecer",       L"\U0001F41D", 0x8DAEB7},
};
static const wchar_t *CACA_ICO[] = {L"\U0001F41E", L"\U0001FAB2", L"\U0001F577", L"\U0001F997", L"\U0001F982", L"\U0001F43A"};
static const unsigned CACA_COR[] = {0xE8414F, 0x5A8EF0, 0xB4ABA4, 0x72C15E, 0xE5432F, 0xA9825B};

/* "strawberry mushroom" -> "Strawberry, Mushroom" */
static void nomes_campos(const char *lista, wchar_t *s, size_t n)
{
    char tmp[160];
    snprintf(tmp, sizeof tmp, "%s", lista ? lista : "");
    s[0] = 0;
    for (char *t = strtok(tmp, " "); t; t = strtok(NULL, " ")) {
        if (s[0]) wcsncat(s, L", ", n - wcslen(s) - 1);
        wcsncat(s, info(t)->nome, n - wcslen(s) - 1);
    }
}

/* linha compacta de caça/boss: azulejo, nome, detalhe, tempo de luta e interruptor */
static void linha_caca(double x, double y, double w, int k, const wchar_t *ico, unsigned cor, const wchar_t *sub,
                       const wchar_t *dica_txt, int passo)
{
    int on = ed.extras.tarefa[k], hv = sobre(A_CHAVE, T_TAREFA + k);
    if (estilo_novo) cartao_n(x, y, w, 44, 14, hv ? mix(K_CARTAO2, K_BORDA, 0.6) : K_CARTAO2, on ? K_DESTAQUE : BORDA_N, on ? 255 : BORDA_N_A);
    else ret(x, y, w, 44, 10, AR(hv ? K_BORDA : K_CARTAO2, 255), AR(on ? K_DESTAQUE : K_BORDA, on ? 200 : 255));
    alvo(x, y, w - 160, 44, A_CHAVE, T_TAREFA + k);
    if (dica_txt) dica(A_CHAVE, T_TAREFA + k, dica_txt);
    GpBitmap *ic = icone_nome(EXTRAS_TAREFAS[k].nome);
    if (ic) desenha_imagem_alfa(ic, x + 8, y + 7, 30, 30, 1);
    else {
        ret(x + 8, y + 7, 30, 30, 8, AR(cor, 40), AR(cor, 110));
        txt(f_emoji_p, cor, x + 8, y + 7, 30, 30, ico, DT_CENTER | DT_VCENTER);
    }
    wchar_t nome[64], s[32];
    MultiByteToWideChar(CP_UTF8, 0, EXTRAS_TAREFAS[k].nome, -1, nome, 64);
    txt(f_h2, on ? K_TEXTO : K_FRACO, x + 46, y + 3, w - 210, 20, nome, DT_VCENTER | DT_END_ELLIPSIS);
    txt(f_peq, K_FRACO, x + 46, y + 22, w - 210, 18, sub, DT_VCENTER | DT_END_ELLIPSIS);
    fmt_int(s, 32, ed.extras.caca_segundos[k]);
    spinner(x + w - 156, y + 7, 96, s, passo);
    interruptor(x + w - 52, y + 10, on, T_TAREFA + k);
}

static void desenha_caca(void)
{
    double w = (MW - 12) / 2.0, xr = MX + w + 12;
    wchar_t sub[96], cd[32];
    cabecalho(MX, w, MY, L"BUG RUN", NULL, 0);
    txt(f_mini, K_FRACO, MX + w - 156, MY, 96, 16, L"LUTA", DT_CENTER | DT_VCENTER);
    for (int j = 0; j < 6; j++) {
        int k = EX_PRIMEIRO_CACA + j;
        static wchar_t campos[6][160];
        nomes_campos(EXTRAS_TAREFAS[k].campos, campos[j], 160);
        fmt_int(cd, 32, EXTRAS_TAREFAS[k].cooldown_s / 60 * 60);
        swprintf(sub, 96, L"a cada %ls", cd);
        linha_caca(MX, MY + 24 + j * 50, w, k, CACA_ICO[j], CACA_COR[j], sub, campos[j], S_CACA_SEG + j);
    }

    static const int BOSS[5] = {EX_BOSS_KINGBEETLE, EX_BOSS_TUNNELBEAR, EX_BOSS_SNAIL, EX_BOSS_COCOCRAB, EX_BOSS_COMMANDO};
    static const wchar_t *BOSS_ICO[5] = {L"\U0001F451", L"\U0001F43B", L"\U0001F40C", L"\U0001F980", L"\U0001F424"};
    static const unsigned BOSS_COR[5] = {0xF2C531, 0xB08A63, 0xA9825B, 0xE5432F, 0xF2C531};
    cabecalho(xr, w, MY, L"BOSSES", NULL, 0);
    txt(f_mini, K_FRACO, xr + w - 156, MY, 96, 16, L"LUTA", DT_CENTER | DT_VCENTER);
    for (int j = 0; j < 5; j++) {
        int k = BOSS[j];
        long long falta = extras_falta_s(k);
        fmt_int(cd, 32, EXTRAS_TAREFAS[k].cooldown_s >= 3600 ? EXTRAS_TAREFAS[k].cooldown_s / 3600 * 3600 : EXTRAS_TAREFAS[k].cooldown_s);
        wchar_t f[32];
        if (falta > 0) fmt_tempo(f, 32, (int)falta); else wcscpy(f, L"pronto");
        swprintf(sub, 96, L"%ls%ls · %ls", j == 3 ? L"experimental · " : L"", cd, f);
        linha_caca(xr, MY + 24 + j * 50, w, k, BOSS_ICO[j], BOSS_COR[j], sub,
                   j == 3 ? L"Experimental: desvia do caranguejo sem detecção." : NULL, S_BOSS_SEG + j);
    }
    double y = MY + 24 + 5 * 50;
    ret(xr, y, w, 44, 10, AR(K_CARTAO2, 255), AR(K_BORDA, 255));
    rotulo(xr + 14, y + 7, 30, L"Evitar o Mondo Chick", L"Não vai pro Mountain Top nos minutos 0 a 15 de cada hora, quando o Mondo Chick aparece.");
    interruptor(xr + w - 52, y + 10, ed.extras.mondo_evitar, T_MONDO);
    nota(xr, y + 52, w, L"Mondo Chick e Vicious Bee ficam em Especiais.");
    (void)BOSSES;
}

static void fmt_horas(wchar_t *s, size_t n, double h)
{
    int min = (int)(h * 60 + 0.5);
    if (min < 60) swprintf(s, n, L"%d min", min);
    else if (min % 60 == 0) swprintf(s, n, L"%dh", min / 60);
    else swprintf(s, n, L"%dh%02d", min / 60, min % 60);
}

static void desenha_planters(void)
{
    cabecalho(CX, CW, MY, L"PLANTERS (MANUAL)", L"coloca pela tecla da hotbar e colhe com E", 0);
    double w = (CW - 20) / 3.0;
    for (int i = 0; i < EXTRAS_PLANTERS; i++) {
        PlanterVaga *pv = &ed.extras.planter[i];
        int on = pv->campo[0] && pv->slot > 0;
        double x = CX + i * (w + 10), y = MY + 26;
        if (estilo_novo) cartao_n(x, y, w, 236, 16, K_CARTAO2, on ? K_DESTAQUE : BORDA_N, on ? 255 : BORDA_N_A);
        else ret(x, y, w, 236, 12, AR(K_CARTAO2, 255), AR(on ? K_DESTAQUE : K_BORDA, on ? 200 : 255));
        GpBitmap *ipl = icone("planter");
        if (ipl) logo_estado(ipl, x + 12, y + 10, 48, on ? 1 : 0.45, 0);
        else {
        ret(x + 16, y + 14, 40, 40, 12, AR(mix(K_ROSTO_FUNDO, 0x72C15E, on ? 0.14 : 0.05), 255), AR(0x72C15E, on ? 190 : 65));
        {
            double px = x + 36, py = y + 34;
            int pa = on ? 255 : 110;
            unsigned pv = on ? 0x72C15E : K_APAGADO;
            unsigned pv_c = mix(pv, 0xFFFFFF, 0.35);
            unsigned pv_v = on ? 0xB8734B : K_APAGADO;
            GpPointF vaso[4] = {{S(px - 8), S(py + 2)}, {S(px + 8), S(py + 2)}, {S(px + 6), S(py + 12)}, {S(px - 6), S(py + 12)}};
            v_poly(vaso, 4, AR(pv_v, pa), AR(mix(pv_v, 0x000000, 0.3), pa), 1.2);
            ret(px - 9.5, py - 1, 19, 3.6, 1.5, AR(mix(pv_v, 0xFFFFFF, 0.2), pa), 0);
            v_linha(px, py - 1, px, py - 10, 2.0, AR(pv, pa));
            bola(px - 5, py - 7, 4.2, AR(pv, pa));
            bola(px + 5, py - 8, 4.2, AR(pv_c, pa));
        }
        }
        wchar_t s[64];
        swprintf(s, 64, L"Planter %d", i + 1);
        txt(f_h2, on ? K_TEXTO : K_FRACO, x + 68, y + 14, 120, 20, s, DT_VCENTER);
        char ccampo[32] = "";
        long long falta = 0;
        int plantado = extras_planter_estado(i, ccampo, sizeof ccampo, &falta);
        const wchar_t *estado = !on ? L"desligado" : plantado ? (falta > 0 ? L"plantado" : L"pronto pra colher") : L"vazio";
        txt(f_peq, plantado && falta <= 0 ? K_VERDE : K_FRACO, x + 68, y + 34, 120, 18, estado, DT_VCENTER);
        interruptor(x + w - 56, y + 22, on, T_PLANTER + i);

        double ly = y + 70;
        linha(x + 14, ly - 6, x + w - 14, ly - 6, AR(K_BORDA, 255));
        txt(f_txt, K_FRACO, x + 16, ly, 80, 32, L"Campo", DT_VCENTER);
        int hc = sobre(A_PL_CAMPO, i);
        if (hc) ret(x + 92, ly, w - 106, 32, 8, AR(K_BORDA, 255), 0);
        if (pv->campo[0]) {
            const InfoCampo *c = info(pv->campo);
            txt(f_txt, K_TEXTO, x + 92, ly, w - 140, 32, c->nome, DT_VCENTER | DT_RIGHT | DT_END_ELLIPSIS);
            selo(x + w - 30, ly + 16, 13, c, 0, 0);
        } else {
            txt(f_txt, K_DESTAQUE, x + 92, ly, w - 108, 32, L"escolher", DT_VCENTER | DT_RIGHT);
        }
        alvo(x + 92, ly, w - 106, 32, A_PL_CAMPO, i);

        ly += 42;
        linha(x + 14, ly - 6, x + w - 14, ly - 6, AR(K_BORDA, 255));
        txt(f_txt, K_FRACO, x + 16, ly, 80, 32, L"Tecla", DT_VCENTER);
        if (pv->slot) swprintf(s, 64, L"%d", pv->slot); else wcscpy(s, L"—");
        spinner(x + w - 14 - 96, ly + 1, 96, s, S_PL_SLOT + i);

        ly += 42;
        linha(x + 14, ly - 6, x + w - 14, ly - 6, AR(K_BORDA, 255));
        txt(f_txt, K_FRACO, x + 16, ly, 80, 32, L"Colher em", DT_VCENTER);
        fmt_horas(s, 64, pv->horas);
        spinner(x + w - 14 - 96, ly + 1, 96, s, S_PL_HORAS + i);

        ly += 42;
        linha(x + 14, ly - 6, x + w - 14, ly - 6, AR(K_BORDA, 255));
        txt(f_txt, K_FRACO, x + 16, ly, 80, 32, L"Falta", DT_VCENTER);
        if (plantado && falta > 0) fmt_tempo(s, 64, (int)falta);
        else wcscpy(s, plantado ? L"pronto" : L"—");
        txt(f_txt, plantado && falta <= 0 ? K_VERDE : K_TEXTO, x + 92, ly, w - 108, 32, s, DT_VCENTER | DT_RIGHT);
    }
    nota(CX, MY + 274, CW, L"Modo manual do Natro: na hora, o macro vai ao campo, aperta a tecla do planter e depois volta pra colher.");
    nota(CX, MY + 322, CW, L"Planters automáticos pelo néctar: em breve, dependem de ler o néctar na fonte nova do jogo.");
}

static const Card QUESTS[] = {
    {L"Black Bear",  L"quests repetíveis",       L"\U0001F43B", 0x8DAEB7},
    {L"Brown Bear",  L"quests repetíveis",       L"\U0001F43B", 0xB08A63},
    {L"Polar Bear",  L"coleta e mobs",           L"\u2744",     0xA9C2D3},
    {L"Honey Bee",   L"Honey Bee quests",        L"\U0001F41D", 0xF2B33D},
    {L"Bucko Bee",   L"time azul",               L"\U0001F41D", 0x5A8EF0},
    {L"Riley Bee",   L"time vermelho",           L"\U0001F41D", 0xE8414F},
};
static const Card QUESTS_HIST[] = {
    {L"Spirit Bear",  L"história",               L"\U0001F43B", 0xA9C2D3},
    {L"Mother Bear",  L"história",               L"\U0001F43B", 0xD9A066},
    {L"Science Bear", L"história",               L"\U0001F43B", 0xB08A63},
    {L"Panda Bear",   L"história",               L"\U0001F43C", 0xE6EDF0},
    {L"Dapper Bear",  L"história",               L"\U0001F43B", 0x5A8EF0},
    {L"Onett",        L"história",               L"\U0001F41D", 0x8DAEB7},
};

static void desenha_quests(void)
{
    cabecalho(MX, MW, MY, L"QUESTS INFINITAS", L"as repetíveis", 1);
    double y = grade(MX, MW, MY + 26, QUESTS, 6, 3, 56, NULL, 0);
    cabecalho(MX, MW, y + 4, L"QUESTS DE HISTÓRIA", L"as que acabam", 1);
    y = grade(MX, MW, y + 30, QUESTS_HIST, 6, 3, 56, NULL, 0);
    nota(MX, y + 2, MW, L"Depende de ler o texto das quests na fonte nova do jogo: chega junto com o reconhecimento.");
}

/* ------------------------------------------------ Status */
static void desenha_status(void)
{
    int rod = macro_rodando();
    wchar_t s[128];
    double w = (CW - 30) / 4.0;
    cartao(CX, MY, w, 96, L"ESTADO");
    txt(f_grande, rod ? (g_pausa ? K_AMARELO : K_VERDE) : K_FRACO, CX + 16, MY + 28, w - 32, 36,
        rod ? (g_pausa ? L"Pausado" : L"Rodando") : L"Parado", DT_VCENTER);
    MultiByteToWideChar(CP_UTF8, 0, rod ? g_fase : "pronto pra iniciar", -1, s, 128);
    txt(f_peq, K_FRACO, CX + 16, MY + 66, w - 32, 20, s, DT_VCENTER | DT_END_ELLIPSIS);

    cartao(CX + (w + 10), MY, w, 96, L"VIAGENS");
    swprintf(s, 128, L"%d", g_ciclo);
    txt(f_grande, K_TEXTO, CX + (w + 10) + 16, MY + 28, w - 32, 36, s, DT_VCENTER);
    txt(f_peq, K_FRACO, CX + (w + 10) + 16, MY + 66, w - 32, 20, L"nesta sessão", DT_VCENTER);

    cartao(CX + 2 * (w + 10), MY, w, 96, L"TEMPO");
    fmt_tempo(s, 128, rod ? (int)((agora_ms() - g_inicio_ms) / 1000) : 0);
    txt(f_grande, K_TEXTO, CX + 2 * (w + 10) + 16, MY + 28, w - 32, 36, s, DT_VCENTER);
    txt(f_peq, K_FRACO, CX + 2 * (w + 10) + 16, MY + 66, w - 32, 20, L"rodando", DT_VCENTER);

    double mx = CX + 3 * (w + 10);
    cartao(mx, MY, w, 96, L"MOCHILA");
    if (st_mochila >= 0) swprintf(s, 128, L"%d%%", st_mochila); else wcscpy(s, L"—");
    txt(f_grande, K_TEXTO, mx + 16, MY + 28, w - 32, 36, s, DT_VCENTER);
    ret(mx + 16, MY + 72, w - 32, 6, 3, AR(K_CAMPO, 255), 0);
    if (st_mochila > 0)
        ret(mx + 16, MY + 72, (w - 32) * (st_mochila > 100 ? 100 : st_mochila) / 100.0, 6, 3, AR(K_DESTAQUE, 255), 0);

    double y2 = MY + 106, w2 = (CW - 10) / 2.0;
    cartao(CX, y2, w2, 70, L"CAMPO ATUAL");
    if (rod && cfg.ncampos > 0) {
        const Viagem *v = &cfg.campos[g_viagem_idx % cfg.ncampos];
        const InfoCampo *c = info(v->campo);
        selo(CX + 32, y2 + 48, 14, c, 0, 0);
        txt(f_h2, K_TEXTO, CX + 54, y2 + 34, 180, 28, c->nome, DT_VCENTER);
        if (g_coleta_inicio_ms > 0) {
            fmt_tempo(s, 128, (int)(v->minutos * 60 - (agora_ms() - g_coleta_inicio_ms) / 1000));
            wcscat(s, L" restantes");
        } else {
            MultiByteToWideChar(CP_UTF8, 0, g_fase, -1, s, 128);
        }
        txt(f_peq, K_FRACO, CX + 200, y2 + 34, w2 - 216, 28, s, DT_VCENTER | DT_RIGHT);
    } else {
        txt(f_peq, K_FRACO, CX + 16, y2 + 34, w2 - 32, 28, L"nenhum (macro parado)", DT_VCENTER);
    }
    double rx = CX + w2 + 10;
    cartao(rx, y2, w2, 70, L"ROBLOX");
    bola(rx + 22, y2 + 48, 5, AR(st_roblox ? K_VERDE : K_PERIGO, 255));
    if (st_roblox) swprintf(s, 128, L"conectado   ·   janela %ld×%ld", st_janela.right - st_janela.left, st_janela.bottom - st_janela.top);
    else wcscpy(s, ed.abrir_jogo ? L"fechado (abre sozinho ao iniciar)" : L"fechado");
    txt(f_txt, K_TEXTO, rx + 36, y2 + 34, w2 - 52, 28, s, DT_VCENTER | DT_END_ELLIPSIS);

    double y3 = y2 + 80;
    cartao(CX, y3, CW, MFIM - y3, L"REGISTRO");
    ret(CX + 12, y3 + 34, CW - 24, MFIM - y3 - 46, 8, AR(K_LOG, 255), AR(K_BORDA, 255));
}

/* ------------------------------------------------ Ferramentas */
static void linha_diag(double y, const wchar_t *rot, const wchar_t *expl, const wchar_t *valor, unsigned cor)
{
    rotulo(MX + 16, y, 30, rot, expl);
    txt(f_txt, cor, MX + 300, y, MW - 316, 30, valor, DT_VCENTER | DT_END_ELLIPSIS);
}

static void desenha_diag_linhas(double y, int todas)
{
    wchar_t s[160];
    if (st_roblox) swprintf(s, 160, L"%ld × %ld", st_janela.right - st_janela.left, st_janela.bottom - st_janela.top);
    else wcscpy(s, L"não encontrada");
    linha_diag(y, L"Janela do Roblox", L"Tamanho da área do jogo que o macro lê.", s, st_roblox ? K_TEXTO : K_PERIGO);
    unsigned cor = K_FRACO;
    if (st_roblox && st_pol_ok) {
        wchar_t a[32], m[32];
        fmt_num(a, 32, st_pol);
        fmt_num(m, 32, st_pol_max);
        swprintf(s, 160, L"%ls / %ls   (%d%%)", a, m, st_mochila < 0 ? 0 : st_mochila);
        cor = K_TEXTO;
    } else if (st_roblox) {
        RECT eu, x;
        GetWindowRect(g_janela, &eu);
        wcscpy(s, IntersectRect(&x, &eu, &st_janela) ? L"não reconhecido (esta janela tapa o jogo)" : L"não reconhecido");
        cor = K_AMARELO;
    } else {
        wcscpy(s, L"—");
    }
    linha_diag(y + 44, L"Pollen", L"Atual / máximo, lido da caixa do topo do jogo.", s, cor);
    if (st_roblox) swprintf(s, 160, L"%d / %d   %ls", st_hive, st_hive_lim, st_hive >= st_hive_lim ? L"(vista)" : L"");
    else wcscpy(s, L"—");
    linha_diag(y + 88, L"Hive na tela", L"Pontos com a cor da hive / quantos precisa pra contar como vista.", s, K_TEXTO);
    if (!todas) return;
    static const wchar_t *nomes[] = {L"Canhão na frente", L"Claim Hive na tela", L"Desconectado", L"Noite"};
    static const wchar_t *expl[] = {L"Prompt do Red Cannon visível: dá pra disparar com E.",
                                    L"Prompt de pegar hive visível.",
                                    L"Tela de desconexão ou erro do Roblox.",
                                    L"É noite no Bee Swarm."};
    int v[] = {st_canhao, st_claim, st_caiu, st_noite};
    for (int k = 0; k < 4; k++)
        linha_diag(y + 132 + k * 44, nomes[k], expl[k], !st_roblox ? L"—" : v[k] ? L"sim" : L"não",
                   !st_roblox ? K_FRACO : v[k] ? (k == 2 ? K_PERIGO : K_VERDE) : K_TEXTO);
}

static void botao_largo(double x, double y, double w, const wchar_t *ico, const wchar_t *rot, int id)
{
    double l = luz(id, 0), enc = aperto(id, 0) * 1.5;
    if (estilo_novo) adesivo_favo(x, y + enc, w, 38, AR(mix(K_DESTAQUE, K_DEST_ESC, l), 255), 2.0, 3 - enc, 255);
    else ret(x + enc, y + enc, w - 2 * enc, 38 - 2 * enc, 10, AR(mix(K_DESTAQUE, K_DEST_ESC, l), 255), 0);
    txt(f_ico_p, DEST_TXT, x + (estilo_novo ? 20 : 14) + 2 * l, y, 20, 38, ico, DT_VCENTER);
    txt(estilo_novo ? f_aba_n : f_btn, DEST_TXT, x + (estilo_novo ? 46 : 40), y, w - 56, 38, rot, DT_VCENTER);
    alvo(x, y, w, 38, id, 0);
}

static void desenha_ferramentas(void)
{
    wchar_t s[MAX_PATH + 32];
    switch (sub[AB_FERRAMENTAS]) {
    case 0:
        secao_titulo(MX, MY, L"PRINTS DO JOGO");
        cartao(MX, MY + 26, MW, 128, NULL);
        txt(f_txt, K_TEXTO, MX + 16, MY + 40, MW - 32, 24, L"Salva a área do jogo em capturas\\ pra calibrar a leitura.", DT_VCENTER);
        botao_largo(MX + 16, MY + 74, 200, L"\uE722", L"Tirar print do jogo", A_PRINT);
        botao_largo(MX + 226, MY + 74, 220, L"\uE8B7", L"Abrir pasta de prints", A_PASTA);
        if (ultimo_print[0]) {
            MultiByteToWideChar(CP_ACP, 0, ultimo_print, -1, s, MAX_PATH);
            txt(f_peq, K_FRACO, MX + 16, MY + 120, MW - 32, 22, s, DT_VCENTER | DT_PATH_ELLIPSIS);
        }
        break;
    case 1: {
        secao_titulo(MX, MY, L"SIMULAR PADRÃO");
        txt(f_peq, K_FRACO, MX, MY, MW, 18, L"roda o padrão em seco, sem apertar nada", DT_VCENTER | DT_RIGHT);
        cartao(MX, MY + 26, 350, 170, NULL);
        rotulo(MX + 16, MY + 42, 30, L"Padrão", NULL);
        caixa_texto(MX + 130, MY + 42, 204);
        rotulo(MX + 16, MY + 90, 30, L"Tamanho", NULL);
        spinner(MX + 130, MY + 90, 204, TAM_LONGO[tam_idx(sim.tamanho)], S_SIM_TAM);
        rotulo(MX + 16, MY + 138, 30, L"Repetições", NULL);
        wchar_t r[16];
        swprintf(r, 16, L"%d", sim.reps);
        spinner(MX + 130, MY + 138, 204, r, S_SIM_REPS);
        caixa_previa(&sim, MX + 362, MY + 26, MW - 362, MFIM - MY - 26);
        break;
    }
    case 2:
        desenha_padroes();
        break;
    case 3:
        secao_titulo(MX, MY, L"DIAGNÓSTICO AO VIVO");
        txt(f_peq, K_FRACO, MX, MY, MW, 18, L"o que o macro está enxergando agora (só lê a tela)", DT_VCENTER | DT_RIGHT);
        cartao(MX, MY + 26, MW, 322, NULL);
        desenha_diag_linhas(MY + 40, 1);
        cartao(MX, MY + 358, MW, 100, L"AI GATHER");
        rotulo(MX + 16, MY + 384, 30, L"Overlay AI", L"Janela transparente por cima do Roblox com um quadradinho e o nome de cada token que a AI vê. Não clica em nada.");
        interruptor(MX + MW - 16 - 42, MY + 387, ai_overlay(-1), T_AI_OVERLAY);
        rotulo(MX + 16, MY + 418, 30, L"Gravar dados p/ AI", L"Só lê a tela e salva quadros e recortes em ai\\dados e ai\\recortes, pra treinar o modelo.");
        interruptor(MX + MW - 16 - 42, MY + 421, ai_gravar(-1), T_AI_GRAVAR);
        break;
    default:
        secao_titulo(MX, MY, L"CALIBRAÇÃO");
        cartao(MX, MY + 26, MW, 190, NULL);
        rotulo(MX + 16, MY + 40, 30, L"Offset Y da tela", L"Desloca a leitura do HUD pra baixo/cima, se o jogo tiver barra extra.");
        swprintf(s, 32, L"%d px", ed.offset_y);
        spinner(MX + MW - 16 - 130, MY + 40, 130, s, S_OFFSET);
        linha(MX + 16, MY + 80, MX + MW - 16, MY + 80, AR(K_BORDA, 255));
        desenha_diag_linhas(MY + 92, 0);
        nota(MX, MY + 226, MW, L"Deixe o jogo visível e esta janela fora da frente: a leitura é feita nos pixels da tela.");
        break;
    }
}

/* ------------------------------------------------ Ajustes */
static const wchar_t *SEC_NOME[N_SEC] = {L"Macro", L"Aparência", L"Jogo", L"Prioridade", L"Rede", L"Presets", L"Créditos"};
static const wchar_t *SEC_ICO[N_SEC] = {L"\uE945", L"\uE790", L"\uE7FC", L"\uE8CB", L"\uE774", L"\uE8C8", L"\uE734"};
#define AJ_X 200
#define AJ_W (LARG - PAINEL_X - 14 - AJ_X)
#define AJ_DIR(w) (AJ_X + AJ_W - 18 - (w))

static void linha_aj(double y, const wchar_t *rot, const wchar_t *expl, int sep)
{
    if (sep) linha(AJ_X + 16, y - 8, AJ_X + AJ_W - 16, y - 8, AR(K_BORDA, 255));
    rotulo(AJ_X + 18, y, 30, rot, expl);
}

static void tecla(double x, double y, const wchar_t *t)
{
    ret(x, y + 3, 40, 24, 6, AR(K_CAMPO, 255), AR(K_BORDA, 255));
    linha(x + 3, y + 26, x + 37, y + 26, AR(K_BORDA, 255));
    txt(f_h2, K_TEXTO, x, y + 3, 40, 24, t, DT_CENTER | DT_VCENTER);
}

static void desenha_ajustes(void)
{
    for (int i = 0; i < N_SEC; i++) {
        double y = MY + i * 40;
        int sel = aj_sec == i, h = sobre(A_SECAO, i);
        if (estilo_novo && sel) adesivo_ret(PAINEL_X + 10, y, AJ_X - PAINEL_X - 20, 34, 17, AR(K_CARTAO2, 255), 1.4, 2, 200);
        else if (sel || h) ret(PAINEL_X + 10, y, AJ_X - PAINEL_X - 20, 34, 8, AR(sel ? K_CARTAO2 : K_BORDA, sel ? 255 : 90), sel ? AR(K_BORDA, 255) : 0);
        if (sel) ret(PAINEL_X + 10, y + 9, 3, 16, 1.5, AR(K_DESTAQUE, 255), 0);
        txt(f_ico_p, sel ? K_DESTAQUE : K_FRACO, PAINEL_X + 24, y, 18, 34, SEC_ICO[i], DT_VCENTER);
        txt(sel ? f_aba_b : f_aba, sel || h ? K_TEXTO : K_FRACO, PAINEL_X + 50, y, 130, 34, SEC_NOME[i], DT_VCENTER);
        alvo(PAINEL_X + 10, y, AJ_X - PAINEL_X - 20, 34, A_SECAO, i);
    }
    if (estilo_novo) cartao_n(AJ_X, MY - 2, AJ_W, MFIM - MY + 2, 16, K_CARTAO2, BORDA_N, BORDA_N_A);
    else ret(AJ_X, MY - 2, AJ_W, MFIM - MY + 2, 12, AR(K_CARTAO2, 255), AR(K_BORDA, 255));
    txt(f_h1, K_TEXTO, AJ_X + 18, MY + 8, 300, 30, SEC_NOME[aj_sec], DT_VCENTER);

    static const wchar_t *tabs_macro[] = {L"Atalhos", L"Captura", L"Misc"};
    static const wchar_t *tabs_jogo[] = {L"Hive", L"Entrada"};
    static const wchar_t *tabs_apar[] = {L"Tema"};
    const wchar_t **tabs = NULL;
    int ntabs = 0;
    if (aj_sec == SEC_MACRO) { tabs = tabs_macro; ntabs = 3; }
    else if (aj_sec == SEC_JOGO) { tabs = tabs_jogo; ntabs = 2; }
    else if (aj_sec == SEC_APARENCIA) { tabs = tabs_apar; ntabs = 1; }
    if (ntabs) segmentado(AJ_X + AJ_W - 18 - 6 - 90 * ntabs, MY + 8, 90, tabs, ntabs, aj_tab[aj_sec], A_AJ_TAB, -1);
    linha(AJ_X + 16, MY + 48, AJ_X + AJ_W - 16, MY + 48, AR(K_BORDA, 255));
    double y = MY + 62;
    wchar_t s[160];
    int t = aj_tab[aj_sec];

    switch (aj_sec) {
    case SEC_MACRO:
        if (t == 0) {
            static const wchar_t *acoes[] = {L"Iniciar", L"Pausar / seguir", L"Parar"};
            static const wchar_t *teclas[] = {L"F1", L"F2", L"F3"};
            for (int k = 0; k < 3; k++) {
                linha_aj(y + k * 46, acoes[k], NULL, k);
                tecla(AJ_DIR(40), y + k * 46, teclas[k]);
            }
            txt(f_peq, K_FRACO, AJ_X + 18, y + 140, AJ_W - 36, 20, L"Os atalhos valem em qualquer janela, inclusive com o jogo em foco.", DT_VCENTER);
        } else if (t == 1) {
            linha_aj(y, L"Minimizar ao iniciar", L"Desligado: a janela pode ficar aberta enquanto o macro roda.", 0);
            interruptor(AJ_DIR(42), y + 3, minimizar_ao_iniciar, T_MINIMIZAR);
            linha_aj(y + 46, L"Se a janela tapar o jogo", L"Ao iniciar, se esta janela estiver por cima do Roblox.", 1);
            const char *met = tela_metodo();
            int pw = met && !strncmp(met, "PrintWindow", 11), bb = met && !strncmp(met, "BitBlt", 6);
            txt(f_txt, K_FRACO, AJ_X + 260, y + 46, AJ_W - 278, 30,
                pw ? L"pode ficar (o jogo é lido mesmo coberto)" : bb ? L"vai pro outro monitor"
                   : L"decide na primeira leitura do jogo", DT_VCENTER | DT_RIGHT);
            linha_aj(y + 92, L"Fechar no X", L"O macro continua rodando; clique no rosto da abelha perto do relógio pra ver ou sair.", 1);
            txt(f_txt, K_FRACO, AJ_X + 200, y + 92, AJ_W - 218, 30, L"fica na bandeja, perto do relógio", DT_VCENTER | DT_RIGHT);
            linha_aj(y + 138, L"Leitura do jogo", NULL, 1);
            txt(f_txt, K_FRACO, AJ_X + 200, y + 138, AJ_W - 218, 30,
                pw ? L"janela do Roblox, PrintWindow (sem injeção)" : bb ? L"pixels da tela (sem injeção)"
                   : L"ainda não leu o jogo", DT_VCENTER | DT_RIGHT);
        } else {
            linha_aj(y, L"Espera do reset", L"Tempo pro personagem renascer depois do reset.", 0);
            swprintf(s, 160, L"%.1f s", ed.espera_reset_ms / 1000.0);
            spinner(AJ_DIR(120), y, 120, s, S_ESPERA);
        }
        break;
    case SEC_APARENCIA: {
        y -= 46;                                 /* sem a linha "Modo": a Colmeia é só escura */
        linha_aj(y + 46, L"Cor de destaque", L"Muda botões, abas, interruptores, anéis e o rosto do ícone.", 0);
        double cw = (AJ_W - 36 - 30) / 4.0;
        for (int k = 0; k <= NTEMAS; k++) {
            double cx = AJ_X + 18 + (k % 4) * (cw + 10), cy = y + 86 + (k / 4) * 52;
            int pers = k == NTEMAS;
            int sel = pers ? tema_idx == TEMA_PERSONALIZADO : tema_idx == k, h = sobre(A_TEMA, k);
            unsigned cor = pers ? tema_cor : TEMAS[k].cor;
            ret(cx, cy, cw, 44, 10, AR(h ? K_BORDA : K_CAMPO, 255), AR(sel ? K_DESTAQUE : K_BORDA, 255));
            if (sel) ret(cx + 1, cy + 1, cw - 2, 42, 9, 0, AR(K_DESTAQUE, 255));
            if (pers && !sel) {
                arco(cx + 22, cy + 22, 8, 4, 0, 120, AR(0xE5383B, 255));
                arco(cx + 22, cy + 22, 8, 4, 120, 120, AR(0x2FB86E, 255));
                arco(cx + 22, cy + 22, 8, 4, 240, 120, AR(0x2D7FF9, 255));
            } else {
                bola(cx + 22, cy + 22, 10, AR(cor, 255));
            }
            txt(f_txt, sel ? K_TEXTO : K_FRACO, cx + 40, cy, cw - 44, 44, pers ? L"Personalizada" : TEMAS[k].nome, DT_VCENTER | DT_END_ELLIPSIS);
            alvo(cx, cy, cw, 44, A_TEMA, k);
        }
        double py = y + 86 + 3 * 52 + 4;
        linha(AJ_X + 16, py - 8, AJ_X + AJ_W - 16, py - 8, AR(K_BORDA, 255));
        txt(f_txt, K_TEXTO, AJ_X + 18, py, 200, 48, L"Ícone", DT_VCENTER);
        desenha_logo(AJ_X + 114, py + 24, 46, 255);
        desenha_logo(AJ_X + 164, py + 32, 30, 255);
        desenha_logo(AJ_X + 200, py + 38, 20, 255);
        txt(f_peq, K_FRACO, AJ_X + 230, py, AJ_W - 248, 48, L"a barra de título e a barra de tarefas mudam junto", DT_VCENTER);
        linha_aj(py + 58, L"Animação de abertura", L"A animação da Colmeia ao abrir o macro. Um clique ou uma tecla pula.", 1);
        interruptor(AJ_DIR(42), py + 61, abertura, T_ABERTURA);
        break;
    }
    case SEC_JOGO:
        if (t == 0) {
            static const wchar_t *hv[] = {L"1", L"2", L"3", L"4", L"5", L"6"};
            linha_aj(y, L"Hive", L"Qual das 6 hives do servidor é a sua.", 0);
            segmentado(AJ_DIR(6 * 40 + 6), y, 40, hv, 6, ed.hive - 1, A_HIVE, -1);
            linha_aj(y + 46, L"Abelhas", L"Quantas abelhas tem na sua hive (1 a 50).", 1);
            caixa_texto(AJ_DIR(100), y + 46, 100);
        } else {
            linha_aj(y, L"Abrir o jogo ao iniciar", L"Se o Roblox estiver fechado, abre o Bee Swarm sozinho.", 0);
            interruptor(AJ_DIR(42), y + 3, ed.abrir_jogo, T_ABRIR);
            linha_aj(y + 46, L"Servidor privado", L"Opcional: cole o link do seu servidor privado.", 1);
            caixa_texto(AJ_X + 18, y + 84, AJ_W - 36);
            linha_aj(y + 134, L"Reconectar se cair", L"Se o Roblox cair ou fechar no meio, reabre o jogo e continua de onde parou.", 1);
            interruptor(AJ_DIR(42), y + 137, ed.reconectar, T_RECONECTAR);
            static const wchar_t *met[] = {L"Andando", L"Canhão"};
            linha_aj(y + 180, L"Ir pros campos", L"Andando pelas rotas ou pelo Red Cannon (mais rápido nos campos de cima).", 1);
            segmentado(AJ_DIR(206), y + 180, 100, met, 2, !_stricmp(ed.metodo, "cannon"), A_METODO, -1);
        }
        break;
    case SEC_REDE: {
        Webhook *w = &ed.extras.webhook;
        linha_aj(y, L"Webhook do Discord", L"Cole a URL de um webhook do seu servidor do Discord. Vazio = desligado, nada é enviado. É a única parte da Colmeia que usa a internet.", 0);
        int valida = w->url[0] && webhook_url_valida(w->url);
        txt(f_peq, !w->url[0] ? K_FRACO : valida ? K_VERDE : K_AMARELO, AJ_X + 260, y, AJ_W - 278, 30,
            !w->url[0] ? L"vazio = desligado" : valida ? L"URL válida" : L"URL inválida: use um link discord.com/api/webhooks/…",
            DT_VCENTER | DT_RIGHT | DT_END_ELLIPSIS);
        caixa_texto(AJ_X + 18, y + 34, AJ_W - 36);
        linha_aj(y + 78, L"ID pra @menção", L"Seu ID do Discord (só números; pode colar <@123…>). Usado pra te marcar num erro crítico.", 0);
        caixa_texto(AJ_DIR(220), y + 78, 220);
        linha(AJ_X + 16, y + 118, AJ_X + AJ_W - 16, y + 118, AR(K_BORDA, 255));
        static const wchar_t *nomes[] = {L"Status", L"Coletáveis", L"Erros e avisos", L"Mencionar no erro crítico", L"Print nos eventos",
                                         L"Relatório de início", L"Relatório com gráficos"};
        static const wchar_t *expl[] = {L"Iniciou, pausou, parou, campo, voltou, convertendo.",
                                        L"Coletáveis, boosters, planters e caça.",
                                        L"Erros e avisos do macro.",
                                        L"Marca o ID acima quando der um erro crítico.",
                                        L"Anexa um print da tela nos eventos que pedem.",
                                        L"Quando o macro começa: a config da sessão e o honey.",
                                        L"O relatório periódico vem em imagem com gráficos (honey por minuto, mochila, última hora, sessão, planters)."};
        int *vals[] = {&w->status, &w->coletaveis, &w->erros, &w->mencionar, &w->print_eventos, &w->inicio, &w->relatorio_imagem};
        double colw = (AJ_W - 36 - 20) / 2.0;
        for (int k = 0; k < 7; k++) {
            double cx = AJ_X + 18 + (k % 2) * (colw + 20), cy = y + 128 + (k / 2) * 38;
            rotulo(cx, cy, 30, nomes[k], expl[k]);
            interruptor(cx + colw - 42, cy + 3, *vals[k], T_WEBHOOK + k);
        }
        wchar_t v[32];
        {   /* 8ª célula da grade: atualização periódica de Honey/Pollen */
            double cx = AJ_X + 18 + colw + 20, cy = y + 128 + 3 * 38;
            rotulo(cx, cy, 30, L"Honey/Pollen a cada", L"Atualização periódica pro Discord: Honey, Pollen, ganho, honey/hora, campo, fase, tempo e viagens. Leva print se \"Print nos eventos\" estiver ligado.");
            if (w->atualizacao_min > 0) fmt_int(v, 32, w->atualizacao_min * 60); else wcscpy(v, L"desligado");
            spinner(cx + colw - 120, cy, 120, v, S_WH_ATU);
        }
        linha(AJ_X + 16, y + 282, AJ_X + AJ_W - 16, y + 282, AR(K_BORDA, 255));
        rotulo(AJ_X + 18, y + 290, 30, L"Print a cada", L"Manda um print da tela de tempos em tempos (desligado = nunca).");
        if (w->print_min > 0) fmt_int(v, 32, w->print_min * 60); else wcscpy(v, L"desligado");
        spinner(AJ_X + 18 + colw - 120, y + 290, 120, v, S_WH_PRINT);
        double c2 = AJ_X + 18 + colw + 20;
        rotulo(c2, y + 290, 30, L"Relatório a cada", L"Resumo de viagens, tempo e coletáveis (desligado = nunca).");
        if (w->relatorio_min > 0) fmt_int(v, 32, w->relatorio_min * 60); else wcscpy(v, L"desligado");
        spinner(c2 + colw - 120, y + 290, 120, v, S_WH_REL);
        if (valida) botao_txt(AJ_X + 18, y + 334, 100, L"Testar", A_WH_TESTAR, 0, 1);
        else txt(f_peq, K_APAGADO, AJ_X + 18, y + 334, 100, 28, L"Testar", DT_CENTER | DT_VCENTER);
        dica(A_WH_TESTAR, 0, L"Manda uma mensagem de teste com print; o resultado aparece no registro.");
        /* Daily Honey LB: só um print do placar mandado aqui no webhook */
        rotulo(AJ_X + 18 + colw + 20, y + 333, 30, L"Placar diário de Honey",
               L"Às 4h UTC vai até o placar de Honey do dia e manda o print aqui no webhook.");
        interruptor(AJ_X + AJ_W - 18 - 42, y + 336, ed.extras.tarefa[EX_HONEYLB], T_TAREFA + EX_HONEYLB);
        break;
    }
    case SEC_PRESETS:
        desenha_presets(y);
        break;
    case SEC_CREDITOS: {
        double ay = y + 6;
        desenha_logo(AJ_X + 50, ay + 32, 62, 255);
        desenha_abelha_vetor(AJ_X + 134, ay + 34, 30.0, 0.15, 255, 1);
        desenha_wordmark_colmeia(AJ_X + 294, ay + 22, 186, 255);
        txt(f_peq, K_FRACO, AJ_X + 200, ay + 46, AJ_W - 218, 20, L"macro de Bee Swarm Simulator, feito do zero em C", DT_VCENTER);
        static const wchar_t *cred[] = {
            L"Rotas e padrões: Natro Macro (GPL-3.0)",
            L"Scripts: Lua 5.4",
            L"Layout inspirado no Revolution Macro",
            L"Só entrada simulada e leitura de pixels, sem injeção",
        };
        for (int k = 0; k < 4; k++) linha_aj(ay + 92 + k * 40, cred[k], NULL, 1);
        break;
    }
    default: {
        static const wchar_t *desc[N_SEC] = {
            [SEC_PRIORIDADE] = L"Escolher a ordem entre coletáveis, boosters, planters e coleta.",
            [SEC_PRESETS] = L"Salvar e trocar conjuntos de ajustes (o \"Preset\" da barra de baixo).",
        };
        cartao(AJ_X + 16, y, AJ_W - 32, 90, NULL);
        selo_breve(AJ_X + AJ_W - 16 - 16 - 72, y + 14);
        txt(f_h2, K_TEXTO, AJ_X + 32, y + 14, 300, 22, SEC_NOME[aj_sec], DT_VCENTER);
        txt(f_txt, K_FRACO, AJ_X + 32, y + 44, AJ_W - 64, 30, desc[aj_sec] ? desc[aj_sec] : L"", DT_VCENTER | DT_END_ELLIPSIS);
        break;
    }
    }
}

/* ------------------------------------------------ busca */
typedef struct { const wchar_t *t; int aba, sub, sec, tab; } Atalho;
static const Atalho BUSCA[] = {
    {L"Campos da rotação",                 AB_COLETA,      0, -1, 0},
    {L"Ordem dos campos",                  AB_COLETA,      1, -1, 0},
    {L"Movespeed e conversão",             AB_COLETA,      2, -1, 0},
    {L"Dispensers e Wealth Clock",         AB_COLETAVEIS,  0, -1, 0},
    {L"Hotbar",                            AB_COLETAVEIS,  1, -1, 0},
    {L"Field boosters e boost chaser",     AB_COLETAVEIS,  2, -1, 0},
    {L"Auto Field Boost (manter boost)",   AB_COLETAVEIS,  2, -1, 0},
    {L"Glitter, Micro-Converter, Enzymes", AB_COLETAVEIS,  2, -1, 0},
    {L"Ant Challenge, Wind Shrine",        AB_COLETAVEIS,  4, -1, 0},
    {L"Sticker Printer e Sticker Stack",   AB_COLETAVEIS,  4, -1, 0},
    {L"Mondo Chick e Vicious Bee",         AB_COLETAVEIS,  4, -1, 0},
    {L"Caça: Bug Run, bosses e Mondo",     AB_COLETAVEIS,  3, -1, 0},
    {L"Daily Honey LB (placar no webhook)", AB_AJUSTES,    0, SEC_REDE, 0},
    {L"Quests",                            AB_COLETAVEIS,  5, -1, 0},
    {L"Planters",                          AB_PLANTERS,    0, -1, 0},
    {L"Status e registro",                 AB_STATUS,      0, -1, 0},
    {L"Tirar print do jogo",               AB_FERRAMENTAS, 0, -1, 0},
    {L"Simular padrão",                    AB_FERRAMENTAS, 1, -1, 0},
    {L"Importar ou criar padrão",          AB_FERRAMENTAS, 2, -1, 0},
    {L"Diagnóstico do Pollen e da hive",   AB_FERRAMENTAS, 3, -1, 0},
    {L"Overlay AI e gravar dados",         AB_FERRAMENTAS, 3, -1, 0},
    {L"Calibração e offset Y",             AB_FERRAMENTAS, 4, -1, 0},
    {L"Atalhos F1 F2 F3",                  AB_AJUSTES,     0, SEC_MACRO, 0},
    {L"Minimizar ao iniciar",              AB_AJUSTES,     0, SEC_MACRO, 1},
    {L"Espera do reset",                   AB_AJUSTES,     0, SEC_MACRO, 2},
    {L"Tema e cor de destaque",     AB_AJUSTES,     0, SEC_APARENCIA, 0},
    {L"Hive e abelhas",                    AB_AJUSTES,     0, SEC_JOGO, 0},
    {L"Abrir o jogo e servidor privado",   AB_AJUSTES,     0, SEC_JOGO, 1},
    {L"Reconectar se cair",                AB_AJUSTES,     0, SEC_JOGO, 1},
    {L"Canhão ou andando",                 AB_AJUSTES,     0, SEC_JOGO, 1},
    {L"Webhook do Discord",                AB_AJUSTES,     0, SEC_REDE, 0},
    {L"Créditos",                          AB_AJUSTES,     0, SEC_CREDITOS, 0},
};
#define NBUSCA ((int)(sizeof BUSCA / sizeof *BUSCA))
static int achados[NBUSCA], nachados;

static void filtra_busca(void)
{
    nachados = 0;
    for (int i = 0; i < NBUSCA; i++) {
        if (busca_txt[0] && FindNLSStringEx(LOCALE_NAME_USER_DEFAULT, FIND_FROMSTART | LINGUISTIC_IGNORECASE | LINGUISTIC_IGNOREDIACRITIC,
                                            BUSCA[i].t, -1, busca_txt, -1, NULL, NULL, NULL, 0) < 0)
            continue;
        achados[nachados++] = i;
    }
}

static void desenha_busca(void)
{
    alvo(0, 0, LARG, ALT, A_FECHA_POP, 0);
    filtra_busca();
    int n = nachados > 9 ? 9 : nachados;
    double w = 400, x = LARG - PAINEL_X - w, y = 42, h = 56 + (n ? n * 32 + 6 : 34);
    ret(x + 2, y + 4, w, h, 12, AR(0x000000, 60), 0);
    if (estilo_novo) adesivo_ret(x, y, w, h, 16, AR(K_CARTAO, 255), 2.0, 0, 200);
    else ret(x, y, w, h, 12, AR(K_CARTAO, 255), AR(K_BORDA, 255));
    alvo(x, y, w, h, A_NADA, 0);
    ret(x + 10, y + 10, w - 20, 34, 8, AR(K_CAMPO, 255), AR(K_DESTAQUE, 255));
    txt(f_ico_p, K_FRACO, x + 20, y + 10, 18, 34, L"\uE721", DT_VCENTER);
    if (busca_txt[0]) {
        txt(f_txt, K_TEXTO, x + 44, y + 10, w - 64, 34, busca_txt, DT_VCENTER | DT_END_ELLIPSIS);
        double cx = x + 44 + largura(f_txt, busca_txt) + 1;
        if (((int)(agora_ms() / 500)) % 2 == 0) linha(cx, y + 19, cx, y + 35, AR(K_TEXTO, 255));
    } else {
        txt(f_txt, K_APAGADO, x + 44, y + 10, w - 64, 34, L"Buscar uma opção…", DT_VCENTER);
    }
    if (!n) txt(f_peq, K_FRACO, x + 20, y + 52, w - 40, 30, L"nada encontrado", DT_VCENTER);
    for (int k = 0; k < n; k++) {
        const Atalho *a = &BUSCA[achados[k]];
        double ly = y + 52 + k * 32;
        int hv = sobre(A_BUSCA_IR, achados[k]) || (k == 0 && hov_id != A_BUSCA_IR);
        if (hv) ret(x + 8, ly, w - 16, 30, 7, AR(K_CARTAO2, 255), 0);
        txt(f_ico_p, hv ? K_DESTAQUE : K_FRACO, x + 18, ly, 18, 30, ABA_ICO[a->aba], DT_VCENTER);
        txt(f_txt, K_TEXTO, x + 44, ly, w - 150, 30, a->t, DT_VCENTER | DT_END_ELLIPSIS);
        txt(f_peq, K_FRACO, x + w - 110, ly, 94, 30, ABA_NOME[a->aba], DT_VCENTER | DT_RIGHT);
        alvo(x + 8, ly, w - 16, 30, A_BUSCA_IR, achados[k]);
    }
}

/* ------------------------------------------------ dicas */
static void desenha_dica(void)
{
    if (hov_id < 0 || seletor || arrasta_linha >= 0) return;
    const wchar_t *t = NULL;
    for (int i = 0; i < ndicas; i++)
        if (dicas[i].id == hov_id && dicas[i].arg == hov_arg) { t = dicas[i].t; break; }
    if (!t) return;
    RECT ar = {0};
    for (int i = nalvos - 1; i >= 0; i--)
        if (alvos[i].id == hov_id && alvos[i].arg == hov_arg) { ar = alvos[i].r; break; }
    GdipFlush(G, FlushIntentionSync);
    SelectObject(DC, f_peq);
    RECT m = {0, 0, D(260), 0};
    DrawTextW(DC, t, -1, &m, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    double w = m.right / escala + 20, h = m.bottom / escala + 12;
    double x = ar.left / escala, y = ar.bottom / escala + 6;
    if (x + w > LARG - 8) x = LARG - 8 - w;
    if (y + h > ALT - 8) y = ar.top / escala - 6 - h;
    ret(x, y, w, h, 7, AR(0x0F0F11, 245), 0);
    GdipFlush(G, FlushIntentionSync);
    RECT r = {D(x + 10), D(y + 6), D(x + w - 10), D(y + h - 6)};
    SetTextColor(DC, CR(0xF0F0F2));
    DrawTextW(DC, t, -1, &r, DT_WORDBREAK | DT_NOPREFIX);
}

/* ------------------------------------------------ controles nativos */
static void posiciona(HWND h, double x, double y, double w, double hh, int mostra)
{
    if (mostra) SetWindowPos(h, NULL, D(x), D(y), D(w), D(hh), SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(h, mostra ? SW_SHOWNA : SW_HIDE);
}

static void nativos(void)
{
    int pop = seletor || busca || intro_ativo;
    layout_linhas();
    int no_editor = !pop && aba == AB_COLETA && sub[AB_COLETA] == 0 && editando >= 0 && lin_vis[editando];
    int no_sim = !pop && aba == AB_FERRAMENTAS && sub[AB_FERRAMENTAS] == 1;
    const char *atual = no_editor ? ed.campos[editando].padrao : sim.padrao;
    if (no_editor) posiciona(h_padrao, MX + 170, lin_y[editando] + 12, 200, 300, 1);
    else if (no_sim) posiciona(h_padrao, MX + 130, MY + 42, 204, 300, 1);
    else posiciona(h_padrao, 0, 0, 0, 0, 0);
    if (no_editor || no_sim) {
        int sel = -1;
        for (int i = 0; i < npadroes; i++)
            if (!_stricmp(padroes[i].arq, atual)) sel = i;
        SendMessageW(h_padrao, CB_SETCURSEL, sel, 0);
    }
    posiciona(h_log, CX + 22, MY + 186 + 42, CW - 44, MFIM - MY - 186 - 62, !pop && aba == AB_STATUS);
    posiciona(h_veloc, MX + MW - 16 - 130, MY + 30 + 68 + 6, 120, 18, !pop && aba == AB_COLETA && sub[AB_COLETA] == 2);
    int jogo = !pop && aba == AB_AJUSTES && aj_sec == SEC_JOGO;
    posiciona(h_abelhas, AJ_DIR(100) + 10, MY + 62 + 46 + 6, 80, 18, jogo && aj_tab[SEC_JOGO] == 0);
    posiciona(h_servidor, AJ_X + 28, MY + 62 + 84 + 6, AJ_W - 56, 18, jogo && aj_tab[SEC_JOGO] == 1);
    posiciona(h_padrao_novo, MX + 90, MY + 146, 400 - 116, 18, !pop && aba == AB_FERRAMENTAS && sub[AB_FERRAMENTAS] == 2);
    posiciona(h_shrine_item, MX + 26, MY + 120 + 52 + 6, 180, 18, !pop && aba == AB_COLETAVEIS && sub[AB_COLETAVEIS] == 4);
    int rede = !pop && aba == AB_AJUSTES && aj_sec == SEC_REDE;
    posiciona(h_wh_url, AJ_X + 28, MY + 62 + 34 + 6, AJ_W - 56, 18, rede);
    posiciona(h_wh_mencao, AJ_DIR(220) + 10, MY + 62 + 78 + 6, 200, 18, rede);
    posiciona(h_preset_nome, AJ_X + 120, MY + 62 + 6, 200, 18, !pop && aba == AB_AJUSTES && aj_sec == SEC_PRESETS);
}

/* ------------------------------------------------ tema: arquivo, ícone, abelha */
static void tema_arquivo(char *p, size_t n) { snprintf(p, n, "%s\\tema.ini", g_base); }

static void tema_carregar(void)
{
    char p[MAX_PATH], c[16];
    tema_arquivo(p, sizeof p);
    tema_idx = GetPrivateProfileIntA("tema", "indice", 0, p);
    minimizar_ao_iniciar = GetPrivateProfileIntA("tema", "minimizar_ao_iniciar", 0, p) != 0;
    abertura = GetPrivateProfileIntA("tema", "abertura", 1, p) != 0;
    estilo_novo = GetPrivateProfileIntA("tema", "estilo", 1, p) != 0;
    char ev[16] = "";
    if (GetEnvironmentVariableA("COLMEIA_ESTILO", ev, sizeof ev) && !_stricmp(ev, "novo")) estilo_novo = 1;
    GetPrivateProfileStringA("tema", "cor", "", c, sizeof c, p);
    if (tema_idx >= 0 && tema_idx < NTEMAS) tema_cor = TEMAS[tema_idx].cor;
    else if (tema_idx == TEMA_PERSONALIZADO && c[0]) tema_cor = (unsigned)strtoul(c, NULL, 16) & 0xFFFFFF;
    else { tema_idx = 0; tema_cor = TEMAS[0].cor; }
}

static void tema_salvar(void)
{
    char p[MAX_PATH], v[16];
    tema_arquivo(p, sizeof p);
    snprintf(v, sizeof v, "%d", tema_idx);
    WritePrivateProfileStringA("tema", "indice", v, p);
    snprintf(v, sizeof v, "%06X", tema_cor);
    WritePrivateProfileStringA("tema", "cor", v, p);
    WritePrivateProfileStringA("tema", "minimizar_ao_iniciar", minimizar_ao_iniciar ? "1" : "0", p);
    WritePrivateProfileStringA("tema", "abertura", abertura ? "1" : "0", p);
}

static HICON icone_lado(int lado)
{
    GpBitmap *b;
    GpGraphics *g;
    HICON h = NULL;
    if (!rosto || GdipCreateBitmapFromScan0(lado, lado, 0, PixelFormat32bppARGB, NULL, &b) != Ok) return NULL;
    GdipGetImageGraphicsContext((GpImage *)b, &g);
    GdipSetInterpolationMode(g, InterpolationModeHighQualityBicubic);
    GdipSetPixelOffsetMode(g, PixelOffsetModeHalf);
    GdipDrawImageRectI(g, (GpImage *)rosto, 0, 0, lado, lado);
    GdipDeleteGraphics(g);
    GdipCreateHICONFromBitmap(b, &h);
    GdipDisposeImage((GpImage *)b);
    return h;
}

/* rosto da abelha: cor = fundo + t·(destaque − fundo), seguindo o mapa gerado da arte original */
static void pinta_icone(void)
{
    if (!rosto_mapa) return;
    int w = ((const int32_t *)rosto_mapa)[0], h = ((const int32_t *)rosto_mapa)[1];
    const uint8_t *d = rosto_mapa + 8;
    if (!rosto_px) rosto_px = malloc((size_t)w * h * 4);
    if (!rosto_px) return;
    for (int i = 0; i < w * h; i++) {
        unsigned c = mix(K_ROSTO_FUNDO, DEST, d[2 * i] / 255.0), a = d[2 * i + 1];
        unsigned r = ((c >> 16) & 255) * a / 255, g = ((c >> 8) & 255) * a / 255, b = (c & 255) * a / 255;
        rosto_px[i] = a << 24 | r << 16 | g << 8 | b;
    }
    if (rosto) GdipDisposeImage((GpImage *)rosto);
    rosto = NULL;
    GdipCreateBitmapFromScan0(w, h, w * 4, PixelFormat32bppPARGB, (BYTE *)rosto_px, &rosto);
    HICON g = icone_lado(GetSystemMetrics(SM_CXICON)), p = icone_lado(GetSystemMetrics(SM_CXSMICON));
    if (g_janela) {
        SendMessageW(g_janela, WM_SETICON, ICON_BIG, (LPARAM)g);
        SendMessageW(g_janela, WM_SETICON, ICON_SMALL, (LPARAM)p);
    }
    if (ico_grande) DestroyIcon(ico_grande);
    if (ico_peq) DestroyIcon(ico_peq);
    ico_grande = g;
    ico_peq = p;
    if (g_janela && bandeja.cbSize) bandeja_icone(NIM_MODIFY);
}

/* abelha: só as partes laranja (listra e rosto) puxam pra cor do tema; corpo e asas ficam */
static void pinta_bgra(const uint8_t *src, int w, int h, uint8_t **px, GpBitmap **bmp)
{
    if (!src || w <= 0 || h <= 0) return;
    size_t n = (size_t)w * h;
    if (!*px) *px = malloc(n * 4);
    if (!*px) return;
    for (size_t i = 0; i < n; i++) {
        const uint8_t *s = src + i * 4;
        uint8_t *o = *px + i * 4;
        unsigned a = s[3];
        memcpy(o, s, 4);
        if (!a) continue;
        double b = s[0] * 255.0 / a, g = s[1] * 255.0 / a, r = s[2] * 255.0 / a;
        double m = g > b ? g : b, peso = (r - m - 30) / 70;
        if (peso <= 0) continue;
        if (peso > 1) peso = 1;
        double k = r / 243.0;
        double nr = ((DEST >> 16) & 255) * k, ng = ((DEST >> 8) & 255) * k, nb = (DEST & 255) * k;
        r += (nr - r) * peso; g += (ng - g) * peso; b += (nb - b) * peso;
        o[0] = (uint8_t)fmin(255, b * a / 255 + 0.5);
        o[1] = (uint8_t)fmin(255, g * a / 255 + 0.5);
        o[2] = (uint8_t)fmin(255, r * a / 255 + 0.5);
    }
    if (*bmp) GdipDisposeImage((GpImage *)*bmp);
    *bmp = NULL;
    GdipCreateBitmapFromScan0(w, h, w * 4, PixelFormat32bppPARGB, *px, bmp);
}

static void pinta_abelha(void)
{
    pinta_bgra(abelha_src, abelha_w, abelha_h, &abelha_px, &abelha);
    pinta_bgra(wordmark_src, wordmark_w, wordmark_h, &wordmark_px, &wordmark);
}

static void aplica_tema(int salvar)
{
    P = ESCURO;
    DEST = tema_cor;
    DEST_ESC = mix(DEST, 0x000000, 0.18);
    DEST_TXT = lum(DEST) > 0.62 ? 0x16161A : 0xFFFFFF;
    if (b_campo) DeleteObject(b_campo);
    if (b_log) DeleteObject(b_log);
    b_campo = CreateSolidBrush(CR(K_CAMPO));
    b_log = CreateSolidBrush(CR(K_LOG));
    pinta_icone();
    pinta_icones();
    pinta_abelha();
    if (g_janela) {
        BOOL escuro = TRUE;
        if (FAILED(DwmSetWindowAttribute(g_janela, 20, &escuro, sizeof escuro)))
            DwmSetWindowAttribute(g_janela, 19, &escuro, sizeof escuro);
        COLORREF barra = CR(K_FUNDO), letra = CR(K_TEXTO);
        DwmSetWindowAttribute(g_janela, 35, &barra, sizeof barra);
        DwmSetWindowAttribute(g_janela, 36, &letra, sizeof letra);
        if (h_log) SetWindowTheme(h_log, L"DarkMode_Explorer", NULL);
        if (h_padrao) SetWindowTheme(h_padrao, L"DarkMode_CFD", NULL);
        RedrawWindow(g_janela, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_FRAME | RDW_ERASE);
        if (h_mini) InvalidateRect(h_mini, NULL, FALSE);
    }
    if (salvar) tema_salvar();
}

static void escolhe_cor(void)
{
    typedef BOOL (WINAPI *ChooseColorFn)(LPCHOOSECOLORW);
    HMODULE m = LoadLibraryW(L"comdlg32.dll");
    if (!m) return;
    ChooseColorFn f = NULL;
    FARPROC fp = GetProcAddress(m, "ChooseColorW");
    if (fp) memcpy(&f, &fp, sizeof f);
    static COLORREF minhas[16];
    CHOOSECOLORW cc = {sizeof cc};
    cc.hwndOwner = g_janela;
    cc.rgbResult = CR(tema_cor);
    cc.lpCustColors = minhas;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (f && f(&cc)) {
        tema_idx = TEMA_PERSONALIZADO;
        tema_cor = (unsigned)GetRValue(cc.rgbResult) << 16 | (unsigned)GetGValue(cc.rgbResult) << 8 | GetBValue(cc.rgbResult);
        aplica_tema(1);
    }
    FreeLibrary(m);
}

/* ------------------------------------------------ ações */
static void preset_gravar(void);
static void salva(void)
{
    preset_gravar();
    if (macro_rodando()) {
        mudou_rodando = 1;
        if (!avisou_rodando) LOG("Mudanças salvas; valem na próxima viagem.");
        avisou_rodando = 1;
    }
}

/* a captura lê os pixels da tela: se a janela estiver por cima do Roblox, sai da frente.
 * Fica pendente até o Roblox aparecer (o macro pode estar abrindo o jogo). Uma vez por Iniciar. */
typedef struct { HMONITOR evita; RECT area; int achou; } OutroMon;
static BOOL CALLBACK monitor_cb(HMONITOR m, HDC dc, LPRECT r, LPARAM l)
{
    (void)dc; (void)r;
    OutroMon *o = (OutroMon *)l;
    if (m == o->evita) return TRUE;
    MONITORINFO mi = {sizeof mi};
    GetMonitorInfoW(m, &mi);
    o->area = mi.rcWork;
    o->achou = 1;
    return FALSE;
}
static int outro_monitor(const RECT *jogo, RECT *area)
{
    OutroMon o = {MonitorFromRect(jogo, MONITOR_DEFAULTTONEAREST), {0, 0, 0, 0}, 0};
    EnumDisplayMonitors(NULL, NULL, monitor_cb, (LPARAM)&o);
    *area = o.area;
    return o.achou;
}

static void sai_da_frente(void)
{
    if (!macro_rodando()) { minimizar_pend = 0; return; }
    RECT rb, eu, x;
    if (!rbx_cliente(&rb)) return;
    if (minimizar_ao_iniciar) {
        minimizar_pend = 0;
        if (!IsIconic(g_janela) && IsWindowVisible(g_janela)) {
            ShowWindow(g_janela, SW_MINIMIZE);
            LOG("Janela minimizada (Ajustes > Macro > Captura).");
        }
        return;
    }
    /* o RECONHECIMENTO escolhe o jeito de capturar na primeira leitura: espera ele decidir */
    const char *met = tela_metodo();
    if (!met || !strncmp(met, "ainda", 5)) return;
    minimizar_pend = 0;
    if (!strncmp(met, "PrintWindow", 11)) return;      /* lê o Roblox mesmo coberto: a janela pode ficar */
    if (IsIconic(g_janela) || !IsWindowVisible(g_janela)) return;
    GetWindowRect(g_janela, &eu);
    if (!IntersectRect(&x, &eu, &rb)) return;
    RECT a;
    if (outro_monitor(&rb, &a)) {
        int cheia = IsZoomed(g_janela);
        if (cheia) { ShowWindow(g_janela, SW_SHOWNOACTIVATE); ShowWindow(g_janela, SW_RESTORE); GetWindowRect(g_janela, &eu); }
        int w = eu.right - eu.left, h = eu.bottom - eu.top;
        SetWindowPos(g_janela, NULL, a.left + (a.right - a.left - w) / 2, a.top + (a.bottom - a.top - h) / 2,
                     0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        if (cheia) ShowWindow(g_janela, SW_SHOWMAXIMIZED);
        LOG("Janela movida pro outro monitor pra não tapar o jogo.");
    } else {
        ShowWindow(g_janela, SW_MINIMIZE);
        LOG("Janela minimizada pra não tapar o jogo (só tem um monitor).");
    }
}

static void iniciar(void)
{
    if (macro_rodando()) return;
    salva();
    avisou_rodando = 0;
    mudou_rodando = 0;
    if (macro_iniciar()) {
        minimizar_pend = 1;
        sai_da_frente();
    }
}

/* ------------------------------------------------ presets: presets\<nome>.ini; o config.ini é sempre o ativo */
static void preset_arq(const wchar_t *nome, char *p, size_t n)
{
    char a[200];
    WideCharToMultiByte(CP_ACP, 0, nome, -1, a, sizeof a, NULL, NULL);
    snprintf(p, n, "%s\\presets\\%s.ini", g_base, a);
}

static void preset_ativo(wchar_t *w, size_t n)
{
    if (!ed.preset[0] || !MultiByteToWideChar(CP_UTF8, 0, ed.preset, -1, w, (int)n)) wcsncpy(w, L"Padrão", n);
}

static int compara_nome(const void *a, const void *b) { return _wcsicmp((const wchar_t *)a, (const wchar_t *)b); }

static void presets_listar(void)
{
    char pad[MAX_PATH];
    wchar_t wp[MAX_PATH];
    snprintf(pad, sizeof pad, "%s\\presets\\*.ini", g_base);
    MultiByteToWideChar(CP_ACP, 0, pad, -1, wp, MAX_PATH);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(wp, &fd);
    npresets = 0;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            wchar_t *p = wcsrchr(fd.cFileName, L'.');
            if (p) *p = 0;
            wcsncpy(presets_nome[npresets], fd.cFileName, 63);
            presets_nome[npresets][63] = 0;
            npresets++;
        } while (npresets < MAX_PRESETS && FindNextFileW(h, &fd));
        FindClose(h);
    }
    qsort(presets_nome, npresets, sizeof presets_nome[0], compara_nome);
}

static int preset_idx_ativo(void)
{
    wchar_t a[64];
    preset_ativo(a, 64);
    for (int i = 0; i < npresets; i++) if (!_wcsicmp(presets_nome[i], a)) return i;
    return -1;
}

static void preset_lembrar(void)          /* tema.ini guarda o nome também (se o config.c ainda não gravar) */
{
    char p[MAX_PATH];
    snprintf(p, sizeof p, "%s\\tema.ini", g_base);
    WritePrivateProfileStringA("tema", "preset", ed.preset, p);
}

static void preset_gravar(void)           /* config.ini + presets\<ativo>.ini */
{
    wchar_t a[64];
    char p[MAX_PATH];
    cfg_salvar(&ed, g_conf);
    preset_ativo(a, 64);
    preset_arq(a, p, sizeof p);
    cfg_salvar(&ed, p);
}

static void recarrega_caixas(void)
{
    char v[64];
    carregando = 1;
    snprintf(v, sizeof v, "%d", ed.hive_slots);
    SetWindowTextA(h_abelhas, v);
    snprintf(v, sizeof v, "%g", ed.velocidade);
    SetWindowTextA(h_veloc, v);
    SetWindowTextA(h_servidor, ed.servidor);
    SetWindowTextA(h_wh_url, ed.extras.webhook.url);
    SetWindowTextA(h_wh_mencao, ed.extras.webhook.mencao_id);
    SetWindowTextA(h_shrine_item, ed.extras.shrine_item);
    carregando = 0;
}

static void preset_usar(const Config *n, const wchar_t *nome)
{
    ed = *n;
    WideCharToMultiByte(CP_UTF8, 0, nome, -1, ed.preset, sizeof ed.preset, NULL, NULL);
    editando = -1;
    previa_chave[0] = 0;
    apagar_conf = -1;
    preset_gravar();
    preset_lembrar();
    presets_listar();
    recarrega_caixas();
    LOG("Preset ativo: %s", ed.preset);
}

static void preset_trocar(const wchar_t *nome)
{
    char p[MAX_PATH];
    Config n;
    preset_gravar();                      /* guarda o atual antes de trocar */
    cfg_padrao(&n);
    preset_arq(nome, p, sizeof p);
    if (!cfg_carregar(&n, p)) { LOG("Não consegui ler o preset."); return; }
    preset_usar(&n, nome);
}

static int nome_preset(wchar_t *w, size_t n)   /* lê e limpa o nome da caixa; 0 = vazio */
{
    wchar_t t[64], *o = w;
    GetWindowTextW(h_preset_nome, t, 64);
    for (wchar_t *c = t; *c && (size_t)(o - w) + 1 < n; c++)
        if (!wcschr(L"\\/:*?\"<>|.", *c) && *c >= 32) *o++ = *c;
    *o = 0;
    while (o > w && o[-1] == L' ') *--o = 0;
    wchar_t *ini = w;
    while (*ini == L' ') ini++;
    memmove(w, ini, (wcslen(ini) + 1) * sizeof *w);
    if (!w[0]) { LOG("Digite um nome pro preset."); return 0; }
    for (int i = 0; i < npresets; i++)
        if (!_wcsicmp(presets_nome[i], w)) { LOG("Já existe um preset com esse nome."); return 0; }
    return 1;
}

static void preset_criar(int copiar_atual)
{
    wchar_t nome[64];
    char p[MAX_PATH];
    if (!nome_preset(nome, 64)) return;
    preset_gravar();
    Config n;
    if (copiar_atual) n = ed; else cfg_padrao(&n);
    preset_arq(nome, p, sizeof p);
    cfg_salvar(&n, p);
    SetWindowTextW(h_preset_nome, L"");
    preset_usar(&n, nome);
}

static void preset_renomear(int i)
{
    wchar_t nome[64];
    char de[MAX_PATH], para[MAX_PATH];
    if (!nome_preset(nome, 64)) return;
    int ativo = i == preset_idx_ativo();
    preset_arq(presets_nome[i], de, sizeof de);
    preset_arq(nome, para, sizeof para);
    if (!MoveFileA(de, para)) { LOG("Não consegui renomear o preset."); return; }
    SetWindowTextW(h_preset_nome, L"");
    if (ativo) {
        WideCharToMultiByte(CP_UTF8, 0, nome, -1, ed.preset, sizeof ed.preset, NULL, NULL);
        preset_gravar();
        preset_lembrar();
    }
    presets_listar();
}

static void preset_duplicar(int i)
{
    wchar_t nome[64];
    char de[MAX_PATH], para[MAX_PATH];
    preset_arq(presets_nome[i], de, sizeof de);
    for (int k = 1; k < 100; k++) {
        swprintf(nome, 64, k == 1 ? L"%ls (cópia)" : L"%ls (cópia %d)", presets_nome[i], k);
        preset_arq(nome, para, sizeof para);
        if (GetFileAttributesA(para) == INVALID_FILE_ATTRIBUTES) break;
    }
    if (!CopyFileA(de, para, TRUE)) { LOG("Não consegui duplicar o preset."); return; }
    presets_listar();
}

static void preset_apagar(int i)          /* vai pra Lixeira, dá pra recuperar */
{
    if (i == preset_idx_ativo()) { LOG("Troque de preset antes de apagar o ativo."); return; }
    char p[MAX_PATH];
    wchar_t w[MAX_PATH + 2] = {0};
    preset_arq(presets_nome[i], p, sizeof p);
    MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH);
    SHFILEOPSTRUCTW op = {0};
    op.hwnd = g_janela;
    op.wFunc = FO_DELETE;
    op.pFrom = w;
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    if (SHFileOperationW(&op) == 0) LOG("Preset apagado (está na Lixeira).");
    apagar_conf = -1;
    presets_listar();
}

static void preset_passo(int dir)
{
    if (npresets < 2) return;
    int i = preset_idx_ativo();
    i = i < 0 ? 0 : (i + (dir ? 1 : npresets - 1)) % npresets;
    preset_trocar(presets_nome[i]);
}

static void presets_iniciar(void)
{
    char p[MAX_PATH];
    snprintf(p, sizeof p, "%s\\presets", g_base);
    CreateDirectoryA(p, NULL);
    if (!ed.preset[0]) {
        snprintf(p, sizeof p, "%s\\tema.ini", g_base);
        GetPrivateProfileStringA("tema", "preset", "", ed.preset, sizeof ed.preset, p);
    }
    if (!ed.preset[0]) WideCharToMultiByte(CP_UTF8, 0, L"Padrão", -1, ed.preset, sizeof ed.preset, NULL, NULL);
    wchar_t a[64];
    preset_ativo(a, 64);
    preset_arq(a, p, sizeof p);
    if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) cfg_salvar(&ed, p);
    preset_lembrar();
    presets_listar();
}

static void botao_txt(double x, double y, double w, const wchar_t *rot, int id, int arg, int tipo)
{
    /* tipo 0 = contorno, 1 = cheio, 2 = perigo */
    double l = luz(id, arg), enc = aperto(id, arg) * 1.2;
    unsigned fundo = tipo == 1 ? mix(K_DESTAQUE, K_DEST_ESC, l) : tipo == 2 ? mix(K_CAMPO, K_PERIGO, l) : mix(K_CAMPO, K_BORDA, l);
    unsigned cor = tipo == 1 ? DEST_TXT : tipo == 2 ? mix(K_PERIGO, K_BRANCO, l) : K_TEXTO;
    if (estilo_novo && tipo == 1) adesivo_ret(x, y + enc, w, 28, 14, AR(fundo, 255), 1.6, 3 - enc, 255);
    else if (estilo_novo) ret(x, y + enc, w, 28, 14, AR(fundo, 255), AR(tipo == 2 ? K_PERIGO : BORDA_N, tipo == 2 ? 140 : BORDA_N_A + 30));
    else
    ret(x + enc, y + enc, w - 2 * enc, 28 - 2 * enc, 7, AR(fundo, 255), tipo == 1 ? 0 : AR(tipo == 2 ? K_PERIGO : K_BORDA, tipo == 2 ? 140 : 255));
    txt(f_peq, cor, x, y, w, 28, rot, DT_CENTER | DT_VCENTER);
    alvo(x, y, w, 28, id, arg);
}

static void desenha_presets(double y)
{
    rotulo(AJ_X + 18, y, 30, L"Nome", L"Digite um nome e crie um preset novo (com os ajustes padrão) ou salve o atual com outro nome. Também serve pra renomear.");
    caixa_texto(AJ_X + 110, y, 220);
    botao_txt(AJ_X + 342, y + 1, 70, L"Novo", A_PRESET_NOVO, 0, 1);
    botao_txt(AJ_X + 418, y + 1, 104, L"Salvar como", A_PRESET_SALVAR_COMO, 0, 1);
    linha(AJ_X + 16, y + 42, AJ_X + AJ_W - 16, y + 42, AR(K_BORDA, 255));
    secao_titulo(AJ_X + 18, y + 52, L"PRESETS SALVOS");
    int ativo = preset_idx_ativo(), max = (int)((MFIM - 30 - (y + 78)) / 40);
    for (int i = 0; i < npresets && i < max; i++) {
        double ly = y + 78 + i * 40;
        int sel = i == ativo;
        ret(AJ_X + 16, ly, AJ_W - 32, 34, 8, AR(sel ? K_CAMPO : K_CARTAO2, 255), AR(sel ? K_DESTAQUE : K_BORDA, 255));
        txt(sel ? f_h2 : f_txt, K_TEXTO, AJ_X + 30, ly, 200, 34, presets_nome[i], DT_VCENTER | DT_END_ELLIPSIS);
        double bx = AJ_X + AJ_W - 16 - 8;
        bx -= 76; botao_txt(bx, ly + 3, 76, apagar_conf == i ? L"Confirmar" : L"Apagar", A_PRESET_APAGAR, i, sel ? 0 : 2);
        bx -= 82; botao_txt(bx, ly + 3, 76, L"Duplicar", A_PRESET_DUPLICAR, i, 0);
        bx -= 82; botao_txt(bx, ly + 3, 76, L"Renomear", A_PRESET_RENOMEAR, i, 0);
        if (sel) {
            ret(bx - 68, ly + 7, 60, 20, 10, AR(K_DESTAQUE, 40), AR(K_DESTAQUE, 160));
            txt(f_mini, K_DESTAQUE, bx - 68, ly + 7, 60, 20, L"ativo", DT_CENTER | DT_VCENTER);
        } else {
            botao_txt(bx - 82, ly + 3, 76, L"Usar", A_PRESET_USAR, i, 1);
        }
    }
    if (npresets > max) {
        wchar_t s[64];
        swprintf(s, 64, L"+ %d presets (troque pelo < > da barra de baixo)", npresets - max);
        txt(f_peq, K_FRACO, AJ_X + 18, MFIM - 58, AJ_W - 36, 20, s, DT_VCENTER);
    }
    txt(f_peq, K_FRACO, AJ_X + 18, MFIM - 34, AJ_W - 36, 20,
        L"O config.ini é sempre o preset ativo; toda mudança salva na hora.", DT_VCENTER);
}

/* ------------------------------------------------ bandeja e janelinha */
static void bandeja_icone(DWORD acao)
{
    bandeja.cbSize = sizeof bandeja;
    bandeja.hWnd = g_janela;
    bandeja.uID = 1;
    bandeja.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    bandeja.uCallbackMessage = WM_BANDEJA;
    bandeja.hIcon = ico_peq;
    wcscpy(bandeja.szTip, L"Colmeia");
    Shell_NotifyIconW(acao, &bandeja);
}

static void bandeja_aviso(const wchar_t *titulo, const wchar_t *texto)
{
    bandeja.uFlags = NIF_INFO;
    wcsncpy(bandeja.szInfoTitle, titulo, 63);
    wcsncpy(bandeja.szInfo, texto, 255);
    bandeja.dwInfoFlags = NIIF_NONE;
    Shell_NotifyIconW(NIM_MODIFY, &bandeja);
}

#define MINI_W 300
#define MINI_H 228
typedef struct { RECT r; int id; } MiniAlvo;
static MiniAlvo mini_al[6];
static int nmini, mini_hov = -1;

static void mini_botao(double x, double y, double w, const wchar_t *ico, const wchar_t *rot, int id, int cheio, int ativo)
{
    int h = ativo && mini_hov == id;
    unsigned fundo = cheio ? (ativo ? (h ? K_DEST_ESC : K_DESTAQUE) : mix(K_DESTAQUE, K_CARTAO, 0.6))
                           : (h ? (id == ID_SAIR ? K_PERIGO : K_BORDA) : K_CARTAO2);
    unsigned cor = cheio ? (ativo ? DEST_TXT : mix(DEST_TXT, K_CARTAO, 0.45)) : (h && id == ID_SAIR ? K_BRANCO : K_TEXTO);
    if (estilo_novo && cheio) adesivo_favo(x, y, w, 30, AR(fundo, 255), ativo ? 1.8 : 1.0, ativo ? 3 : 1.5, ativo ? 255 : 90);
    else if (estilo_novo) cartao_n(x, y, w, 30, 15, fundo, BORDA_N, BORDA_N_A + 20);
    else ret(x, y, w, 30, 8, AR(fundo, 255), cheio ? 0 : AR(K_BORDA, 255));
    txt(f_ico_p, cor, x + (estilo_novo && cheio ? 16 : 12), y, 16, 30, ico, DT_VCENTER);
    txt(estilo_novo ? f_aba_n : f_btn, cor, x + (estilo_novo && cheio ? 38 : 34), y, w - 44, 30, rot, DT_VCENTER);
    if (ativo && nmini < 6) mini_al[nmini++] = (MiniAlvo){{D(x), D(y), D(x + w), D(y + 30)}, id};
}

static void pinta_mini(HWND h)
{
    PAINTSTRUCT ps;
    HDC tela = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    HDC dc_salvo = DC;
    GpGraphics *g_salvo = G;
    DC = CreateCompatibleDC(tela);
    HBITMAP bmp = CreateCompatibleBitmap(tela, rc.right, rc.bottom);
    HGDIOBJ velho = SelectObject(DC, bmp);
    SetBkMode(DC, TRANSPARENT);
    GdipCreateFromHDC(DC, &G);
    GdipSetSmoothingMode(G, SmoothingModeAntiAlias);
    GdipSetPixelOffsetMode(G, PixelOffsetModeHalf);
    GpSolidFill *b;
    GdipCreateSolidFill(AR(K_CARTAO, 255), &b);
    GdipFillRectangle(G, (GpBrush *)b, 0, 0, (float)rc.right, (float)rc.bottom);
    GdipDeleteBrush((GpBrush *)b);
    nmini = 0;

    int rod = macro_rodando();
    wchar_t s[96];
    desenha_logo(26, 24, 24, 255);
    txt(f_h2, K_TEXTO, 46, 10, 120, 28, L"Colmeia", DT_VCENTER);
    const wchar_t *est = rod ? (g_pausa ? L"Pausado" : L"Rodando") : L"Parado";
    unsigned ce = rod ? (g_pausa ? K_AMARELO : K_VERDE) : K_FRACO;
    double we = largura(f_peq, est) + 26;
    ret(MINI_W - 14 - we, 14, we, 22, 11, AR(ce, 34), AR(ce, 120));
    bola(MINI_W - 14 - we + 11, 25, 3.5, AR(ce, 255));
    txt(f_peq, ce, MINI_W - 14 - we + 18, 14, we - 20, 22, est, DT_VCENTER);
    linha(12, 46, MINI_W - 12, 46, AR(K_BORDA, 255));

    txt(f_peq, K_FRACO, 14, 54, 80, 24, L"Campo", DT_VCENTER);
    if (rod && cfg.ncampos > 0) wcscpy(s, info(cfg.campos[g_viagem_idx % cfg.ncampos].campo)->nome);
    else wcscpy(s, L"—");
    txt(f_h2, K_TEXTO, 90, 54, MINI_W - 104, 24, s, DT_VCENTER | DT_RIGHT | DT_END_ELLIPSIS);
    txt(f_peq, K_FRACO, 14, 78, 80, 24, L"Fase", DT_VCENTER);
    MultiByteToWideChar(CP_UTF8, 0, rod ? g_fase : "pronto", -1, s, 96);
    txt(f_txt, K_TEXTO, 90, 78, MINI_W - 104, 24, s, DT_VCENTER | DT_RIGHT | DT_END_ELLIPSIS);
    txt(f_peq, K_FRACO, 14, 102, 80, 24, L"Mochila", DT_VCENTER);
    if (st_mochila >= 0) swprintf(s, 96, L"%d%%", st_mochila); else wcscpy(s, L"—");
    txt(f_h2, K_TEXTO, 90, 102, MINI_W - 104, 24, s, DT_VCENTER | DT_RIGHT);
    ret(14, 130, MINI_W - 28, 6, 3, AR(K_CAMPO, 255), 0);
    if (st_mochila > 0) ret(14, 130, (MINI_W - 28) * (st_mochila > 100 ? 100 : st_mochila) / 100.0, 6, 3, AR(K_DESTAQUE, 255), 0);

    double bw = (MINI_W - 28 - 8) / 2.0;
    if (rod) mini_botao(14, 146, bw, g_pausa ? L"\uE768" : L"\uE769", g_pausa ? L"Seguir" : L"Pausar", ID_PAUSAR, 1, 1);
    else mini_botao(14, 146, bw, L"\uE768", L"Iniciar", ID_INICIAR, 1, 1);
    mini_botao(14 + bw + 8, 146, bw, L"\uE71A", L"Parar", ID_PARAR, 1, rod);
    mini_botao(14, 182, bw, L"\uE8A7", L"Abrir janela", ID_ABRIR, 0, 1);
    mini_botao(14 + bw + 8, 182, bw, L"\uE7E8", L"Sair", ID_SAIR, 0, 1);

    GdipFlush(G, FlushIntentionSync);
    GdipDeleteGraphics(G);
    BitBlt(tela, 0, 0, rc.right, rc.bottom, DC, 0, 0, SRCCOPY);
    SelectObject(DC, velho);
    DeleteObject(bmp);
    DeleteDC(DC);
    DC = dc_salvo;
    G = g_salvo;
    EndPaint(h, &ps);
}

static LRESULT CALLBACK mini_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: pinta_mini(h); return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE) ShowWindow(h, SW_HIDE);   /* clicou fora */
        return 0;
    case WM_MOUSEMOVE: {
        POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        int id = -1;
        for (int i = 0; i < nmini; i++) if (PtInRect(&mini_al[i].r, p)) id = mini_al[i].id;
        if (id != mini_hov) { mini_hov = id; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, h, 0};
        TrackMouseEvent(&t);
        return 0;
    }
    case WM_MOUSELEAVE: mini_hov = -1; InvalidateRect(h, NULL, FALSE); return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && mini_hov >= 0) { SetCursor(LoadCursor(NULL, IDC_HAND)); return TRUE; }
        break;
    case WM_LBUTTONUP: {
        POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        for (int i = 0; i < nmini; i++)
            if (PtInRect(&mini_al[i].r, p)) {
                int id = mini_al[i].id;
                if (id == ID_ABRIR || id == ID_SAIR) ShowWindow(h, SW_HIDE);
                SendMessageW(g_janela, WM_COMMAND, id, 0);
                InvalidateRect(h, NULL, FALSE);
                break;
            }
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) ShowWindow(h, SW_HIDE);
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

static void mini_mostrar(void)
{
    if (!h_mini) {
        WNDCLASSEXW wc = {sizeof wc};
        wc.lpfnWndProc = mini_proc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.lpszClassName = L"ColmeiaMini";
        RegisterClassExW(&wc);
        h_mini = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, wc.lpszClassName, L"Colmeia", WS_POPUP | WS_BORDER,
                                 0, 0, D(MINI_W), D(MINI_H), NULL, NULL, wc.hInstance, NULL);
        DWORD canto = 2;                                   /* cantos arredondados do Windows 11 */
        DwmSetWindowAttribute(h_mini, 33, &canto, sizeof canto);
    }
    COLORREF borda = CR(K_BORDA);
    DwmSetWindowAttribute(h_mini, 34, &borda, sizeof borda);
    RECT a;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &a, 0);
    SetWindowPos(h_mini, HWND_TOPMOST, a.right - D(MINI_W) - D(12), a.bottom - D(MINI_H) - D(12),
                 D(MINI_W), D(MINI_H), SWP_SHOWWINDOW);
    SetForegroundWindow(h_mini);
    InvalidateRect(h_mini, NULL, FALSE);
}

static void menu_bandeja(void)
{
    int rod = macro_rodando();
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, ID_ABRIR, L"Abrir");
    if (rod) AppendMenuW(m, MF_STRING, ID_PAUSAR, g_pausa ? L"Seguir" : L"Pausar");
    else AppendMenuW(m, MF_STRING, ID_INICIAR, L"Iniciar");
    AppendMenuW(m, MF_STRING | (rod ? 0 : MF_GRAYED), ID_PARAR, L"Parar");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, ID_SAIR, L"Sair");
    SetMenuDefaultItem(m, ID_ABRIR, FALSE);
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(g_janela);
    TrackPopupMenu(m, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, p.x, p.y, 0, g_janela, NULL);
    PostMessageW(g_janela, WM_NULL, 0, 0);
    DestroyMenu(m);
}

static void abrir_janela(void)
{
    ShowWindow(g_janela, SW_SHOW);
    if (IsIconic(g_janela)) ShowWindow(g_janela, SW_RESTORE);
    SetForegroundWindow(g_janela);
}

static void sair(void)
{
    salva();
    macro_encerrar();                     /* para o macro e solta as teclas */
    Shell_NotifyIconW(NIM_DELETE, &bandeja);
    if (h_mini) DestroyWindow(h_mini);
    DestroyWindow(g_janela);
}



/* ------------------------------------------------ padrões: importar e criar */
static void recarrega_padroes(void)
{
    lista_padroes();
    SendMessageW(h_padrao, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < npadroes; i++) SendMessageW(h_padrao, CB_ADDSTRING, 0, (LPARAM)padroes[i].nome);
    nativos();
}

/* nome de padrão no formato do FERRAMENTAS (padrao_nome_ok): letras, números, _ e -.
 * Tira acento ("Sanduíche" -> "Sanduiche"), troca o resto por _ e acha um nome livre (_2, _3...). */
static int nome_padrao_livre(const wchar_t *orig, char *nome, size_t n)
{
    wchar_t dec[128];
    int k = NormalizeString(NormalizationD, orig, -1, dec, 128);
    if (k <= 0) wcsncpy(dec, orig, 127), dec[127] = 0;
    char base[61];
    size_t j = 0;
    for (const wchar_t *c = dec; *c && j < 50; c++) {
        if (*c >= 0x300 && *c <= 0x36F) continue;               /* acento solto */
        if ((*c >= L'a' && *c <= L'z') || (*c >= L'A' && *c <= L'Z') || (*c >= L'0' && *c <= L'9') || *c == L'-' || *c == L'_')
            base[j++] = (char)*c;
        else if (j && base[j - 1] != '_')
            base[j++] = '_';
    }
    while (j && base[j - 1] == '_') j--;
    base[j] = 0;
    if (!base[0]) snprintf(base, sizeof base, "padrao");
    for (int v = 1; v < 100; v++) {
        if (v == 1) snprintf(nome, n, "%s", base);
        else snprintf(nome, n, "%s_%d", base, v);
        if (padrao_nome_ok(nome) && !padrao_existe(nome)) return 1;
    }
    return 0;
}

static void importar_padrao(void)
{
    typedef BOOL (WINAPI *AbrirFn)(LPOPENFILENAMEW);
    HMODULE m = LoadLibraryW(L"comdlg32.dll");
    if (!m) return;
    AbrirFn f = NULL;
    FARPROC fp = GetProcAddress(m, "GetOpenFileNameW");
    if (fp) memcpy(&f, &fp, sizeof f);
    wchar_t arq[MAX_PATH] = L"";
    OPENFILENAMEW o = {sizeof o};
    o.hwndOwner = g_janela;
    o.lpstrFilter = L"Padrões (*.lua, *.ahk)\0*.lua;*.ahk\0Todos os arquivos\0*.*\0";
    o.lpstrFile = arq;
    o.nMaxFile = MAX_PATH;
    o.lpstrTitle = L"Importar padrão";
    o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    BOOL ok = f && f(&o);
    FreeLibrary(m);
    if (!ok) return;

    wchar_t base[100], *b = wcsrchr(arq, L'\\'), *ext;
    wcsncpy(base, b ? b + 1 : arq, 99);
    base[99] = 0;
    ext = wcsrchr(base, L'.');
    int ahk = ext && !_wcsicmp(ext, L".ahk"), lua = ext && !_wcsicmp(ext, L".lua");
    if (ext) *ext = 0;
    if (!ahk && !lua) { LOG("Escolha um arquivo .lua ou .ahk."); return; }
    char u[64];
    if (!nome_padrao_livre(base, u, sizeof u)) { LOG("Não achei um nome livre pro padrão."); return; }
    if (lua) {
        char destino[MAX_PATH];
        wchar_t d[MAX_PATH];
        snprintf(destino, sizeof destino, "%s\\padroes\\%s.lua", g_base, u);
        MultiByteToWideChar(CP_ACP, 0, destino, -1, d, MAX_PATH);
        if (!CopyFileW(arq, d, TRUE)) { LOG("Não consegui copiar o padrão."); return; }
        LOG("Padrão importado: %s", u);
    } else {
        char a[MAX_PATH * 3], erro[300] = "";
        WideCharToMultiByte(CP_UTF8, 0, arq, -1, a, sizeof a, NULL, NULL);
        if (!padrao_importar_ahk(a, u, erro, sizeof erro)) { LOG("Não deu pra importar o .ahk: %s", erro); return; }
    }
    recarrega_padroes();
}

/* editor: lista de passos (direção entre as 8 + tiles × size), o padrão inteiro repete "reps" vezes */
#define MAX_PASSOS 16
typedef struct { int dir; double tiles; } Passo;
static Passo passos[MAX_PASSOS] = {{0, 4}, {2, 1}, {4, 4}, {2, 1}};
static int npassos = 4, passos_cabem = MAX_PASSOS;
static unsigned rascunho_ver = 1;
static char rascunho_arq[MAX_PATH];
static const wchar_t *DIR_NOME[8] = {L"Frente", L"Frente e direita", L"Direita", L"Trás e direita",
                                     L"Trás", L"Trás e esquerda", L"Esquerda", L"Frente e esquerda"};
static const char *DIR_TECLA[8][2] = {{"TC_FB", NULL}, {"TC_FB", "AFC_LR"}, {"AFC_LR", NULL}, {"AFC_FB", "AFC_LR"},
                                      {"AFC_FB", NULL}, {"AFC_FB", "TC_LR"}, {"TC_LR", NULL}, {"TC_FB", "TC_LR"}};

static int grava_padrao(const char *arq, const char *nome)
{
    FILE *f = fopen(arq, "w");
    if (!f) return 0;
    fprintf(f, "-- %s: criado no editor de padroes da Colmeia\n", nome);
    fprintf(f, "for A_Index = 1, reps do\n");
    for (int i = 0; i < npassos; i++) {
        const char *k1 = DIR_TECLA[passos[i].dir][0], *k2 = DIR_TECLA[passos[i].dir][1];
        fprintf(f, "  segura(%s)\n", k1);
        if (k2) fprintf(f, "  segura(%s)\n", k2);
        fprintf(f, "  caminha(%g * size)\n", passos[i].tiles);
        if (k2) fprintf(f, "  solta(%s)\n", k2);
        fprintf(f, "  solta(%s)\n", k1);
    }
    fprintf(f, "end\n");
    fclose(f);
    return 1;
}

static void rascunho_mudou(void)
{
    if (!rascunho_arq[0]) {
        char t[MAX_PATH];
        GetTempPathA(sizeof t, t);
        snprintf(rascunho_arq, sizeof rascunho_arq, "%scolmeia_rascunho_padrao.lua", t);
    }
    grava_padrao(rascunho_arq, "rascunho");
    rascunho_ver++;
}

static void salvar_padrao(void)
{
    wchar_t t[64], *o = t;
    GetWindowTextW(h_padrao_novo, t, 64);
    for (wchar_t *c = t; *c; c++) if (!wcschr(L"\\/:*?\"<>|", *c) && *c >= 32) *o++ = *c;
    *o = 0;
    while (o > t && o[-1] == L' ') *--o = 0;
    if (!t[0]) { LOG("Dê um nome pro padrão."); return; }
    if (!npassos) { LOG("O padrão precisa de pelo menos um passo."); return; }
    char u[64], arq[MAX_PATH];
    if (!nome_padrao_livre(t, u, sizeof u)) { LOG("Não achei um nome livre pro padrão."); return; }
    snprintf(arq, sizeof arq, "%s\\padroes\\%s.lua", g_base, u);
    if (!grava_padrao(arq, u)) { LOG("Não consegui salvar o padrão."); return; }
    recarrega_padroes();
    LOG("Padrão salvo: padroes\\%s.lua", u);
}

static Viagem rascunho_v;

static void desenha_padroes(void)
{
    double wl = 400;
    secao_titulo(MX, MY, L"IMPORTAR PADRÃO");
    cartao(MX, MY + 26, wl, 64, NULL);
    botao_largo(MX + 16, MY + 39, 190, L"\uE8B5", L"Importar arquivo…", A_IMPORTAR);
    txt(f_peq, K_FRACO, MX + 216, MY + 26, wl - 226, 64, L".lua, ou .ahk do Natro", DT_VCENTER);

    secao_titulo(MX, MY + 104, L"CRIAR PADRÃO");
    cartao(MX, MY + 128, wl, MFIM - MY - 128, NULL);
    rotulo(MX + 16, MY + 140, 30, L"Nome", NULL);
    caixa_texto(MX + 80, MY + 140, wl - 96);
    txt(f_mini, K_FRACO, MX + 78, MY + 178, 170, 16, L"DIREÇÃO", DT_VCENTER);
    txt(f_mini, K_FRACO, MX + 256, MY + 178, 96, 16, L"TILES × SIZE", DT_VCENTER);
    double y0 = MY + 198, fim = MFIM - 50;
    passos_cabem = (int)((fim - y0) / 36);
    if (passos_cabem > MAX_PASSOS) passos_cabem = MAX_PASSOS;
    wchar_t s[32];
    for (int i = 0; i < npassos && i < passos_cabem; i++) {
        double y = y0 + i * 36;
        swprintf(s, 32, L"%d", i + 1);
        txt(f_peq, K_FRACO, MX + 16, y, 24, 30, s, DT_CENTER | DT_VCENTER);
        ret(MX + 44, y + 2, 26, 26, 7, AR(K_CAMPO, 255), AR(K_BORDA, 255));
        seta(MX + 57, y + 15, 270 + passos[i].dir * 45, AR(K_DESTAQUE, 255));
        spinner(MX + 78, y, 170, DIR_NOME[passos[i].dir], S_PD_DIR + i);
        swprintf(s, 32, L"%g", passos[i].tiles);
        spinner(MX + 256, y, 96, s, S_PD_TILES + i);
        botao_redondo(MX + 360, y + 2, 26, L"\uE711", A_PD_DEL, i, 0);
    }
    double by = MFIM - 42;
    int pode = npassos < passos_cabem;
    if (pode) botao_txt(MX + 16, by, 96, L"+ Passo", A_PD_ADD, 0, 0);
    else txt(f_peq, K_APAGADO, MX + 16, by, 96, 28, L"lista cheia", DT_CENTER | DT_VCENTER);
    botao_txt(MX + 120, by, 130, L"Salvar padrão", A_PD_SALVAR, 0, 1);
    ajuda(MX + 260, by + 6, L"Cada passo anda tiles × o tamanho do campo (XS a XL). A lista inteira repete o número de Repetições do campo. Salva em padroes\\<nome>.lua.");

    if (!rascunho_arq[0]) rascunho_mudou();
    rascunho_v = sim;
    snprintf(previa_forcada, sizeof previa_forcada, "%s#%u", rascunho_arq, rascunho_ver);
    caixa_previa(&rascunho_v, MX + wl + 12, MY + 26, MW - wl - 12, MFIM - MY - 26);
    previa_forcada[0] = 0;
}

static int *valor_passo(int s, int *min, int *max, int *pas)
{
    Viagem *v = editando >= 0 ? &ed.campos[editando] : &ed.campos[0];
    switch (s) {
    case S_REPS:         *min = 1;    *max = 20;    *pas = 1;   return &v->reps;
    case S_MINUTOS:      *min = 1;    *max = SEM_LIMITE; *pas = 1; return &v->minutos;
    case S_GIRAR:        *min = -4;   *max = 4;     *pas = 1;   return &v->girar;
    case S_ESPERA:       *min = 3000; *max = 20000; *pas = 500; return &ed.espera_reset_ms;
    case S_CONVERSAO:    *min = 60;   *max = 900;   *pas = 30;  return &ed.max_conversao_s;
    case S_OFFSET:       *min = -60;  *max = 60;    *pas = 1;   return &ed.offset_y;
    case S_BOOST_ESPACO: *min = 0;    *max = 120;   *pas = 5;   return &ed.extras.boost_espaco_min;
    case S_SIM_REPS:     *min = 1;    *max = 20;    *pas = 1;   return &sim.reps;
    case S_SPK_DIST:     *min = 1;    *max = 10;    *pas = 1;   return &v->sprinkler_dist;
    case S_SPK_SLOT:     *min = 1;    *max = EXTRAS_SLOTS; *pas = 1; return &ed.sprinkler_slot;
    }
    if (s >= S_PL_SLOT && s < S_PL_SLOT + EXTRAS_PLANTERS) { *min = 0; *max = EXTRAS_SLOTS; *pas = 1; return &ed.extras.planter[s - S_PL_SLOT].slot; }
    if (s >= S_CACA_SEG && s < S_CACA_SEG + 6) { *min = 10; *max = 900; *pas = 0; return &ed.extras.caca_segundos[EX_PRIMEIRO_CACA + s - S_CACA_SEG]; }
    switch (s) {
    case S_ANT_SLOT:   *min = 0;  *max = EXTRAS_SLOTS; *pas = 1; return &ed.extras.ant_sprinkler_slot;
    case S_ANT_SEG:    *min = 30; *max = 1800; *pas = 0; return &ed.extras.caca_segundos[EX_ANTCHALLENGE];
    case S_SHRINE_QTD: *min = 1;  *max = 999;  *pas = 1; return &ed.extras.shrine_qtd;
    case S_STACK_INT:  *min = 60; *max = 86400; *pas = 0; return &ed.extras.stack_intervalo_s;
    case S_MONDO_SEG:  *min = 30; *max = 1800; *pas = 0; return &ed.extras.caca_segundos[EX_MONDO];
    case S_VB_MAX:     *min = 1;  *max = 20;   *pas = 1; return &ed.extras.vicious_max_trocas;
    case S_AFB_DICE:   *min = 0;  *max = EXTRAS_SLOTS; *pas = 1; return &ed.extras.afb_dice_slot;
    case S_AFB_GLIT:   *min = 0;  *max = EXTRAS_SLOTS; *pas = 1; return &ed.extras.afb_glitter_slot;
    case S_AFB_REN:    *min = 10; *max = 900;  *pas = 0; return &ed.extras.afb_renovar_s;
    case S_AFB_DMAX:   *min = 0;  *max = 999;  *pas = 1; return &ed.extras.afb_dice_max;
    case S_AFB_GMAX:   *min = 0;  *max = 999;  *pas = 1; return &ed.extras.afb_glitter_max;
    }
    if (s >= S_BOSS_SEG && s < S_BOSS_SEG + 5) {
        static const int BOSS[5] = {EX_BOSS_KINGBEETLE, EX_BOSS_TUNNELBEAR, EX_BOSS_SNAIL, EX_BOSS_COCOCRAB, EX_BOSS_COMMANDO};
        *min = 5; *max = 7200; *pas = 0;
        return &ed.extras.caca_segundos[BOSS[s - S_BOSS_SEG]];
    }
    ItemTempo *it[] = {&ed.extras.glitter, &ed.extras.micro, &ed.extras.enzimas};
    *min = 5; *max = 86400; *pas = 0;                  /* pas 0 = degraus redondos */
    if (s >= S_HB_INT && s < S_HB_INT + EXTRAS_SLOTS) return &ed.extras.hotbar[s - S_HB_INT].intervalo_s;
    if (s >= S_IT_INT && s < S_IT_INT + 3) return &it[s - S_IT_INT]->intervalo_s;
    *min = 0; *max = EXTRAS_SLOTS; *pas = 1;
    if (s >= S_IT_SLOT && s < S_IT_SLOT + 3) return &it[s - S_IT_SLOT]->slot;
    return NULL;
}

static void aplica_passo(int s, int dir)
{
    if (s == S_TAMANHO || s == S_SIM_TAM) {
        Viagem *v = s == S_SIM_TAM ? &sim : (editando >= 0 ? &ed.campos[editando] : NULL);
        if (!v) return;
        int i = tam_idx(v->tamanho) + (dir ? 1 : -1);
        v->tamanho = TAM_VAL[i < 0 ? 0 : i > 4 ? 4 : i];
        if (s == S_TAMANHO) salva();
        return;
    }
    if ((s == S_REPS || s == S_MINUTOS || s == S_GIRAR || s == S_SPK_DIST) && editando < 0) return;
    if (s == S_WH_PRINT || s == S_WH_REL || s == S_WH_ATU) {
        static const int M[] = {0, 1, 2, 3, 5, 10, 15, 20, 30, 45, 60, 90, 120, 180, 240, 360, 720, 1440};
        int n = (int)(sizeof M / sizeof *M);
        int *m = s == S_WH_PRINT ? &ed.extras.webhook.print_min : s == S_WH_REL ? &ed.extras.webhook.relatorio_min
               : &ed.extras.webhook.atualizacao_min;
        int v = dir ? M[n - 1] : M[0];
        for (int i = 0; i < n; i++) if (dir && M[i] > *m) { v = M[i]; break; }
        for (int i = n - 1; i >= 0; i--) if (!dir && M[i] < *m) { v = M[i]; break; }
        *m = v;
        salva();
        return;
    }
    if (s >= S_PD_DIR && s < S_PD_DIR + MAX_PASSOS) {
        Passo *ps = &passos[s - S_PD_DIR];
        ps->dir = (ps->dir + (dir ? 1 : 7)) % 8;
        rascunho_mudou();
        return;
    }
    if (s >= S_PD_TILES && s < S_PD_TILES + MAX_PASSOS) {
        Passo *ps = &passos[s - S_PD_TILES];
        ps->tiles += dir ? 0.5 : -0.5;
        if (ps->tiles < 0.5) ps->tiles = 0.5;
        if (ps->tiles > 30) ps->tiles = 30;
        rascunho_mudou();
        return;
    }
    if (s >= S_PL_HORAS && s < S_PL_HORAS + EXTRAS_PLANTERS) {
        static const double H[] = {0.25, 0.5, 0.75, 1, 1.5, 2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 24};
        int n = (int)(sizeof H / sizeof *H);
        double *h = &ed.extras.planter[s - S_PL_HORAS].horas, v = dir ? H[n - 1] : H[0];
        for (int i = 0; i < n; i++) if (dir && H[i] > *h + 1e-6) { v = H[i]; break; }
        for (int i = n - 1; i >= 0; i--) if (!dir && H[i] < *h - 1e-6) { v = H[i]; break; }
        *h = v;
        salva();
        return;
    }
    int min, max, pas, *p = valor_passo(s, &min, &max, &pas);
    if (!p) return;
    int v = *p + (dir ? pas : -pas);
    if (!pas) {
        static const int DEGRAUS[] = {5, 10, 15, 20, 30, 45, 60, 90, 120, 180, 300, 600, 900, 1200,
                                      1800, 2700, 3600, 5400, 7200, 10800, 14400, 21600, 43200, 86400};
        int n = (int)(sizeof DEGRAUS / sizeof *DEGRAUS);
        v = dir ? DEGRAUS[n - 1] : DEGRAUS[0];
        for (int i = 0; i < n; i++) if (dir && DEGRAUS[i] > *p) { v = DEGRAUS[i]; break; }
        for (int i = n - 1; i >= 0; i--) if (!dir && DEGRAUS[i] < *p) { v = DEGRAUS[i]; break; }
    }
    *p = v < min ? min : v > max ? max : v;
    if (s != S_SIM_REPS) salva();
}

static void slider(int px)
{
    if (editando < 0 || sl_w <= 0) return;
    double v = (px / escala - sl_x) / sl_w * 100;
    int n = (int)floor(v / 5 + 0.5) * 5;
    ed.campos[editando].mochila = n < 5 ? 5 : n > 100 ? 100 : n;
}

static void move_linha(int de, int para)
{
    if (de == para || de < 0 || para < 0 || de >= ed.ncampos || para >= ed.ncampos) return;
    Viagem t = ed.campos[de];
    if (de < para) memmove(&ed.campos[de], &ed.campos[de + 1], sizeof(Viagem) * (para - de));
    else memmove(&ed.campos[para + 1], &ed.campos[para], sizeof(Viagem) * (de - para));
    ed.campos[para] = t;
}

static void vai_para(const Atalho *a)
{
    aba = a->aba;
    sub[aba] = a->sub;
    if (a->sec >= 0) { aj_sec = a->sec; aj_tab[a->sec] = a->tab; }
    editando = -1;
    busca = 0;
}

static void acao(Alvo *a, int x)
{
    switch (a->id) {
    case A_ABA: aba = a->arg; editando = -1; seletor = 0; busca = 0; break;
    case A_SUB: sub[aba] = a->arg; editando = -1; break;
    case A_MAIS:
        if (ed.ncampos < MAX_CAMPOS) { sub[AB_COLETA] = 0; seletor = 1; }
        else LOG("A rotação já tem %d campos (o máximo).", MAX_CAMPOS);
        break;
    case A_BUSCA: busca = !busca; busca_txt[0] = 0; seletor = 0; break;
    case A_BUSCA_IR: vai_para(&BUSCA[a->arg]); break;
    case A_FECHA_POP: seletor = 0; busca = 0; break;
    case A_EDITAR: editando = editando == a->arg ? -1 : a->arg; break;
    case A_CONCLUIDO: editando = -1; break;
    case A_APAGAR:
        if (a->arg < ed.ncampos) {
            memmove(&ed.campos[a->arg], &ed.campos[a->arg + 1], sizeof(Viagem) * (ed.ncampos - a->arg - 1));
            ed.ncampos--;
            editando = -1;
            salva();
        }
        break;
    case A_ALCA: arrasta_linha = a->arg; editando = -1; SetCapture(g_janela); break;
    case A_SUBIR: move_linha(a->arg, a->arg - 1); salva(); break;
    case A_DESCER: move_linha(a->arg, a->arg + 1); salva(); break;
    case A_TROCAR: seletor = 2; break;
    case A_PL_CAMPO: planter_sel = a->arg; seletor = 3; break;
    case A_SPK_TIPO: ed.sprinkler_tipo = a->arg; salva(); break;
    case A_SPK_LOCAL:
        if (editando >= 0) { ed.campos[editando].sprinkler_local = SPK_LOCAL[a->arg]; salva(); }
        break;
    case A_IMPORTAR: importar_padrao(); break;
    case A_IR_PADROES: aba = AB_FERRAMENTAS; sub[AB_FERRAMENTAS] = 2; editando = -1; break;
    case A_PD_ADD:
        if (npassos < passos_cabem && npassos < MAX_PASSOS) {
            passos[npassos] = npassos ? passos[npassos - 1] : (Passo){0, 2};
            npassos++;
            rascunho_mudou();
        }
        break;
    case A_PD_DEL:
        if (a->arg < npassos) {
            memmove(&passos[a->arg], &passos[a->arg + 1], sizeof(Passo) * (npassos - a->arg - 1));
            npassos--;
            rascunho_mudou();
        }
        break;
    case A_PD_SALVAR: salvar_padrao(); break;
    case A_PRINTER_OVO: ed.extras.printer_ovo = a->arg; salva(); break;
    case A_STACK_ITEM: ed.extras.stack_item = a->arg; salva(); break;
    case A_MONDO_ACAO: ed.extras.mondo_acao = a->arg; salva(); break;
    case A_VB_CAMPO: ed.extras.vicious_campos ^= 1 << a->arg; salva(); break;
    case A_WH_TESTAR:
        if (webhook_url_valida(ed.extras.webhook.url)) webhook_testar(&ed.extras.webhook);
        else LOG("Webhook: a URL não é de um webhook do Discord.");
        break;
    case A_PRESET_ANT: preset_passo(0); break;
    case A_PRESET_PROX: preset_passo(1); break;
    case A_PRESET_NOVO: preset_criar(0); break;
    case A_PRESET_SALVAR_COMO: preset_criar(1); break;
    case A_PRESET_USAR: preset_trocar(presets_nome[a->arg]); break;
    case A_PRESET_RENOMEAR: preset_renomear(a->arg); break;
    case A_PRESET_DUPLICAR: preset_duplicar(a->arg); break;
    case A_PRESET_APAGAR:
        if (apagar_conf == a->arg) preset_apagar(a->arg);
        else apagar_conf = a->arg;
        break;
    case A_METODO: snprintf(ed.metodo, sizeof ed.metodo, "%s", a->arg ? "cannon" : "walk"); salva(); break;
    case A_ESCOLHE:
        if (seletor == 1 && ed.ncampos < MAX_CAMPOS) {
            viagem_padrao(&ed.campos[ed.ncampos], CAMPOS[a->arg].arq);
            editando = ed.ncampos++;
            ed_aba = 0;
        } else if (seletor == 2 && editando >= 0) {
            snprintf(ed.campos[editando].campo, sizeof ed.campos[editando].campo, "%s", CAMPOS[a->arg].arq);
        } else if (seletor == 3) {
            PlanterVaga *pv = &ed.extras.planter[planter_sel];
            snprintf(pv->campo, sizeof pv->campo, "%s", CAMPOS[a->arg].arq);
            if (!pv->slot) pv->slot = planter_sel + 1;
        }
        seletor = 0;
        salva();
        break;
    case A_INFINITO:
        if (editando >= 0) {
            int *m = &ed.campos[editando].minutos;
            *m = *m >= SEM_LIMITE ? 15 : SEM_LIMITE;
            salva();
        }
        break;
    case A_ED_TAB: ed_aba = a->arg; break;
    case A_CANTO3:
        if (editando >= 0) {
            Viagem *v = &ed.campos[editando];
            if (a->arg == 4) v->canto = !v->canto;
            else { v->inverter_fb = a->arg / 3 == 2; v->inverter_lr = a->arg % 3 == 2; }
            salva();
        }
        break;
    case A_PASSO: aplica_passo(a->arg / 2, a->arg % 2); break;
    case A_SLIDER: arrastando = 1; SetCapture(g_janela); slider(x); break;
    case A_CHAVE: {
        if (a->arg == T_CHASER) { ed.extras.boost_chaser = !ed.extras.boost_chaser; salva(); break; }
        if (a->arg == T_AFB) { ed.extras.afb_ligado = !ed.extras.afb_ligado; salva(); break; }
        if (a->arg == T_VB_DIARIO) { ed.extras.vicious_diario = !ed.extras.vicious_diario; salva(); break; }
        if (a->arg == T_VB_TROCAR) { ed.extras.vicious_trocar = !ed.extras.vicious_trocar; salva(); break; }
        if (a->arg == T_ABERTURA) { abertura = !abertura; tema_salvar(); break; }
        if (a->arg == T_AI_OVERLAY) { ai_overlay(!ai_overlay(-1)); break; }
        if (a->arg == T_AI_GRAVAR) { ai_gravar(!ai_gravar(-1)); break; }
        if (a->arg >= T_WEBHOOK) {
            Webhook *w = &ed.extras.webhook;
            int *vals[] = {&w->status, &w->coletaveis, &w->erros, &w->mencionar, &w->print_eventos, &w->inicio, &w->relatorio_imagem};
            if (a->arg - T_WEBHOOK < 7) { int *v = vals[a->arg - T_WEBHOOK]; *v = !*v; salva(); }
            break;
        }
        if (a->arg >= T_PLANTER) {
            PlanterVaga *pv = &ed.extras.planter[a->arg - T_PLANTER];
            if (pv->campo[0] && pv->slot) pv->slot = 0;
            else {
                if (!pv->slot) pv->slot = a->arg - T_PLANTER + 1;
                if (!pv->campo[0]) { planter_sel = a->arg - T_PLANTER; seletor = 3; }
                if (pv->horas <= 0) pv->horas = 1;
            }
            salva();
            break;
        }
        if (a->arg >= T_HOTBAR) { int *h = &ed.extras.hotbar[a->arg - T_HOTBAR].ligado; *h = !*h; salva(); break; }
        if (a->arg >= T_TAREFA) { int *t = &ed.extras.tarefa[a->arg - T_TAREFA]; *t = !*t; salva(); break; }
        if (a->arg == T_MINIMIZAR) { minimizar_ao_iniciar = !minimizar_ao_iniciar; tema_salvar(); break; }
        if (a->arg == T_ABRIR) { ed.abrir_jogo = !ed.abrir_jogo; salva(); break; }
        if (a->arg == T_RECONECTAR) { ed.reconectar = !ed.reconectar; salva(); break; }
        if (a->arg == T_MONDO) { ed.extras.mondo_evitar = !ed.extras.mondo_evitar; salva(); break; }
        if (editando < 0) break;
        Viagem *v = &ed.campos[editando];
        int *p = a->arg == T_INV_FB ? &v->inverter_fb : a->arg == T_INV_LR ? &v->inverter_lr : &v->canto;
        *p = !*p;
        salva();
        break;
    }
    case A_QUANDO: {
        int *q = &ed.extras.hotbar[a->arg].quando;
        *q = (*q + 1) % 3;
        salva();
        break;
    }
    case A_HIVE: ed.hive = a->arg + 1; salva(); break;
    case A_SECAO: aba = AB_AJUSTES; aj_sec = a->arg; apagar_conf = -1; if (a->arg == SEC_PRESETS) presets_listar(); break;
    case A_AJ_TAB: aj_tab[aj_sec] = a->arg; break;
    case A_TEMA:
        if (a->arg == NTEMAS) escolhe_cor();
        else { tema_idx = a->arg; tema_cor = TEMAS[a->arg].cor; aplica_tema(1); }
        break;
    case A_INICIAR: iniciar(); break;
    case A_PAUSAR: macro_pausar(); break;
    case A_PARAR: macro_parar(); break;
    case A_PRINT: salvar_captura(ultimo_print, sizeof ultimo_print); break;
    case A_PASTA: {
        char p[MAX_PATH];
        snprintf(p, sizeof p, "%s\\capturas", g_base);
        CreateDirectoryA(p, NULL);
        ShellExecuteA(NULL, "open", p, NULL, NULL, SW_SHOWNORMAL);
        break;
    }
    }
    nativos();
    InvalidateRect(g_janela, NULL, FALSE);
}

/* ------------------------------------------------ pintura */
static const Trilho TRILHO_COLETA[] = {{L"\uEC0A", L"Campos"}, {L"\uE74A", L"Ordem"}, {L"\uE713", L"Opções"}};
static const Trilho TRILHO_COLETAVEIS[] = {{L"\uE7B8", L"Coletáveis"}, {L"\uE765", L"Hotbar"}, {L"\uE945", L"Boost"},
                                          {L"\uEBE8", L"Caça"}, {L"\uE734", L"Especiais"}, {L"\uE9D5", L"Quests"}};
static const Trilho TRILHO_FERRAMENTAS[] = {{L"\uE722", L"Prints"}, {L"\uE768", L"Simular"}, {L"\uE8A5", L"Padrões"}, {L"\uE7B3", L"Diagnóstico"}, {L"\uED5E", L"Calibração"}};

static GpPointF bee_pt(double cx, double cy, double tam, double u, double v, double w, int dir)
{
    double x = cx + dir * (u * 0.56 + v * 0.54) * tam;
    double y = cy + (u * 0.30 - v * 0.24 - w * 0.64) * tam;
    return (GpPointF){S(x), S(y)};
}

static void bee_poly(const GpPointF *pts, int n, ARGB fundo, ARGB borda, double esp)
{
    if (fundo >> 24) {
        GpSolidFill *b;
        GdipCreateSolidFill(fundo, &b);
        GdipFillPolygon(G, (GpBrush *)b, pts, n, FillModeAlternate);
        GdipDeleteBrush((GpBrush *)b);
    }
    if (borda >> 24) {
        GpPen *pe;
        GdipCreatePen1(borda, S(esp), UnitPixel, &pe);
        GdipSetPenLineJoin(pe, LineJoinRound);
        GdipDrawPolygon(G, pe, pts, n);
        GdipDeletePen(pe);
    }
}

static void bee_curva(const GpPointF *pts, int n, ARGB fundo)
{
    if (!(fundo >> 24)) return;
    GpPath *p;
    GdipCreatePath(FillModeAlternate, &p);
    GdipAddPathClosedCurve(p, pts, n);
    GpSolidFill *b;
    GdipCreateSolidFill(fundo, &b);
    GdipFillPath(G, (GpBrush *)b, p);
    GdipDeleteBrush((GpBrush *)b);
    GdipDeletePath(p);
}

/* abelha vetorial 3D idêntica à arte original, com cor do tema limpa e asas batendo */
static void desenha_abelha_vetor(double cx, double cy, double tam, double asa, int alfa, int dir)
{
    if (alfa <= 0) return;
    if (alfa > 255) alfa = 255;
    double L = 0.66, W = 0.52, H = 0.50;
    double s1 = -0.22, s2 = 0.20;
    double w_asa = 0.10 + asa * 0.40;

    ARGB c_topo  = AR(0x233342, alfa);
    ARGB c_esq   = AR(0x141E27, alfa);
    ARGB c_frente= AR(0x1A2733, alfa);
    ARGB c_borda = AR(0x0D141B, (alfa * 180) / 255);
    ARGB c_listra_topo = AR(mix(DEST, 0xFFFFFF, 0.12), alfa);
    ARGB c_listra_esq  = AR(mix(DEST, 0x000000, 0.14), alfa);
    ARGB c_rosto       = AR(DEST, alfa);
    ARGB c_asa         = AR(0x9BC3DA, (alfa * 165) / 255);
    ARGB c_asa_borda   = AR(0xDCF0FA, (alfa * 215) / 255);

    /* asa traseira (direita) */
    {
        GpPointF p[4] = {
            bee_pt(cx, cy, tam, -0.36, W, 0.08, dir),
            bee_pt(cx, cy, tam,  0.18, W, 0.08, dir),
            bee_pt(cx, cy, tam,  0.14, W + 1.05, w_asa, dir),
            bee_pt(cx, cy, tam, -0.40, W + 1.05, w_asa, dir),
        };
        bee_poly(p, 4, c_asa, c_asa_borda, 1.1);
    }

    /* face lateral esquerda + listra */
    {
        GpPointF p[4] = {
            bee_pt(cx, cy, tam, -L, -W, -H, dir), bee_pt(cx, cy, tam,  L, -W, -H, dir),
            bee_pt(cx, cy, tam,  L, -W,  H, dir), bee_pt(cx, cy, tam, -L, -W,  H, dir),
        };
        bee_poly(p, 4, c_esq, c_borda, 1.0);
        GpPointF st[4] = {
            bee_pt(cx, cy, tam, s1, -W, -H, dir), bee_pt(cx, cy, tam, s2, -W, -H, dir),
            bee_pt(cx, cy, tam, s2, -W,  H, dir), bee_pt(cx, cy, tam, s1, -W,  H, dir),
        };
        bee_poly(st, 4, c_listra_esq, 0, 0);
    }

    /* face superior + listra */
    {
        GpPointF p[4] = {
            bee_pt(cx, cy, tam, -L, -W, H, dir), bee_pt(cx, cy, tam,  L, -W, H, dir),
            bee_pt(cx, cy, tam,  L,  W, H, dir), bee_pt(cx, cy, tam, -L,  W, H, dir),
        };
        bee_poly(p, 4, c_topo, c_borda, 1.0);
        GpPointF st[4] = {
            bee_pt(cx, cy, tam, s1, -W, H, dir), bee_pt(cx, cy, tam, s2, -W, H, dir),
            bee_pt(cx, cy, tam, s2,  W, H, dir), bee_pt(cx, cy, tam, s1,  W, H, dir),
        };
        bee_poly(st, 4, c_listra_topo, 0, 0);
    }

    /* face frontal */
    {
        GpPointF p[4] = {
            bee_pt(cx, cy, tam, L, -W, -H, dir), bee_pt(cx, cy, tam, L,  W, -H, dir),
            bee_pt(cx, cy, tam, L,  W,  H, dir), bee_pt(cx, cy, tam, L, -W,  H, dir),
        };
        bee_poly(p, 4, c_frente, c_borda, 1.0);
    }

    /* olhos gordinhos arredondados e boca sorrindo em perspectiva na face frontal */
    {
        GpPointF oe[6] = {
            bee_pt(cx, cy, tam, L, -0.40,  0.09, dir), bee_pt(cx, cy, tam, L, -0.25,  0.19, dir),
            bee_pt(cx, cy, tam, L, -0.10,  0.09, dir), bee_pt(cx, cy, tam, L, -0.12,  0.00, dir),
            bee_pt(cx, cy, tam, L, -0.24,  0.06, dir), bee_pt(cx, cy, tam, L, -0.37,  0.02, dir),
        };
        bee_curva(oe, 6, c_rosto);

        GpPointF od[6] = {
            bee_pt(cx, cy, tam, L,  0.10,  0.09, dir), bee_pt(cx, cy, tam, L,  0.25,  0.19, dir),
            bee_pt(cx, cy, tam, L,  0.40,  0.09, dir), bee_pt(cx, cy, tam, L,  0.37,  0.02, dir),
            bee_pt(cx, cy, tam, L,  0.24,  0.06, dir), bee_pt(cx, cy, tam, L,  0.12,  0.00, dir),
        };
        bee_curva(od, 6, c_rosto);

        GpPointF boca[8] = {
            bee_pt(cx, cy, tam, L, -0.20,  0.00, dir),
            bee_pt(cx, cy, tam, L, -0.09, -0.05, dir),
            bee_pt(cx, cy, tam, L,  0.00, -0.08, dir),
            bee_pt(cx, cy, tam, L,  0.09, -0.05, dir),
            bee_pt(cx, cy, tam, L,  0.20,  0.00, dir),
            bee_pt(cx, cy, tam, L,  0.26, -0.20, dir),
            bee_pt(cx, cy, tam, L,  0.00, -0.38, dir),
            bee_pt(cx, cy, tam, L, -0.26, -0.20, dir),
        };
        bee_curva(boca, 8, c_rosto);
    }

    /* asa dianteira (esquerda) */
    {
        GpPointF p[4] = {
            bee_pt(cx, cy, tam, -0.36, -W, 0.08, dir),
            bee_pt(cx, cy, tam,  0.20, -W, 0.08, dir),
            bee_pt(cx, cy, tam,  0.14, -W - 1.08, w_asa, dir),
            bee_pt(cx, cy, tam, -0.42, -W - 1.08, w_asa, dir),
        };
        bee_poly(p, 4, c_asa, c_asa_borda, 1.15);
    }
}


/* logo vetorial da Colmeia: quadrado arredondado com o rostinho exato na cor do tema */
static void desenha_logo(double cx, double cy, double tam, int alfa)
{
    if (alfa <= 0) return;
    if (alfa > 255) alfa = 255;
    double r = tam * 0.50;
    ret(cx - r, cy - r, tam, tam, tam * 0.24, AR(K_ROSTO_FUNDO, alfa), AR(DEST, (alfa * 190) / 255));

    ARGB c_rosto = AR(DEST, alfa);
    /* olho esquerdo (curva exata do rosto original) */
    GpPointF oe[6] = {
        {S(cx - r * 0.72), S(cy - r * 0.40)},
        {S(cx - r * 0.48), S(cy - r * 0.50)},
        {S(cx - r * 0.24), S(cy - r * 0.34)},
        {S(cx - r * 0.28), S(cy - r * 0.22)},
        {S(cx - r * 0.46), S(cy - r * 0.32)},
        {S(cx - r * 0.68), S(cy - r * 0.28)},
    };
    bee_curva(oe, 6, c_rosto);

    /* olho direito (curva exata do rosto original) */
    GpPointF od[6] = {
        {S(cx + r * 0.24), S(cy - r * 0.34)},
        {S(cx + r * 0.48), S(cy - r * 0.50)},
        {S(cx + r * 0.72), S(cy - r * 0.40)},
        {S(cx + r * 0.68), S(cy - r * 0.28)},
        {S(cx + r * 0.46), S(cy - r * 0.32)},
        {S(cx + r * 0.28), S(cy - r * 0.22)},
    };
    bee_curva(od, 6, c_rosto);

    /* boca sorrindo gordinha exata */
    GpPointF boca[8] = {
        {S(cx - r * 0.29), S(cy - r * 0.04)},
        {S(cx - r * 0.14), S(cy + r * 0.06)},
        {S(cx + r * 0.02), S(cy + r * 0.10)},
        {S(cx + r * 0.18), S(cy + r * 0.06)},
        {S(cx + r * 0.33), S(cy - r * 0.04)},
        {S(cx + r * 0.44), S(cy + r * 0.32)},
        {S(cx - r * 0.02), S(cy + r * 0.66)},
        {S(cx - r * 0.44), S(cy + r * 0.32)},
    };
    bee_curva(boca, 8, c_rosto);
}

/* marca d'água COLMEIA recortada e recolorida pela cor do tema (DEST) */
static void desenha_wordmark_colmeia(double cx, double cy, double larg, int alfa)
{
    if (!wordmark || wordmark_w <= 0 || wordmark_h <= 0 || alfa <= 0) return;
    if (alfa > 255) alfa = 255;
    double alt = larg * wordmark_h / (double)wordmark_w;
    GdipSetInterpolationMode(G, InterpolationModeHighQualityBicubic);
    if (alfa == 255) {
        GdipDrawImageRect(G, (GpImage *)wordmark, S(cx - larg * 0.5), S(cy - alt * 0.5), S(larg), S(alt));
    } else {
        GpImageAttributes *ia;
        GdipCreateImageAttributes(&ia);
        ColorMatrix cm = {{{1,0,0,0,0}, {0,1,0,0,0}, {0,0,1,0,0}, {0,0,0,(float)alfa / 255.0f,0}, {0,0,0,0,1}}};
        GdipSetImageAttributesColorMatrix(ia, ColorAdjustTypeDefault, TRUE, &cm, NULL, ColorMatrixFlagsDefault);
        GdipDrawImageRectRect(G, (GpImage *)wordmark,
                              S(cx - larg * 0.5), S(cy - alt * 0.5), S(larg), S(alt),
                              0, 0, (float)wordmark_w, (float)wordmark_h, UnitPixel, ia, NULL, NULL);
        GdipDisposeImageAttributes(ia);
    }
}

static void desenha_estrela(double cx, double cy, double r, ARGB cor)
{
    if (!(cor >> 24) || r <= 0.5) return;
    double ri = r * 0.34;
    GpPointF pts[8] = {
        {S(cx),      S(cy - r)},  {S(cx + ri), S(cy - ri)},
        {S(cx + r),  S(cy)},      {S(cx + ri), S(cy + ri)},
        {S(cx),      S(cy + r)},  {S(cx - ri), S(cy + ri)},
        {S(cx - r),  S(cy)},      {S(cx - ri), S(cy - ri)},
    };
    bee_poly(pts, 8, cor, 0, 0);
}

static void desenha_intro_t(double ms, int fechar_no_fim)
{
    double espera = 200.0;   /* aguarda a animação de abrir janela do Windows */
    double dur = 2700.0;
    double t = (ms - espera) / dur;
    if (t < 0.0) t = 0.0;
    if (t >= 1.0) {
        if (fechar_no_fim) {
            intro_ativo = 0;
            KillTimer(g_janela, 2);
            nativos();
            InvalidateRect(g_janela, NULL, FALSE);
        }
        return;
    }

    /* ease-in-out suave descendo na diagonal (topo-direita -> baixo-esquerda) */
    double u = t / 0.88;
    if (u > 1.0) u = 1.0;
    double ease = u < 0.5 ? 2.0 * u * u : 1.0 - pow(-2.0 * u + 2.0, 2.0) / 2.0;
    double x0 = LARG + 135.0, y0 = -95.0;
    double x1 = -135.0,        y1 = ALT + 95.0;
    double bee_x = x0 + (x1 - x0) * ease;
    double bee_y = y0 + (y1 - y0) * ease + sin(t * 22.0) * 5.0;
    double asa = sin(t * 58.0);

    /* linha de corte diagonal perpendicular ao voo (revela o macro atrás da abelha) */
    double nx = x1 - x0, ny = y1 - y0;
    double nl = hypot(nx, ny);
    nx /= nl; ny /= nl;                    /* direção do voo */
    double px = -ny, py = nx;              /* perpendicular */
    double cx_c = bee_x + nx * 16.0;
    double cy_c = bee_y + ny * 16.0;
    double span = LARG + ALT + 260.0;

    int alfa_cort = (t > 0.82) ? (int)(255.0 * (1.0 - (t - 0.82) / 0.18)) : 255;
    if (alfa_cort < 0) alfa_cort = 0;

    if (alfa_cort > 0) {
        /* faixa contínua de mel/líquido cartoon balançando na borda da cortina */
        #define NWAVE 64
        GpPointF onda_frente[NWAVE];
        GpPointF onda_hi[NWAVE];
        GpPointF faixa[NWAVE * 2];
        GpPointF cort[NWAVE + 2];
        double wspan = 940.0;
        for (int i = 0; i < NWAVE; i++) {
            double s = -wspan + (2.0 * wspan * i) / (NWAVE - 1);
            double w = sin(s * 0.015 + t * 11.0) * 26.0
                     + sin(s * 0.036 - t * 16.0) * 14.0
                     + sin(s * 0.062 + t * 21.0) * 5.0;
            double esp_liq = 18.0 + 7.0 * sin(s * 0.025 + t * 13.0);
            double fx = cx_c + px * s + nx * w;
            double fy = cy_c + py * s + ny * w;
            double tx = cx_c + px * s + nx * (w - esp_liq);
            double ty = cy_c + py * s + ny * (w - esp_liq);
            onda_frente[i] = (GpPointF){S(fx), S(fy)};
            onda_hi[i]     = (GpPointF){S(fx - nx * 4.5), S(fy - ny * 4.5)};
            cort[i]        = onda_frente[i];
            faixa[i]       = onda_frente[i];
            faixa[NWAVE * 2 - 1 - i] = (GpPointF){S(tx), S(ty)};
        }
        cort[NWAVE]     = (GpPointF){S(cx_c + px * span + nx * span), S(cy_c + py * span + ny * span)};
        cort[NWAVE + 1] = (GpPointF){S(cx_c - px * span + nx * span), S(cy_c - py * span + ny * span)};

        GpPath *cp;
        GdipCreatePath(FillModeAlternate, &cp);
        GdipAddPathPolygon(cp, cort, NWAVE + 2);

        GpSolidFill *b;
        GdipCreateSolidFill(AR(K_FUNDO, alfa_cort), &b);
        GdipFillPath(G, (GpBrush *)b, cp);
        GdipDeleteBrush((GpBrush *)b);

        /* wordmark COLMEIA estilizado clipado na cortina */
        if (alfa_cort > 20) {
            GdipFlush(G, FlushIntentionSync);
            GpRegion *reg;
            GdipCreateRegionPath(cp, &reg);
            GdipSetClipRegion(G, reg, CombineModeReplace);
            bola(LARG * 0.50, ALT * 0.50 - 6.0, 130.0, AR(DEST, (alfa_cort * 20) / 255));
            desenha_wordmark_colmeia(LARG * 0.50, ALT * 0.50 - 10.0, 420.0, alfa_cort);
            GdipFlush(G, FlushIntentionSync);
            HRGN hr = NULL;
            GdipGetRegionHRgn(reg, G, &hr);
            if (hr) {
                SaveDC(DC);
                SelectClipRgn(DC, hr);
                txt(f_peq, K_FRACO, 0, ALT * 0.50 + 44, LARG, 20, L"Bee Swarm Simulator", DT_CENTER | DT_VCENTER);
                RestoreDC(DC, -1);
                DeleteObject(hr);
            }
            GdipResetClip(G);
            GdipDeleteRegion(reg);
        }
        GdipDeletePath(cp);

        /* líquido cartoon contínuo (brilho suave + corpo preenchido + contorno + reflexo) */
        unsigned cor_borda = mix(DEST, 0x000000, 0.24);
        unsigned cor_brilho = mix(DEST, 0xFFFFFF, 0.62);

        GpPen *glow;
        GdipCreatePen1(AR(DEST, (alfa_cort * 42) / 255), S(28.0), UnitPixel, &glow);
        GdipSetPenLineJoin(glow, LineJoinRound);
        GdipDrawCurve(G, glow, onda_frente, NWAVE);
        GdipDeletePen(glow);

        GpPath *lp;
        GdipCreatePath(FillModeAlternate, &lp);
        GdipAddPathPolygon(lp, faixa, NWAVE * 2);
        GpSolidFill *lb;
        GdipCreateSolidFill(AR(DEST, (alfa_cort * 235) / 255), &lb);
        GdipFillPath(G, (GpBrush *)lb, lp);
        GdipDeleteBrush((GpBrush *)lb);
        GpPen *lpen;
        GdipCreatePen1(AR(cor_borda, (alfa_cort * 200) / 255), S(2.2), UnitPixel, &lpen);
        GdipSetPenLineJoin(lpen, LineJoinRound);
        GdipDrawPath(G, lpen, lp);
        GdipDeletePen(lpen);
        GdipDeletePath(lp);

        GpPen *hi;
        GdipCreatePen1(AR(cor_brilho, (alfa_cort * 210) / 255), S(3.2), UnitPixel, &hi);
        GdipSetPenLineJoin(hi, LineJoinRound);
        GdipDrawCurve(G, hi, onda_hi, NWAVE);
        GdipDeletePen(hi);
        #undef NWAVE
    }

    /* efeitos cartoon suaves da abelha */
    double fade_trilha = (t > 0.84) ? (1.0 - (t - 0.84) / 0.16) : 1.0;
    int alfa_bee = (t > 0.88) ? (int)(255.0 * (1.0 - (t - 0.88) / 0.12)) : 255;

    bola(bee_x, bee_y, 78.0, AR(DEST, (alfa_bee * 34) / 255));

    unsigned cor_borda_gota = mix(DEST, 0x000000, 0.22);
    unsigned cor_brilho_gota = mix(DEST, 0xFFFFFF, 0.58);
    for (int i = 1; i <= 7; i++) {
        double dist = 68.0 + i * 28.0;
        double esp = sin(i * 2.1 + t * 11.0) * (8.0 + i * 1.6);
        double part_x = bee_x - nx * dist + px * esp;
        double part_y = bee_y - ny * dist + py * esp;
        if (part_x < -30.0 || part_x > LARG + 30.0 || part_y < -30.0 || part_y > ALT + 30.0) continue;
        int pa = (int)((1.0 - i / 8.0) * 230.0 * fade_trilha);
        double r = 9.0 - i * 0.8;
        if (pa > 0 && r > 1.5) {
            bola(part_x, part_y, r + 1.5, AR(cor_borda_gota, (pa * 170) / 255));
            bola(part_x, part_y, r, AR(DEST, pa));
            bola(part_x - r * 0.25, part_y - r * 0.25, r * 0.34, AR(cor_brilho_gota, pa));
        }
    }

    /* estrelinhas cartoon piscando em volta da abelha */
    for (int i = 0; i < 5; i++) {
        double ang = i * 1.25 + t * 4.5;
        double dist = 68.0 + (i % 2) * 20.0;
        double sx = bee_x + cos(ang) * dist - nx * 16.0;
        double sy = bee_y + sin(ang) * dist - ny * 16.0;
        double pulso = 0.5 + 0.5 * sin(t * 20.0 + i * 1.8);
        int sa = (int)(225.0 * pulso * fade_trilha);
        desenha_estrela(sx, sy, 5.0 + 4.0 * pulso, AR(mix(DEST, 0xFFFFFF, 0.65), sa));
    }

    /* a abelha vetorial 3D bem grande voando na diagonal */
    desenha_abelha_vetor(bee_x, bee_y, 96.0, asa, alfa_bee, -1);
}

static void desenha_intro(void)
{
    desenha_intro_t((double)(GetTickCount64() - intro_ini), 1);
}

static void pinta(HWND h)
{
    PAINTSTRUCT ps;
    HDC tela = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    DC = CreateCompatibleDC(tela);
    HBITMAP bmp = CreateCompatibleBitmap(tela, rc.right, rc.bottom);
    HGDIOBJ velho = SelectObject(DC, bmp);
    SetBkMode(DC, TRANSPARENT);
    GdipCreateFromHDC(DC, &G);
    GdipSetSmoothingMode(G, SmoothingModeAntiAlias);
    GdipSetPixelOffsetMode(G, PixelOffsetModeHalf);

    GpSolidFill *b;
    GdipCreateSolidFill(AR(K_FUNDO, 255), &b);
    GdipFillRectangle(G, (GpBrush *)b, 0, 0, (float)rc.right, (float)rc.bottom);
    GdipDeleteBrush((GpBrush *)b);

    nalvos = 0;
    ndicas = 0;
    ret(PAINEL_X, PAINEL_Y, PAINEL_W, PAINEL_FIM - PAINEL_Y, 10, AR(K_CARTAO, 255), 0);
    if (estilo_novo) favo(PAINEL_X, PAINEL_Y, PAINEL_W, PAINEL_FIM - PAINEL_Y);
    desenha_abas();
    switch (aba) {
    case AB_COLETA:
        desenha_trilho(TRILHO_COLETA, 3, 1);
        if (sub[AB_COLETA] == 0) desenha_campos();
        else if (sub[AB_COLETA] == 1) desenha_ordem();
        else desenha_opcoes();
        break;
    case AB_COLETAVEIS:
        desenha_trilho(TRILHO_COLETAVEIS, 6, 0);
        if (sub[aba] == 0) desenha_coletaveis();
        else if (sub[aba] == 1) desenha_hotbar();
        else if (sub[aba] == 2) desenha_boost();
        else if (sub[aba] == 3) desenha_caca();
        else if (sub[aba] == 4) desenha_especiais();
        else desenha_quests();
        break;
    case AB_PLANTERS: desenha_planters(); break;
    case AB_STATUS: desenha_status(); break;
    case AB_FERRAMENTAS:
        desenha_trilho(TRILHO_FERRAMENTAS, 5, 0);
        desenha_ferramentas();
        break;
    default: desenha_ajustes(); break;
    }
    desenha_base();
    if (seletor) desenha_seletor();
    if (busca) desenha_busca();
    desenha_dica();
    if (intro_ativo) desenha_intro();

    GdipFlush(G, FlushIntentionSync);
    GdipDeleteGraphics(G);
    BitBlt(tela, 0, 0, rc.right, rc.bottom, DC, 0, 0, SRCCOPY);
    SelectObject(DC, velho);
    DeleteObject(bmp);
    DeleteDC(DC);
    EndPaint(h, &ps);
}

/* combo fechado desenhado do zero; a lista aberta é owner-draw */
static LRESULT CALLBACK combo_proc(HWND h, UINT m, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT r;
        GetClientRect(h, &r);
        HBRUSH fb = CreateSolidBrush(CR(K_CARTAO2));
        FillRect(dc, &r, fb);
        DeleteObject(fb);
        GpGraphics *g;
        GdipCreateFromHDC(dc, &g);
        GdipSetSmoothingMode(g, SmoothingModeAntiAlias);
        GdipSetPixelOffsetMode(g, PixelOffsetModeHalf);
        GpGraphics *salvo = G;
        G = g;
        int ativo = SendMessageW(h, CB_GETDROPPEDSTATE, 0, 0) || GetFocus() == h;
        ret(0, 0, r.right / escala, r.bottom / escala - 0.5, 7, AR(K_CAMPO, 255), AR(ativo ? K_DESTAQUE : K_BORDA, 255));
        GpPen *p;
        GdipCreatePen1(AR(ativo ? K_DESTAQUE : K_FRACO, 255), S(1.6), UnitPixel, &p);
        GdipSetPenStartCap(p, LineCapRound);
        GdipSetPenEndCap(p, LineCapRound);
        float cx = (float)r.right - S(15), cy = (float)r.bottom / 2;
        GdipDrawLine(g, p, cx - S(4), cy - S(2), cx, cy + S(2));
        GdipDrawLine(g, p, cx, cy + S(2), cx + S(4), cy - S(2));
        GdipDeletePen(p);
        GdipDeleteGraphics(g);
        G = salvo;
        int i = (int)SendMessageW(h, CB_GETCURSEL, 0, 0);
        if (i >= 0) {
            wchar_t t[128];
            SendMessageW(h, CB_GETLBTEXT, i, (LPARAM)t);
            RECT tr = {D(10), 0, r.right - D(30), r.bottom};
            SetBkMode(dc, TRANSPARENT);
            SelectObject(dc, f_txt);
            SetTextColor(dc, CR(K_TEXTO));
            DrawTextW(dc, t, -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
        }
        EndPaint(h, &ps);
        return 0;
    }
    LRESULT res = DefSubclassProc(h, m, wp, lp);
    if (m == WM_SETFOCUS || m == WM_KILLFOCUS || m == CB_SETCURSEL) InvalidateRect(h, NULL, FALSE);
    return res;
}

static void log_add(const char *utf8)
{
    wchar_t w[1100];
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, 1090);
    if (n <= 0) return;
    wcscat(w, L"\r\n");
    int len = GetWindowTextLengthW(h_log);
    if (len > 60000) {
        SendMessageW(h_log, EM_SETSEL, 0, 30000);
        SendMessageW(h_log, EM_REPLACESEL, FALSE, (LPARAM)L"");
        len = GetWindowTextLengthW(h_log);
    }
    SendMessageW(h_log, EM_SETSEL, len, len);
    SendMessageW(h_log, EM_REPLACESEL, FALSE, (LPARAM)w);
}

static void le_edits(HWND quem)
{
    char s[320];
    GetWindowTextA(quem, s, sizeof s);
    if (quem == h_abelhas) {
        int v = atoi(s);
        if (v >= 1 && v <= 50) ed.hive_slots = v; else return;
    } else if (quem == h_veloc) {
        for (char *p = s; *p; p++) if (*p == ',') *p = '.';
        double v = atof(s);
        if (v >= 5 && v <= 200) ed.velocidade = v; else return;
    } else if (quem == h_servidor) {
        snprintf(ed.servidor, sizeof ed.servidor, "%s", s);
    } else if (quem == h_wh_url) {
        char *a = s, *z;                               /* sem espaços nas pontas; nunca vai pro log */
        while (*a == ' ') a++;
        for (z = a + strlen(a); z > a && (z[-1] == ' ' || z[-1] == '\r' || z[-1] == '\n'); ) *--z = 0;
        snprintf(ed.extras.webhook.url, sizeof ed.extras.webhook.url, "%s", a);
        InvalidateRect(g_janela, NULL, FALSE);
    } else if (quem == h_shrine_item) {
        snprintf(ed.extras.shrine_item, sizeof ed.extras.shrine_item, "%s", s);
    } else if (quem == h_wh_mencao) {
        size_t j = 0;
        for (char *c = s; *c && j + 1 < sizeof ed.extras.webhook.mencao_id; c++)
            if (*c >= '0' && *c <= '9') ed.extras.webhook.mencao_id[j++] = *c;
        ed.extras.webhook.mencao_id[j] = 0;
    }
    salva();
}

static void busca_tecla(WPARAM c)
{
    size_t n = wcslen(busca_txt);
    if (c == VK_BACK) { if (n) busca_txt[n - 1] = 0; }
    else if (c == VK_ESCAPE) busca = 0;
    else if (c == VK_RETURN) { filtra_busca(); if (nachados) vai_para(&BUSCA[achados[0]]); }
    else if (c >= 32 && n + 1 < sizeof busca_txt / sizeof *busca_txt) { busca_txt[n] = (wchar_t)c; busca_txt[n + 1] = 0; }
    nativos();
    InvalidateRect(g_janela, NULL, FALSE);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: pinta(h); return 0;
    case WM_GETMINMAXINFO: {                    /* não fica menor que o layout original */
        RECT r = {0, 0, D(LARG_MIN), D(ALT_MIN)};
        AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
        ((MINMAXINFO *)lp)->ptMinTrackSize = (POINT){r.right - r.left, r.bottom - r.top};
        return 0;
    }
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED && LOWORD(lp) > 0) {
            g_larg = LOWORD(lp) / escala;
            g_alt = HIWORD(lp) / escala;
            if (g_larg < LARG_MIN) g_larg = LARG_MIN;
            if (g_alt < ALT_MIN) g_alt = ALT_MIN;
            if (h_padrao) nativos();
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_MEASUREITEM: {
        MEASUREITEMSTRUCT *mi = (MEASUREITEMSTRUCT *)lp;
        mi->itemHeight = (int)mi->itemID == -1 ? D(28) : D(26);
        return TRUE;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)lp;
        if (d->itemState & ODS_COMBOBOXEDIT) { InvalidateRect(d->hwndItem, NULL, FALSE); return TRUE; }
        int sel = d->itemState & ODS_SELECTED;
        HBRUSH b = CreateSolidBrush(CR(sel ? K_DESTAQUE : K_CAMPO));
        FillRect(d->hDC, &d->rcItem, b);
        DeleteObject(b);
        if ((int)d->itemID >= 0) {
            wchar_t t[128];
            SendMessageW(d->hwndItem, CB_GETLBTEXT, d->itemID, (LPARAM)t);
            RECT r = d->rcItem;
            r.left += D(10);
            SetBkMode(d->hDC, TRANSPARENT);
            SelectObject(d->hDC, f_txt);
            SetTextColor(d->hDC, CR(sel ? DEST_TXT : K_TEXTO));
            DrawTextW(d->hDC, t, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        }
        return TRUE;
    }
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, CR(K_TEXTO));
        SetBkColor((HDC)wp, CR(K_CAMPO));
        return (LRESULT)b_campo;
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wp, CR(P.log_txt));
        SetBkColor((HDC)wp, CR(K_LOG));
        return (LRESULT)b_log;
    case WM_CTLCOLORLISTBOX:
        SetTextColor((HDC)wp, CR(K_TEXTO));
        SetBkColor((HDC)wp, CR(K_CAMPO));
        return (LRESULT)b_campo;
    case WM_COMMAND: {
        HWND c = (HWND)lp;
        int n = HIWORD(wp);
        if (!c && HIWORD(wp) == 0) {                                   /* menu da bandeja / janelinha */
            switch (LOWORD(wp)) {
            case ID_ABRIR: abrir_janela(); return 0;
            case ID_PAUSAR: macro_pausar(); InvalidateRect(h, NULL, FALSE); return 0;
            case ID_INICIAR: iniciar(); InvalidateRect(h, NULL, FALSE); return 0;
            case ID_PARAR: macro_parar(); InvalidateRect(h, NULL, FALSE); return 0;
            case ID_SAIR: sair(); return 0;
            }
        }
        if (!c && LOWORD(wp) == IDCANCEL && (seletor || editando >= 0)) {   /* Esc */
            if (seletor) seletor = 0; else editando = -1;
            nativos();
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (c == h_padrao) {
            if (n == CBN_SELCHANGE) {
                int i = (int)SendMessageW(c, CB_GETCURSEL, 0, 0);
                if (i >= 0 && aba == AB_FERRAMENTAS) {
                    snprintf(sim.padrao, sizeof sim.padrao, "%s", padroes[i].arq);
                } else if (i >= 0 && editando >= 0) {
                    snprintf(ed.campos[editando].padrao, sizeof ed.campos[editando].padrao, "%s", padroes[i].arq);
                    salva();
                }
            }
            InvalidateRect(c, NULL, FALSE);
            InvalidateRect(h, NULL, FALSE);
        } else if (n == EN_CHANGE && !carregando && (c == h_abelhas || c == h_veloc || c == h_servidor || c == h_wh_url || c == h_wh_mencao || c == h_shrine_item)) {
            le_edits(c);
        }
        return 0;
    }
    case WM_CHAR:
        if (busca) { busca_tecla(wp); return 0; }
        break;
    case WM_KEYDOWN:
        if (intro_ativo) { intro_ativo = 0; KillTimer(h, 2); nativos(); InvalidateRect(h, NULL, FALSE); return 0; }
        if (busca && (wp == VK_ESCAPE || wp == VK_RETURN)) { busca_tecla(wp); return 0; }
        if (wp == VK_ESCAPE && (seletor || editando >= 0)) {
            if (seletor) seletor = 0; else editando = -1;
            nativos();
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        break;
    case WM_LBUTTONDOWN: {
        if (intro_ativo) { intro_ativo = 0; KillTimer(h, 2); nativos(); InvalidateRect(h, NULL, FALSE); return 0; }
        Alvo *a = acha(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        SetFocus(h);
        if (a) {
            prs_id = a->id; prs_arg = a->arg; prs_t = GetTickCount64();
            if (a->id == A_CHAVE) { chave_arg = a->arg; chave_t = prs_t; }
            SetTimer(h, 3, 15, NULL);
            acao(a, GET_X_LPARAM(lp));
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (arrastando) { slider(x); InvalidateRect(h, NULL, FALSE); return 0; }
        if (arrasta_linha >= 0) {
            int alvo_i = (int)floor((y / escala - MY) / (LIN_H + LIN_GAP));
            if (alvo_i < 0) alvo_i = 0;
            if (alvo_i >= ed.ncampos) alvo_i = ed.ncampos - 1;
            if (alvo_i != arrasta_linha) { move_linha(arrasta_linha, alvo_i); arrasta_linha = alvo_i; }
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        Alvo *a = acha(x, y);
        int id = a ? a->id : -1, arg = a ? a->arg : -1;
        if (id != hov_id || arg != hov_arg) {
            ant_id = hov_id; ant_arg = hov_arg; luz_ant = luz_hov;
            hov_id = id; hov_arg = arg; luz_hov = 0;
            SetTimer(h, 3, 15, NULL);
            InvalidateRect(h, NULL, FALSE);
        }
        TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, h, 0};
        TrackMouseEvent(&t);
        return 0;
    }
    case WM_MOUSELEAVE:
        ant_id = hov_id; ant_arg = hov_arg; luz_ant = luz_hov;
        hov_id = hov_arg = -1;
        SetTimer(h, 3, 15, NULL);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_LBUTTONUP:
        if (arrastando) { arrastando = 0; ReleaseCapture(); salva(); InvalidateRect(h, NULL, FALSE); }
        if (arrasta_linha >= 0) { arrasta_linha = -1; ReleaseCapture(); salva(); nativos(); InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_MOUSEWHEEL: {
        POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(h, &p);
        Alvo *a = acha(p.x, p.y);
        int sobe = GET_WHEEL_DELTA_WPARAM(wp) > 0;
        if (a && a->id == A_PASSO) aplica_passo(a->arg / 2, sobe);
        else if (a && a->id == A_RODA) aplica_passo(a->arg, sobe);
        else if (a && a->id == A_SLIDER && editando >= 0) {
            Viagem *v = &ed.campos[editando];
            v->mochila += sobe ? 5 : -5;
            if (v->mochila < 5) v->mochila = 5;
            if (v->mochila > 100) v->mochila = 100;
            salva();
        }
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && hov_id > A_RODA && hov_id != A_AJUDA && hov_id != A_ENFEITE) {
            SetCursor(LoadCursor(NULL, hov_id == A_ALCA ? IDC_SIZENS : IDC_HAND));
            return TRUE;
        }
        break;
    case WM_HOTKEY:
        if (wp == 1) iniciar();
        else if (wp == 2) macro_pausar();
        else if (wp == 3) macro_parar();
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_TIMER: {
        if (wp == 2) {
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (wp == 3) {                          /* animação de hover/aperto/interruptor */
            int falta = 0;
            ULONGLONG agora = GetTickCount64();
            if (luz_hov < 1) { luz_hov += 0.17; if (luz_hov > 1) luz_hov = 1; falta = 1; }
            if (luz_ant > 0) { luz_ant -= 0.17; if (luz_ant < 0) luz_ant = 0; falta = 1; }
            if (prs_id >= 0 && agora - prs_t < 200) falta = 1;
            if (chave_arg >= 0 && agora - chave_t < 170) falta = 1;
            if (!falta) KillTimer(h, 3);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        if (minimizar_pend) sai_da_frente();
        st_roblox = rbx_cliente(&st_janela);
        st_mochila = st_roblox ? mochila_ler(&st_cor) : -1;
        if (aba == AB_FERRAMENTAS && sub[aba] >= 3 && st_roblox) {
            st_hive = colmeia_contagem(&st_hive_lim);
            st_pol_ok = pollen_valores(&st_pol, &st_pol_max);
            st_canhao = canhao_na_frente();
            st_claim = prompt_claim_hive();
            st_caiu = desconectado();
            st_noite = noite();
        } else if (!st_roblox) {
            st_pol_ok = 0;
        }
        InvalidateRect(h, NULL, FALSE);
        if (h_mini && IsWindowVisible(h_mini)) InvalidateRect(h_mini, NULL, FALSE);
        return 0;
    }
    case WM_COLMEIA_LOG:
        log_add((const char *)lp);
        free((void *)lp);
        return 0;
    case WM_CLOSE:                       /* o X não encerra: fica na bandeja */
        salva();
        ShowWindow(h, SW_HIDE);
        if (!avisou_bandeja) {
            bandeja_aviso(L"A Colmeia continua aberta", macro_rodando()
                ? L"O macro segue rodando. Clique no rosto da abelha perto do relógio pra ver ou sair."
                : L"Ela ficou na bandeja, perto do relógio. Clique no rosto da abelha pra abrir ou sair.");
            avisou_bandeja = 1;
        }
        return 0;
    case WM_BANDEJA:
        if (lp == WM_LBUTTONUP) {
            if (h_mini && IsWindowVisible(h_mini)) ShowWindow(h_mini, SW_HIDE);
            else {
                if (macro_rodando() && !g_pausa) macro_pausar();
                mini_mostrar();
            }
        } else if (lp == WM_RBUTTONUP) {
            menu_bandeja();
        } else if (lp == WM_LBUTTONDBLCLK) {
            abrir_janela();
        }
        return 0;
    case WM_ENDSESSION:
        if (wp) { macro_encerrar(); Shell_NotifyIconW(NIM_DELETE, &bandeja); }
        return 0;
    case WM_DESTROY:
        g_janela = NULL;
        PostQuitMessage(0);
        return 0;
    }
    if (m == msg_barra_criada && msg_barra_criada) bandeja_icone(NIM_ADD);   /* o Explorer reiniciou */
    return DefWindowProcW(h, m, wp, lp);
}

/* ------------------------------------------------ montagem */
static HFONT fonte(const wchar_t *nome, int px, int peso)
{
    return CreateFontW(-D(px), 0, 0, 0, peso, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, nome);
}

static const void *recurso(int id, DWORD *tam)
{
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(id), (LPCWSTR)RT_RCDATA);
    if (!r) return NULL;
    if (tam) *tam = SizeofResource(NULL, r);
    return LockResource(LoadResource(NULL, r));
}

static void carrega_icones(void)
{
    DWORD n = 0;
    const uint8_t *d = recurso(6, &n), *fim = d + n;
    if (!d || n < 4) return;
    int qtd = *(const int32_t *)d;
    d += 4;
    for (int k = 0; k < qtd && nicones < 128 && d + 40 <= fim; k++) {
        Icone *ic = &icones[nicones];
        memcpy(ic->nome, d, 31);
        ic->nome[31] = 0;
        ic->w = ((const int32_t *)(d + 32))[0];
        ic->h = ((const int32_t *)(d + 32))[1];
        d += 40;
        if (ic->w <= 0 || ic->h <= 0 || d + (size_t)ic->w * ic->h * 4 > fim) break;
        ic->src = d;
        d += (size_t)ic->w * ic->h * 4;
        nicones++;
    }
}

/* os ícones já vêm no estilo adesivo (contorno branco + fio preto, feito no gera_recursos.py):
 * aqui só vira bitmap, uma vez; a cor do tema aparece só como brilho de seleção/hover (logo_estado) */
static void pinta_icones(void)
{
    for (int i = 0; i < nicones; i++) {
        Icone *ic = &icones[i];
        if (ic->bmp) continue;
        size_t n = (size_t)ic->w * ic->h;
        if (!ic->px && !(ic->px = malloc(n * 4))) continue;
        memcpy(ic->px, ic->src, n * 4);
        GdipCreateBitmapFromScan0(ic->w, ic->h, ic->w * 4, PixelFormat32bppPARGB, ic->px, &ic->bmp);
    }
}

static void carrega_arte(void)
{
    carrega_icones();
    DWORD n = 0;
    const int32_t *d = recurso(2, &n);
    if (d && n >= 8) {
        abelha_w = d[0];
        abelha_h = d[1];
        if (n >= 8 + (DWORD)abelha_w * abelha_h * 4) abelha_src = (const uint8_t *)(d + 2);
    }
    const int32_t *t = recurso(3, &n);
    if (t && n >= 8 && n >= 8 + (DWORD)t[0] * t[1] * 2) rosto_mapa = (const uint8_t *)t;
    const int32_t *wm = recurso(4, &n);
    if (wm && n >= 8) {
        wordmark_w = wm[0];
        wordmark_h = wm[1];
        if (n >= 8 + (DWORD)wordmark_w * wordmark_h * 4) wordmark_src = (const uint8_t *)(wm + 2);
    }
}

static void lista_padroes(void)
{
    char pad[MAX_PATH];
    snprintf(pad, sizeof pad, "%s\\padroes\\*.lua", g_base);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pad, &fd);
    npadroes = 0;
    static const char *AI[] = {"AI Gather", "AI Gather Red", "AI Gather Blue", "AI Gather White"};
    for (int i = 0; i < 4; i++, npadroes++) {             /* sem arquivo: o gather.c cuida (sessão AI) */
        snprintf(padroes[npadroes].arq, sizeof padroes[npadroes].arq, "%s", AI[i]);
        MultiByteToWideChar(CP_UTF8, 0, AI[i], -1, padroes[npadroes].nome, 64);
    }
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        Item *it = &padroes[npadroes];
        snprintf(it->arq, sizeof it->arq, "%s", fd.cFileName);
        char *p = strrchr(it->arq, '.');
        if (p) *p = 0;
        MultiByteToWideChar(CP_UTF8, 0, it->arq, -1, it->nome, 64);
        npadroes++;
    } while (npadroes < 64 && FindNextFileA(h, &fd));
    FindClose(h);
}

static HWND cria_edit(DWORD extra, const char *valor)
{
    HWND e = CreateWindowExW(0, L"EDIT", NULL, WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL | extra,
                             0, 0, 10, 10, g_janela, NULL, NULL, NULL);
    SendMessageW(e, WM_SETFONT, (WPARAM)f_txt, TRUE);
    SetWindowTextA(e, valor);
    return e;
}

int ui_rodar(void)
{
    wchar_t nome_mutex[64] = L"Local\\ColmeiaMacro";   /* COLMEIA_MUTEX: só pra cópia de teste */
    DWORD nm = GetEnvironmentVariableW(L"COLMEIA_MUTEX", nome_mutex, 64);
    if (!nm || nm >= 64) wcscpy(nome_mutex, L"Local\\ColmeiaMacro");
    HANDLE mutex = CreateMutexW(NULL, TRUE, nome_mutex);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND outra = FindWindowW(L"ColmeiaJanela", NULL);
        if (outra) { ShowWindow(outra, SW_SHOW); ShowWindow(outra, SW_RESTORE); SetForegroundWindow(outra); }
        return 0;
    }
    GdiplusStartupInput gin = {1, NULL, FALSE, FALSE};
    ULONG_PTR gtok;
    GdiplusStartup(&gtok, &gin, NULL);
    INITCOMMONCONTROLSEX icc = {sizeof icc, ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    HDC dc = GetDC(NULL);
    escala = GetDeviceCaps(dc, LOGPIXELSY) / 96.0;
    ReleaseDC(NULL, dc);

    f_aba    = fonte(L"Segoe UI", 14, FW_NORMAL);
    f_aba_b  = fonte(L"Segoe UI Semibold", 14, FW_SEMIBOLD);
    f_h1     = fonte(L"Segoe UI Semibold", 19, FW_SEMIBOLD);
    f_h2     = fonte(L"Segoe UI Semibold", 14, FW_SEMIBOLD);
    f_txt    = fonte(L"Segoe UI", 14, FW_NORMAL);
    f_peq    = fonte(L"Segoe UI", 12, FW_NORMAL);
    f_mini   = fonte(L"Segoe UI", 11, FW_NORMAL);
    f_mini_b = fonte(L"Segoe UI Semibold", 11, FW_SEMIBOLD);
    f_secao  = fonte(L"Segoe UI", 11, FW_BOLD);
    f_grande = fonte(L"Segoe UI Semibold", 26, FW_SEMIBOLD);
    f_num    = fonte(L"Segoe UI Semibold", 16, FW_SEMIBOLD);
    f_ico    = fonte(L"Segoe MDL2 Assets", 15, FW_NORMAL);
    f_ico_p  = fonte(L"Segoe MDL2 Assets", 12, FW_NORMAL);
    f_ico_m  = fonte(L"Segoe MDL2 Assets", 8, FW_NORMAL);
    f_ico_g  = fonte(L"Segoe MDL2 Assets", 17, FW_NORMAL);
    f_emoji  = fonte(L"Segoe UI Emoji", 20, FW_NORMAL);
    f_emoji_p= fonte(L"Segoe UI Emoji", 16, FW_NORMAL);
    f_emoji_g= fonte(L"Segoe UI Emoji", 26, FW_NORMAL);
    f_mono   = fonte(L"Consolas", 12, FW_NORMAL);
    f_btn    = fonte(L"Segoe UI Semibold", 14, FW_SEMIBOLD);
    f_secao_n = fonte(L"Segoe UI Black", 12, FW_BLACK);
    f_aba_n  = fonte(L"Segoe UI Black", 13, FW_BLACK);
    f_num_n  = fonte(L"Segoe UI Black", 16, FW_BLACK);
    carrega_arte();
    lista_padroes();
    ed = cfg;
    presets_iniciar();
    if (ed.ncampos > 0) sim = ed.campos[0]; else viagem_padrao(&sim, "pinetree");
    tema_carregar();
    aplica_tema(0);

    HINSTANCE inst = GetModuleHandleW(NULL);
    WNDCLASSEXW wc = {sizeof wc};
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    wc.hIconSm = LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    wc.lpszClassName = L"ColmeiaJanela";
    RegisterClassExW(&wc);

    DWORD estilo = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    RECT r = {0, 0, D(LARG), D(ALT)};
    AdjustWindowRect(&r, estilo, FALSE);
    int w = r.right - r.left, hh = r.bottom - r.top;
    RECT area;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    int y = area.top + (area.bottom - area.top - hh) / 2;
    g_janela = CreateWindowExW(0, wc.lpszClassName, L"Colmeia", estilo,
                               area.left + (area.right - area.left - w) / 2, y < area.top ? area.top : y,
                               w, hh, NULL, NULL, inst, NULL);

    /* controles nativos */
    carregando = 1;
    h_padrao = CreateWindowExW(0, L"COMBOBOX", NULL,
                               WS_CHILD | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS,
                               0, 0, 10, 300, g_janela, NULL, NULL, NULL);
    SendMessageW(h_padrao, WM_SETFONT, (WPARAM)f_txt, TRUE);
    SetWindowSubclass(h_padrao, combo_proc, 1, 0);
    for (int i = 0; i < npadroes; i++) SendMessageW(h_padrao, CB_ADDSTRING, 0, (LPARAM)padroes[i].nome);
    h_log = CreateWindowExW(0, L"EDIT", NULL, WS_CHILD | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
                            0, 0, 10, 10, g_janela, NULL, NULL, NULL);
    SendMessageW(h_log, WM_SETFONT, (WPARAM)f_mono, TRUE);
    char v[64];
    snprintf(v, sizeof v, "%d", ed.hive_slots);
    h_abelhas = cria_edit(ES_NUMBER, v);
    SendMessageW(h_abelhas, EM_SETLIMITTEXT, 2, 0);
    snprintf(v, sizeof v, "%g", ed.velocidade);
    h_veloc = cria_edit(0, v);
    SendMessageW(h_veloc, EM_SETLIMITTEXT, 6, 0);
    h_servidor = cria_edit(0, ed.servidor);
    h_preset_nome = cria_edit(0, "");
    h_padrao_novo = cria_edit(0, "");
    h_wh_url = cria_edit(ES_PASSWORD, ed.extras.webhook.url);
    SendMessageW(h_wh_url, EM_SETLIMITTEXT, 255, 0);
    h_wh_mencao = cria_edit(0, ed.extras.webhook.mencao_id);
    h_shrine_item = cria_edit(0, ed.extras.shrine_item);
    SendMessageW(h_shrine_item, EM_SETLIMITTEXT, 31, 0);
    SendMessageW(h_wh_mencao, EM_SETLIMITTEXT, 40, 0);
    SendMessageW(h_padrao_novo, EM_SETLIMITTEXT, 40, 0);
    SendMessageW(h_preset_nome, EM_SETLIMITTEXT, 40, 0);
    carregando = 0;
    aplica_tema(0);                     /* agora com a janela: barra de título, ícone, controles */
    msg_barra_criada = RegisterWindowMessageW(L"TaskbarCreated");
    bandeja_icone(NIM_ADD);
    nativos();

    if (!RegisterHotKey(g_janela, 1, MOD_NOREPEAT, VK_F1) ||
        !RegisterHotKey(g_janela, 2, MOD_NOREPEAT, VK_F2) ||
        !RegisterHotKey(g_janela, 3, MOD_NOREPEAT, VK_F3))
        LOG("Aviso: F1/F2/F3 já estão em uso por outro programa; use os botões.");
    LOG("Pronto. Abra o Bee Swarm (ou deixe o macro abrir) e aperte Iniciar (F1).");
    SetTimer(g_janela, 1, 250, NULL);
    SendMessageW(g_janela, WM_TIMER, 1, 0);
    intro_ativo = abertura;
    intro_ini = GetTickCount64();
    nativos();
    SetTimer(g_janela, 2, 16, NULL);

    STARTUPINFOW si = {sizeof si};
    GetStartupInfoW(&si);
    ShowWindow(g_janela, (si.dwFlags & STARTF_USESHOWWINDOW) ? si.wShowWindow : SW_SHOWNORMAL);
    UpdateWindow(g_janela);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (busca || msg.hwnd == h_mini || !IsDialogMessageW(g_janela, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    ReleaseMutex(mutex);
    GdiplusShutdown(gtok);
    return 0;
}

#ifdef EXPORT_GIF
int ui_exportar_gif(const char *pasta)
{
    GdiplusStartupInput gin = {1, NULL, FALSE, FALSE};
    ULONG_PTR gtok;
    GdiplusStartup(&gtok, &gin, NULL);
    escala = 1.0;
    g_larg = LARG_MIN;
    g_alt  = ALT_MIN;

    f_h1  = fonte(L"Segoe UI Semibold", 19, FW_SEMIBOLD);
    f_peq = fonte(L"Segoe UI", 12, FW_NORMAL);
    carrega_arte();
    tema_carregar();
    aplica_tema(0);

    int W = LARG_MIN, H = ALT_MIN;
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void *bits = NULL;
    HDC scr = GetDC(NULL);
    DC = CreateCompatibleDC(scr);
    HBITMAP bmp = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ velho = SelectObject(DC, bmp);
    ReleaseDC(NULL, scr);
    SetBkMode(DC, TRANSPARENT);
    CreateDirectoryA(pasta, NULL);

    int nframes = 75;
    for (int i = 0; i < nframes; i++) {
        GdipCreateFromHDC(DC, &G);
        GdipSetSmoothingMode(G, SmoothingModeAntiAlias);
        GdipSetPixelOffsetMode(G, PixelOffsetModeHalf);

        /* fundo preto puro no lugar do macro */
        GpSolidFill *b;
        GdipCreateSolidFill(0xFF000000, &b);
        GdipFillRectangle(G, (GpBrush *)b, 0, 0, (float)W, (float)H);
        GdipDeleteBrush((GpBrush *)b);

        desenha_intro_t(i * 40.0, 0);

        GdipFlush(G, FlushIntentionSync);
        GdipDeleteGraphics(G);

        char arq[MAX_PATH];
        snprintf(arq, sizeof arq, "%s\\frame_%03d.bmp", pasta, i);
        FILE *f = fopen(arq, "wb");
        if (f) {
            BITMAPFILEHEADER fh = {0x4D42, (DWORD)(sizeof fh + sizeof(BITMAPINFOHEADER) + W * H * 4), 0, 0,
                                   (DWORD)(sizeof fh + sizeof(BITMAPINFOHEADER))};
            fwrite(&fh, sizeof fh, 1, f);
            fwrite(&bi.bmiHeader, sizeof(BITMAPINFOHEADER), 1, f);
            fwrite(bits, 1, (size_t)W * H * 4, f);
            fclose(f);
        }
    }

    SelectObject(DC, velho);
    DeleteObject(bmp);
    DeleteDC(DC);
    GdiplusShutdown(gtok);
    return 0;
}
#endif
