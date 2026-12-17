/* colmeia.exe
 *   (duplo clique)                 abre a janela
 *   colmeia simular <arquivo.lua>  roda uma rota/padrão sem apertar nada, só imprime
 *   colmeia captura                salva um print da janela do Roblox em capturas\
 *   colmeia diag                   mostra cor/leitura da mochila e da colmeia ao vivo */
#include "colmeia.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

char g_base[MAX_PATH], g_conf[MAX_PATH];
volatile LONG g_parar, g_interromper;

static CRITICAL_SECTION trava_log;

void LOG(const char *fmt, ...)
{
    char msg[1024];
    int n = 0;
    if (!g_seco) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        n = snprintf(msg, sizeof msg, "%02d:%02d:%02d  ", t.wHour, t.wMinute, t.wSecond);
    }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg + n, sizeof msg - n, fmt, ap);
    va_end(ap);

    /* registro em arquivo (logs\colmeia_AAAA-MM-DD.log), pra investigar o que aconteceu depois */
    if (!g_seco && g_base[0]) {
        EnterCriticalSection(&trava_log);
        static FILE *arq;
        static int dia;
        SYSTEMTIME t;
        GetLocalTime(&t);
        if (!arq || dia != t.wDay) {
            if (arq) fclose(arq);
            char pasta[MAX_PATH], nome[MAX_PATH];
            snprintf(pasta, sizeof pasta, "%s\\logs", g_base);
            CreateDirectoryA(pasta, NULL);
            snprintf(nome, sizeof nome, "%s\\colmeia_%04d-%02d-%02d.log", pasta, t.wYear, t.wMonth, t.wDay);
            arq = fopen(nome, "a");
            dia = t.wDay;
        }
        if (arq) { fprintf(arq, "%s\n", msg); fflush(arq); }
        LeaveCriticalSection(&trava_log);
    }

    if (g_janela) {
        char *copia = _strdup(msg);
        if (copia && !PostMessage(g_janela, WM_COLMEIA_LOG, 0, (LPARAM)copia)) free(copia);
        return;
    }
    EnterCriticalSection(&trava_log);
    puts(msg);
    fflush(stdout);
    LeaveCriticalSection(&trava_log);
}

static int cmd_simular(const char *arquivo)
{
    g_seco = 1;
    g_tempo_sim = 0;
    g_viagem = &cfg.campos[0];
    LOG("Simulando %s (tamanho=%.2f reps=%d hive=%d velocidade=%.2f)",
        arquivo, g_viagem->tamanho, g_viagem->reps, cfg.hive, cfg.velocidade);
    int r = script_uma_vez(arquivo);
    LOG("Fim: %s, tempo total %.2fs", r == 1 ? "ok" : "ERRO", g_tempo_sim / 1000);
    return r == 1 ? 0 : 1;
}

int salvar_captura(char *nome, size_t n)
{
    RECT r;
    if (!rbx_cliente(&r)) { LOG("Não achei a janela do Roblox (minimizada?)."); return 0; }
    Img img;
    if (!tela_capturar(&img, 0, 0, r.right - r.left, r.bottom - r.top)) { LOG("Falha na captura."); return 0; }
    char pasta[MAX_PATH];
    snprintf(pasta, sizeof pasta, "%s\\capturas", g_base);
    CreateDirectoryA(pasta, NULL);
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    snprintf(nome, n, "%s\\captura_%04d%02d%02d_%02d%02d%02d.bmp", pasta,
             tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec);
    int ok = img_salvar_bmp(&img, nome);
    LOG(ok ? "Print salvo: %s (%dx%d)" : "Falha ao salvar %s", nome, img.w, img.h);
    img_liberar(&img);
    return ok;
}

static int cmd_diag(void)
{
    LOG("Diagnóstico (só lê a tela). Ctrl+C pra sair.");
    for (;;) {
        RECT r;
        if (!rbx_cliente(&r)) { LOG("Roblox não encontrado/minimizado."); Sleep(1000); continue; }
        uint32_t cor;
        int p = mochila_ler(&cor);
        int lim, n = colmeia_contagem(&lim);
        LOG("janela %ldx%ld  mochila cor=#%06X leitura=%s%d  colmeia %d/%d%s",
            r.right - r.left, r.bottom - r.top, (unsigned)cor,
            p < 0 ? "?" : "", p < 0 ? 0 : p, n, lim, n >= lim ? " (VISTA)" : "");
        Sleep(500);
    }
    return 0;
}

static void abre_console(void)
{
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) AllocConsole();
    freopen("CONOUT$", "w", stdout);
    freopen("CONOUT$", "w", stderr);
    SetConsoleOutputCP(CP_UTF8);
}

int main(int argc, char **argv)
{
    InitializeCriticalSection(&trava_log);
    SetProcessDPIAware();
    in_iniciar();

    GetModuleFileNameA(NULL, g_base, MAX_PATH);
    char *b = strrchr(g_base, '\\');
    if (b) *b = 0;
    snprintf(g_conf, sizeof g_conf, "%s\\config.ini", g_base);
    cfg_padrao(&cfg);
    cfg_carregar(&cfg, g_conf);

    if (argc < 2) return ui_rodar();

    abre_console();
#ifdef EXPORT_GIF
    if (!strcmp(argv[1], "gif") && argc > 2) { extern int ui_exportar_gif(const char *); return ui_exportar_gif(argv[2]); }
#endif
    if (!strcmp(argv[1], "simular") && argc > 2) return cmd_simular(argv[2]);
    if (!strcmp(argv[1], "captura")) { char n[MAX_PATH]; return !salvar_captura(n, sizeof n); }
    if (!strcmp(argv[1], "diag")) return cmd_diag();
    printf("uso: colmeia [simular arquivo.lua | captura | diag]\n");
    return 1;
}
