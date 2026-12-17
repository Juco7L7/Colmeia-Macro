/* Entrada: SendInput por scancode + espera de alta precisão.
 * Toda espera passa por dormir(), que é onde o macro checa
 * F3, perda de foco e o monitor da coleta. */
#include "colmeia.h"
#include <mmsystem.h>
#include <math.h>

/* 15 ms é menos de um quadro a 60 fps e o Roblox pode não registrar.
 * 35 ms = 2 quadros; o E (interagir: hive, conversão, coletáveis) segura
 * 120 ms como o Natro (Send e down / Sleep 100 / e up). */
#define PRESSIONA_MS 35
#define TECLA_E_MS   120
#define INTERVALO_MS 25

_Thread_local int     g_seco;
_Thread_local double  g_tempo_sim;
_Thread_local Evento *g_grav;
_Thread_local int     g_ngrav, g_maxgrav;

static _Thread_local unsigned char seguradas[0x200];
static _Thread_local int mouse_apertado;
/* o que foi mandado DE VERDADE pro Windows (só a thread do macro manda).
 * Global pra que F2/F3, na thread da janela, soltem tudo na hora. */
static volatile LONG reais[0x200], mouse_real;
volatile LONG g_perdeu_foco;
volatile LONG g_caiu;
static LARGE_INTEGER freq;
static Monitor monitor_atual;
static double proximo_check;

static void grava(int sc, int desce)
{
    if (g_grav && g_ngrav < g_maxgrav)
        g_grav[g_ngrav++] = (Evento){g_tempo_sim, sc, desce};
}

void in_iniciar(void)
{
    QueryPerformanceFrequency(&freq);
    timeBeginPeriod(1);
}

double agora_ms(void)
{
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1000.0 / (double)freq.QuadPart;
}

void in_monitor(Monitor m) { monitor_atual = m; proximo_check = 0; }

const char *nome_tecla(int sc)
{
    switch (sc) {
    case SC_W: return "FRENTE";      case SC_S: return "TRAS";
    case SC_A: return "ESQUERDA";    case SC_D: return "DIREITA";
    case SC_E: return "E";           case SC_R: return "R";
    case SC_I: return "ZOOM_IN";     case SC_O: return "ZOOM_OUT";
    case SC_VIRGULA: return "GIRA_ESQ"; case SC_PONTO: return "GIRA_DIR";
    case SC_ESPACO: return "ESPACO"; case SC_SHIFT: return "SHIFT";
    case SC_ESC: return "ESC";       case SC_ENTER: return "ENTER";
    case SC_PGUP: return "GIRA_CIMA"; case SC_PGDN: return "GIRA_BAIXO";
    }
    static char buf[16];
    snprintf(buf, sizeof buf, "sc%03x", sc);
    return buf;
}

int dormir(double ms)
{
    if (ms < 0) ms = 0;
    if (g_seco) {                      /* simulação: só avança o relógio */
        g_tempo_sim += ms;
        return g_tempo_sim < 30 * 60 * 1000.0;   /* trava de segurança: 30 min virtuais */
    }
    double fim = agora_ms() + ms;
    for (;;) {
        if (g_parar || g_interromper || g_pausa || g_caiu) return 0;
        double t = agora_ms();
        if (t >= proximo_check) {
            proximo_check = t + 250;
            HWND h = rbx_janela();
            if (!h) {                  /* fechou/crashou: o macro decide se reconecta */
                InterlockedExchange(&g_caiu, 1);
                in_soltar_agora();
                return 0;
            }
            if (GetForegroundWindow() != h) {
                InterlockedExchange(&g_perdeu_foco, 1);
                InterlockedExchange(&g_parar, 1);
                in_soltar_agora();
                LOG("PAREI POR PERDA DE FOCO: outra janela ficou na frente do Roblox. "
                    "Clique no Roblox e aperte F1 pra recomeçar.");
                return 0;
            }
            if (monitor_atual && monitor_atual()) {
                InterlockedExchange(&g_interromper, 1);
                return 0;
            }
        }
        double resta = fim - t;
        if (resta <= 0) return 1;
        if (resta > 2.0) Sleep(1);     /* timeBeginPeriod(1) => ~1 ms */
        else YieldProcessor();         /* último ~2 ms no laço fino   */
    }
}

static void envia(int sc, int soltar)
{
    INPUT in;
    ZeroMemory(&in, sizeof in);
    in.type = INPUT_KEYBOARD;
    in.ki.wScan = (WORD)(sc & 0xFF);
    in.ki.dwFlags = KEYEVENTF_SCANCODE
                  | (soltar ? KEYEVENTF_KEYUP : 0)
                  | ((sc & 0x100) ? KEYEVENTF_EXTENDEDKEY : 0);
    SendInput(1, &in, sizeof in);
}

static void mouse_envia(int apertado)
{
    INPUT in;
    ZeroMemory(&in, sizeof in);
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = apertado ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
    SendInput(1, &in, sizeof in);
}

/* parado/pausado: nada desce mais, só sobe */
static int bloqueado(void) { return g_parar || g_pausa; }

void in_segura(int sc)
{
    sc &= 0x1FF;
    if (g_grav) grava(sc, 1);
    else if (g_seco) LOG("[%7.2fs] segura %s", g_tempo_sim / 1000, nome_tecla(sc));
    else {
        if (bloqueado()) return;
        InterlockedExchange(&reais[sc], 1);
        envia(sc, 0);
    }
    seguradas[sc] = 1;
}

void in_solta(int sc)
{
    sc &= 0x1FF;
    if (g_grav) grava(sc, 0);
    else if (g_seco) LOG("[%7.2fs] solta  %s", g_tempo_sim / 1000, nome_tecla(sc));
    else {
        InterlockedExchange(&reais[sc], 0);
        envia(sc, 1);
    }
    seguradas[sc] = 0;
}

void in_soltar_agora(void)
{
    for (int sc = 0; sc < 0x200; sc++)
        if (InterlockedExchange(&reais[sc], 0)) envia(sc, 1);
    if (InterlockedExchange(&mouse_real, 0)) mouse_envia(0);
}

/* ---- Walk() do Natro (lib_Walk.ahk), em TODO movimento (rotas de ida e
 * volta, coletáveis, padrões), como o Natro: um Haste pego no caminho muda a
 * distância. A base sai do movespeed da config igual ao script que o Natro
 * gera (nm_createWalk, ~16978):
 *   both         := Mod(ms*1000,1265)=0 || Mod(Round((ms+0.005)*1000),1265)=0
 *   hasty_guard  := both || Mod(ms*1000,1100) < 0.00001
 *   gifted_hasty := both || Mod(ms*1000,1150) < 0.00001
 *   base         := round(ms / (both ? 1.265 : hasty_guard ? 1.1 : gifted_hasty ? 1.15 : 1))
 * Sem buff nenhum a fórmula devolve o próprio movespeed da config. */
static double base_ms, base_de = -1;
static int hasty_guard, gifted_hasty;

static void calcula_base(void)
{
    double ms = cfg.velocidade;
    if (ms == base_de) return;
    base_de = ms;
    int both = fmod(ms * 1000, 1265) == 0 || llround((ms + 0.005) * 1000) % 1265 == 0;
    hasty_guard = both || fmod(ms * 1000, 1100) < 0.00001;
    gifted_hasty = both || fmod(ms * 1000, 1150) < 0.00001;
    base_ms = round(ms / (both ? 1.265 : hasty_guard ? 1.1 : gifted_hasty ? 1.15 : 1));
}

/* studs/s agora (fórmula do DetectMovespeed). 0 = sem janela (usar a fixa).
 * Leitura duvidosa = o valor ANTERIOR lido (o Walk faz a média com ele):
 * Haste -1 (pilha sem modelo) repete a última pilha lida; sem nenhuma, 1
 * (o Natro conta Haste sem número como 1). Os outros -1 = não tem. */
/* hasteCap do Walk(n, hasteCap): Haste até o cap não compensa, acima conta só o
 * que passa dele: (1 + max(0, haste-hasteCap)*0.1) */
static double velocidade_cap(int cap)
{
    static _Thread_local int haste_ant = 1;
    BuffsVel b;
    if (g_seco || !buffs_velocidade(&b)) return 0;
    calcula_base();
    int haste = b.haste;
    if (haste < 0) haste = haste_ant;
    else if (haste > 0) haste_ant = haste;
    int h = haste - cap > 0 ? haste - cap : 0;
    return (base_ms + (b.coconut == 1 ? 10 : 0) + (b.urso == 1 ? 4 : 0))
         * (hasty_guard ? 1.1 : 1) * (gifted_hasty ? 1.15 : 1)
         * (1 + h * 0.1)
         * (b.haste_mais == 1 ? 2 : 1) * (b.oleo == 1 ? 1.2 : 1) * (b.smoothie == 1 ? 1.25 : 1);
}

double velocidade_agora(void) { return velocidade_cap(0); }

/* Walk(n) do lib_Walk.ahk, linha a linha:
 *   d := freq//8, l := n*freq*4                  → d = 0,125 stud, alvo = n*4 studs
 *   d += (v := DetectMovespeed(&s,&f)) * (f-s)   → a 1ª leitura já conta como andado
 *   while (d < l)
 *     d += (v + (v := DetectMovespeed(&s,&f)))/2 * (f-s)   → média da anterior com a atual
 * A velocidade é relida em todo passo (sem intervalo fixo). Diferença só: entre
 * uma leitura e outra há um dormir(1) pra checar F2/F3/foco e não travar um
 * núcleo da CPU, e o tempo conta de ponta a ponta (o Natro descarta os µs entre
 * uma leitura e a próxima). Sem leitura de buffs: o Walk antigo do Natro,
 * HyperSleep(4000/movespeed*n). */
int in_tiles(double tiles) { return in_tiles_cap(tiles, 0); }

int in_tiles_cap(double tiles, int cap)
{
    if (cfg.velocidade <= 0) return 0;
    double s = agora_ms();
    double v = velocidade_cap(cap);
    double f = agora_ms();
    if (v <= 0) return dormir(tiles * 4000.0 / cfg.velocidade - (f - s));   /* sem buffs: fixa */
    double alvo = tiles * 4, d = 0.125 + v * (f - s) / 1000;
    while (d < alvo) {
        if (!dormir(1)) return 0;
        s = f;
        double v2 = velocidade_cap(cap);
        f = agora_ms();
        if (v2 <= 0) v2 = v;              /* leitura falhou: mantém a anterior */
        d += (v + v2) / 2 * (f - s) / 1000;
        v = v2;
    }
    return 1;
}

/* segura as teclas por 'tiles' tiles (1 tile = 4 studs) */
int in_anda(double tiles, int k1, int k2)
{
    in_segura(k1);
    if (k2) in_segura(k2);
    int ok = in_tiles(tiles);
    in_solta(k1);
    if (k2) in_solta(k2);
    return ok;
}

/* send "{tecla N}" dos scripts de rota/padrão do Natro: eles rodam sem SendMode
 * (= Input no AHK v2), então os N apertos saem de uma vez, sem gastar tempo.
 * 0 = interrompido (não manda nada) */
int in_toque(int sc, int n)
{
    if (!g_seco && (g_parar || g_pausa || g_interromper || g_caiu)) return 0;
    for (int i = 0; i < n; i++) {
        in_segura(sc);
        in_solta(sc);
    }
    return 1;
}

int in_aperta(int sc, int n)
{
    for (int i = 0; i < n; i++) {
        in_segura(sc);
        int ok = dormir((sc & 0x1FF) == SC_E ? TECLA_E_MS : PRESSIONA_MS);
        in_solta(sc);
        if (!ok || !dormir(INTERVALO_MS)) return 0;
    }
    return 1;
}

void in_mouse(int apertado)
{
    if (g_grav) {
        mouse_apertado = apertado;
        return;
    }
    if (g_seco) {
        LOG("[%7.2fs] mouse %s", g_tempo_sim / 1000, apertado ? "aperta" : "solta");
    } else {
        if (apertado && bloqueado()) return;
        InterlockedExchange(&mouse_real, apertado);
        mouse_envia(apertado);
    }
    mouse_apertado = apertado;
}

void in_mouse_mover(int x, int y)
{
    RECT r;
    if (g_seco || !rbx_cliente(&r)) return;
    SetCursorPos(r.left + x, r.top + y);
}

void in_solta_tudo(void)
{
    for (int sc = 0; sc < 0x200; sc++)
        if (seguradas[sc]) in_solta(sc);
    if (mouse_apertado) in_mouse(0);
}
