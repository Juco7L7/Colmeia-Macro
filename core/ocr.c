/* OCR do HUD novo do BSS (dez/2026): lê "atual/máximo" da caixa do Pollen.
 *
 * O texto tem miolo branco com contorno escuro e muda de tamanho (encolhe quando
 * o número fica comprido). Só o miolo conta: o contorno separa um caractere do
 * outro. Cada componente 4-conectado do miolo é um pedaço; pedaços que se
 * sobrepõem em x são o mesmo caractere. '/' e ',' saem pela altura em relação à
 * linha; os dígitos viram uma grade normalizada comparada com os modelos de
 * core/digitos.h (tools/extrai_digitos.py — mesma segmentação e mesma grade).
 * Nada aqui depende do fundo da caixa, que ganha uma barra colorida ao encher.
 * No campo vem um sufixo " (+2/sec)": a leitura para no primeiro espaço.
 * Só lê pixels da tela. */
#include "colmeia.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "digitos.h"

/* posições relativas a w/2 e ao topo + cfg.offset_y (medidas em 1366x768) */
#define OCR_TOPO   26
#define OCR_BASE   53
#define POLLEN_X0  62      /* miolo da caixa Pollen: x 744..962 em 1366 */
#define POLLEN_X1  279     /* exclusivo */
#define HONEY_X0   (-240)  /* miolo da caixa Honey: x 443..662 em 1366 */
#define HONEY_X1   (-21)
#define MAX_GLIFOS 40
#define LIMITE_DIST 0.30   /* acima disso o dígito não é reconhecido */

/* miolo do texto: branco/cinza-claro (a barra verde/colorida não passa) */
int ocr_claro(uint32_t c)
{
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    return mn >= 160 && mx - mn <= 70;
}

typedef struct { int x0, x1, y0, y1, n; } Caixa;

static void grade(const unsigned char *mk, int w, int h, unsigned char *g)
{
    for (int i = 0; i < GRADE_H; i++)
        for (int j = 0; j < GRADE_W; j++) {
            int n = 0;
            for (int a = 0; a < GRADE_SS; a++) {
                int sy = ((i * GRADE_SS + a) * 2 + 1) * h / (2 * GRADE_H * GRADE_SS);
                for (int b = 0; b < GRADE_SS; b++) {
                    int sx = ((j * GRADE_SS + b) * 2 + 1) * w / (2 * GRADE_W * GRADE_SS);
                    n += mk[sy * w + sx];
                }
            }
            g[i * GRADE_W + j] = (unsigned char)n;
        }
}

/* buracos do caractere (fundo cercado, 4-conectado, >= 2 px): quantos (máx. 2) e
 * y médio/h do maior. 8 tem 2; 0, 4, 6, 9 têm 1 (6 embaixo, 9 em cima).
 * Igual a furos() do tools/extrai_digitos.py. */
static void furos(const unsigned char *mk, int w, int h, int *nf, double *fy)
{
    int W = w + 2, H = h + 2, n = 0, maior = 0;
    double my = 0.5;
    unsigned char *m = calloc((size_t)W * H, 1), *vis = calloc((size_t)W * H, 1);
    int *pilha = malloc(sizeof(int) * (size_t)W * H);
    *nf = 0; *fy = 0.5;
    if (!m || !vis || !pilha) { free(m); free(vis); free(pilha); return; }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) m[(y + 1) * W + x + 1] = mk[y * w + x];
    for (int p0 = 0; p0 < W * H; p0++) {
        if (m[p0] || vis[p0]) continue;
        int tp = 0, cont = 0;
        long soma_y = 0;
        pilha[tp++] = p0; vis[p0] = 1;
        while (tp) {
            int p = pilha[--tp], x = p % W, y = p / W;
            cont++; soma_y += y;
            int viz[4] = { x + 1 < W ? p + 1 : -1, x > 0 ? p - 1 : -1, y + 1 < H ? p + W : -1, y > 0 ? p - W : -1 };
            for (int v = 0; v < 4; v++)
                if (viz[v] >= 0 && !vis[viz[v]] && !m[viz[v]]) { vis[viz[v]] = 1; pilha[tp++] = viz[v]; }
        }
        if (p0 == 0) continue;               /* o fundo de fora (a borda acrescentada) */
        if (cont >= 2) {
            n++;
            if (cont > maior) { maior = cont; my = ((double)soma_y / cont - 1 + 0.5) / h; }
        }
    }
    *nf = n > 2 ? 2 : n;
    *fy = my;
    free(m); free(vis); free(pilha);
}

static char digito(const unsigned char *mk, int w, int h, double *dist)
{
    unsigned char g[GRADE_W * GRADE_H];
    int nf;
    double fy;
    grade(mk, w, h, g);
    furos(mk, w, h, &nf, &fy);
    double asp = (double)w / h, melhor = 1e9;
    char c = 0;
    for (int m = 0; m < NMODELOS; m++) {
        const Modelo *t = &modelos[m];
        int s = 0;
        for (int k = 0; k < GRADE_W * GRADE_H; k++) s += abs(g[k] - t->g[k]);
        double d = (double)s / (GRADE_SS * GRADE_SS * GRADE_W * GRADE_H)
                 + 0.5 * (asp > t->aspecto ? asp - t->aspecto : t->aspecto - asp);
        if (nf != t->furos) d += 0.25;
        else if (nf == 1) d += 0.5 * (fy > t->furo_y ? fy - t->furo_y : t->furo_y - fy);
        if (d < melhor) { melhor = d; c = t->c; }
    }
    *dist = melhor;
    return c;
}

static int cmp_x0(const void *a, const void *b)
{
    return ((const Caixa *)a)->x0 - ((const Caixa *)b)->x0;
}

static int cmp_int(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

/* miolo do texto do Honey (#FFE280) */
int ocr_claro_amarelo(uint32_t c)
{
    int r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    return r + g + b >= 480 && (r < g ? r : g) >= 150 && b < r - 40;
}

static int linha(const Img *img, int (*claro)(uint32_t), char *out, int n);

/* lê uma linha de texto branco de img (já recortada na faixa do texto). Devolve
 * quantos caracteres pôs em out, ou -1 se achou algo que não reconhece. */
int ocr_linha(const Img *img, int topo, char *out, int n)
{
    (void)topo;
    return linha(img, ocr_claro, out, n);
}

static int linha(const Img *img, int (*claro)(uint32_t), char *out, int n)
{
    int W = img->w, H = img->h, k = 0;
    unsigned char *m = malloc((size_t)W * H);
    int *lab = calloc((size_t)W * H, sizeof(int));
    int *pilha = malloc(sizeof(int) * (size_t)W * H);
    Caixa *cs = NULL;
    int nc = 0, cap = 0;
    if (!m || !lab || !pilha) { k = -1; goto fim; }
    for (int i = 0; i < W * H; i++) m[i] = (unsigned char)claro(img->px[i]);

    /* componentes 4-conectados */
    for (int p0 = 0; p0 < W * H; p0++) {
        if (!m[p0] || lab[p0]) continue;
        if (nc == cap) {
            cap = cap ? cap * 2 : 64;
            Caixa *t = realloc(cs, sizeof(Caixa) * cap);
            if (!t) { k = -1; goto fim; }
            cs = t;
        }
        Caixa c = { W, -1, H, -1, 0 };
        int topo_p = 0;
        pilha[topo_p++] = p0;
        lab[p0] = nc + 1;
        while (topo_p) {
            int p = pilha[--topo_p], x = p % W, y = p / W;
            c.n++;
            if (x < c.x0) c.x0 = x;
            if (x > c.x1) c.x1 = x;
            if (y < c.y0) c.y0 = y;
            if (y > c.y1) c.y1 = y;
            int viz[4] = { x + 1 < W ? p + 1 : -1, x > 0 ? p - 1 : -1, y + 1 < H ? p + W : -1, y > 0 ? p - W : -1 };
            for (int v = 0; v < 4; v++)
                if (viz[v] >= 0 && m[viz[v]] && !lab[viz[v]]) { lab[viz[v]] = nc + 1; pilha[topo_p++] = viz[v]; }
        }
        cs[nc++] = c;
    }

    /* pedaços que se sobrepõem em x (>= metade do mais estreito) = um caractere;
     * grupo[i] = índice do caractere do componente i (-1 = descartado) */
    int *grupo = malloc(sizeof(int) * (nc + 1));
    Caixa gs[MAX_GLIFOS];
    int ng = 0;
    if (!grupo) { k = -1; goto fim; }
    {
        Caixa *ord = malloc(sizeof(Caixa) * (nc + 1));
        if (!ord) { free(grupo); k = -1; goto fim; }
        /* ordena por x0 guardando em n o índice original (cs[i].n = nº de pixels) */
        for (int i = 0; i < nc; i++) { ord[i] = cs[i]; ord[i].n = i; }
        qsort(ord, nc, sizeof(Caixa), cmp_x0);
        for (int i = 0; i < nc; i++) grupo[i] = -1;
        for (int i = 0; i < nc; i++) {
            const Caixa *c = &ord[i];
            if (cs[c->n].n < 3) continue;
            if (ng) {
                Caixa *g = &gs[ng - 1];
                int ov = (g->x1 < c->x1 ? g->x1 : c->x1) - (g->x0 > c->x0 ? g->x0 : c->x0) + 1;
                int wg = g->x1 - g->x0 + 1, wc = c->x1 - c->x0 + 1;
                if (ov * 2 >= (wg < wc ? wg : wc)) {
                    if (c->x0 < g->x0) g->x0 = c->x0;
                    if (c->x1 > g->x1) g->x1 = c->x1;
                    if (c->y0 < g->y0) g->y0 = c->y0;
                    if (c->y1 > g->y1) g->y1 = c->y1;
                    grupo[c->n] = ng - 1;
                    continue;
                }
            }
            if (ng == MAX_GLIFOS) { free(ord); free(grupo); k = -1; goto fim; }
            gs[ng] = *c;
            grupo[c->n] = ng++;
        }
        free(ord);
    }

    /* caracteres encostados (comum na fonte pequena: "74", "144") viram um bloco mais
     * largo que alto: divide nos vales da contagem de miolo por coluna, perto das
     * posições esperadas. Cada pedaço guarda em n o grupo de origem (pros pixels).
     * Igual a divide() do tools/extrai_digitos.py. */
    {
        Caixa gl[MAX_GLIFOS];
        int nl = 0;
        for (int g = 0; g < ng; g++) {
            int w = gs[g].x1 - gs[g].x0 + 1, h = gs[g].y1 - gs[g].y0 + 1;
            if (w <= h || h < 6 || w > 4 * h) {
                if (nl == MAX_GLIFOS) break;
                gl[nl] = gs[g]; gl[nl++].n = g;
                continue;
            }
            int col[96] = {0};
            if (w > 96) continue;
            for (int y = gs[g].y0; y <= gs[g].y1; y++)
                for (int x = gs[g].x0; x <= gs[g].x1; x++) {
                    int l = lab[y * W + x];
                    if (l && grupo[l - 1] == g) col[x - gs[g].x0]++;
                }
            int np = (int)floor(w / (0.65 * h) + 0.5);
            if (np < 2) np = 2;
            int cortes[16], nk = 0;
            cortes[nk++] = 0;
            for (int q = 1; q < np && nk < 15; q++) {
                double alvo = (double)q * w / np, folga = (double)w / (4 * np);
                int lo = (int)(alvo - folga), hi = (int)(alvo + folga);
                if (lo < 1) lo = 1;
                if (hi > w - 1) hi = w - 1;
                int melhor = lo;
                for (int i = lo; i <= hi; i++) {
                    double di = fabs(i - alvo), dm = fabs(melhor - alvo);
                    if (col[i] < col[melhor] || (col[i] == col[melhor] && di < dm)) melhor = i;
                }
                cortes[nk++] = melhor;
            }
            cortes[nk++] = w;
            for (int q = 0; q + 1 < nk; q++) {
                int a = gs[g].x0 + cortes[q], b = gs[g].x0 + cortes[q + 1] - 1, y0 = -1, y1 = -1, x0 = -1, x1 = -1;
                for (int y = gs[g].y0; y <= gs[g].y1; y++)
                    for (int x = a; x <= b; x++) {
                        int l = lab[y * W + x];
                        if (l && grupo[l - 1] == g) {
                            if (y0 < 0) y0 = y;
                            y1 = y;
                            if (x0 < 0 || x < x0) x0 = x;
                            if (x > x1) x1 = x;
                        }
                    }
                if (y0 < 0 || nl == MAX_GLIFOS) continue;
                Caixa c = { x0, x1, y0, y1, g };
                gl[nl++] = c;
            }
        }
        memcpy(gs, gl, sizeof(Caixa) * nl);
        ng = nl;
    }

    /* descarta borda/reflexo */
    int alt[MAX_GLIFOS], na = 0, valido[MAX_GLIFOS];
    for (int i = 0; i < ng; i++) {
        int w = gs[i].x1 - gs[i].x0 + 1, h = gs[i].y1 - gs[i].y0 + 1;
        valido[i] = w <= 16 && h <= 24;
        if (valido[i]) alt[na++] = h;
    }
    if (!na) { free(grupo); goto fim; }
    qsort(alt, na, sizeof(int), cmp_int);
    int Hl = alt[na / 2];

    /* no campo o jogo põe " (+2/sec)" depois do número: para no primeiro espaço
     * (vão maior que ~meia altura de linha; entre caracteres do número é <= 4 px).
     * Igual a corta_sufixo() do tools/extrai_digitos.py. */
    int vao = Hl * 55 / 100 > 6 ? Hl * 55 / 100 : 6, ant = -1;
    for (int i = 0; i < ng; i++) {
        if (!valido[i]) continue;
        if (ant >= 0 && gs[i].x0 - gs[ant].x1 - 1 > vao) {
            for (int j = i; j < ng; j++) valido[j] = 0;
            break;
        }
        ant = i;
    }

    /* altura de linha = mediana (já sem o sufixo); topo da linha = mediana dos dígitos */
    na = 0;
    for (int i = 0; i < ng; i++)
        if (valido[i]) alt[na++] = gs[i].y1 - gs[i].y0 + 1;
    qsort(alt, na, sizeof(int), cmp_int);
    Hl = alt[na / 2];
    int tops[MAX_GLIFOS], nt = 0;
    for (int i = 0; i < ng; i++) {
        int h = gs[i].y1 - gs[i].y0 + 1;
        if (valido[i] && h * 4 > Hl * 3 && h * 4 < Hl * 5) tops[nt++] = gs[i].y0;
    }
    qsort(tops, nt, sizeof(int), cmp_int);
    int topo_l = nt ? tops[nt / 2] : 0;

    for (int i = 0; i < ng && k >= 0; i++) {
        if (!valido[i]) continue;
        int w = gs[i].x1 - gs[i].x0 + 1, h = gs[i].y1 - gs[i].y0 + 1;
        char c;
        if (h * 4 >= Hl * 5) c = '/';
        else if (h * 4 <= Hl * 3) {
            if ((gs[i].y0 - topo_l) * 20 < Hl * 9) { k = -1; break; }
            c = ',';
        } else {
            unsigned char *mk = calloc((size_t)w * h, 1);
            if (!mk) { k = -1; break; }
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    int l = lab[(gs[i].y0 + y) * W + gs[i].x0 + x];
                    mk[y * w + x] = l && grupo[l - 1] == gs[i].n;
                }
            double d;
            c = digito(mk, w, h, &d);
            free(mk);
            if (!c || d > LIMITE_DIST) { k = -1; break; }
        }
        if (k + 1 < n) out[k++] = c;
    }
    free(grupo);
fim:
    if (k >= 0 && n > 0) out[k] = 0;
    free(m); free(lab); free(pilha); free(cs);
    return k;
}

/* "1,234/5,678" → números; confere os grupos de milhar. 1 = ok */
static int numero(const char *s, const char *fim, long long *v)
{
    long long r = 0;
    int dig = 0, grupo = 0, viu_virgula = 0;
    for (const char *p = s; p < fim; p++) {
        if (*p == ',') {
            if (!dig || (viu_virgula ? grupo != 3 : grupo > 3)) return 0;
            viu_virgula = 1; grupo = 0;
        } else if (*p >= '0' && *p <= '9') {
            r = r * 10 + (*p - '0'); dig++; grupo++;
            if (dig > 15) return 0;
        } else return 0;
    }
    if (!dig || (viu_virgula && grupo != 3)) return 0;
    *v = r;
    return 1;
}

int ocr_fracao(const char *s, long long *atual, long long *max)
{
    const char *b = strchr(s, '/');
    if (!b || strchr(b + 1, '/')) return 0;
    long long a, m;
    if (!numero(s, b, &a) || !numero(b + 1, b + strlen(b), &m) || m <= 0 || a > m) return 0;
    *atual = a; *max = m;
    return 1;
}

/* recorta a faixa do texto do Pollen de uma imagem do cliente inteiro */
int ocr_pollen_img(const Img *tela, int offset_y, long long *atual, long long *max, char *txt, int ntxt)
{
    int x0 = tela->w / 2 + POLLEN_X0, x1 = tela->w / 2 + POLLEN_X1;
    int y0 = offset_y + OCR_TOPO, y1 = offset_y + OCR_BASE + 1;
    if (x0 < 0 || y0 < 0 || x1 > tela->w || y1 > tela->h) return 0;
    Img r = { x1 - x0, y1 - y0, malloc(sizeof(uint32_t) * (x1 - x0) * (y1 - y0)) };
    if (!r.px) return 0;
    for (int y = 0; y < r.h; y++)
        memcpy(r.px + y * r.w, tela->px + (y0 + y) * tela->w + x0, sizeof(uint32_t) * r.w);
    char s[48];
    int k = ocr_linha(&r, OCR_TOPO, s, sizeof s);
    free(r.px);
    if (txt && ntxt > 0) snprintf(txt, ntxt, "%s", k < 0 ? "?" : s);
    return k > 0 && ocr_fracao(s, atual, max);
}

/* lê direto da tela (só a faixa do texto) */
int ocr_pollen(long long *atual, long long *max, char *txt, int ntxt)
{
    RECT r;
    if (!rbx_cliente(&r)) return 0;
    int w = r.right - r.left;
    Img img;
    if (!tela_capturar(&img, w / 2 + POLLEN_X0, cfg.offset_y + OCR_TOPO,
                       POLLEN_X1 - POLLEN_X0, OCR_BASE - OCR_TOPO + 1)) return 0;
    char s[48];
    int k = ocr_linha(&img, OCR_TOPO, s, sizeof s);
    img_liberar(&img);
    if (txt && ntxt > 0) snprintf(txt, ntxt, "%s", k < 0 ? "?" : s);
    return k > 0 && ocr_fracao(s, atual, max);
}

/* "188,167,635" → número; 1 = ok */
static int honey_de(const char *s, int k, long long *v)
{
    return k > 0 && !strchr(s, '/') && numero(s, s + strlen(s), v);
}

int ocr_honey_img(const Img *tela, int offset_y, long long *honey)
{
    int x0 = tela->w / 2 + HONEY_X0, x1 = tela->w / 2 + HONEY_X1;
    int y0 = offset_y + OCR_TOPO, y1 = offset_y + OCR_BASE + 1;
    if (x0 < 0 || y0 < 0 || x1 > tela->w || y1 > tela->h) return 0;
    Img r = { x1 - x0, y1 - y0, malloc(sizeof(uint32_t) * (x1 - x0) * (y1 - y0)) };
    if (!r.px) return 0;
    for (int y = 0; y < r.h; y++)
        memcpy(r.px + y * r.w, tela->px + (y0 + y) * tela->w + x0, sizeof(uint32_t) * r.w);
    char s[48];
    int k = linha(&r, ocr_claro_amarelo, s, sizeof s);
    free(r.px);
    return honey_de(s, k, honey);
}

int ocr_honey(long long *honey)
{
    RECT r;
    if (!rbx_cliente(&r)) return 0;
    int w = r.right - r.left;
    Img img;
    if (!tela_capturar(&img, w / 2 + HONEY_X0, cfg.offset_y + OCR_TOPO,
                       HONEY_X1 - HONEY_X0, OCR_BASE - OCR_TOPO + 1)) return 0;
    char s[48];
    int k = linha(&img, ocr_claro_amarelo, s, sizeof s);
    img_liberar(&img);
    return honey_de(s, k, honey);
}
