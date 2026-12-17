/* ai.c — AI Gather, sessão AI. Etapa 1: detector clássico + modo Gravar.
 * Só lê pixels (tela_capturar). Nada de rede, nada de modelo treinado.
 *
 * Detector:
 *   1. meia resolução; histograma de cor quantizada (4 bits/canal) do quadro:
 *      cor comum = chão do campo/flor/sombra; cor rara = candidato;
 *   2. dilata 3x3, componentes conexos, filtra por tamanho e redondeza;
 *   3. cada blob vira um 24x24 e é comparado com os modelos de ai/tokens/
 *      (NCC em cinza + cor média do miolo). Sem modelo parecido = tipo -1.
 * Gravar: junta quadros reais (JPEG + pré-rótulo .txt) em ai/dados/ durante a
 *   coleta; detalhes e limite de disco no bloco do modo Gravar, mais abaixo. */
#include "../core/colmeia.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define L        24      /* lado dos modelos */
#define MAXMOD   256
#define LIMIAR   0.55f   /* score mínimo pra dar nome ao blob */

/* ---- calibrar com os dados gravados (meia resolução) ---- */
#define Y_TOPO   12      /* % do alto ignorado em cima (barra de buffs) */
#define Y_BASE   90      /* % do alto onde começa a hotbar */
#define COMUM    200     /* bin com mais de 1/COMUM dos pixels é "campo" */
#define A_MIN    40
#define A_MAX    2500
#define LADO_MIN 8
#define LADO_MAX 70

typedef struct { char nome[32]; float g[L * L]; float rgb[3]; } Modelo;
static Modelo g_mod[MAXMOD];
static int    g_nmod;
static INIT_ONCE g_once = INIT_ONCE_STATIC_INIT;
static SRWLOCK   g_lk = SRWLOCK_INIT;

/* ---------- imagem ---------- */
static uint32_t px_em(const Img *im, int x, int y)
{
    x = x < 0 ? 0 : x >= im->w ? im->w - 1 : x;
    y = y < 0 ? 0 : y >= im->h ? im->h - 1 : y;
    return im->px[(size_t)y * im->w + x];
}

/* quadrado de lado `lado` centrado em (cx,cy) -> n x n (média de 4 pontos por célula) */
static void amostra(const Img *im, int cx, int cy, int lado, int n, uint32_t *dst)
{
    int x0 = cx - lado / 2, y0 = cy - lado / 2;
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            unsigned r = 0, g = 0, b = 0;
            for (int s = 0; s < 4; s++) {
                uint32_t p = px_em(im, x0 + ((i * 2 + (s & 1)) * lado) / (2 * n),
                                       y0 + ((j * 2 + (s >> 1)) * lado) / (2 * n));
                r += p >> 16 & 255; g += p >> 8 & 255; b += p & 255;
            }
            dst[j * n + i] = (r / 4) << 16 | (g / 4) << 8 | (b / 4);
        }
}

/* cinza normalizado (média 0, norma 1) + cor média do disco central */
static void assinatura(const uint32_t *p, Modelo *m)
{
    float soma = 0, q = 0, c[3] = {0, 0, 0};
    int nc = 0, raio2 = (L / 2 - 1) * (L / 2 - 1);
    for (int k = 0; k < L * L; k++) {
        float r = p[k] >> 16 & 255, g = p[k] >> 8 & 255, b = p[k] & 255;
        m->g[k] = 0.299f * r + 0.587f * g + 0.114f * b;
        soma += m->g[k];
        int dx = k % L - L / 2, dy = k / L - L / 2;
        if (dx * dx + dy * dy <= raio2) { c[0] += r; c[1] += g; c[2] += b; nc++; }
    }
    soma /= L * L;
    for (int k = 0; k < L * L; k++) { m->g[k] -= soma; q += m->g[k] * m->g[k]; }
    q = sqrtf(q); if (q < 1e-3f) q = 1;
    for (int k = 0; k < L * L; k++) m->g[k] /= q;
    for (int i = 0; i < 3; i++) m->rgb[i] = c[i] / (nc * 255.0f);
}

static float parecido(const Modelo *a, const Modelo *b)
{
    float ncc = 0, cd = 0;
    for (int k = 0; k < L * L; k++) ncc += a->g[k] * b->g[k];
    for (int i = 0; i < 3; i++) cd += fabsf(a->rgb[i] - b->rgb[i]);
    float cor = 1 - cd;               /* cd: 0..3 */
    if (cor < 0) cor = 0;
    return 0.75f * ncc + 0.25f * cor;
}

/* BMP 24/32 bits (o que img_salvar_bmp e o Paint gravam) */
static int bmp_ler(const char *arq, Img *im)
{
    im->w = im->h = 0; im->px = NULL;
    FILE *f = fopen(arq, "rb");
    if (!f) return 0;
    BITMAPFILEHEADER fh = {0}; BITMAPINFOHEADER ih = {0};
    int ok = fread(&fh, sizeof fh, 1, f) == 1 && fread(&ih, sizeof ih, 1, f) == 1
          && fh.bfType == 0x4D42 && (ih.biBitCount == 24 || ih.biBitCount == 32)
          && ih.biWidth > 0 && ih.biWidth <= 4096 && ih.biHeight != 0 && abs(ih.biHeight) <= 4096;
    int w = ih.biWidth, h = abs(ih.biHeight), bpp = ih.biBitCount / 8;
    int linha = (w * bpp + 3) & ~3;
    unsigned char *buf = ok ? malloc(linha) : NULL;
    if (buf) im->px = malloc((size_t)w * h * 4);
    if (!im->px || fseek(f, fh.bfOffBits, SEEK_SET)) ok = 0;
    for (int y = 0; ok && y < h; y++) {
        if (fread(buf, linha, 1, f) != 1) { ok = 0; break; }
        uint32_t *d = im->px + (size_t)(ih.biHeight > 0 ? h - 1 - y : y) * w;
        for (int x = 0; x < w; x++)
            d[x] = buf[x * bpp + 2] << 16 | buf[x * bpp + 1] << 8 | buf[x * bpp];
    }
    free(buf); fclose(f);
    if (!ok) { free(im->px); im->px = NULL; return 0; }
    im->w = w; im->h = h;
    return 1;
}

/* PNG/GIF (ícones da wiki) pelo GDI+ (API "flat", já linkado); transparência sobre cinza */
typedef struct { UINT32 ver; void *cb; BOOL sem_thread, sem_codecs; } GdipIn;
int WINAPI GdiplusStartup(ULONG_PTR *t, const GdipIn *in, void *out);
int WINAPI GdipCreateBitmapFromFile(const WCHAR *arq, void **bmp);
int WINAPI GdipGetImageWidth(void *img, UINT *w);
int WINAPI GdipGetImageHeight(void *img, UINT *h);
int WINAPI GdipBitmapGetPixel(void *bmp, INT x, INT y, DWORD *argb);
int WINAPI GdipDisposeImage(void *img);

int WINAPI GdipCreateBitmapFromScan0(INT w, INT h, INT passo, INT formato, BYTE *px, void **bmp);
int WINAPI GdipSaveImageToFile(void *img, const WCHAR *arq, const CLSID *cod, const void *par);

static int gdip_ok(void)
{
    static ULONG_PTR tok;
    static SRWLOCK lk = SRWLOCK_INIT;
    GdipIn in = {1, NULL, FALSE, FALSE};
    AcquireSRWLockExclusive(&lk);
    if (!tok && GdiplusStartup(&tok, &in, NULL)) tok = 0;
    int ok = tok != 0;
    ReleaseSRWLockExclusive(&lk);
    return ok;
}

static int gdip_ler(const char *arq, Img *im)
{
    WCHAR w[MAX_PATH + 16]; void *b = NULL; UINT bw = 0, bh = 0;
    im->w = im->h = 0; im->px = NULL;
    if (!gdip_ok()) return 0;
    if (!MultiByteToWideChar(CP_ACP, 0, arq, -1, w, MAX_PATH + 16) || GdipCreateBitmapFromFile(w, &b) || !b) return 0;
    GdipGetImageWidth(b, &bw); GdipGetImageHeight(b, &bh);
    if (bw && bh && bw <= 2048 && bh <= 2048 && (im->px = malloc((size_t)bw * bh * 4))) {
        for (UINT y = 0; y < bh; y++)
            for (UINT x = 0; x < bw; x++) {
                DWORD p = 0; GdipBitmapGetPixel(b, x, y, &p);
                unsigned a = p >> 24, c[3] = {p >> 16 & 255, p >> 8 & 255, p & 255};
                for (int k = 0; k < 3; k++) c[k] = (c[k] * a + 128 * (255 - a)) / 255;
                im->px[(size_t)y * bw + x] = c[0] << 16 | c[1] << 8 | c[2];
            }
        im->w = bw; im->h = bh;
    }
    GdipDisposeImage(b);
    return im->px != NULL;
}

/* ---------- modelos ---------- */
int ai_recarregar(void)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA("ai\\tokens\\*.*", &fd);
    AcquireSRWLockExclusive(&g_lk);
    g_nmod = 0;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            char arq[MAX_PATH + 16]; Img im; uint32_t p[L * L];
            snprintf(arq, sizeof arq, "ai\\tokens\\%s", fd.cFileName);
            const char *ext = strrchr(fd.cFileName, '.');
            if (g_nmod >= MAXMOD || !ext) continue;
            if (!_stricmp(ext, ".bmp") ? !bmp_ler(arq, &im) : (_stricmp(ext, ".png") && _stricmp(ext, ".gif")) || !gdip_ler(arq, &im)) continue;
            amostra(&im, im.w / 2, im.h / 2, im.w < im.h ? im.w : im.h, L, p);
            free(im.px);
            Modelo *m = &g_mod[g_nmod++];
            assinatura(p, m);
            /* nome = arquivo sem extensão e sem o sufixo "_<número>" (haste_3 -> haste) */
            snprintf(m->nome, sizeof m->nome, "%s", fd.cFileName);
            char *corte = strrchr(m->nome, '.');
            if (corte) *corte = 0;
            corte = strrchr(m->nome, '_');
            if (corte && corte != m->nome && corte[1] && strspn(corte + 1, "0123456789") == strlen(corte + 1)) *corte = 0;
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    int n = g_nmod;
    ReleaseSRWLockExclusive(&g_lk);
    return n;
}

static BOOL CALLBACK carrega_uma_vez(PINIT_ONCE o, PVOID p, PVOID *c)
{
    (void)o; (void)p; (void)c;
    ai_recarregar();
    return TRUE;
}

/* onnx.c: YOLO; tipo >= AI_YOLO é classe do modelo */
#define AI_YOLO 1000
int         ai_yolo_detectar(const Img *img, AiAlvo *out, int max);
int         ai_yolo_detectar_lim(const Img *img, AiAlvo *out, int max, float limiar);
const char *ai_yolo_nome(int i);

const char *ai_nome(int tipo)
{
    if (tipo >= AI_YOLO) return ai_yolo_nome(tipo - AI_YOLO);
    return tipo >= 0 && tipo < g_nmod ? g_mod[tipo].nome : "?";
}

/* ---------- detector ---------- */
typedef struct { int area, x0, y0, x1, y1; long sx, sy; } Blob;

static int classico(const Img *img, AiAlvo *out, int max)
{
    InitOnceExecuteOnce(&g_once, carrega_uma_vez, NULL, NULL);
    if (!img || !img->px || img->w < 64 || img->h < 64 || max <= 0) return 0;
    int W = img->w / 2, H = img->h / 2, ya = H * Y_TOPO / 100, yb = H * Y_BASE / 100;
    size_t N = (size_t)W * H;
    uint16_t *q = malloc(N * 2);
    unsigned char *m = calloc(N, 1), *d = calloc(N, 1);
    int *pilha = malloc(N * sizeof(int));
    static __thread int hist[4096];
    int n = 0;
    if (!q || !m || !d || !pilha) goto fim;

    memset(hist, 0, sizeof hist);
    for (int y = ya; y < yb; y++)
        for (int x = 0; x < W; x++) {
            uint32_t p = img->px[(size_t)(y * 2) * img->w + x * 2];
            q[y * W + x] = (p >> 20 & 15) << 8 | (p >> 12 & 15) << 4 | (p >> 4 & 15);
            hist[q[y * W + x]]++;
        }
    int comum = W * (yb - ya) / COMUM;
    for (int y = ya; y < yb; y++)
        for (int x = 0; x < W; x++)
            m[y * W + x] = hist[q[y * W + x]] < comum;
    for (int y = ya + 1; y < yb - 1; y++)              /* dilata 3x3 */
        for (int x = 1; x < W - 1; x++) {
            size_t i = (size_t)y * W + x;
            d[i] = m[i] | m[i - 1] | m[i + 1] | m[i - W] | m[i + W]
                 | m[i - W - 1] | m[i - W + 1] | m[i + W - 1] | m[i + W + 1];
        }

    Blob b[64]; int nb = 0;
    for (int y = ya; y < yb && nb < 64; y++)
        for (int x = 0; x < W && nb < 64; x++) {
            if (!d[y * W + x]) continue;
            Blob B = {0, x, y, x, y, 0, 0};
            int topo = 0; pilha[topo++] = y * W + x; d[y * W + x] = 0;
            while (topo) {
                int i = pilha[--topo], px = i % W, py = i / W;
                B.area++; B.sx += px; B.sy += py;
                B.x0 = px < B.x0 ? px : B.x0; B.x1 = px > B.x1 ? px : B.x1;
                B.y0 = py < B.y0 ? py : B.y0; B.y1 = py > B.y1 ? py : B.y1;
                int viz[4] = {i - 1, i + 1, i - W, i + W};
                for (int k = 0; k < 4; k++) {
                    int j = viz[k];
                    if (j < 0 || (size_t)j >= N || !d[j]) continue;
                    if ((k < 2) && j / W != py) continue;   /* não dá a volta na linha */
                    d[j] = 0; pilha[topo++] = j;
                }
            }
            int bw = B.x1 - B.x0 + 1, bh = B.y1 - B.y0 + 1;
            if (B.area < A_MIN || B.area > A_MAX) continue;
            if (bw < LADO_MIN || bh < LADO_MIN || bw > LADO_MAX || bh > LADO_MAX) continue;
            if (bw * 10 < bh * 6 || bh * 10 < bw * 6) continue;          /* redondo-ish */
            if (B.area * 100 < bw * bh * 45) continue;                    /* cheio-ish */
            b[nb++] = B;
        }

    AcquireSRWLockShared(&g_lk);
    for (int i = 0; i < nb && n < max; i++) {
        int bw = b[i].x1 - b[i].x0 + 1, bh = b[i].y1 - b[i].y0 + 1;
        int lado = (bw > bh ? bw : bh) * 2 * 115 / 100;               /* em px do cliente */
        AiAlvo a = { (int)(b[i].sx * 2 / b[i].area), (int)(b[i].sy * 2 / b[i].area), lado / 2, -1, 0 };
        uint32_t p[L * L]; Modelo s;
        amostra(img, a.x, a.y, lado, L, p);
        assinatura(p, &s);
        for (int k = 0; k < g_nmod; k++) {
            float c = parecido(&s, &g_mod[k]);
            if (c > a.conf) { a.conf = c; if (c >= LIMIAR) a.tipo = k; }
        }
        out[n++] = a;
    }
    ReleaseSRWLockShared(&g_lk);
    /* conhecidos primeiro, depois por confiança */
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0; j--) {
            int pj = out[j].tipo >= 0, pa = out[j - 1].tipo >= 0;
            if (pj < pa || (pj == pa && out[j].conf <= out[j - 1].conf)) break;
            AiAlvo t = out[j]; out[j] = out[j - 1]; out[j - 1] = t;
        }
fim:
    free(q); free(m); free(d); free(pilha);
    return n;
}

/* detector do macro: modelo treinado se houver, senão o clássico */
int ai_detectar(const Img *img, AiAlvo *out, int max)
{
    int ny = ai_yolo_detectar(img, out, max);
    if (ny >= 0) {
        for (int i = 0; i < ny; i++) out[i].tipo += AI_YOLO;
        return ny;
    }
    return classico(img, out, max);
}

/* ---------- modo Gravar ----------
 * Junta quadros reais pro treino: só durante a coleta (g_coleta_inicio_ms > 0),
 * 1 quadro a cada intervalo, JPEG, e só quando há candidato (clássico ou YOLO com
 * confiança baixa). Ao lado de cada .jpg vai um .txt com o que foi achado (pré-rótulo).
 * ai/ai.ini [gravar]: limite_gb=8, intervalo_ms=2000, qualidade_jpeg=85. No limite
 * (ou com menos de 2 GB livres no disco) para sozinho e avisa no log e no webhook. */
static volatile LONG g_gravando;
static HANDLE g_th;

static int salva_jpeg(const Img *im, const char *arq, long q)
{
    static const CLSID jpg = {0x557cf401, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
    static const GUID qual = {0x1d5be4b5, 0xfa4a, 0x452d, {0x9c, 0xdd, 0x5d, 0xb3, 0x51, 0x05, 0xe7, 0xeb}};
    struct { UINT n; struct { GUID g; ULONG nv, tipo; void *v; } p[1]; } par = {1, {{qual, 1, 4, &q}}};
    WCHAR w[MAX_PATH]; void *b = NULL;
    if (!gdip_ok() || !MultiByteToWideChar(CP_ACP, 0, arq, -1, w, MAX_PATH)) return 0;
    if (GdipCreateBitmapFromScan0(im->w, im->h, im->w * 4, 0x00022009 /* 32bppRGB */, (BYTE *)im->px, &b) || !b) return 0;
    int ok = GdipSaveImageToFile(b, w, &jpg, &par) == 0;
    GdipDisposeImage(b);
    return ok;
}

static unsigned long long tam_arq(const char *arq)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    return GetFileAttributesExA(arq, GetFileExInfoStandard, &d) ? (unsigned long long)d.nFileSizeHigh << 32 | d.nFileSizeLow : 0;
}

static unsigned long long tam_pasta(const char *pasta)
{
    char pad[MAX_PATH]; WIN32_FIND_DATAA fd; unsigned long long t = 0;
    snprintf(pad, sizeof pad, "%s\\*", pasta);
    HANDLE h = FindFirstFileA(pad, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) t += (unsigned long long)fd.nFileSizeHigh << 32 | fd.nFileSizeLow;
    while (FindNextFileA(h, &fd));
    FindClose(h);
    return t;
}

/* ---------- marcação automática pela confirmação do buff ----------
 * A cada ~200 ms da coleta guarda o quadro num anel (~1,6 s) e procura na barra de
 * buffs os ícones de ai/buffs/ que têm token correspondente. Quando um buff aparece
 * (ou o Haste ganha pilha, pela leitura da RECONHECIMENTO), olha os quadros de
 * 0,3-1,2 s antes e marca como esse token o candidato mais perto dos pés. Descarta:
 * nenhum ou 2+ candidatos perto, ou YOLO discordando com confiança >= 0,6.
 * Os ícones vêm de ai/buffs/jogo/<arquivo>.png (recorte da barra do jogo, ~37 px);
 * pra juntar mais, a cada 30 s de coleta a barra vai pra ai/buffs/barras/ (até 2000).
 * Saída em ai/auto/: <t>.jpg (quadro), <t>.txt ("classe cx cy w h conf", normalizado)
 * e <t>_r.jpg (recorte). ai/ai.ini [auto]: ligado, pe_y, raio, barra_x1/y0/y1. */
#define ANEL 8
#define BL   3                      /* escalas do ícone na barra (meia resolução) */
static const struct { const char *arq, *classe; } MAPA[] = {
    {"Haste_Buff", "haste"}, {"Focus_Buff", "focus"}, {"Melody_Buff", "melody"},
    {"Inspire", "inspire"}, {"Baby_Love", "baby love"}, {"Precision", "precision"},
    {"PreciseMark", "precise mark"}, {"Pollen_Mark", "pollen mark"}, {"Rage_Buff", "rage"},
    {"Tabby_Love", "tabby love"},
};
#define NMAPA (int)(sizeof MAPA / sizeof *MAPA)
static struct { Img im; ULONGLONG t; } g_anel[ANEL];
static int g_anel_n, g_tique, g_haste_ant = -1;
static float *g_tpl[NMAPA][BL];     /* cinza normalizado, lado = 16/18/20 (ícone ~37 px no cliente) */
static int g_tpl_ok, g_hist[NMAPA];
static const int LADOS[BL] = {16, 18, 20};

static void auto_carrega(void)
{
    g_tpl_ok = 1;
    for (int k = 0; k < NMAPA; k++) {
        char arq[MAX_PATH]; Img im;
        /* só recortes do JOGO: o ícone da wiki não casa com o da barra (testado) */
        snprintf(arq, sizeof arq, "ai\\buffs\\jogo\\%s.png", MAPA[k].arq);
        if (!gdip_ler(arq, &im)) continue;
        for (int e = 0; e < BL; e++) {
            int n = LADOS[e]; uint32_t *p = malloc((size_t)n * n * 4); float *g = malloc((size_t)n * n * sizeof(float));
            if (!p || !g) { free(p); free(g); continue; }
            amostra(&im, im.w / 2, im.h / 2, im.w < im.h ? im.w : im.h, n, p);
            float m = 0, q = 0;
            for (int i = 0; i < n * n; i++) { g[i] = 0.299f * (p[i] >> 16 & 255) + 0.587f * (p[i] >> 8 & 255) + 0.114f * (p[i] & 255); m += g[i]; }
            m /= n * n;
            for (int i = 0; i < n * n; i++) { g[i] -= m; q += g[i] * g[i]; }
            q = sqrtf(q); if (q < 1) q = 1;
            for (int i = 0; i < n * n; i++) g[i] /= q;
            free(p); g_tpl[k][e] = g;
        }
        free(im.px);
    }
}

/* 1 = ícone k presente na barra (NCC >= 0,72 em alguma escala/posição) */
static int buff_presente(const float *cz, int W, int H, int k)
{
    for (int e = 0; e < BL; e++) {
        const float *t = g_tpl[k][e]; int n = LADOS[e];
        if (!t) continue;
        for (int y = 0; y + n <= H; y++)
            for (int x = 0; x + n <= W; x++) {
                float m = 0, q = 0, d = 0;
                for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) m += cz[(y + j) * W + x + i];
                m /= n * n;
                for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
                    float v = cz[(y + j) * W + x + i] - m; q += v * v; d += v * t[j * n + i];
                }
                if (q > 1 && d / sqrtf(q) >= 0.72f) return 1;
            }
    }
    return 0;
}

/* marca o token `classe` num quadro do anel; devolve bytes gravados (0 = descartado) */
static unsigned long long auto_marca(const char *classe, ULONGLONG t_ev, const char *ini)
{
    double pe = GetPrivateProfileIntA("auto", "pe_y_pct", 62, ini) / 100.0;
    double raio = GetPrivateProfileIntA("auto", "raio_pct", 12, ini) / 100.0;
    int melhor_q = -1; AiAlvo alvo = {0};
    for (int q = 0; q < g_anel_n; q++) {
        long long dt = (long long)(t_ev - g_anel[q].t);
        if (dt < 300 || dt > 1200) continue;
        const Img *im = &g_anel[q].im;
        AiAlvo a[48]; int n = classico(im, a, 24), ny = ai_yolo_detectar_lim(im, a + n, 24, 0.10f);
        for (int i = 0; i < ny; i++) a[n + i].tipo += AI_YOLO;
        if (ny > 0) n += ny;
        double fx = im->w / 2.0, fy = im->h * pe, R = im->w * raio;
        int perto = 0, mi = -1; double md = 1e9;
        for (int i = 0; i < n; i++) {
            double d = hypot(a[i].x - fx, a[i].y - fy);
            if (d > R) continue;
            if (a[i].tipo >= AI_YOLO && a[i].conf >= 0.6f && _stricmp(ai_nome(a[i].tipo), classe)) { perto = 99; break; }
            if (mi >= 0 && hypot(a[i].x - a[mi].x, a[i].y - a[mi].y) < a[mi].r) continue;   /* mesmo objeto (clássico+YOLO) */
            perto++;
            if (d < md) { md = d; mi = i; }
        }
        if (perto != 1 || mi < 0) continue;
        if (melhor_q < 0 || llabs(dt - 600) < llabs((long long)(t_ev - g_anel[melhor_q].t) - 600)) { melhor_q = q; alvo = a[mi]; }
    }
    if (melhor_q < 0) return 0;
    const Img *im = &g_anel[melhor_q].im;
    SYSTEMTIME st; GetLocalTime(&st);
    char base[96], arq[112];
    CreateDirectoryA("ai\\auto", NULL);
    snprintf(base, sizeof base, "ai\\auto\\%04d%02d%02d_%02d%02d%02d_%03d",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    snprintf(arq, sizeof arq, "%s.jpg", base);
    if (!salva_jpeg(im, arq, 90)) return 0;
    unsigned long long b = tam_arq(arq);
    int r = alvo.r < 6 ? 6 : alvo.r;
    snprintf(arq, sizeof arq, "%s.txt", base);
    FILE *f = fopen(arq, "w");
    if (f) {
        fprintf(f, "%s %.5f %.5f %.5f %.5f %.2f\n", classe, alvo.x / (double)im->w, alvo.y / (double)im->h,
                2.0 * r / im->w, 2.0 * r / im->h, alvo.conf);
        fclose(f); b += tam_arq(arq);
    }
    uint32_t px[64 * 64]; Img c = {64, 64, px};
    amostra(im, alvo.x, alvo.y, r * 4, 64, px);
    snprintf(arq, sizeof arq, "%s_r.jpg", base);
    if (salva_jpeg(&c, arq, 90)) b += tam_arq(arq);
    LOG("AI auto: marquei '%s' (%d,%d).", classe, alvo.x, alvo.y);
    return b;
}

/* chamado a cada ~200 ms pelo Gravar; devolve bytes gravados */
static unsigned long long auto_tique(const char *ini)
{
    if (!GetPrivateProfileIntA("auto", "ligado", 1, ini)) return 0;
    if (g_coleta_inicio_ms <= 0) { g_anel_n = 0; g_haste_ant = -1; memset(g_hist, 0, sizeof g_hist); return 0; }
    RECT r; Img im;
    if (!rbx_cliente(&r) || !tela_capturar(&im, 0, 0, r.right - r.left, r.bottom - r.top)) return 0;
    if (!g_tpl_ok) auto_carrega();
    if (g_anel_n == ANEL) { img_liberar(&g_anel[0].im); memmove(g_anel, g_anel + 1, sizeof g_anel[0] * (ANEL - 1)); g_anel_n--; }
    ULONGLONG agora = GetTickCount64();
    g_anel[g_anel_n].im = im; g_anel[g_anel_n].t = agora; g_anel_n++;
    if (++g_tique & 1) return 0;                     /* barra de buffs a cada ~400 ms */
    unsigned long long b = 0;
    static ULONGLONG ult_barra; static int nbarras = -1;
    if (nbarras < 0) { nbarras = 0; CreateDirectoryA("ai\\buffs", NULL); CreateDirectoryA("ai\\buffs\\barras", NULL); }
    if (agora - ult_barra > 30000 && nbarras < 2000 && im.w >= 500 && im.h >= 120) {
        uint32_t *px = malloc(500 * 70 * 4);
        if (px) {
            for (int y = 0; y < 70; y++) memcpy(px + y * 500, im.px + (size_t)(48 + y) * im.w, 500 * 4);
            Img fx = {500, 70, px}; char arq[64];
            snprintf(arq, sizeof arq, "ai\\buffs\\barras\\b%04d_%llu.jpg", nbarras, (unsigned long long)agora);
            if (salva_jpeg(&fx, arq, 92)) { b += tam_arq(arq); nbarras++; }
            free(px);
        }
        ult_barra = agora;
    }
    BuffsVel bv;
    if (buffs_velocidade_img(&im, cfg.offset_y, &bv) && bv.haste >= 0) {
        if (g_haste_ant >= 0 && bv.haste > g_haste_ant) b += auto_marca("haste", agora, ini);
        g_haste_ant = bv.haste;
    }
    int x1 = GetPrivateProfileIntA("auto", "barra_x1", 500, ini), y0 = GetPrivateProfileIntA("auto", "barra_y0", 50, ini),
        y1 = GetPrivateProfileIntA("auto", "barra_y1", 115, ini);
    if (x1 > im.w) x1 = im.w;
    if (y1 > im.h) y1 = im.h;
    int W = x1 / 2, H = (y1 - y0) / 2;
    if (W < 20 || H < 16) return b;
    float *cz = malloc((size_t)W * H * sizeof(float));
    if (!cz) return b;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint32_t p = im.px[(size_t)(y0 + y * 2) * im.w + x * 2];
            cz[y * W + x] = 0.299f * (p >> 16 & 255) + 0.587f * (p >> 8 & 255) + 0.114f * (p & 255);
        }
    for (int k = 1; k < NMAPA; k++) {                /* k = 0 (Haste) vai pela contagem de pilhas */
        if (!g_tpl[k][0]) continue;
        int tem = buff_presente(cz, W, H, k);
        g_hist[k] = (g_hist[k] << 1 | tem) & 15;      /* 0011 = sumido, sumido, apareceu, confirmou */
        if (g_hist[k] == 3) b += auto_marca(MAPA[k].classe, agora - 400, ini);
    }
    free(cz);
    return b;
}

/* retreino contínuo: só no PC com o venv de treino; +N exemplos e X horas desde o último */
static HANDLE g_treino;
static void auto_talvez_treinar(const char *ini)
{
    static ULONGLONG ultimo;
    if (g_treino) {
        if (WaitForSingleObject(g_treino, 0) == WAIT_TIMEOUT) return;
        CloseHandle(g_treino); g_treino = NULL;
    }
    const char *py = "ai\\treino\\venv\\Scripts\\python.exe";
    if (GetFileAttributesA(py) == INVALID_FILE_ATTRIBUTES || !GetPrivateProfileIntA("treino", "automatico", 1, ini)) return;
    ULONGLONG h = (ULONGLONG)GetPrivateProfileIntA("treino", "horas", 6, ini) * 3600000ULL;
    if (ultimo && GetTickCount64() - ultimo < h) return;
    int n = 0, feito = 0; WIN32_FIND_DATAA fd;
    HANDLE f = FindFirstFileA("ai\\auto\\*.txt", &fd);
    if (f != INVALID_HANDLE_VALUE) { do n++; while (FindNextFileA(f, &fd)); FindClose(f); }
    FILE *e = fopen("ai\\auto\\treinado_ate.txt", "r");
    if (e) { if (fscanf(e, "%d", &feito) != 1) feito = 0; fclose(e); }
    if (n - feito < (int)GetPrivateProfileIntA("treino", "novos", 300, ini)) return;
    char cmd[256] = "\"ai\\treino\\venv\\Scripts\\python.exe\" -I ai\\treino\\continuo.py";
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE log = CreateFileA("ai\\treino\\continuo.log", FILE_APPEND_DATA, FILE_SHARE_READ, &sa, OPEN_ALWAYS, 0, NULL);
    STARTUPINFOA si = {sizeof si}; PROCESS_INFORMATION pi;
    si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = si.hStdError = log; si.hStdInput = NULL;
    ultimo = GetTickCount64();
    if (CreateProcessA(NULL, cmd, NULL, NULL, TRUE, BELOW_NORMAL_PRIORITY_CLASS | CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread); g_treino = pi.hProcess;
        LOG("AI: retreino automático iniciado (%d exemplos novos; log em ai/treino/continuo.log).", n - feito);
    }
    if (log != INVALID_HANDLE_VALUE) CloseHandle(log);
}

static DWORD WINAPI grava_thread(LPVOID par)
{
    (void)par;
    const char *ini = ".\\ai\\ai.ini";
    CreateDirectoryA("ai", NULL); CreateDirectoryA("ai\\dados", NULL);
    int gb = GetPrivateProfileIntA("gravar", "limite_gb", 8, ini);
    int intervalo = GetPrivateProfileIntA("gravar", "intervalo_ms", 2000, ini);
    int q = GetPrivateProfileIntA("gravar", "qualidade_jpeg", 85, ini);
    unsigned long long limite = (unsigned long long)(gb > 0 ? gb : 8) << 30, usado = tam_pasta("ai\\dados") + tam_pasta("ai\\auto");
    int salvos = 0;
    LOG("AI Gravar: ligado (limite %d GB; ai/dados + ai/auto já têm %.2f GB).", gb, usado / 1073741824.0);
    while (g_gravando) {
        ULONGLONG t0 = GetTickCount64(), livre = 0;
        GetDiskFreeSpaceExA("ai\\dados", (PULARGE_INTEGER)&livre, NULL, NULL);
        if (usado >= limite || (livre && livre < (2ULL << 30))) {
            const char *pq = usado >= limite ? "chegou no limite" : "o disco está com menos de 2 GB livres";
            LOG("AI Gravar: parei, %s (%.2f GB em ai/dados, %d quadros nesta sessão).", pq, usado / 1073741824.0, salvos);
            webhook_eventof(WH_AVISO, 0, "AI Gravar parou: %s (%.2f GB em ai/dados).", pq, usado / 1073741824.0);
            break;
        }
        RECT r; Img im;
        if (g_coleta_inicio_ms > 0 && rbx_cliente(&r) && tela_capturar(&im, 0, 0, r.right - r.left, r.bottom - r.top)) {
            AiAlvo a[48];
            int n = classico(&im, a, 24), ny = ai_yolo_detectar_lim(&im, a + n, 24, 0.10f);
            for (int i = 0; i < ny; i++) a[n + i].tipo += AI_YOLO;
            if (ny > 0) n += ny;
            if (n > 0) {
                SYSTEMTIME st; GetLocalTime(&st);
                char base[96], arq[112];
                snprintf(base, sizeof base, "ai\\dados\\%04d%02d%02d_%02d%02d%02d_%03d",
                         st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
                snprintf(arq, sizeof arq, "%s.jpg", base);
                if (salva_jpeg(&im, arq, q)) {
                    usado += tam_arq(arq); salvos++;
                    snprintf(arq, sizeof arq, "%s.txt", base);
                    FILE *f = fopen(arq, "w");
                    if (f) {
                        fprintf(f, "# %dx%d  x y raio nome conf\n", im.w, im.h);
                        for (int i = 0; i < n; i++)
                            fprintf(f, "%d %d %d %s %.2f\n", a[i].x, a[i].y, a[i].r, ai_nome(a[i].tipo), a[i].conf);
                        fclose(f);
                        usado += tam_arq(arq);
                    }
                }
            }
            img_liberar(&im);
        }
        auto_talvez_treinar(ini);
        while (g_gravando && GetTickCount64() - t0 < (ULONGLONG)intervalo) {
            ULONGLONG t1 = GetTickCount64();
            usado += auto_tique(ini);
            ULONGLONG gasto = GetTickCount64() - t1;
            if (gasto < 200) Sleep((DWORD)(200 - gasto));
        }
    }
    while (g_anel_n) img_liberar(&g_anel[--g_anel_n].im);
    g_gravando = 0;
    LOG("AI Gravar: desligado (%d quadros nesta sessão).", salvos);
    return 0;
}

int ai_gravar(int ligar)
{
    if (ligar == 1 && !g_gravando) {
        if (g_th) { WaitForSingleObject(g_th, 2000); CloseHandle(g_th); g_th = NULL; }
        g_gravando = 1;
        g_th = CreateThread(NULL, 0, grava_thread, NULL, 0, NULL);
        if (!g_th) g_gravando = 0;
    } else if (ligar == 0 && g_gravando) {
        g_gravando = 0;
    }
    return g_gravando != 0;
}
