/* webhook.c — avisos no Discord (como o lib_Discord/Status/StatMonitor do Natro).
 *
 * Tudo roda numa thread própria com fila: quem chama só copia o texto (e tira
 * o print da tela, se pedido) e volta na hora. A thread manda por WinHTTP:
 * JSON simples, ou multipart/form-data quando tem print (PNG pelo GDI+).
 *
 * Segurança:
 *  - só manda pra https://discord.com/api/webhooks/... ou
 *    https://discordapp.com/api/webhooks/... (o resto da URL só pode ter
 *    letras, números, '-', '_' e '/');
 *  - URL vazia = nenhuma conexão (nem a thread sobe);
 *  - a URL nunca vai pro log;
 *  - simulação (g_seco) não manda nada.
 *
 * Também mede o tempo em cada fase (g_fase) e manda, se ligado, o print da tela
 * e o relatório de estatística (honey/hora, coletando/convertendo, viagens)
 * de tempos em tempos, e um relatório final quando o macro para. */
#include "colmeia.h"
#include <ole2.h>
#include <gdiplus.h>
#include <winhttp.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define PREFIXO1 "https://discord.com/api/webhooks/"
#define PREFIXO2 "https://discordapp.com/api/webhooks/"
#define FILA_MAX 32
#define BORDA    "----ColmeiaWebhook7f3a9c2e51d04b"

/* cores do Natro (submacros_Status.ahk) */
static const int COR[] = {
    [WH_STATUS] = 15658739,  [WH_COLETA] = 9755247, [WH_CONVERTE] = 8871681,
    [WH_SUCESSO] = 48128,    [WH_PLANTER] = 48355,  [WH_CACA] = 7036559,
    [WH_AVISO] = 14408468,   [WH_ERRO] = 15085139,  [WH_CRITICO] = 15085139,
};
#define COR_RELATORIO 14052794   /* a do StatMonitor */

typedef struct {
    int   tipo, teste;
    int   relatorio;           /* 0 = evento, 1 = relatório, 2 = atualização de Honey/Pollen */
    int   hud;                 /* 1 = a thread acrescenta Honey e Pollen lidos na hora */
    char  texto[1600];
    char  url[256];
    char  mencao[24];          /* "" = sem menção */
    Img   print;               /* px == NULL = sem print */
    unsigned char *anexo;      /* PNG já pronto (relatório em imagem); NULL = nenhum */
    size_t nanexo;
} Msg;

static Msg *fila[FILA_MAX];
static int  nfila;
static CRITICAL_SECTION trava;
static HANDLE acorda;
static INIT_ONCE uma_vez = INIT_ONCE_STATIC_INIT;

/* ------------------------------------------------ config */

void webhook_padrao(Webhook *w)
{
    memset(w, 0, sizeof *w);
    w->status = 1;
    w->coletaveis = 1;
    w->erros = 1;
    w->mencionar = 1;
    w->print_eventos = 1;
    w->print_min = 0;
    w->relatorio_min = 60;
    w->atualizacao_min = 5;
    w->inicio = 1;
    w->relatorio_imagem = 1;
}

static int limita(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

static void copia_digitos(char *dst, size_t n, const char *v)
{
    size_t i = 0;
    for (; *v && i + 1 < n; v++) if (*v >= '0' && *v <= '9') dst[i++] = *v;
    dst[i] = 0;
}

int webhook_chave(Webhook *w, const char *k, const char *v)
{
    if (_strnicmp(k, "webhook_", 8)) return 0;
    k += 8;
    if      (!_stricmp(k, "url"))           snprintf(w->url, sizeof w->url, "%s", v);
    else if (!_stricmp(k, "mencao_id"))     copia_digitos(w->mencao_id, sizeof w->mencao_id, v);
    else if (!_stricmp(k, "status"))        w->status = atoi(v) != 0;
    else if (!_stricmp(k, "coletaveis"))    w->coletaveis = atoi(v) != 0;
    else if (!_stricmp(k, "erros"))         w->erros = atoi(v) != 0;
    else if (!_stricmp(k, "mencionar"))     w->mencionar = atoi(v) != 0;
    else if (!_stricmp(k, "print_eventos")) w->print_eventos = atoi(v) != 0;
    else if (!_stricmp(k, "print_min"))     w->print_min = limita(atoi(v), 0, 1440);
    else if (!_stricmp(k, "relatorio_min")) w->relatorio_min = limita(atoi(v), 0, 1440);
    else if (!_stricmp(k, "atualizacao_min")) w->atualizacao_min = limita(atoi(v), 0, 1440);
    else if (!_stricmp(k, "inicio"))        w->inicio = atoi(v) != 0;
    else if (!_stricmp(k, "relatorio_imagem")) w->relatorio_imagem = atoi(v) != 0;
    else return 0;
    return 1;
}

void webhook_salvar(FILE *f, const Webhook *w)
{
    fprintf(f, "# webhook do Discord (só https://discord.com/api/webhooks/...; vazio = desligado)\n");
    fprintf(f, "webhook_url = %s\nwebhook_mencao_id = %s\n", w->url, w->mencao_id);
    fprintf(f, "webhook_status = %d\nwebhook_coletaveis = %d\nwebhook_erros = %d\nwebhook_mencionar = %d\n",
            w->status, w->coletaveis, w->erros, w->mencionar);
    fprintf(f, "webhook_print_eventos = %d\nwebhook_print_min = %d\nwebhook_relatorio_min = %d\n",
            w->print_eventos, w->print_min, w->relatorio_min);
    fprintf(f, "webhook_atualizacao_min = %d\nwebhook_inicio = %d\nwebhook_relatorio_imagem = %d\n",
            w->atualizacao_min, w->inicio, w->relatorio_imagem);
}

/* ------------------------------------------------ URL */

/* devolve o caminho depois do host (começa em "/api/webhooks/") e o host */
static const char *separa(const char *url, const char **host)
{
    if (!url) return NULL;
    const char *p = NULL;
    if (!strncmp(url, PREFIXO1, strlen(PREFIXO1)))      { *host = "discord.com";    p = url + strlen("https://discord.com"); }
    else if (!strncmp(url, PREFIXO2, strlen(PREFIXO2))) { *host = "discordapp.com"; p = url + strlen("https://discordapp.com"); }
    else return NULL;
    const char *resto = p + strlen("/api/webhooks/");
    if (!*resto || strstr(resto, "..")) return NULL;
    for (const char *c = resto; *c; c++)
        if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') ||
              *c == '-' || *c == '_' || *c == '/'))
            return NULL;
    return p;
}

int webhook_url_valida(const char *url)
{
    const char *h;
    return separa(url, &h) != NULL;
}

/* ------------------------------------------------ JSON */

typedef struct { char *p; size_t n, cap; } Buf;

static int cresce(Buf *b, size_t mais)
{
    if (b->n + mais + 1 <= b->cap) return 1;
    size_t c = b->cap ? b->cap : 1024;
    while (c < b->n + mais + 1) c *= 2;
    char *q = realloc(b->p, c);
    if (!q) return 0;
    b->p = q; b->cap = c;
    return 1;
}

static void poe(Buf *b, const void *d, size_t n)
{
    if (!cresce(b, n)) return;
    memcpy(b->p + b->n, d, n);
    b->n += n;
    b->p[b->n] = 0;
}

static void poes(Buf *b, const char *s) { poe(b, s, strlen(s)); }

static void poef(Buf *b, const char *fmt, ...)
{
    char tmp[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (n > 0) poe(b, tmp, (size_t)n < sizeof tmp ? (size_t)n : sizeof tmp - 1);
}

static void poe_json(Buf *b, const char *s)    /* string JSON com aspas; UTF-8 passa direto */
{
    poes(b, "\"");
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { char e[2] = {'\\', (char)c}; poe(b, e, 2); }
        else if (c == '\n') poes(b, "\\n");
        else if (c == '\t') poes(b, "  ");
        else if (c < 0x20) continue;
        else poe(b, s, 1);
    }
    poes(b, "\"");
}

static void monta_json(Buf *b, const Msg *m)
{
    SYSTEMTIME t;
    GetSystemTime(&t);
    poes(b, "{");
    if (m->mencao[0]) {
        poef(b, "\"content\":\"<@%s>\",\"allowed_mentions\":{\"users\":[\"%s\"]},", m->mencao, m->mencao);
    } else {
        poes(b, "\"allowed_mentions\":{\"parse\":[]},");
    }
    poes(b, "\"username\":\"Colmeia\",\"embeds\":[{");
    SYSTEMTIME l;
    GetLocalTime(&l);
    static const char *TITULO[] = {NULL, "Relatório", "Atualização", "Início"};
    if (m->relatorio >= 1 && m->relatorio <= 3)
        poef(b, "\"title\":\"[%02d:%02d] %s\",", l.wHour, l.wMinute, TITULO[m->relatorio]);
    poes(b, "\"description\":");
    poe_json(b, m->texto);
    poef(b, ",\"color\":%d", m->relatorio ? COR_RELATORIO : COR[limita(m->tipo, 0, WH_CRITICO)]);
    poef(b, ",\"timestamp\":\"%04d-%02d-%02dT%02d:%02d:%02d.000Z\"",
         t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    if (m->print.px || m->anexo) poes(b, ",\"image\":{\"url\":\"attachment://tela.png\"}");
    poes(b, "}]}");
}

/* ------------------------------------------------ PNG (GDI+) */

static int gdi_inicia(void)
{
    static int gdi_ok;
    if (!gdi_ok) {
        ULONG_PTR tok;
        GdiplusStartupInput gin = {1, NULL, FALSE, FALSE};
        gdi_ok = GdiplusStartup(&tok, &gin, NULL) == Ok;
    }
    return gdi_ok;
}

static int png_bmp(GpBitmap *bmp, Buf *out);

static int png(const Img *im, Buf *out)
{
    if (!gdi_inicia()) return 0;
    GpBitmap *bmp = NULL;
    if (GdipCreateBitmapFromScan0(im->w, im->h, im->w * 4, PixelFormat32bppRGB, (BYTE *)im->px, &bmp) != Ok)
        return 0;
    int ok = png_bmp(bmp, out);
    GdipDisposeImage((GpImage *)bmp);
    return ok;
}

static int png_bmp(GpBitmap *bmp, Buf *out)
{
    IStream *st = NULL;
    int ok = 0;
    if (CreateStreamOnHGlobal(NULL, TRUE, &st) == S_OK) {
        static const CLSID PNG = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
        if (GdipSaveImageToStream((GpImage *)bmp, st, &PNG, NULL) == Ok) {
            HGLOBAL hg;
            STATSTG est;
            if (GetHGlobalFromStream(st, &hg) == S_OK && st->lpVtbl->Stat(st, &est, STATFLAG_NONAME) == S_OK) {
                void *p = GlobalLock(hg);
                if (p) {
                    poe(out, p, (size_t)est.cbSize.QuadPart);
                    GlobalUnlock(hg);
                    ok = out->n > 0;
                }
            }
        }
        st->lpVtbl->Release(st);
    }
    return ok;
}

/* ------------------------------------------------ Honey e Pollen (OCR do RECONHECIMENTO) */

static void fmt_num(char *s, size_t n, long long v)    /* 1234567 -> "1.234.567" */
{
    char t[32], r[48];
    snprintf(t, sizeof t, "%lld", v < 0 ? -v : v);
    size_t len = strlen(t), k = 0;
    if (v < 0) r[k++] = '-';
    for (size_t i = 0; i < len; i++) {
        if (i && (len - i) % 3 == 0) r[k++] = '.';
        r[k++] = t[i];
    }
    r[k] = 0;
    snprintf(s, n, "%s", r);
}

/* uma captura só do cliente: honey (-1 = não leu) e pollen atual/máximo (-1 = não leu) */
static void le_hud(long long *honey, long long *pa, long long *pm)
{
    *honey = *pa = *pm = -1;
    RECT r;
    Img img;
    if (!rbx_cliente(&r) || !tela_capturar(&img, 0, 0, r.right - r.left, r.bottom - r.top)) return;
    long long h, a, m;
    if (ocr_honey_img(&img, cfg.offset_y, &h)) *honey = h;
    if (ocr_pollen_img(&img, cfg.offset_y, &a, &m, NULL, 0) && m > 0) { *pa = a; *pm = m; }
    img_liberar(&img);
}

static void linha_hud(char *s, size_t n, long long honey, long long pa, long long pm)
{
    char h[48] = "?", a[48], m[48];
    if (honey >= 0) fmt_num(h, sizeof h, honey);
    if (pm > 0) {
        fmt_num(a, sizeof a, pa);
        fmt_num(m, sizeof m, pm);
        snprintf(s, n, "Honey: **%s** · Pollen: %s/%s (%lld%%)", h, a, m, pa * 100 / pm);
    } else {
        snprintf(s, n, "Honey: **%s** · Pollen: ?", h);
    }
}

/* ------------------------------------------------ HTTP */

/* POST; devolve o status HTTP (0 = não conectou) */
static int post(const char *url, const char *ctype, const char *corpo, size_t n)
{
    const char *host, *cam = separa(url, &host);
    if (!cam) return 0;
    wchar_t whost[64], wcam[300], cab[200];
    MultiByteToWideChar(CP_ACP, 0, host, -1, whost, 64);
    MultiByteToWideChar(CP_ACP, 0, cam, -1, wcam, 300);
    _snwprintf(cab, 200, L"Content-Type: %hs\r\n", ctype);
    cab[199] = 0;

    int status = 0;
    HINTERNET s = WinHttpOpen(L"Colmeia/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return 0;
    WinHttpSetTimeouts(s, 5000, 10000, 20000, 20000);
    HINTERNET c = WinHttpConnect(s, whost, INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, L"POST", wcam, NULL, WINHTTP_NO_REFERER,
                                         WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : NULL;
    if (r && WinHttpSendRequest(r, cab, (DWORD)-1, (LPVOID)corpo, (DWORD)n, (DWORD)n, 0) &&
        WinHttpReceiveResponse(r, NULL)) {
        DWORD cod = 0, tam = sizeof cod;
        if (WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &cod, &tam, WINHTTP_NO_HEADER_INDEX))
            status = (int)cod;
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    return status;
}

static void envia(Msg *m)
{
    if (m->hud) {                         /* lido na hora do envio (a fila quase sempre está vazia) */
        long long h, pa, pm;
        char l[200];
        le_hud(&h, &pa, &pm);
        if (h >= 0 || pm > 0) {
            linha_hud(l, sizeof l, h, pa, pm);
            size_t k = strlen(m->texto);
            snprintf(m->texto + k, sizeof m->texto - k, "\n%s", l);
        }
    }
    Buf json = {0}, corpo = {0}, img = {0};
    monta_json(&json, m);
    const char *ctype = "application/json";
    const char *dados = json.p;
    size_t n = json.n;
    if (m->anexo) poe(&img, m->anexo, m->nanexo);
    if ((m->anexo && img.n) || (m->print.px && png(&m->print, &img))) {
        poes(&corpo, "--" BORDA "\r\nContent-Disposition: form-data; name=\"payload_json\"\r\n"
                     "Content-Type: application/json\r\n\r\n");
        poe(&corpo, json.p, json.n);
        poes(&corpo, "\r\n--" BORDA "\r\nContent-Disposition: form-data; name=\"files[0]\"; filename=\"tela.png\"\r\n"
                     "Content-Type: image/png\r\n\r\n");
        poe(&corpo, img.p, img.n);
        poes(&corpo, "\r\n--" BORDA "--\r\n");
        ctype = "multipart/form-data; boundary=" BORDA;
        dados = corpo.p;
        n = corpo.n;
    } else if (m->print.px) {
        /* PNG falhou: manda só o texto (o JSON foi montado com a imagem; refaz) */
        img_liberar(&m->print);
        m->print.px = NULL;
        json.n = 0;
        monta_json(&json, m);
        dados = json.p;
        n = json.n;
    }
    int st = dados ? post(m->url, ctype, dados, n) : 0;
    if (st == 429) {                        /* limite do Discord: espera e tenta uma vez */
        Sleep(2500);
        st = post(m->url, ctype, dados, n);
    }
    static DWORD ult_erro;
    if (st >= 200 && st < 300) {
        if (m->teste) LOG("Webhook: mensagem de teste enviada (HTTP %d).", st);
    } else if (m->teste || GetTickCount() - ult_erro > 60000) {
        ult_erro = GetTickCount();
        if (!st) LOG("Webhook: não consegui conectar no Discord.");
        else if (st == 401 || st == 404) LOG("Webhook: o Discord não achou esse webhook (HTTP %d); confira a URL.", st);
        else LOG("Webhook: o Discord recusou (HTTP %d).", st);
    }
    free(json.p); free(corpo.p); free(img.p);
}

/* ------------------------------------------------ fila */

static void solta_msg(Msg *m)
{
    if (!m) return;
    if (m->print.px) img_liberar(&m->print);
    free(m->anexo);
    free(m);
}

static Msg *tira(void)
{
    EnterCriticalSection(&trava);
    Msg *m = NULL;
    if (nfila) {
        m = fila[0];
        memmove(fila, fila + 1, sizeof fila[0] * (size_t)--nfila);
    }
    LeaveCriticalSection(&trava);
    return m;
}

static int categoria_ligada(const Webhook *w, int tipo)
{
    switch (tipo) {
    case WH_STATUS: case WH_COLETA: case WH_CONVERTE: return w->status;
    case WH_SUCESSO: case WH_PLANTER: case WH_CACA:   return w->coletaveis;
    default:                                          return w->erros;
    }
}

static void tira_print(Img *im)
{
    RECT r;
    im->px = NULL;
    if (!rbx_cliente(&r) || !tela_capturar(im, 0, 0, r.right - r.left, r.bottom - r.top)) im->px = NULL;
}

static void poe_na_fila(Msg *m);

static int avisou_url;

static void enfileira(const Webhook *w, int tipo, int print, int teste, int relatorio, const char *texto)
{
    if (g_seco || !w->url[0]) return;              /* simulação ou URL vazia: nada */
    if (!webhook_url_valida(w->url)) {
        if (!avisou_url || teste)
            LOG("Webhook: URL inválida (precisa começar com " PREFIXO1 "); nada foi enviado.");
        avisou_url = 1;
        return;
    }
    avisou_url = 0;
    webhook_iniciar();                             /* print/relatório periódicos precisam da thread */
    if (!teste && !relatorio && !categoria_ligada(w, tipo)) return;
    Msg *m = calloc(1, sizeof *m);
    if (!m) return;
    m->tipo = tipo;
    m->teste = teste;
    m->relatorio = relatorio;
    /* eventos do ciclo (voltou do campo, converteu, pegou...) levam Honey/Pollen */
    m->hud = !teste && !relatorio && tipo <= WH_SUCESSO;
    snprintf(m->texto, sizeof m->texto, "%s", texto);
    snprintf(m->url, sizeof m->url, "%s", w->url);
    if (tipo == WH_CRITICO && w->mencionar && strlen(w->mencao_id) >= 15)
        snprintf(m->mencao, sizeof m->mencao, "%s", w->mencao_id);
    if (print) tira_print(&m->print);
    poe_na_fila(m);
}

/* ------------------------------------------------ thread: envio + estatística */

static double est_coletando, est_convertendo, est_total, est_ref = -1;
static long long honey_ini = -1, honey_agora = -1;
static int ciclo_ini;

static void duracao(char *s, size_t n, double ms)
{
    long t = (long)(ms / 1000);
    snprintf(s, n, "%ldh%02ldm", t / 3600, (t / 60) % 60);
}

static void relatorio(const Webhook *w, int final)
{
    char tot[16], col[16], conv[16], txt[800];
    duracao(tot, sizeof tot, est_total);
    duracao(col, sizeof col, est_coletando);
    duracao(conv, sizeof conv, est_convertendo);
    int viagens = g_ciclo - ciclo_ini;
    long long h;
    if (ocr_honey(&h)) honey_agora = h;
    int n = snprintf(txt, sizeof txt, "%s\nRodando: **%s**\nColetando: %s (%.0f%%)\nConvertendo: %s (%.0f%%)\nViagens: %d",
                     final ? "Macro parado — resumo da sessão" : "Estatística da sessão",
                     tot, col, est_total > 0 ? est_coletando * 100 / est_total : 0,
                     conv, est_total > 0 ? est_convertendo * 100 / est_total : 0, viagens);
    if (honey_ini >= 0 && honey_agora >= 0 && n > 0 && (size_t)n < sizeof txt) {
        char ag[48], gh[48], ph[48];
        double horas = est_total / 3600000.0;
        fmt_num(ag, sizeof ag, honey_agora);
        fmt_num(gh, sizeof gh, honey_agora - honey_ini);
        fmt_num(ph, sizeof ph, horas > 0.01 ? (long long)((honey_agora - honey_ini) / horas) : 0);
        snprintf(txt + n, sizeof txt - n, "\nHoney: %s (+%s)\nHoney/hora: %s", ag, gh, ph);
    } else if (n > 0 && (size_t)n < sizeof txt) {
        snprintf(txt + n, sizeof txt - n, "\nHoney: não consegui ler na tela");
    }
    enfileira(w, WH_STATUS, 0, 0, 1, txt);
}

/* status periódico: Honey, Pollen, ganho, honey/hora, campo e fase (+ print) */
static void atualizacao(const Webhook *w)
{
    long long h, pa, pm;
    le_hud(&h, &pa, &pm);
    if (h >= 0) {
        honey_agora = h;
        if (honey_ini < 0) honey_ini = h;
    }
    char hud[200], txt[700], dur[16];
    linha_hud(hud, sizeof hud, h, pa, pm);
    duracao(dur, sizeof dur, est_total);
    const char *campo = cfg.ncampos > 0 ? cfg.campos[g_viagem_idx % cfg.ncampos].campo : "?";
    const char *f = g_fase;
    int n = snprintf(txt, sizeof txt, "%s\nCampo: **%s** · Fase: %s\nRodando: %s · Viagens: %d",
                     hud, campo, f ? f : "?", dur, g_ciclo - ciclo_ini);
    if (honey_ini >= 0 && honey_agora >= 0 && n > 0 && (size_t)n < sizeof txt) {
        char gh[48], ph[48];
        double horas = est_total / 3600000.0;
        fmt_num(gh, sizeof gh, honey_agora - honey_ini);
        fmt_num(ph, sizeof ph, horas > 0.01 ? (long long)((honey_agora - honey_ini) / horas) : 0);
        snprintf(txt + n, sizeof txt - n, "\nGanho: +%s · Honey/hora: %s", gh, ph);
    }
    enfileira(w, WH_STATUS, w->print_eventos, 0, 2, txt);
}

/* ------------------------------------------------ relatório em imagem (StatMonitor do Natro) */

#define AMOSTRAS 360                       /* última hora, uma a cada 10 s */
static float amo_pct[AMOSTRAS];            /* mochila % (-1 = não leu) */
static signed char amo_fase[AMOSTRAS];     /* 0 outros, 1 coletando, 2 convertendo */
static int amo_n, amo_i;
static long long honey_min[60];            /* honey no fim de cada minuto (-1 = não leu) */
static int hmin_n, hmin_i;
static volatile LONG contador[ST_N];

void webhook_conta(int st)
{
    if (st >= 0 && st < ST_N && !g_seco) InterlockedIncrement(&contador[st]);
}

static void zera_amostras(void)
{
    amo_n = amo_i = hmin_n = hmin_i = 0;
    for (int i = 0; i < ST_N; i++) InterlockedExchange(&contador[i], 0);
}

static void amostra(int pct, int fase)
{
    amo_pct[amo_i] = (float)pct;
    amo_fase[amo_i] = (signed char)fase;
    amo_i = (amo_i + 1) % AMOSTRAS;
    if (amo_n < AMOSTRAS) amo_n++;
}

static void amostra_honey(long long h)
{
    honey_min[hmin_i] = h;
    hmin_i = (hmin_i + 1) % 60;
    if (hmin_n < 60) hmin_n++;
}

/* k-ésima amostra mais antiga (0 = a mais velha) */
static int amo_idx(int k)  { return (amo_i - amo_n + k + AMOSTRAS) % AMOSTRAS; }
static int hmin_idx(int k) { return (hmin_i - hmin_n + k + 60) % 60; }

/* -- desenho */

typedef struct { GpGraphics *g; GpFontFamily *fam; } Tela;

static void ret(Tela *t, float x, float y, float w, float h, ARGB cor)
{
    GpSolidFill *b;
    GdipCreateSolidFill(cor, &b);
    GdipFillRectangle(t->g, (GpBrush *)b, x, y, w, h);
    GdipDeleteBrush((GpBrush *)b);
}

static void ret_redondo(Tela *t, float x, float y, float w, float h, float r, ARGB cor)
{
    GpPath *p;
    GpSolidFill *b;
    GdipCreatePath(FillModeAlternate, &p);
    GdipAddPathArc(p, x, y, 2 * r, 2 * r, 180, 90);
    GdipAddPathArc(p, x + w - 2 * r, y, 2 * r, 2 * r, 270, 90);
    GdipAddPathArc(p, x + w - 2 * r, y + h - 2 * r, 2 * r, 2 * r, 0, 90);
    GdipAddPathArc(p, x, y + h - 2 * r, 2 * r, 2 * r, 90, 90);
    GdipClosePathFigure(p);
    GdipCreateSolidFill(cor, &b);
    GdipFillPath(t->g, (GpBrush *)b, p);
    GdipDeleteBrush((GpBrush *)b);
    GdipDeletePath(p);
}

static void linha(Tela *t, float x1, float y1, float x2, float y2, float larg, ARGB cor)
{
    GpPen *p;
    GdipCreatePen1(cor, larg, UnitPixel, &p);
    GdipDrawLine(t->g, p, x1, y1, x2, y2);
    GdipDeletePen(p);
}

/* texto UTF-8; alin: 0 esquerda, 1 centro, 2 direita */
static void escreve(Tela *t, const char *s, float x, float y, float w, float h, float tam, int negrito,
                    ARGB cor, int alin)
{
    wchar_t ws[256];
    MultiByteToWideChar(CP_UTF8, 0, s, -1, ws, 256);
    ws[255] = 0;
    GpFont *f;
    GpStringFormat *sf;
    GpSolidFill *b;
    GdipCreateFont(t->fam, tam, negrito ? FontStyleBold : FontStyleRegular, UnitPixel, &f);
    GdipCreateStringFormat(0, LANG_NEUTRAL, &sf);
    GdipSetStringFormatAlign(sf, alin == 1 ? StringAlignmentCenter : alin == 2 ? StringAlignmentFar : StringAlignmentNear);
    GdipSetStringFormatLineAlign(sf, StringAlignmentCenter);
    GdipCreateSolidFill(cor, &b);
    RectF r = {x, y, w, h};
    GdipDrawString(t->g, ws, -1, f, &r, sf, (GpBrush *)b);
    GdipDeleteBrush((GpBrush *)b);
    GdipDeleteStringFormat(sf);
    GdipDeleteFont(f);
}

#define C_FUNDO   0xFF1E1F22
#define C_PAINEL  0xFF2B2D31
#define C_TITULO  0xFFB5BAC1
#define C_TEXTO   0xFFF2F3F5
#define C_FRACO   0xFF80848E
#define C_GRADE   0xFF3F4147
#define C_HONEY   0xFFF2B33D
#define C_POLLEN  0xFF4FC3F7
#define C_COLETA  0x5534A853
#define C_CONVERT 0x66E8A33D

static void painel(Tela *t, float x, float y, float w, float h, const char *titulo)
{
    ret_redondo(t, x, y, w, h, 14, C_PAINEL);
    escreve(t, titulo, x + 22, y + 10, w - 44, 40, 24, 1, C_TITULO, 0);
}

static void par(Tela *t, float x, float y, float w, const char *rotulo, const char *valor, ARGB cor)
{
    escreve(t, rotulo, x, y, w, 40, 24, 0, C_FRACO, 0);
    escreve(t, valor, x, y, w, 40, 26, 1, cor, 2);
}

/* desenha o relatório (1600x1000) e devolve o PNG em out */
static int desenha_relatorio(Buf *out)
{
    if (!gdi_inicia()) return 0;
    const int W = 1600, H = 1000;
    GpBitmap *bmp = NULL;
    if (GdipCreateBitmapFromScan0(W, H, 0, PixelFormat32bppARGB, NULL, &bmp) != Ok) return 0;
    Tela t = {0};
    GdipGetImageGraphicsContext((GpImage *)bmp, &t.g);
    if (GdipCreateFontFamilyFromName(L"Segoe UI", NULL, &t.fam) != Ok)
        GdipGetGenericFontFamilySansSerif(&t.fam);
    GdipSetSmoothingMode(t.g, SmoothingModeAntiAlias);
    GdipSetTextRenderingHint(t.g, TextRenderingHintAntiAlias);
    GdipGraphicsClear(t.g, C_FUNDO);

    char s[160], a[48], b[48];
    SYSTEMTIME l;
    GetLocalTime(&l);

    /* cabeçalho */
    escreve(&t, "COLMEIA", 30, 18, 400, 60, 44, 1, C_HONEY, 0);
    escreve(&t, "relatório da sessão", 250, 24, 500, 56, 30, 0, C_TITULO, 0);
    snprintf(s, sizeof s, "%02d/%02d/%04d  %02d:%02d", l.wDay, l.wMonth, l.wYear, l.wHour, l.wMinute);
    escreve(&t, s, W - 530, 18, 500, 60, 30, 1, C_TEXTO, 2);

    /* ---- gráfico 1: honey por minuto (última hora) */
    float gx = 30, gy = 100, gw = 1020, gh = 430;
    painel(&t, gx, gy, gw, gh, "HONEY POR MINUTO — ÚLTIMA HORA");
    float ax = gx + 110, ay = gy + 70, aw = gw - 140, ah = gh - 120;
    long long dif[60];
    int nd = 0;
    long long maxd = 0;
    for (int k = 1; k < hmin_n; k++) {
        long long h0 = honey_min[hmin_idx(k - 1)], h1 = honey_min[hmin_idx(k)];
        dif[nd] = (h0 >= 0 && h1 >= 0 && h1 >= h0) ? h1 - h0 : -1;
        if (dif[nd] > maxd) maxd = dif[nd];
        nd++;
    }
    for (int q = 0; q <= 4; q++) {
        float yy = ay + ah - ah * q / 4;
        linha(&t, ax, yy, ax + aw, yy, 1, C_GRADE);
        if (maxd <= 0) continue;                       /* sem dados: sem números no eixo */
        fmt_num(a, sizeof a, maxd * q / 4);
        escreve(&t, a, gx + 5, yy - 18, 100, 36, 18, 0, C_FRACO, 2);
    }
    if (nd == 0) escreve(&t, "juntando dados (1 ponto por minuto)...", ax, ay, aw, ah, 26, 0, C_FRACO, 1);
    for (int k = 0; k < nd; k++) {
        float bw = aw / 59.0f;
        if (dif[k] < 0 || maxd <= 0) continue;
        float bh = (float)((double)ah * dif[k] / maxd);
        ret(&t, ax + k * bw + 2, ay + ah - bh, bw - 4 > 1 ? bw - 4 : 1, bh, C_HONEY);
    }
    escreve(&t, "-60 min", ax, ay + ah + 4, 200, 30, 18, 0, C_FRACO, 0);
    escreve(&t, "agora", ax + aw - 200, ay + ah + 4, 200, 30, 18, 0, C_FRACO, 2);

    /* ---- gráfico 2: mochila (última hora) + fase */
    gy = 550; gh = 420;
    painel(&t, gx, gy, gw, gh, "MOCHILA — ÚLTIMA HORA");
    escreve(&t, "coletando", gx + gw - 360, gy + 10, 160, 40, 20, 1, 0xFF34A853, 2);
    escreve(&t, "convertendo", gx + gw - 190, gy + 10, 160, 40, 20, 1, 0xFFE8A33D, 2);
    ay = gy + 70; ah = gh - 120;
    for (int q = 0; q <= 4; q++) {
        float yy = ay + ah - ah * q / 4;
        linha(&t, ax, yy, ax + aw, yy, 1, C_GRADE);
        snprintf(a, sizeof a, "%d%%", q * 25);
        escreve(&t, a, gx + 5, yy - 18, 100, 36, 18, 0, C_FRACO, 2);
    }
    float px = aw / (AMOSTRAS - 1);
    for (int k = 0; k < amo_n; ) {                    /* faixas da fase atrás da linha (trechos inteiros) */
        int f = amo_fase[amo_idx(k)], fim = k + 1;
        while (fim < amo_n && amo_fase[amo_idx(fim)] == f) fim++;
        float x0 = ax + (AMOSTRAS - amo_n + k) * px, x1 = ax + (AMOSTRAS - amo_n + fim - 1) * px;
        if (f == 1) ret(&t, x0, ay, x1 - x0 + px, ah, C_COLETA);
        if (f == 2) ret(&t, x0, ay, x1 - x0 + px, ah, C_CONVERT);
        k = fim;
    }
    if (amo_n < 2) escreve(&t, "juntando dados (1 ponto a cada 10 s)...", ax, ay, aw, ah, 26, 0, C_FRACO, 1);
    {
        GpPointF pts[AMOSTRAS];
        int np = 0;
        GpPen *p;
        GdipCreatePen1(C_POLLEN, 3, UnitPixel, &p);
        for (int k = 0; k < amo_n; k++) {
            int i = amo_idx(k);
            float x0 = ax + (AMOSTRAS - amo_n + k) * px;
            if (amo_pct[i] < 0) {                    /* buraco: fecha o trecho */
                if (np > 1) GdipDrawLines(t.g, p, pts, np);
                np = 0;
                continue;
            }
            pts[np++] = (GpPointF){x0, ay + ah - ah * amo_pct[i] / 100.0f};
        }
        if (np > 1) GdipDrawLines(t.g, p, pts, np);
        GdipDeletePen(p);
    }
    escreve(&t, "-60 min", ax, ay + ah + 4, 200, 30, 18, 0, C_FRACO, 0);
    escreve(&t, "agora", ax + aw - 200, ay + ah + 4, 200, 30, 18, 0, C_FRACO, 2);

    /* ---- coluna da direita */
    float rx = 1070, rw = 500, ix = rx + 22, iw = rw - 44;
    double horas = est_total / 3600000.0;
    long long ganho = (honey_ini >= 0 && honey_agora >= 0) ? honey_agora - honey_ini : -1;

    painel(&t, rx, 100, rw, 170, "ÚLTIMA HORA");
    long long ult_h = -1;
    for (int k = 0; k < hmin_n; k++) {               /* honey mais antigo da última hora */
        long long h0 = honey_min[hmin_idx(k)];
        if (h0 >= 0 && honey_agora >= 0) { ult_h = honey_agora - h0; break; }
    }
    if (ult_h >= 0) fmt_num(a, sizeof a, ult_h); else snprintf(a, sizeof a, "—");
    par(&t, ix, 160, iw, "Honey ganho", a, C_HONEY);
    if (ganho >= 0 && horas > 0.01) fmt_num(b, sizeof b, (long long)(ganho / horas)); else snprintf(b, sizeof b, "—");
    par(&t, ix, 205, iw, "Média por hora", b, C_TEXTO);

    painel(&t, rx, 290, rw, 270, "SESSÃO");
    if (honey_agora >= 0) fmt_num(a, sizeof a, honey_agora); else snprintf(a, sizeof a, "—");
    par(&t, ix, 350, iw, "Honey atual", a, C_HONEY);
    if (ganho >= 0) { fmt_num(b, sizeof b, ganho); snprintf(s, sizeof s, "+%s", b); } else snprintf(s, sizeof s, "—");
    par(&t, ix, 392, iw, "Ganho na sessão", s, C_TEXTO);
    duracao(a, sizeof a, est_total);
    par(&t, ix, 434, iw, "Tempo", a, C_TEXTO);
    snprintf(a, sizeof a, "%d", g_ciclo - ciclo_ini);
    par(&t, ix, 476, iw, "Viagens", a, C_TEXTO);
    snprintf(a, sizeof a, "%.0f%% / %.0f%%", est_total > 0 ? est_coletando * 100 / est_total : 0,
             est_total > 0 ? est_convertendo * 100 / est_total : 0);
    par(&t, ix, 518, iw, "Coletando / convertendo", a, C_TEXTO);

    painel(&t, rx, 580, rw, 180, "PLANTERS");
    for (int v = 0; v < EXTRAS_PLANTERS; v++) {
        char campo[32];
        long long falta;
        const PlanterVaga *pv = &cfg.extras.planter[v];
        if (!pv->slot || !pv->campo[0]) snprintf(s, sizeof s, "desligada");
        else if (extras_planter_estado(v, campo, sizeof campo, &falta))
            snprintf(s, sizeof s, "%s — %s", campo, falta > 0 ? (duracao(a, sizeof a, falta * 1000.0), a) : "pronto");
        else snprintf(s, sizeof s, "%s — vazia", pv->campo);
        snprintf(b, sizeof b, "Vaga %d", v + 1);
        par(&t, ix, 636 + v * 38, iw, b, s, C_TEXTO);
    }

    painel(&t, rx, 780, rw, 190, "ESTATÍSTICAS");
    /* esquerda: coletáveis, caças, bosses; direita: planters colhidos, conversões */
    static const int ORDEM[] = {ST_COLETAVEIS, ST_CACAS, ST_BOSSES, ST_PLANTERS, ST_CONVERSOES};
    static const char *NOME_ST[] = {"Coletáveis", "Caças", "Bosses", "Planters", "Conversões"};
    for (int k = 0; k < 5; k++) {
        float yy = 836 + (k % 3) * 40, xx = k < 3 ? ix : ix + iw / 2 + 20;
        snprintf(a, sizeof a, "%ld", contador[ORDEM[k]]);
        par(&t, xx, yy, iw / 2 - 20, NOME_ST[k], a, C_TEXTO);
    }

    GdipDeleteFontFamily(t.fam);
    GdipDeleteGraphics(t.g);
    int ok = png_bmp(bmp, out);
    GdipDisposeImage((GpImage *)bmp);
    return ok;
}

/* relatório em imagem + resumo em texto */
static void relatorio_img(const Webhook *w)
{
    Buf png_rel = {0};
    if (!desenha_relatorio(&png_rel)) { free(png_rel.p); relatorio(w, 0); return; }
    char txt[300], a[48];
    if (honey_agora >= 0) fmt_num(a, sizeof a, honey_agora); else snprintf(a, sizeof a, "?");
    snprintf(txt, sizeof txt, "Honey: **%s** · Viagens: %d", a, g_ciclo - ciclo_ini);
    if (g_seco || !w->url[0] || !webhook_url_valida(w->url)) { free(png_rel.p); return; }
    Msg *m = calloc(1, sizeof *m);
    if (!m) { free(png_rel.p); return; }
    m->tipo = WH_STATUS;
    m->relatorio = 1;
    snprintf(m->texto, sizeof m->texto, "%s", txt);
    snprintf(m->url, sizeof m->url, "%s", w->url);
    m->anexo = (unsigned char *)png_rel.p;
    m->nanexo = png_rel.n;
    poe_na_fila(m);
}

/* relatório de início (o "Startup Report" do StatMonitor) */
static void relatorio_inicio(const Webhook *w)
{
    char txt[1500], a[48];
    int n = snprintf(txt, sizeof txt, "Hive: **%d** · Abelhas: **%d** · Movespeed: **%.1f**\nCampos:", cfg.hive,
                     cfg.hive_slots, cfg.velocidade);
    for (int i = 0; i < cfg.ncampos && n > 0 && (size_t)n < sizeof txt; i++)
        n += snprintf(txt + n, sizeof txt - n, "%s **%s** (%s)", i ? "," : "", cfg.campos[i].campo, cfg.campos[i].padrao);
    const Extras *e = &cfg.extras;
    int nt = 0;
    for (int i = 0; i < EX_NTAREFAS; i++) nt += e->tarefa[i] != 0;
    int np = 0;
    for (int v = 0; v < EXTRAS_PLANTERS; v++) np += e->planter[v].slot && e->planter[v].campo[0];
    int nh = 0;
    for (int s = 0; s < EXTRAS_SLOTS; s++) nh += e->hotbar[s].ligado;
    if (n > 0 && (size_t)n < sizeof txt)
        n += snprintf(txt + n, sizeof txt - n, "\nExtras ligados: **%d** · Planters: **%d** · Hotbar: **%d** slot(s)", nt, np, nh);
    long long h;
    if (ocr_honey(&h) && n > 0 && (size_t)n < sizeof txt) {
        fmt_num(a, sizeof a, h);
        n += snprintf(txt + n, sizeof txt - n, "\nHoney agora: **%s**", a);
    }
    if (n > 0 && (size_t)n < sizeof txt && w->relatorio_min > 0)
        snprintf(txt + n, sizeof txt - n, "\nRelatórios a cada **%d min**%s.", w->relatorio_min,
                 w->relatorio_imagem ? " (com gráficos)" : "");
    enfileira(w, WH_STATUS, 0, 0, 3, txt);
}

static DWORD WINAPI trabalha(LPVOID a)
{
    (void)a;
    double ult = agora_ms(), prox_print = 0, prox_rel = 0, prox_honey = 0, prox_atu = 0;
    double prox_amo = 0, prox_min = 0;
    int rodava = 0, convertia = 0;
    for (;;) {
        WaitForSingleObject(acorda, 1000);
        Msg *m;
        while ((m = tira())) {
            envia(m);
            solta_msg(m);
            Sleep(400);                    /* o Discord limita ~5 por 2 s */
        }

        double t = agora_ms(), dt = t - ult;
        ult = t;
        const Webhook *w = &cfg.extras.webhook;
        int roda = macro_rodando();
        if (roda) {
            if (est_ref != g_inicio_ms) {  /* começou outra execução */
                est_ref = g_inicio_ms;
                est_coletando = est_convertendo = est_total = 0;
                honey_ini = honey_agora = -1;
                ciclo_ini = g_ciclo;
                prox_print = t + w->print_min * 60000.0;
                prox_rel = t + w->relatorio_min * 60000.0;
                prox_atu = t + 60000;      /* 1ª atualização 1 min depois de iniciar */
                prox_honey = t + 5000;
                prox_amo = t + 3000;
                prox_min = t + 60000;
                convertia = 0;
                zera_amostras();
                if (w->inicio && webhook_url_valida(w->url)) relatorio_inicio(w);
            }
            const char *f = g_fase;
            int fase = f && strstr(f, "Coletando") ? 1 : f && strstr(f, "Convert") ? 2 : 0;
            est_total += dt;
            if (fase == 1) est_coletando += dt;
            else if (fase == 2) est_convertendo += dt;
            if (convertia && fase != 2) webhook_conta(ST_CONVERSOES);
            convertia = fase == 2;
            /* amostras do gráfico: a cada 10 s (mochila + fase) e a cada minuto (honey) */
            int quer_grafico = w->relatorio_min > 0 && w->relatorio_imagem && webhook_url_valida(w->url);
            if (quer_grafico && t >= prox_amo) {
                prox_amo = t + 10000;
                long long h, pa, pm;
                le_hud(&h, &pa, &pm);
                if (h >= 0) {
                    honey_agora = h;
                    if (honey_ini < 0) honey_ini = h;
                }
                amostra(pm > 0 ? (int)(pa * 100 / pm) : -1, fase);
            }
            if (quer_grafico && t >= prox_min) {
                prox_min = t + 60000;
                amostra_honey(honey_agora);
            }
            if (w->atualizacao_min > 0 && t >= prox_atu) {
                prox_atu = t + w->atualizacao_min * 60000.0;
                atualizacao(w);
            }
            if (honey_ini < 0 && w->url[0] && (w->relatorio_min > 0 || w->atualizacao_min > 0) && t >= prox_honey) {
                long long h;
                if (ocr_honey(&h)) honey_ini = honey_agora = h;
                prox_honey = t + 30000;
            }
            if (w->print_min > 0 && t >= prox_print) {
                prox_print = t + w->print_min * 60000.0;
                char s[120];
                snprintf(s, sizeof s, "Print da tela (%s)", f ? f : "?");
                enfileira(w, WH_STATUS, 1, 0, 0, s);
            }
            if (w->relatorio_min > 0 && t >= prox_rel) {
                prox_rel = t + w->relatorio_min * 60000.0;
                if (w->relatorio_imagem) relatorio_img(w);
                else relatorio(w, 0);
            }
        } else if (rodava && w->relatorio_min > 0 && est_total > 60000) {
            relatorio(w, 1);               /* parou: resumo final */
        }
        rodava = roda;
    }
    return 0;
}

static BOOL CALLBACK inicia(PINIT_ONCE o, PVOID p, PVOID *c)
{
    (void)o; (void)p; (void)c;
    InitializeCriticalSection(&trava);
    acorda = CreateEventA(NULL, FALSE, FALSE, NULL);
    HANDLE th = CreateThread(NULL, 0, trabalha, NULL, 0, NULL);
    if (th) CloseHandle(th);
    return TRUE;
}

void webhook_iniciar(void)
{
    const Webhook *w = &cfg.extras.webhook;
    if (g_seco || !webhook_url_valida(w->url)) return;   /* URL vazia/errada: nem sobe */
    InitOnceExecuteOnce(&uma_vez, inicia, NULL, NULL);
}

static void poe_na_fila(Msg *m)
{
    InitOnceExecuteOnce(&uma_vez, inicia, NULL, NULL);
    EnterCriticalSection(&trava);
    if (nfila == FILA_MAX) {               /* cheia: descarta a mais velha */
        solta_msg(fila[0]);
        memmove(fila, fila + 1, sizeof fila[0] * (FILA_MAX - 1));
        nfila--;
    }
    fila[nfila++] = m;
    LeaveCriticalSection(&trava);
    SetEvent(acorda);
}

/* ------------------------------------------------ interface */

void webhook_eventof(int tipo, int com_print, const char *fmt, ...)
{
    const Webhook *w = &cfg.extras.webhook;
    if (g_seco || !w->url[0]) return;
    char txt[1600];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(txt, sizeof txt, fmt, ap);
    va_end(ap);
    enfileira(w, tipo, com_print && w->print_eventos, 0, 0, txt);
}

void webhook_evento(const char *texto, int com_print)
{
    webhook_eventof(WH_STATUS, com_print, "%s", texto ? texto : "");
}

int webhook_testar(const Webhook *w)
{
    if (!w) w = &cfg.extras.webhook;
    if (!w->url[0]) { LOG("Webhook: coloque a URL do webhook antes de testar."); return 0; }
    if (!webhook_url_valida(w->url)) {
        LOG("Webhook: URL inválida (precisa começar com " PREFIXO1 ").");
        return 0;
    }
    LOG("Webhook: enviando mensagem de teste...");
    enfileira(w, WH_SUCESSO, 1, 1, 0,
              "Teste da Colmeia: o webhook está funcionando. Se tiver um print aqui embaixo, é a tela do Roblox agora.");
    if (w->mencionar && strlen(w->mencao_id) >= 15)
        enfileira(w, WH_CRITICO, 0, 1, 0, "Teste da menção de erro crítico.");
    return 1;
}
