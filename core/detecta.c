/* Detecções do HUD novo do BSS (dez/2026). Só lê pixels da tela.
 *  - mochila: OCR do texto "atual/máximo" da caixa do Pollen (ocr.c)
 *  - HUD carregado: Pollen "a/b" e Honey legíveis + moldura creme da caixa do Pollen
 *  - colmeia: fração da tela com o amarelo/dourado das hives
 *  - prompts "E" (Claim Hive, Red Cannon): tecla E + caixa azul + texto (prompts.h)
 * Calibrado em 1366x768/1366x697; posições relativas a w/2 e ao topo + cfg.offset_y.
 * Para conferir: "colmeia diag". */
#include "colmeia.h"
#include <stdlib.h>
#include <string.h>
#include "prompts.h"
#include "buffs.h"

/* --------------------------- mochila --------------------------- */

/* até 3 quadros (o HUD anima quando o número sobe: "+N" voando por cima etc.) */
static int ocr_pollen_tenta(long long *a, long long *m)
{
    for (int i = 0; i < 3; i++) {
        if (ocr_pollen(a, m, NULL, 0)) return 1;
        if (i < 2) Sleep(60);
    }
    return 0;
}

int pollen_valores(long long *atual, long long *max)
{
    long long a, m;
    if (!ocr_pollen_tenta(&a, &m)) return 0;
    if (atual) *atual = a;
    if (max) *max = m;
    return 1;
}

static int porcento(long long a, long long m)
{
    if (m <= 0) return -1;
    int p = (int)(a * 100 / m);
    return p < 0 ? 0 : p > 100 ? 100 : p;
}

/* cor = um pixel do miolo da caixa (só pro diagnóstico) */
int mochila_ler(uint32_t *cor)
{
    RECT r;
    if (cor) *cor = 0xFFFFFFFF;
    if (!rbx_cliente(&r)) return -1;
    if (cor) *cor = tela_pixel((r.right - r.left) / 2 + 275, cfg.offset_y + 30);
    long long a, m;
    if (!ocr_pollen_tenta(&a, &m)) return -1;
    return porcento(a, m);
}

/* mediana das 3 últimas leituras válidas: ignora um frame estranho */
static int hist[3], nhist;

void mochila_zerar_filtro(void) { nhist = 0; }

int mochila_filtrada(void)
{
    int v = mochila_ler(NULL);
    if (v < 0) return nhist ? hist[(nhist - 1) % 3] : -1;
    hist[nhist % 3] = v;
    nhist++;
    if (nhist < 3) return v;
    int a = hist[0], b = hist[1], c = hist[2];
    if ((a <= b && b <= c) || (c <= b && b <= a)) return b;
    if ((b <= a && a <= c) || (c <= a && a <= b)) return a;
    return c;
}

/* ------------------------- HUD carregado ------------------------ */

static int creme(uint32_t c)
{
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    int mx = r > g ? r : g;      /* a borda é translúcida: puxa pro verde/amarelo do fundo */
    return r >= 225 && g >= 225 && b >= 175 && b <= 245 && mx - b >= 10;
}

static int escuro(uint32_t c)
{
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    return r < 90 && g < 90 && b < 90;
}

/* moldura da caixa do Pollen: rótulo "Pollen" (letras escuras em fundo creme)
 * e a borda creme à direita do miolo. img = cliente a partir do topo. */
int hud_caixa_img(const Img *t, int offset_y)
{
    int cx = t->w / 2, cre = 0, esc = 0, tot = 0, borda = 0, tb = 0;
    if (cx + 292 > t->w || offset_y + 54 > t->h || offset_y < 0) return 0;
    for (int y = offset_y + 27; y <= offset_y + 52; y++) {
        for (int x = cx + 6; x <= cx + 56; x++) {      /* rótulo */
            uint32_t c = t->px[y * t->w + x];
            cre += creme(c); esc += escuro(c); tot++;
        }
        for (int x = cx + 282; x <= cx + 290; x++) {   /* borda direita */
            borda += creme(t->px[y * t->w + x]); tb++;
        }
    }
    return cre * 100 >= tot * 45 && esc >= 40 && borda * 100 >= tb * 70;
}

/* tela azul de "Loading..." do BSS por cima do jogo: quase tudo fica azulado.
 * img = cliente inteiro. (Loading: 92-100% dos pontos; jogo normal: até ~45%.) */
int tela_loading_img(const Img *t, int offset_y)
{
    int az = 0, n = 0;
    for (int y = offset_y + 130; y < t->h - 60; y += 8)
        for (int x = 0; x < t->w; x += 8) {
            uint32_t c = t->px[y * t->w + x];
            int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
            az += b >= r + 35 && b >= g + 10;
            n++;
        }
    return n && az * 100 >= n * 80;
}

/* HUD do BSS numa imagem do cliente inteiro: Pollen "atual/máximo" e Honey legíveis
 * por OCR e sem a tela de "Loading..." por cima. *pmax = máximo do Pollen lido.
 * (A moldura creme não entra: ela é translúcida e muda de cor com o fundo.) */
int hud_img(const Img *t, int offset_y, long long *pmax)
{
    long long a, m, h;
    if (!ocr_pollen_img(t, offset_y, &a, &m, NULL, 0)) return 0;
    if (!ocr_honey_img(t, offset_y, &h)) return 0;
    if (tela_loading_img(t, offset_y)) return 0;
    if (pmax) *pmax = m;
    return 1;
}

static int hud_agora(long long *pmax)
{
    RECT r;
    if (!rbx_cliente(&r)) return 0;
    Img img;
    if (!tela_capturar(&img, 0, 0, r.right - r.left, r.bottom - r.top)) return 0;
    int ok = hud_img(&img, cfg.offset_y, pmax);
    img_liberar(&img);
    return ok;
}

int hud_carregado(void)
{
    return hud_agora(NULL);
}

/* 1 só depois de o HUD inteiro ficar legível e igual (mesmo máximo do Pollen)
 * por JOGO_PRONTO_MS seguidos. Chame em loop (~a cada 0,5–1 s); jogo_pronto_zerar()
 * antes de começar a esperar. */
#define JOGO_PRONTO_MS 3000
static double pronto_desde;
static long long pronto_max;

void jogo_pronto_zerar(void) { pronto_desde = 0; }

int jogo_pronto(void)
{
    long long m;
    double t = agora_ms();
    if (!hud_agora(&m)) { pronto_desde = 0; return 0; }
    if (!pronto_desde || m != pronto_max) { pronto_desde = t; pronto_max = m; return 0; }
    return t - pronto_desde >= JOGO_PRONTO_MS;
}

/* --------------------------- colmeia --------------------------- */
/* Depois do reset na própria hive a câmera fica de frente pra ela: favo em cima e,
 * embaixo no meio, a almofada branca onde o personagem nasce (~70% da faixa
 * x 400..966, y 430..640 em 1366x697). Girando 180° a câmera encosta na estrutura e
 * a tela vira chão laranja (93-95% de y 250..600). O dourado das hives aparece dos
 * dois lados (vizinhas, sunflower), então não decide nada.
 * Medido nos quadros gravados de 21:48:45 a 21:49:12 (hive 4) e 21:07 (hive 1). */

static int branco_alm(uint32_t c)
{
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    return r >= 215 && g >= 215 && b >= 215;
}

static int laranja_chao(uint32_t c)
{
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    return r >= 170 && g >= 100 && g <= 200 && b <= 100 && r - g >= 30;
}

static double fracao(const Img *t, int x0, int x1, int y0, int y1, int (*f)(uint32_t))
{
    int n = 0, tot = 0;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > t->w) x1 = t->w;
    if (y1 > t->h) y1 = t->h;
    for (int y = y0; y < y1; y += 4)
        for (int x = x0; x < x1; x += 4) { n += f(t->px[y * t->w + x]); tot++; }
    return tot ? (double)n / tot : 0;
}

/* img = cliente inteiro. *branco = almofada branca embaixo no meio (frente);
 * *laranja = chão laranja colado na câmera (costas). Posições proporcionais à janela. */
void colmeia_vista_img(const Img *t, int offset_y, double *branco, double *laranja)
{
    int w = t->w, h = t->h - offset_y;
    if (branco) *branco = fracao(t, w * 400 / 1366, w * 966 / 1366, offset_y + h * 430 / 697,
                                 offset_y + h * 640 / 697, branco_alm);
    if (laranja) *laranja = fracao(t, 0, w, offset_y + h * 250 / 697, offset_y + h * 600 / 697, laranja_chao);
}

#define FRENTE_MIN  0.55   /* almofada: de frente ~0.70 */
#define OUTRO_MAX   0.35   /* nos outros ângulos: 0..0.50 (45°), de costas ~0.04 */

/* +1 = câmera de frente pra hive, -1 = de costas, 0 = não sei; *conf = 0..1 */
int colmeia_lado_img(const Img *t, int offset_y, double *conf)
{
    double b, l;
    colmeia_vista_img(t, offset_y, &b, &l);
    if (conf) *conf = 0;
    if (b >= FRENTE_MIN) { if (conf) *conf = b >= 0.65 ? 1 : 0.5 + (b - FRENTE_MIN) * 5; return 1; }
    if (l >= 0.6 && b < 0.15) { if (conf) *conf = l > 0.9 ? 1 : l; return -1; }
    return 0;
}

static int vista_agora(double *branco, double *laranja)
{
    RECT r;
    if (!rbx_cliente(&r)) return 0;
    Img img;
    if (!tela_capturar(&img, 0, 0, r.right - r.left, r.bottom - r.top)) return 0;
    colmeia_vista_img(&img, cfg.offset_y, branco, laranja);
    img_liberar(&img);
    return 1;
}

int colmeia_lado(double *conf)
{
    RECT r;
    if (conf) *conf = 0;
    if (!rbx_cliente(&r)) return 0;
    Img img;
    if (!tela_capturar(&img, 0, 0, r.right - r.left, r.bottom - r.top)) return 0;
    int v = colmeia_lado_img(&img, cfg.offset_y, conf);
    img_liberar(&img);
    return v;
}

/* pro diagnóstico/UI: almofada branca em milésimos; >= limite = de frente pra hive */
int colmeia_contagem(int *limite)
{
    double b = 0;
    if (limite) *limite = (int)(FRENTE_MIN * 1000);
    if (!vista_agora(&b, NULL)) return 0;
    return (int)(b * 1000);
}

int colmeia_medir(const Img *img, int offset_y, int *limite)
{
    double b;
    colmeia_vista_img(img, offset_y, &b, NULL);
    if (limite) *limite = (int)(FRENTE_MIN * 1000);
    return (int)(b * 1000);
}

/* gira a câmera pra direita (45° por aperto, sem inclinar) e mede */
static int vira_e_mede(int apertos, double *b, double *l)
{
    if (apertos > 0 && !in_aperta(SC_PONTO, apertos)) return 0;
    if (!dormir(400)) return 0;
    *b = *l = 0;
    vista_agora(b, l);
    return 1;
}

int na_hive(void);

/* Deixa a câmera DE COSTAS pra hive (as rotas partem daí). Só age na própria hive
 * (na_hive). Procura o lado com a almofada branca (de frente) a 0°, 180°, 90°, 270°;
 * confirma quando o lado oposto não tem almofada, e termina no lado oposto. Se não
 * confirmar, volta a câmera pra onde estava e devolve 0. */
int colmeia_alinhar(void)
{
    if (g_seco) return 1;
    int na = 0;
    for (int i = 0; i < 8 && !na; i++) {
        na = na_hive();
        if (!na && !dormir(250)) return 0;
    }
    if (!na) {
        LOG("Não estou na minha hive (sem \"Make Honey\" nem \"To Make Honey...\" na tela); não alinho a câmera.");
        return 0;
    }
    static const int rumo[4] = {0, 4, 2, 6};   /* em apertos de 45° pra direita */
    double b[8] = {0}, l[8] = {0};
    int atual = 0;
    for (int i = 0; i < 4; i++) {
        int alvo = rumo[i];
        if (!vira_e_mede((alvo - atual + 8) % 8, &b[alvo], &l[alvo])) return 0;
        atual = alvo;
        if (i % 2 == 0) continue;
        int a = alvo - 4, c = alvo;            /* par oposto: (0,4) e depois (2,6) */
        int costas = -1;
        if (b[a] >= FRENTE_MIN && b[c] <= OUTRO_MAX) costas = c;
        else if (b[c] >= FRENTE_MIN && b[a] <= OUTRO_MAX) costas = a;
        if (costas < 0) continue;
        if (costas != atual) {                 /* vira pro lado sem almofada e confere */
            double bb, ll;
            if (!vira_e_mede((costas - atual + 8) % 8, &bb, &ll)) return 0;
            atual = costas;
            if (bb > OUTRO_MAX) break;
            l[costas] = ll;
        }
        int f = (costas + 4) % 8;
        LOG("Hive confirmada: de frente almofada %.0f%%, de costas %.0f%% (chão laranja %.0f%%); câmera de costas pra ela.",
            b[f] * 100, b[costas] * 100, l[costas] * 100);
        return in_aperta(SC_O, 5);
    }
    /* sem confirmação: se um rumo tem bem mais almofada que o oposto, fica de costas
     * pra ele e devolve 2 ("lado provável") em vez de parar o macro */
    int prov = -1;
    double dif = 0;
    for (int r = 0; r < 8; r += 2) {
        double d = b[r] - b[(r + 4) % 8];
        if (b[r] >= 0.45 && d >= 0.25 && d > dif) { dif = d; prov = r; }
    }
    if (prov >= 0) {
        int costas = (prov + 4) % 8;
        if (costas != atual && !in_aperta(SC_PONTO, (costas - atual + 8) % 8)) return 0;
        LOG("Hive provável (não confirmada): almofada %.0f%% num lado e %.0f%% no oposto; câmera de costas pro lado provável.",
            b[prov] * 100, b[costas] * 100);
        return in_aperta(SC_O, 5) ? 2 : 0;
    }
    LOG("Não confirmei a hive (almofada branca 0°: %.0f%%, 180°: %.0f%%, 90°: %.0f%%, 270°: %.0f%%; "
        "precisa de >= %.0f%% num lado e <= %.0f%% no oposto); câmera de volta como estava.",
        b[0] * 100, b[4] * 100, b[2] * 100, b[6] * 100, FRENTE_MIN * 100, OUTRO_MAX * 100);
    if (atual && !in_aperta(SC_PONTO, 8 - atual)) return 0;
    return 0;
}

/* ------------------------- prompts "E" ------------------------- */
/* Topo, centrado: tecla "E" clara (#EEEEF2, letra cinza-escura) em x -172..-115 de w/2
 * e caixa azul translúcida em x -105..172, linhas 62..119 (+offset_y). O tipo do
 * prompt sai do texto branco dentro da caixa (o "Send Trade Request" é igual por fora). */
#define PR_TOPO 62
#define PR_BASE 119
#define PR_AZUL_X0 (-105)
#define PR_AZUL_X1 173     /* exclusivo */
#define PR_FAIXA_X0 (-172) /* faixa sem tecla ocupa também o lugar da tecla */

/* texto branco; a faixa sem tecla tem letra fina e aceita mais mistura com o azul */
static int pr_branco_t(uint32_t c, int tecla)
{
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    return tecla ? mn >= 200 && mx - mn < 25 : mn >= 185 && mx - mn < 50;
}

static int pr_branco(uint32_t c) { return pr_branco_t(c, 1); }

static int azulado(uint32_t c)
{
    int r = (c >> 16) & 0xFF, b = c & 0xFF;
    return (b >= r + 30 && b >= 130) || pr_branco(c);
}

static int tecla_e(const Img *t, int cx, int oy)
{
    int claro = 0, letra = 0, tot = 0;
    for (int y = oy + 65; y <= oy + 116; y++)
        for (int x = cx - 172; x <= cx - 115; x++) {
            uint32_t c = t->px[y * t->w + x];
            int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
            int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
            int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
            claro += mn >= 215 && mx - mn <= 20;
            letra += mx < 130 && mx - mn <= 20;
            tot++;
        }
    return claro * 100 >= tot * 55 && letra >= 60;
}

static int caixa_azul(const Img *t, int cx, int oy, int x0)
{
    int ok = 0, tot = 0;
    for (int y = oy + 64; y <= oy + 117; y += 2)
        for (int x = cx + x0 + 4; x < cx + PR_AZUL_X1 - 4; x += 2) {
            ok += azulado(t->px[y * t->w + x]);
            tot++;
        }
    return ok * 100 >= tot * 70;           /* translúcida: clareia sobre fundo claro */
}

/* sobreposição (interseção/união) do texto branco da caixa com o modelo */
static double texto_prompt(const Img *t, int cx, int oy, const TextoPrompt *p, double *cobre)
{
    int X0 = p->tecla ? PR_AZUL_X0 : PR_FAIXA_X0;
    int W = PR_AZUL_X1 - X0, H = PR_BASE - PR_TOPO + 1, total = 0, nm = 0;
    unsigned char *m = malloc((size_t)W * H);
    if (!m) return 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            total += m[y * W + x] = (unsigned char)pr_branco_t(t->px[(oy + PR_TOPO + y) * t->w + cx + X0 + x], p->tecla);
    for (int i = 0; i < p->w * p->h; i++) nm += p->bits[i] == '1';
    double melhor = 0, melhor_c = 0;
    for (int dy = -3; dy <= 3; dy++)
        for (int dx = -3; dx <= 3; dx++) {
            int inter = 0;
            for (int y = 0; y < p->h; y++) {
                int my = p->y + dy + y;
                if (my < 0 || my >= H) continue;
                for (int x = 0; x < p->w; x++) {
                    int mx = p->x + dx + x;
                    if (mx >= 0 && mx < W && p->bits[y * p->w + x] == '1' && m[my * W + mx]) inter++;
                }
            }
            double iou = (double)inter / (nm + total - inter);
            if (iou > melhor) melhor = iou;
            if (nm && (double)inter / nm > melhor_c) melhor_c = (double)inter / nm;
        }
    free(m);
    if (cobre) *cobre = melhor_c;          /* quanto do modelo aparece (texto pode ter mais) */
    return melhor;
}

/* o prompt desce animado até a linha 62: acha onde está o topo da caixa azul agora
 * (primeira linha, de 40 a 92, com 4 linhas seguidas azuis no lado direito da caixa) */
static int topo_prompt(const Img *t, int cx, int oy)
{
    int seguidas = 0;
    for (int y = oy + 40; y <= oy + 95 && y < t->h; y++) {
        int az = 0, n = 0;
        for (int x = cx + 120; x < cx + 168; x += 4) { az += azulado(t->px[y * t->w + x]); n++; }
        seguidas = az * 10 >= n * 9 ? seguidas + 1 : 0;
        if (seguidas == 4) return y - 3;
    }
    return -1;
}

/* uma palavra do modelo em qualquer x da caixa (texto centrado de tamanho variável):
 * interseção/união dentro da janela da palavra, y com folga de 3 px */
static double palavra_prompt(const Img *t, int cx, int oy, const TextoPrompt *p)
{
    int X0 = PR_AZUL_X0, W = PR_AZUL_X1 - X0, H = PR_BASE - PR_TOPO + 1, nm = 0;
    unsigned char *m = malloc((size_t)W * H);
    if (!m) return 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            m[y * W + x] = (unsigned char)pr_branco_t(t->px[(oy + PR_TOPO + y) * t->w + cx + X0 + x], 1);
    for (int i = 0; i < p->w * p->h; i++) nm += p->bits[i] == '1';
    double melhor = 0;
    for (int dy = -3; dy <= 3; dy++)
        for (int ox = 0; ox + p->w <= W; ox++) {
            int oy2 = p->y + dy, inter = 0, nj = 0;
            if (oy2 < 0 || oy2 + p->h > H) continue;
            for (int y = 0; y < p->h; y++)
                for (int x = 0; x < p->w; x++) {
                    int em = m[(oy2 + y) * W + ox + x];
                    nj += em;
                    inter += em && p->bits[y * p->w + x] == '1';
                }
            double v = (double)inter / (nm + nj - inter);
            if (v > melhor) melhor = v;
        }
    free(m);
    return melhor;
}

/* modelos de cada tipo (alguns textos aparecem com duas quebras de linha) */
static int modelos_prompt(int qual, const TextoPrompt **m)
{
    switch (qual) {
    case PROMPT_CLAIM_HIVE: m[0] = &CLAIM_HIVE; return 1;
    case PROMPT_MAKE_HONEY: m[0] = &MAKE_HONEY; return 1;
    case PROMPT_FAIXA_COLETE: m[0] = &FAIXA_COLETE_POLLEN; m[1] = &FAIXA_COLETE_POLLEN2; return 2;
    case PROMPT_TRADE: m[0] = &TRADE; return 1;
    case PROMPT_CANHAO: m[0] = &CANHAO; return 1;
    case PROMPT_PLANTER: m[0] = &PLANTER; return 1;
    default: return 0;
    }
}

/* qual: PROMPT_*. img = cliente a partir do topo (pelo menos offset_y + 160 linhas).
 * *iou (opcional) = quanto o texto bateu com o melhor modelo (0..1). */
int prompt_img(const Img *t, int offset_y, int qual, double *iou)
{
    const TextoPrompt *ms[2];
    int nm = modelos_prompt(qual, ms), cx = t->w / 2;
    if (iou) *iou = 0;
    if (!nm || cx - 180 < 0 || cx + PR_AZUL_X1 > t->w || offset_y < 0 || offset_y + 160 > t->h) return 0;
    int topo = topo_prompt(t, cx, offset_y);
    if (topo < 0) return 0;
    int oy = topo - PR_TOPO;               /* deslocamento da animação */
    if (ms[0]->tecla) {
        if (!tecla_e(t, cx, oy) || !caixa_azul(t, cx, oy, PR_AZUL_X0)) return 0;
    } else if (tecla_e(t, cx, oy) || !caixa_azul(t, cx, oy, PR_FAIXA_X0)) return 0;
    if (qual == PROMPT_PLANTER) {          /* "Harvest" em qualquer x da 1ª linha */
        double v = palavra_prompt(t, cx, oy, ms[0]);
        if (iou) *iou = v;
        return v >= 0.6;
    }
    double v = 0, c = 0;
    for (int i = 0; i < nm; i++) {
        double cb = 0, d = texto_prompt(t, cx, oy, ms[i], &cb);
        if (d > v) v = d;
        if (cb > c) c = cb;
    }
    /* trade: a 2ª linha (nome do jogador) varia, então basta a 1ª linha estar lá */
    if (qual == PROMPT_TRADE) { if (iou) *iou = c; return c >= 0.7; }
    if (iou) *iou = v;
    return v >= 0.6;
}

/* algum prompt com tecla E na tela agora (qualquer texto)? */
int prompt_e_img(const Img *t, int offset_y)
{
    int cx = t->w / 2;
    if (cx - 180 < 0 || cx + PR_AZUL_X1 > t->w || offset_y < 0 || offset_y + 160 > t->h) return 0;
    int topo = topo_prompt(t, cx, offset_y);
    if (topo < 0) return 0;
    int oy = topo - PR_TOPO;
    return tecla_e(t, cx, oy) && caixa_azul(t, cx, oy, PR_AZUL_X0);
}

/* Prompt E "de objeto" (dispenser, booster, planter...): há tecla E + caixa azul e o
 * texto NÃO é "Send Trade Request", "Claim Hive", "Make Honey" nem "Fire the Red Cannon". Ainda não confere
 * qual objeto é (falta print de cada um): o chamador deve estar parado na frente dele.
 * Serve pro gancho extras_prompt_ok (qual é ignorado por enquanto). */
int prompt_e_objeto_img(const Img *t, int offset_y)
{
    return prompt_e_img(t, offset_y) &&
           !prompt_img(t, offset_y, PROMPT_TRADE, NULL) &&
           !prompt_img(t, offset_y, PROMPT_CLAIM_HIVE, NULL) &&
           !prompt_img(t, offset_y, PROMPT_MAKE_HONEY, NULL) &&
           !prompt_img(t, offset_y, PROMPT_CANHAO, NULL);
}

int prompt_e_objeto(int qual)
{
    RECT r;
    if (!rbx_cliente(&r)) return 0;
    Img img;
    if (!tela_capturar(&img, 0, 0, r.right - r.left, cfg.offset_y + 160)) return 0;
    int ok = prompt_e_objeto_img(&img, cfg.offset_y);
    /* colher planter: exige também "Harvest the ..." */
    if (ok && qual == EX_PROMPT_PLANTER) ok = prompt_img(&img, cfg.offset_y, PROMPT_PLANTER, NULL);
    img_liberar(&img);
    return ok;
}

static int prompt_agora(int qual)
{
    RECT r;
    if (!rbx_cliente(&r)) return 0;
    Img img;
    if (!tela_capturar(&img, 0, 0, r.right - r.left, cfg.offset_y + 160)) return 0;
    int ok = prompt_img(&img, cfg.offset_y, qual, NULL);
    img_liberar(&img);
    return ok;
}

int prompt_claim_hive(void) { return prompt_agora(PROMPT_CLAIM_HIVE); }

/* "E  Fire the Red Cannon" (calibracao/canhao_prompt.png) */
int canhao_na_frente(void) { return prompt_agora(PROMPT_CANHAO); }

/* na própria hive: prompt "Make Honey" (mochila com pollen) ou a faixa "To Make Honey,
 * Collect Pollen From Flower Fields" (mochila vazia). Uma captura só. */
int na_hive(void)
{
    RECT r;
    if (!rbx_cliente(&r)) return 0;
    Img img;
    if (!tela_capturar(&img, 0, 0, r.right - r.left, cfg.offset_y + 160)) return 0;
    int ok = prompt_img(&img, cfg.offset_y, PROMPT_MAKE_HONEY, NULL) ||
             prompt_img(&img, cfg.offset_y, PROMPT_FAIXA_COLETE, NULL);
    img_liberar(&img);
    return ok;
}

/* ------------------------ barra de buffs ------------------------ */
/* Topo à esquerda: ícones de 38x38 em x = 38*k, y = 58..95 (+offset_y), em 1366x697.
 * O ícone fica transparente de cima pra baixo conforme o buff acaba; o desenho fica.
 * Haste = boneco correndo cinza (~35% de cinza neutro no ícone, quase nada de preto);
 * Melody = notas pretas (não é Haste). Número da pilha "xN" embaixo à direita: traço do
 * miolo #F3F3F3 (fundo #F0F0F0), modelos em core/buffs.h (tools/extrai_buffs.py).
 * Medido nos quadros de coleta de calibracao/coleta/. */
#define BUFF_Y0    58
#define BUFF_Y1    96      /* exclusivo */
#define BUFF_SLOTS 20

/* desenho do ícone: cinza neutro (boneco do Haste) ou preto (notas da Melody).
 * Igual a cor()/desenho() do tools/extrai_buffs.py. */
/* tipo: 0 = cinza neutro, 1 = preto neutro, 2 = escuro (qualquer cor) */
static int desenho_px(uint32_t v, int preto)
{
    int r = (v >> 16) & 0xFF, g = (v >> 8) & 0xFF, b = v & 0xFF;
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    if (preto == 2) return r + g + b < 3 * 0x50;
    if (preto) return mx < 0x38 && mx - mn <= 12;
    return mn >= 0x6E && mx <= 0xB8 && mx - mn <= 12;
}

/* semelhança (0..1) do desenho do ícone em x0 com o modelo 32x34: fração dos pixels de
 * cada um que caem perto (1 px) de um pixel do outro, com deslocamento de até 2 px */
static double sem_desenho(const Img *t, int x0, int oy, const char *mod, int preto)
{
    enum { DW = 32, DH = 34 };
    unsigned char m[DW * DH];
    int nm = 0, nt = 0;
    for (int y = 0; y < DH; y++)
        for (int x = 0; x < DW; x++) {
            int fora = x + 3 >= 16 && y + 60 >= 79;
            m[y * DW + x] = !fora && desenho_px(t->px[(oy + 60 + y) * t->w + x0 + 3 + x], preto);
            nm += m[y * DW + x];
        }
    for (int i = 0; i < DW * DH; i++) nt += mod[i] == '1';
    if (nm * 2 < nt || nm * 10 > nt * 18) return 0;   /* textura cinza do cenário tem bem mais pixels que o boneco */
    double melhor = 0;
    for (int oy2 = -2; oy2 <= 2; oy2++)
        for (int ox = -2; ox <= 2; ox++) {
            int a = 0, b = 0;
            for (int y = 0; y < DH; y++)
                for (int x = 0; x < DW; x++) {
                    int em_m = m[y * DW + x], em_t = 0;
                    int ty = y - oy2, tx = x - ox;
                    if (tx >= 0 && ty >= 0 && tx < DW && ty < DH) em_t = mod[ty * DW + tx] == '1';
                    if (!em_m && !em_t) continue;
                    int perto_t = 0, perto_m = 0;
                    for (int dy = -1; dy <= 1; dy++)
                        for (int dx = -1; dx <= 1; dx++) {
                            int yy = y + dy, xx = x + dx;
                            if (yy < 0 || xx < 0 || yy >= DH || xx >= DW) continue;
                            perto_m |= m[yy * DW + xx];
                            int ty2 = yy - oy2, tx2 = xx - ox;
                            if (tx2 >= 0 && ty2 >= 0 && tx2 < DW && ty2 < DH) perto_t |= mod[ty2 * DW + tx2] == '1';
                        }
                    if (em_m) a += perto_t;
                    if (em_t) b += perto_m;
                }
            double v = (double)(a + b) / (nm + nt);
            if (v > melhor) melhor = v;
        }
    return melhor;
}

static int miolo_num(uint32_t v)
{
    int r = (v >> 16) & 0xFF, g = (v >> 8) & 0xFF, b = v & 0xFF;
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    return mn >= 0xF2 && mx - mn <= 8;
}

/* semelhança (0..1) de um glifo com um modelo, nos dois sentidos (o menor): fração do
 * traço de um que tem traço do outro a até 1 px; testa deslocamentos de 1 px */
static double sem_dig(const unsigned char *g, int w, int h, const DigBuff *d)
{
    if (abs(w - d->w) > 1 || abs(h - d->h) > 1) return 0;
    double melhor = 0;
    for (int oy = -1; oy <= 1; oy++)
        for (int ox = -1; ox <= 1; ox++) {
            int a = 0, ng = 0, b = 0, nd = 0;
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    if (!g[y * w + x]) continue;
                    ng++;
                    int ok = 0;
                    for (int dy = -1; dy <= 1 && !ok; dy++)
                        for (int dx = -1; dx <= 1 && !ok; dx++) {
                            int mx = x + ox + dx, my = y + oy + dy;
                            ok = mx >= 0 && my >= 0 && mx < d->w && my < d->h && d->bits[my * d->w + mx] == '1';
                        }
                    a += ok;
                }
            for (int y = 0; y < d->h; y++)
                for (int x = 0; x < d->w; x++) {
                    if (d->bits[y * d->w + x] != '1') continue;
                    nd++;
                    int ok = 0;
                    for (int dy = -1; dy <= 1 && !ok; dy++)
                        for (int dx = -1; dx <= 1 && !ok; dx++) {
                            int gx = x - ox + dx, gy = y - oy + dy;
                            ok = gx >= 0 && gy >= 0 && gx < w && gy < h && g[gy * w + gx];
                        }
                    b += ok;
                }
            if (!ng || !nd) continue;
            double pa = (double)a / ng, pb = (double)b / nd, v = pa < pb ? pa : pb;
            if (v > melhor) melhor = v;
        }
    return melhor;
}

/* número "xN" do ícone que começa em x0: N, ou 1 se não há número, ou -1 se não li */
static int numero_buff(const Img *t, int x0, int oy)
{
    enum { NX0 = 10, NX1 = 38, NY0 = 78, NY1 = 96 };
    int W = NX1 - NX0, H = NY1 - NY0, col[NX1 - NX0];
    unsigned char m[(NY1 - NY0) * (NX1 - NX0)];
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) m[y * W + x] = (unsigned char)miolo_num(t->px[(oy + NY0 + y) * t->w + x0 + NX0 + x]);
    for (int x = 0; x < W; x++) {
        col[x] = 0;
        for (int y = 0; y < H; y++) col[x] |= m[y * W + x];
    }
    int n = 0, valor = 0, glifo = 0;
    for (int i = 0; i < W; ) {
        if (!col[i]) { i++; continue; }
        int j = i;
        while (j < W && (col[j] || (j + 1 < W && col[j + 1]))) j++;
        int y0 = -1, y1 = -1;
        for (int y = 0; y < H; y++)
            for (int x = i; x < j; x++)
                if (m[y * W + x]) { if (y0 < 0) y0 = y; y1 = y; }
        glifo++;
        if (glifo > 1) {                   /* o 1º é o "x" */
            int w = j - i, h = y1 - y0 + 1;
            unsigned char g[(NY1 - NY0) * (NX1 - NX0)];
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) g[y * w + x] = m[(y0 + y) * W + i + x];
            double melhor = 0, segundo = 0;
            char c = 0;
            for (int d = 0; d < NDIG_BUFF; d++) {
                double v = sem_dig(g, w, h, &dig_buff[d]);
                if (v > melhor) { segundo = melhor; melhor = v; c = dig_buff[d].c; }
                else if (v > segundo) segundo = v;
            }
            /* sem modelo do dígito (7, 8, 9, 0 ainda faltam) ele parece outro: exige
             * semelhança alta e folga sobre o 2º, senão "não li" */
#ifdef DETECTA_DEBUG
            printf(" [dig %c %.2f 2o %.2f]", c, melhor, segundo);
#endif
            if (melhor < 0.95 || melhor - segundo < 0.05) {   /* reais: 1.00, 2º <= 0.88 */
                /* pilha máxima é 10: "1" seguido de outro dígito só pode ser 10 */
                if (n == 1 && valor == 1) { valor = 10; n = 2; i = j; continue; }
                return -1;
            }
            valor = valor * 10 + (c - '0');
            n++;
        }
        i = j;
    }
    if (glifo == 0) return 1;              /* sem número = 1 pilha */
    return n ? valor : -1;
}

/* faixa de 1 px do Natro em alguma linha da barra (y 58..95, x < 38*BUFF_SLOTS),
 * cada canal a até tol do modelo; como o Gdip_ImageSearch dele com "variação" */
static int faixa_na_barra(const Img *t, int offset_y, const FaixaNatro *f, int tol)
{
    int x1 = t->w < 38 * BUFF_SLOTS ? t->w : 38 * BUFF_SLOTS;
    int r0 = (f->cor[0] >> 16) & 0xFF, g0 = (f->cor[0] >> 8) & 0xFF, b0 = f->cor[0] & 0xFF;
    for (int y = offset_y + BUFF_Y0; y < offset_y + BUFF_Y1 && y < t->h; y++) {
        const uint32_t *lin = t->px + y * t->w;
        for (int x = 0; x + f->n <= x1; x++) {
            uint32_t c = lin[x];
            if (abs((int)((c >> 16) & 0xFF) - r0) > tol || abs((int)((c >> 8) & 0xFF) - g0) > tol ||
                abs((int)(c & 0xFF) - b0) > tol) continue;
            int i = 1;
            for (; i < f->n; i++) {
                uint32_t a = lin[x + i], m = f->cor[i];
                if (abs((int)((a >> 16) & 0xFF) - (int)((m >> 16) & 0xFF)) > tol ||
                    abs((int)((a >> 8) & 0xFF) - (int)((m >> 8) & 0xFF)) > tol ||
                    abs((int)(a & 0xFF) - (int)(m & 0xFF)) > tol) break;
            }
            if (i == f->n) return 1;
        }
    }
    return 0;
}

static int faixa_natro(const Img *t, int offset_y, const char *nome, int tol)
{
    for (int i = 0; i < NFAIXAS_NATRO; i++)
        if (!strcmp(faixas_natro[i].nome, nome)) return faixa_na_barra(t, offset_y, &faixas_natro[i], tol);
    return 0;
}

int buffs_velocidade_img(const Img *t, int offset_y, BuffsVel *b)
{
    BuffsVel z = { 0, 0, -1, -1, -1, -1, 0, 0 };
    *b = z;
    if (offset_y < 0 || offset_y + BUFF_Y1 > t->h) return 0;
    int runners = 0;
    for (int k = 0; k < BUFF_SLOTS && 38 * k + 38 <= t->w; k++) {
        if (sem_desenho(t, 38 * k, offset_y, DES_MELODY, 1) >= 0.85) { b->melody = 1; continue; }
        /* urso: os verdadeiros dão 1.00; a parede de favos chega a 0.93 */
        if (sem_desenho(t, 38 * k, offset_y, DES_URSO, 2) >= 0.97 ||
            sem_desenho(t, 38 * k, offset_y, DES_URSO2, 2) >= 0.97 ||
            sem_desenho(t, 38 * k, offset_y, DES_URSO3, 2) >= 0.97 ||
            sem_desenho(t, 38 * k, offset_y, DES_URSO4, 2) >= 0.97) { b->urso = 1; continue; }
        if (sem_desenho(t, 38 * k, offset_y, DES_HASTE, 0) < 0.85) continue;   /* inteiro: >= 0.92; acabando (quase transparente): 0.83-0.84, fica de fora; cenário: <= 0.81 */
        runners++;
        if (runners == 1) b->haste = numero_buff(t, 38 * k, offset_y);
        else b->coconut = 1;               /* 2º boneco = Coconut Haste (como no Natro) */
    }
    b->icones = runners;
    /* método do Natro (DetectMovespeed), por cor: Haste+ (fundo 0xEDDB4C, x20, var. 2),
     * Oil e Super Smoothie (var. 4), 7 ursos (var. 8). Na barra nova: ursos conferidos
     * (Polar, Panda, Science casam na escala 1:1); Haste+/Oil/Smoothie sem amostra, mas
     * nenhum falso em ~1.350 quadros gravados. */
    b->haste_mais = faixa_natro(t, offset_y, "HastePlus", 2);
    b->smoothie = faixa_natro(t, offset_y, "Smoothie", 4);
    b->oleo = b->smoothie ? 0 : faixa_natro(t, offset_y, "Oil", 4);   /* o Smoothie tira o Oil */
    static const char *ursos[] = {"BearBrown", "BearBlack", "BearPanda", "BearPolar",
                                  "BearGummy", "BearScience", "BearMother"};
    for (int i = 0; i < 7 && b->urso != 1; i++)
        if (faixa_natro(t, offset_y, ursos[i], 8)) b->urso = 1;
    if (b->urso != 1) b->urso = 0;
    return 1;
}

int buffs_velocidade(BuffsVel *b)
{
    RECT r;
    BuffsVel z = { 0, 0, -1, -1, -1, -1, 0, 0 };
    *b = z;
    if (!rbx_cliente(&r)) return 0;
    int w = r.right - r.left;
    Img img;
    if (!tela_capturar(&img, 0, 0, w < 38 * BUFF_SLOTS ? w : 38 * BUFF_SLOTS, cfg.offset_y + BUFF_Y1)) return 0;
    int ok = buffs_velocidade_img(&img, cfg.offset_y, b);
    img_liberar(&img);
    return ok;
}

/* ------------------------ bicho vivo (caça/boss) ------------------------ */
/* Barra de vida de bicho/boss, como o nm_HealthDetection do Natro: retângulo verde
 * #1FE744 (vida) e/ou vermelho-escuro #6B131A (dano), com pelo menos 20 px de largura
 * e 4 linhas de altura. Visto nas barras do Mantis (calibracao/loading/abertura10,
 * 23:35:34-40): a pequena no canto (Mantis Lvl 6) e a grande "HP: 165". */
static int cor_vida(uint32_t c)
{
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    return (abs(r - 0x1F) <= 8 && abs(g - 0xE7) <= 10 && abs(b - 0x44) <= 10) ||
           (abs(r - 0x6B) <= 8 && abs(g - 0x13) <= 8 && abs(b - 0x1A) <= 8);
}

/* é barra de vida de bicho? O bloco começa na linha ya (verde contínuo de xi a xf):
 * largura = essa linha, altura = enquanto a coluna da esquerda continua verde. Dentro
 * dela, "texto" = tudo que não é cor de vida; exige texto curto e centrado ("HP: 12").
 * A barra de progresso do planter tem texto da largura toda; bolhas verdes e a faixa
 * vermelha do "You died" não têm o texto curto no meio. */
static int confere_barra(const Img *t, int xi, int xf, int ya)
{
    int bx0 = xi, bx1 = xf, yb = ya;
    (void)xf;
    while (bx0 > 0 && cor_vida(t->px[ya * t->w + bx0 - 1])) bx0--;
    int xc = bx0 + 1;
    while (ya > 0 && cor_vida(t->px[(ya - 1) * t->w + xc])) ya--;   /* topo real da barra */
    yb = ya;
    while (yb + 1 < t->h && cor_vida(t->px[(yb + 1) * t->w + xc])) yb++;
    /* largura: a maior entre a linha de cima e a de baixo (numa barra pequena o
     * texto encosta na linha de cima; a de baixo é verde contínua) */
    for (int k = 0; k < 2; k++) {
        int y = k ? yb : ya, x = bx0;
        while (x + 1 < t->w && cor_vida(t->px[y * t->w + x + 1])) x++;
        if (x > bx1) bx1 = x;
    }
    int larg = bx1 - bx0 + 1, alt = yb - ya + 1, tx0 = -1, tx1 = -1, nt = 0;
    if (larg < 20 || alt < 5 || alt * 3 > larg) return 0;   /* barra: larga e baixa */
    /* bicho vivo: a ponta esquerda é verde (a vida que resta); só vermelho = cubo/NPC */
    {
        uint32_t c = t->px[((ya + yb) / 2) * t->w + xc];
        int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF;
        if (!(g > 0xC0 && r < 0x50)) return 0;
    }
    /* texto = colunas com >= 2 pixels fora da cor de vida nas linhas do meio da barra
     * (2 px de margem em volta: borda com antialias e coisas encostadas por cima) */
    for (int x = bx0 + 2; x < bx1 - 1; x++) {
        int n = 0;
        for (int y = ya + 2; y <= yb - 2; y++) n += !cor_vida(t->px[y * t->w + x]);
        if (n < 2) continue;
        nt += n;
        if (tx0 < 0) tx0 = x;
        tx1 = x;
    }
    if (nt < 6) return 0;
    int lt = tx1 - tx0 + 1, centro = (tx0 + tx1) / 2 - (bx0 + bx1) / 2;
#ifdef DETECTA_DEBUG
    printf(" [barra x%d-%d y%d-%d texto %d-%d (%.2f) n%d]", bx0, bx1, ya, yb, tx0, tx1, (double)lt / larg, nt);
#endif
    /* texto do HP: 38-52% da barra; o da barra de progresso do planter: ~75% */
    return lt * 100 <= larg * 62 && abs(centro) * 100 <= larg * 20;
}

/* procura em [x0,x1) a partir da linha y0; 1 = achou (posição em *bx,*by) */
int barra_vida_img(const Img *t, int x0, int x1, int y0, int *bx, int *by)
{
    int seguidas = 0, ult_ini = -1, ult_fim = -1, ya = 0, ini_a = 0, fim_a = 0;
    if (x0 < 0) x0 = 0;
    if (x1 > t->w) x1 = t->w;
    for (int y = y0 < 0 ? 0 : y0; y < t->h; y++) {
        int ini = -1, fim = -1, run = 0;
        for (int x = x0; x < x1; x++) {
            if (cor_vida(t->px[y * t->w + x])) {
                if (++run == 20) { ini = x - 19; }
                if (run >= 20) fim = x;
            } else {
                if (run >= 20) break;      /* primeira corrida longa da linha */
                run = 0;
            }
        }
        if (ini >= 0 && seguidas > 0 && ini <= ult_fim && fim >= ult_ini) {
            seguidas++;
            ult_ini = ini; ult_fim = fim;
            continue;
        }
        /* fechou um bloco (ou começa outro): confere o que tinha */
        if (seguidas >= 4 && confere_barra(t, ini_a, fim_a, ya)) {
            if (bx) *bx = (ult_ini + ult_fim) / 2;
            if (by) *by = (ya + y - 1) / 2;
            return 1;
        }
        if (ini >= 0) { seguidas = 1; ya = y; ult_ini = ini_a = ini; ult_fim = fim_a = fim; }
        else seguidas = 0;
    }
    if (seguidas >= 4 && confere_barra(t, ini_a, fim_a, ya)) {
        if (bx) *bx = (ult_ini + ult_fim) / 2;
        if (by) *by = (ya + t->h - 1) / 2;
        return 1;
    }
    return 0;
}

/* 1 = barra de vida de bicho na tela, 0 = não, -1 = sem janela. qual = EX_CACA_* /
 * EX_BOSS_* / -1; o King Beetle procura só na metade direita (como o Natro). As
 * imagens específicas de cada boss (king.png, tunnelbear.png...) ainda não têm
 * modelo: por enquanto todos usam a barra de vida. */
int bicho_vivo(int qual)
{
    RECT r;
    if (!rbx_cliente(&r)) return -1;
    int w = r.right - r.left, h = r.bottom - r.top;
    Img img;
    if (!tela_capturar(&img, 0, 0, w, h)) return -1;
    int x0 = qual == EX_BOSS_KINGBEETLE ? w / 2 : 0;
    int ok = barra_vida_img(&img, x0, w, cfg.offset_y + 36, NULL, NULL);
    img_liberar(&img);
    return ok;
}

/* ------------------------------ morte ------------------------------ */
/* Faixa "You died! Your bees must recover at the hive." no canto de baixo à direita
 * (fundo roxo -> magenta; com a tela vermelha da morte o texto fica rosado). O texto
 * começa em x = W-330; a altura varia porque as notificações se empilham. Compara o
 * "You died!" (core/prompts.h, MORTE) linha a linha, com folga de 12 px em x.
 * Aparece também depois de cada reset (Esc+R+Enter): quem chama trata isso. */
#define LIMITE_MORTE 0.5   /* 82 faixas reais (com e sem a tela vermelha): 0.70-1.00; resto (1.267 quadros): <= 0.39 */

static int morte_claro(uint32_t c)
{
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    return r >= 0xB0 && mn >= 0x78;
}

static double morte_nota(const Img *t, const TextoPrompt *p)
{
    int W = t->w, H = t->h, nm = 0;
    double melhor = 0;
    for (int i = 0; i < p->w * p->h; i++) nm += p->bits[i] == '1';
    int x_a = W - 342, x_b = W - 318;
    for (int oy = H - 260; oy + p->h <= H - 10; oy++) {
        /* atalho: na linha do meio tem que ter texto claro perto de x = W-330 */
        int y_meio = oy + p->h / 2, tem = 0;
        for (int x = x_a; x < x_b + p->w && !tem; x++) tem = morte_claro(t->px[y_meio * W + x]);
        if (!tem) continue;
        for (int ox = x_a; ox <= x_b; ox++) {
            int inter = 0, nj = 0;
            for (int y = 0; y < p->h; y++) {
                const uint32_t *lin = t->px + (oy + y) * W + ox;
                const char *ml = p->bits + y * p->w;
                for (int x = 0; x < p->w; x++)
                    if (morte_claro(lin[x])) { nj++; inter += ml[x] == '1'; }
            }
            double v = (double)inter / (nm + nj - inter);
            if (v > melhor) melhor = v;
        }
    }
    return melhor;
}

int morreu_img(const Img *t, int offset_y, double *nota)
{
    (void)offset_y;
    if (nota) *nota = 0;
    if (t->w < 400 || t->h < 300) return 0;
    double a = morte_nota(t, &MORTE), b = morte_nota(t, &MORTE2), v = a > b ? a : b;
    if (nota) *nota = v;
    return v >= LIMITE_MORTE;
}

/* 1 = faixa "You died!" na tela agora (uma captura; ~ms) */
int morreu(void)
{
    RECT r;
    if (!rbx_cliente(&r)) return 0;
    Img img;
    if (!tela_capturar(&img, 0, 0, r.right - r.left, r.bottom - r.top)) return 0;
    int ok = morreu_img(&img, cfg.offset_y, NULL);
    img_liberar(&img);
    return ok;
}
