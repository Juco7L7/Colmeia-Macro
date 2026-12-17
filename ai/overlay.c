/* overlay.c — sessão AI: overlay de depuração do AI Gather.
 * Janela transparente, sempre por cima e click-through sobre o cliente do
 * Roblox. ~10x/s captura (PrintWindow, não vê o overlay), detecta e desenha
 * um quadradinho em cada detecção com o nome em cima. Liga/desliga: ai_overlay(). */
#include "../core/colmeia.h"

#define CHAVE RGB(255, 0, 255)   /* cor transparente */
#define MAXD  32

static volatile LONG g_ligado;
static HANDLE g_th;
static AiAlvo g_det[MAXD];
static int    g_ndet, g_ms;

static void desenha(HWND h)
{
    PAINTSTRUCT ps; RECT rc;
    HDC dc = BeginPaint(h, &ps);
    GetClientRect(h, &rc);
    HDC m = CreateCompatibleDC(dc);
    HBITMAP bm = CreateCompatibleBitmap(dc, rc.right, rc.bottom), velho = SelectObject(m, bm);
    HBRUSH fundo = CreateSolidBrush(CHAVE);
    FillRect(m, &rc, fundo); DeleteObject(fundo);
    HFONT f = CreateFontA(-13, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                          NONANTIALIASED_QUALITY, 0, "Segoe UI"), fv = SelectObject(m, f);
    SetBkMode(m, OPAQUE);
    SelectObject(m, GetStockObject(NULL_BRUSH));
    char t[64];
    for (int i = 0; i < g_ndet; i++) {
        const AiAlvo *a = &g_det[i];
        COLORREF c = a->tipo >= 0 ? RGB(40, 230, 70) : RGB(150, 150, 150);
        HPEN p = CreatePen(PS_SOLID, 2, c), pv = SelectObject(m, p);
        Rectangle(m, a->x - a->r, a->y - a->r, a->x + a->r, a->y + a->r);
        SelectObject(m, pv); DeleteObject(p);
        snprintf(t, sizeof t, "%s %.0f%%", ai_nome(a->tipo), a->conf * 100);
        SetTextColor(m, RGB(255, 255, 255)); SetBkColor(m, c == RGB(40, 230, 70) ? RGB(20, 120, 40) : RGB(60, 60, 60));
        TextOutA(m, a->x - a->r, a->y - a->r - 16, t, (int)strlen(t));
    }
    snprintf(t, sizeof t, " AI: %d alvos, %d ms ", g_ndet, g_ms);
    SetBkColor(m, RGB(0, 0, 0)); SetTextColor(m, RGB(255, 210, 60));
    TextOutA(m, 4, 4, t, (int)strlen(t));
    BitBlt(dc, 0, 0, rc.right, rc.bottom, m, 0, 0, SRCCOPY);
    SelectObject(m, fv); DeleteObject(f);
    SelectObject(m, velho); DeleteObject(bm); DeleteDC(m);
    EndPaint(h, &ps);
}

static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_TIMER: {
        if (!g_ligado) { DestroyWindow(h); return 0; }
        RECT r; Img im;
        if (!rbx_cliente(&r) || IsIconic(rbx_janela())) { ShowWindow(h, SW_HIDE); return 0; }
        SetWindowPos(h, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
        ULONGLONG t0 = GetTickCount64();
        if (tela_capturar(&im, 0, 0, r.right - r.left, r.bottom - r.top)) {
            g_ndet = ai_detectar(&im, g_det, MAXD);
            img_liberar(&im);
        } else g_ndet = 0;
        g_ms = (int)(GetTickCount64() - t0);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_PAINT: desenha(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_NCHITTEST: return HTTRANSPARENT;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(h, msg, wp, lp);
}

static DWORD WINAPI overlay_thread(LPVOID par)
{
    (void)par;
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "ColmeiaAiOverlay"; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);   /* já registrada na 2ª vez: tudo bem */
    HWND h = CreateWindowExA(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                             wc.lpszClassName, "Colmeia AI", WS_POPUP, 0, 0, 10, 10, NULL, NULL, wc.hInstance, NULL);
    if (!h) { g_ligado = 0; return 0; }
    SetLayeredWindowAttributes(h, CHAVE, 0, LWA_COLORKEY);
    SetTimer(h, 1, 100, NULL);
    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    return 0;
}

int ai_overlay(int ligar)
{
    if (ligar == 1 && !g_ligado) {
        g_ligado = 1;
        if (g_th && WaitForSingleObject(g_th, 0) == WAIT_TIMEOUT) return 1;  /* janela antiga ainda viva */
        if (g_th) { CloseHandle(g_th); g_th = NULL; }
        g_th = CreateThread(NULL, 0, overlay_thread, NULL, 0, NULL);
        if (!g_th) g_ligado = 0;
    } else if (ligar == 0) {
        g_ligado = 0;   /* a janela se fecha no próximo tique */
    }
    return g_ligado != 0;
}
