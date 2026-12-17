/* Janela do Roblox e captura (GDI, só leitura de pixels).
 * Captura: PrintWindow(PW_CLIENTONLY | PW_RENDERFULLCONTENT) pega o conteúdo da janela
 * do Roblox mesmo com outra janela por cima (a da Colmeia, por exemplo). Se ele vier
 * preto, cai no BitBlt da tela (aí o Roblox precisa estar visível, sem nada na frente).
 * O método é escolhido uma vez por janela e vai pro log. COLMEIA_CAPTURA=bitblt ou
 * printwindow força um deles. */
#include "colmeia.h"
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#ifndef PW_CLIENTONLY
#define PW_CLIENTONLY 1
#endif
#ifndef PW_RENDERFULLCONTENT
#define PW_RENDERFULLCONTENT 2
#endif

static HWND janela;

static int eh_roblox(HWND h)
{
    if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return 0;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return 0;
    wchar_t nome[MAX_PATH];
    DWORD n = MAX_PATH;
    int ok = 0;
    if (QueryFullProcessImageNameW(p, 0, nome, &n)) {
        const wchar_t *b = wcsrchr(nome, L'\\');
        ok = _wcsicmp(b ? b + 1 : nome, L"RobloxPlayerBeta.exe") == 0;
    }
    CloseHandle(p);
    if (!ok) return 0;
    RECT r;
    return GetClientRect(h, &r) && r.right > 200 && r.bottom > 200;
}

static BOOL CALLBACK enum_cb(HWND h, LPARAM l)
{
    (void)l;
    if (eh_roblox(h)) { janela = h; return FALSE; }
    return TRUE;
}

HWND rbx_janela(void)
{
    if (janela && IsWindow(janela) && eh_roblox(janela)) return janela;
    janela = NULL;
    EnumWindows(enum_cb, 0);
    return janela;
}

int rbx_cliente(RECT *r)
{
    HWND h = rbx_janela();
    if (!h || IsIconic(h)) return 0;
    RECT c;
    if (!GetClientRect(h, &c)) return 0;
    POINT p = {0, 0};
    ClientToScreen(h, &p);
    r->left = p.x; r->top = p.y;
    r->right = p.x + c.right; r->bottom = p.y + c.bottom;
    return 1;
}

int rbx_em_foco(void)
{
    HWND h = rbx_janela();
    return h && GetForegroundWindow() == h;
}

int rbx_ativar(void)
{
    HWND h = rbx_janela();
    if (!h) return 0;
    if (GetForegroundWindow() == h) return 1;
    if (IsIconic(h)) ShowWindow(h, SW_RESTORE);
    /* o Windows só deixa trocar o foco depois de um evento de teclado */
    INPUT in[2];
    ZeroMemory(in, sizeof in);
    in[0].type = in[1].type = INPUT_KEYBOARD;
    in[0].ki.wVk = in[1].ki.wVk = VK_MENU;
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
    SetForegroundWindow(h);
    for (int i = 0; i < 20 && GetForegroundWindow() != h; i++) Sleep(50);
    return GetForegroundWindow() == h;
}

/* BitBlt de um pedaço da tela (coordenadas da tela) pra dst (w*h, 0x00RRGGBB) */
static int bitblt_tela(int sx, int sy, int w, int h, uint32_t *dst)
{
    HDC tela = GetDC(NULL);
    HDC mem = CreateCompatibleDC(tela);
    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;        /* de cima pra baixo */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    HBITMAP bmp = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    int ok = 0;
    if (bmp) {
        HGDIOBJ velho = SelectObject(mem, bmp);
        if (BitBlt(mem, 0, 0, w, h, tela, sx, sy, SRCCOPY)) {
            GdiFlush();
            const uint32_t *src = bits;
            for (size_t i = 0; i < (size_t)w * h; i++) dst[i] = src[i] & 0xFFFFFF;
            ok = 1;
        }
        SelectObject(mem, velho);
        DeleteObject(bmp);
    }
    DeleteDC(mem);
    ReleaseDC(NULL, tela);
    return ok;
}

/* PrintWindow do cliente inteiro (w x h) pra dst; funciona com a janela coberta */
static int printwindow_cliente(HWND hw, int w, int h, uint32_t *dst)
{
    HDC dcj = GetDC(hw);
    if (!dcj) return 0;
    HDC mem = CreateCompatibleDC(dcj);
    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    HBITMAP bmp = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    int ok = 0;
    if (bmp) {
        HGDIOBJ velho = SelectObject(mem, bmp);
        if (PrintWindow(hw, mem, PW_CLIENTONLY | PW_RENDERFULLCONTENT)) {
            GdiFlush();
            const uint32_t *src = bits;
            for (size_t i = 0; i < (size_t)w * h; i++) dst[i] = src[i] & 0xFFFFFF;
            ok = 1;
        }
        SelectObject(mem, velho);
        DeleteObject(bmp);
    }
    DeleteDC(mem);
    ReleaseDC(hw, dcj);
    return ok;
}

/* quadro "vazio": quase tudo preto (o que o PrintWindow devolve quando não consegue) */
static int quase_preto(const uint32_t *px, int w, int h)
{
    size_t n = 0, tot = 0;
    for (size_t i = 0; i < (size_t)w * h; i += 97, tot++) n += (px[i] & 0xF0F0F0) != 0;
    return n * 100 < tot * 2;
}

/* método e cache do último quadro inteiro (várias leituras seguidas usam o mesmo) */
#define CAP_PRINTWINDOW 1
#define CAP_BITBLT      2
#define CACHE_MS        40
static INIT_ONCE cap_once = INIT_ONCE_STATIC_INIT;
static CRITICAL_SECTION cap_trava;
static HWND cap_hwnd;
static int cap_metodo;
static uint32_t *cache;
static int cache_w, cache_h;
static double cache_t;

static BOOL CALLBACK cap_init(PINIT_ONCE o, PVOID p, PVOID *c)
{
    (void)o; (void)p; (void)c;
    InitializeCriticalSection(&cap_trava);
    return TRUE;
}

const char *tela_metodo(void)
{
    return cap_metodo == CAP_PRINTWINDOW ? "PrintWindow (lê o Roblox mesmo coberto)" :
           cap_metodo == CAP_BITBLT ? "BitBlt da tela (o Roblox precisa estar visível)" : "ainda não escolhido";
}

/* escolhe o método pra esta janela: PrintWindow se ele devolve imagem de verdade */
static void escolhe_metodo(HWND hw, int w, int h, uint32_t *tmp)
{
    char v[32];
    DWORD n = GetEnvironmentVariableA("COLMEIA_CAPTURA", v, sizeof v);
    if (n && n < sizeof v && !_stricmp(v, "bitblt")) cap_metodo = CAP_BITBLT;
    else if (n && n < sizeof v && !_stricmp(v, "printwindow")) cap_metodo = CAP_PRINTWINDOW;
    else {
        double t0 = agora_ms();
        int ok = printwindow_cliente(hw, w, h, tmp) && !quase_preto(tmp, w, h);
        double ms = agora_ms() - t0;
        if (!ok) {
            /* preto também pode ser o jogo de verdade (início do loading): só desisto do
             * PrintWindow se o BitBlt da tela mostrar alguma coisa */
            RECT r;
            if (!rbx_cliente(&r) || !bitblt_tela(r.left, r.top, w, h, tmp) || quase_preto(tmp, w, h)) {
                cap_metodo = 0;                /* decide no próximo quadro */
                return;
            }
        }
        cap_metodo = ok ? CAP_PRINTWINDOW : CAP_BITBLT;
        LOG("Captura: %s (PrintWindow %s, %.0f ms por quadro de %dx%d).", tela_metodo(),
            ok ? "ok" : "veio preto/falhou", ms, w, h);
        return;
    }
    LOG("Captura: %s (forçado por COLMEIA_CAPTURA).", tela_metodo());
}

int tela_capturar(Img *img, int x, int y, int w, int h)
{
    img->w = img->h = 0; img->px = NULL;
    RECT r;
    if (w <= 0 || h <= 0 || !rbx_cliente(&r)) return 0;
    HWND hw = rbx_janela();
    int cw = r.right - r.left, ch = r.bottom - r.top;
    if (x < 0 || y < 0 || x + w > cw || y + h > ch) {
        /* fora do cliente: só o BitBlt da tela serve */
        img->px = malloc((size_t)w * h * 4);
        if (!img->px) return 0;
        if (!bitblt_tela(r.left + x, r.top + y, w, h, img->px)) { img_liberar(img); return 0; }
        img->w = w; img->h = h;
        return 1;
    }
    InitOnceExecuteOnce(&cap_once, cap_init, NULL, NULL);
    EnterCriticalSection(&cap_trava);
    int ok = 0;
    if (hw != cap_hwnd || cw != cache_w || ch != cache_h) {
        uint32_t *novo = realloc(cache, (size_t)cw * ch * 4);
        if (!novo) goto sai;
        cache = novo;
        cache_w = cw; cache_h = ch; cache_t = -1e9;
        if (hw != cap_hwnd) { cap_hwnd = hw; cap_metodo = 0; }
    }
    if (!cap_metodo) { escolhe_metodo(hw, cw, ch, cache); cache_t = -1e9; }
    img->px = malloc((size_t)w * h * 4);
    if (!img->px) goto sai;
    if (cap_metodo == CAP_PRINTWINDOW) {   /* (0 = ainda indeciso: usa o BitBlt) */
        double t = agora_ms();
        if (t - cache_t > CACHE_MS) {
            if (!printwindow_cliente(hw, cw, ch, cache) || quase_preto(cache, cw, ch)) { img_liberar(img); goto sai; }
            cache_t = t;
        }
        for (int j = 0; j < h; j++)
            memcpy(img->px + (size_t)j * w, cache + (size_t)(y + j) * cw + x, (size_t)w * 4);
    } else if (!bitblt_tela(r.left + x, r.top + y, w, h, img->px)) { img_liberar(img); goto sai; }
    img->w = w; img->h = h;
    ok = 1;
sai:
    LeaveCriticalSection(&cap_trava);
    return ok;
}

void img_liberar(Img *img)
{
    free(img->px);
    img->px = NULL; img->w = img->h = 0;
}

int img_salvar_bmp(const Img *img, const char *arquivo)
{
    FILE *f = fopen(arquivo, "wb");
    if (!f) return 0;
    int linha = (img->w * 3 + 3) & ~3;
    BITMAPFILEHEADER fh;
    BITMAPINFOHEADER ih;
    ZeroMemory(&fh, sizeof fh);
    ZeroMemory(&ih, sizeof ih);
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof fh + sizeof ih;
    fh.bfSize = fh.bfOffBits + (DWORD)linha * img->h;
    ih.biSize = sizeof ih;
    ih.biWidth = img->w;
    ih.biHeight = img->h;             /* de baixo pra cima, o padrão */
    ih.biPlanes = 1;
    ih.biBitCount = 24;
    fwrite(&fh, sizeof fh, 1, f);
    fwrite(&ih, sizeof ih, 1, f);
    unsigned char *buf = calloc(1, linha);
    for (int y = img->h - 1; y >= 0; y--) {
        for (int x = 0; x < img->w; x++) {
            uint32_t c = img->px[y * img->w + x];
            buf[x * 3 + 0] = c & 0xFF;
            buf[x * 3 + 1] = (c >> 8) & 0xFF;
            buf[x * 3 + 2] = (c >> 16) & 0xFF;
        }
        fwrite(buf, 1, linha, f);
    }
    free(buf);
    fclose(f);
    return 1;
}

uint32_t tela_pixel(int x, int y)
{
    Img img;
    if (!tela_capturar(&img, x, y, 1, 1)) return 0xFFFFFFFF;
    uint32_t c = img.px[0];
    img_liberar(&img);
    return c;
}
