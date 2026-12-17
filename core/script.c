/* Rotas e padrões são scripts Lua num sandbox: só existem as funções de
 * movimento abaixo + math/string/table. Sem io, os, require, load. */
#include "colmeia.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#define INTERROMPIDO "__interrompido__"
#define CANHAO_FALHOU "__canhao_falhou__"

static int parou(lua_State *L) { return luaL_error(L, INTERROMPIDO); }

static _Thread_local const char *metodo_forcado;   /* script_uma_vez_metodo */

static int l_espera(lua_State *L)
{
    if (!dormir(luaL_checknumber(L, 1))) return parou(L);
    return 0;
}

_Thread_local const Viagem *g_viagem;

/* Walk() do Natro: in_tiles() integra a distância relendo a velocidade (input.c) */
static int caminha_tiles(double tiles) { return in_tiles(tiles); }

/* caminha(n [, hasteCap]) = Walk(n, hasteCap) (Fork e SuperCat usam o cap) */
static int l_caminha(lua_State *L)
{
    double n = luaL_checknumber(L, 1);
    int cap = (int)luaL_optinteger(L, 2, 0);
    if (!in_tiles_cap(n, cap)) return parou(L);
    return 0;
}

/* move(ms, tecla1 [, tecla2]) = nm_Move(ms*MoveSpeedFactor, ...) do Natro: tempo
 * FIXO (sem compensar buff), MoveSpeedFactor := round(18/movespeed, 2), e o
 * SetKeyDelay 5 dele (5 ms depois de cada tecla, SendMode Event) */
static int l_move(lua_State *L)
{
    double ms = luaL_checknumber(L, 1);
    int k1 = (int)luaL_checkinteger(L, 2);
    int k2 = (int)luaL_optinteger(L, 3, 0);
    double fator = cfg.velocidade > 0 ? round(18.0 / cfg.velocidade * 100) / 100 : 0;
    in_segura(k1);
    int ok = dormir(5);
    if (k2) { in_segura(k2); ok = ok && dormir(5); }
    ok = ok && dormir(ms * fator);
    in_solta(k1);
    dormir(5);
    if (k2) { in_solta(k2); dormir(5); }
    if (!ok) return parou(L);
    return 0;
}

/* aperta_evento(tecla [, n]) = Send "{tecla n}" do macro PRINCIPAL do Natro
 * (SendMode Event, KeyDelay padrão 10 ms depois de cada aperto) */
static int l_aperta_evento(lua_State *L)
{
    int sc = (int)luaL_checkinteger(L, 1);
    int n = (int)luaL_optinteger(L, 2, 1);
    for (int i = 0; i < n; i++) {
        if (!in_toque(sc, 1) || !dormir(10)) return parou(L);
    }
    return 0;
}

static int l_segura(lua_State *L)
{
    int n = lua_gettop(L);
    for (int i = 1; i <= n; i++) in_segura((int)luaL_checkinteger(L, i));
    return 0;
}

static int l_solta(lua_State *L)
{
    int n = lua_gettop(L);
    for (int i = 1; i <= n; i++) in_solta((int)luaL_checkinteger(L, i));
    return 0;
}

static int l_aperta(lua_State *L)
{
    int sc = (int)luaL_checkinteger(L, 1);
    int n = (int)luaL_optinteger(L, 2, 1);
    if (!in_toque(sc, n)) return parou(L);   /* send "{tecla N}" do Natro: instantâneo */
    return 0;
}

/* anda(tiles, tecla1 [, tecla2]) — segura, caminha, solta */
static int l_anda(lua_State *L)
{
    double t = luaL_checknumber(L, 1);
    int k1 = (int)luaL_checkinteger(L, 2);
    int k2 = (int)luaL_optinteger(L, 3, 0);
    if (!in_anda(t, k1, k2)) return parou(L);
    return 0;
}

static int l_log(lua_State *L)
{
    LOG("[script] %s", luaL_checkstring(L, 1));
    return 0;
}

static int l_mochila(lua_State *L)
{
    lua_pushinteger(L, g_seco ? 0 : mochila_filtrada());
    return 1;
}

/* agora() — ms; no simular é o relógio simulado (pedido da FERRAMENTAS pro Jump()) */
static int l_agora(lua_State *L)
{
    lua_pushnumber(L, g_seco ? g_tempo_sim : agora_ms());
    return 1;
}

/* uma passada do nm_gotoCannon do Natro, partindo do topo da rampa.
 * rota = 1: a versão que as ROTAS usam (nm_PathVars, ~20371):
 *   Send "{Space down}{Right down}" / Sleep 100 / Send "{Space up}"
 *   nm_Walk(2, RightKey)  (solta a direita) / nm_Walk(1.5, FwdKey, RightKey)
 *   Send "{Right down}", procura por até 10 s, Send "{Right up}"
 * rota = 0: a do macro PRINCIPAL (~11534, a que o Tunnel Bear usa):
 *   Space+Right down / Sleep 100 / Space up / Walk(2) / Fwd down / Walk(1.5) /
 *   Fwd up, a direita continua segurada, procura por até 20 s
 * As duas: a 1ª leitura do canhão já para (o Natro lê sem pausa) e depois
 * até 9x: Sleep 500, uma leitura, senão nm_Walk(1.5, LeftKey).
 * 1 = na frente do canhão, 0 = não achou, -1 = interrompido */
static int canhao_uma_vez(int rota)
{
    int procura_ms = rota ? 10000 : 20000;
    in_mouse_mover(350, cfg.offset_y + 100);
    in_segura(SC_ESPACO);
    in_segura(SC_D);
    int ok = dormir(100);
    in_solta(SC_ESPACO);
    ok = ok && caminha_tiles(2);
    if (rota) {
        in_solta(SC_D);
        ok = ok && in_anda(1.5, SC_W, SC_D);
        if (ok) in_segura(SC_D);
    } else if (ok) {
        in_segura(SC_W);
        ok = caminha_tiles(1.5);
        in_solta(SC_W);
    }
    if (!ok) { in_solta(SC_D); return -1; }
    if (g_seco) {
        in_solta(SC_D);
        LOG("[%7.2fs] (simulação: assume que o canhão apareceu)", g_tempo_sim / 1000);
        return 1;
    }
    /* "E  Fire the Red Cannon" (canhao_na_frente, RECONHECIMENTO) */
    int achou = 0;
    double ini = agora_ms();
    for (double fim = ini + procura_ms; agora_ms() < fim; ) {
        if (canhao_na_frente()) { achou = 1; break; }
        if (!dormir(1)) { in_solta(SC_D); return -1; }
    }
    in_solta(SC_D);
    if (!achou) { LOG("Canhão: o prompt não apareceu em %d s.", procura_ms / 1000); return 0; }
    LOG("Canhão: prompt visto depois de %.1f s andando pra direita; conferindo parado.", (agora_ms() - ini) / 1000);
    for (int i = 1; i < 10; i++) {
        if (!dormir(500)) return -1;
        if (canhao_na_frente()) return 1;
        if (!in_anda(1.5, SC_A, 0)) return -1;
    }
    LOG("Canhão: passei dele e não achei voltando.");
    return 0;
}

/* Loop 10 do Natro; entre as tentativas reseta e refaz vai_rampa().
 * Esgotou: o Natro abandona a rota; aqui a viagem vai andando (SCRIPT_CANHAO_FALHOU). */
#define CANHAO_TENTATIVAS 10
static int vai_canhao_de(lua_State *L, int rota)
{
    for (int t = 1; t <= CANHAO_TENTATIVAS; t++) {
        if (t > 1) {
            LOG("Canhão: tentativa %d/%d (reset e volta pra rampa).", t, CANHAO_TENTATIVAS);
            if (!macro_resetar()) return parou(L);
            lua_getglobal(L, "vai_rampa");
            lua_call(L, 0, 0);
        }
        int r = canhao_uma_vez(rota);
        if (r < 0) return parou(L);
        if (r == 1) {
            if (!g_seco) LOG("Na frente do canhão.");
            return 0;
        }
    }
    return luaL_error(L, CANHAO_FALHOU);
}

static int l_vai_canhao(lua_State *L) { return vai_canhao_de(L, 1); }            /* rotas (nm_PathVars) */
static int l_vai_canhao_principal(lua_State *L) { return vai_canhao_de(L, 0); }  /* macro principal (Tunnel Bear) */

static const char *PRELUDIO =
    "function vai_rampa()\n"
    "  anda(5, FRENTE)\n"
    "  anda(9.2*slot - 4, DIREITA)\n"
    "end\n"
    "function verdade(x) return x ~= nil and x ~= false and x ~= 0 and x ~= '' end\n"
    "function round(x, n)\n"
    "  local m = 10^(n or 0)\n"
    "  return math.floor(x*m + 0.5) / m\n"
    "end\n";

static void define_int(lua_State *L, const char *nome, lua_Integer v)
{
    lua_pushinteger(L, v);
    lua_setglobal(L, nome);
}

static lua_State *novo_estado(void)
{
    lua_State *L = luaL_newstate();
    if (!L) return NULL;
    static const luaL_Reg libs[] = {
        {LUA_GNAME, luaopen_base}, {LUA_MATHLIBNAME, luaopen_math},
        {LUA_STRLIBNAME, luaopen_string}, {LUA_TABLIBNAME, luaopen_table},
        {NULL, NULL}};
    for (const luaL_Reg *l = libs; l->func; l++) {
        luaL_requiref(L, l->name, l->func, 1);
        lua_pop(L, 1);
    }
    static const char *proibidos[] = {"dofile", "loadfile", "load", "require", "collectgarbage", NULL};
    for (int i = 0; proibidos[i]; i++) { lua_pushnil(L); lua_setglobal(L, proibidos[i]); }

    static const luaL_Reg fns[] = {
        {"espera", l_espera}, {"caminha", l_caminha}, {"anda", l_anda},
        {"segura", l_segura}, {"solta", l_solta}, {"aperta", l_aperta},
        {"log", l_log}, {"mochila", l_mochila}, {"agora", l_agora},
        {"vai_canhao", l_vai_canhao}, {"vai_canhao_principal", l_vai_canhao_principal},
        {"move", l_move}, {"aperta_evento", l_aperta_evento}, {NULL, NULL}};
    for (const luaL_Reg *f = fns; f->func; f++) lua_register(L, f->name, f->func);

    define_int(L, "FRENTE", SC_W);   define_int(L, "TRAS", SC_S);
    define_int(L, "ESQUERDA", SC_A); define_int(L, "DIREITA", SC_D);
    define_int(L, "E", SC_E);        define_int(L, "ESPACO", SC_ESPACO);
    define_int(L, "SHIFT", SC_SHIFT);
    define_int(L, "GIRA_ESQ", SC_VIRGULA); define_int(L, "GIRA_DIR", SC_PONTO);
    define_int(L, "GIRA_CIMA", SC_PGUP);   define_int(L, "GIRA_BAIXO", SC_PGDN);
    define_int(L, "ZOOM_IN", SC_I);  define_int(L, "ZOOM_OUT", SC_O);
    /* teclas do padrão: "em direção ao centro" / "longe do centro" */
    const Viagem *v = g_viagem ? g_viagem : &cfg.campos[0];
    define_int(L, "TC_FB",  v->inverter_fb ? SC_S : SC_W);
    define_int(L, "AFC_FB", v->inverter_fb ? SC_W : SC_S);
    define_int(L, "TC_LR",  v->inverter_lr ? SC_D : SC_A);
    define_int(L, "AFC_LR", v->inverter_lr ? SC_A : SC_D);

    lua_pushnumber(L, v->tamanho);  lua_setglobal(L, "size");
    define_int(L, "reps", v->reps);
    define_int(L, "facingcorner", v->canto);
    define_int(L, "slot", cfg.hive);
    define_int(L, "abelhas", cfg.hive_slots);
    lua_pushstring(L, metodo_forcado ? metodo_forcado : cfg.metodo);
    lua_setglobal(L, "metodo");

    if (luaL_dostring(L, PRELUDIO) != LUA_OK) {
        LOG("erro no prelúdio: %s", lua_tostring(L, -1));
        lua_close(L);
        return NULL;
    }
    return L;
}

static int chama(lua_State *L)       /* chunk no topo; devolve 1/0/-1/SCRIPT_CANHAO_FALHOU */
{
    int r = lua_pcall(L, 0, 0, 0);
    if (r == LUA_OK) return 1;
    const char *msg = lua_tostring(L, -1);
    int res;
    if (msg && strstr(msg, INTERROMPIDO)) res = 0;
    else if (msg && strstr(msg, CANHAO_FALHOU)) res = SCRIPT_CANHAO_FALHOU;
    else {
        LOG("erro no script: %s", msg ? msg : "?");
        webhook_eventof(WH_ERRO, 1, "Erro no script: %s", msg ? msg : "?");   /* nada em g_seco */
        res = -1;
    }
    lua_pop(L, 1);
    return res;
}

int script_uma_vez(const char *arquivo)
{
    lua_State *L = novo_estado();
    if (!L) return -1;
    int r;
    if (luaL_loadfile(L, arquivo) != LUA_OK) {
        LOG("não consegui carregar %s: %s", arquivo, lua_tostring(L, -1));
        r = -1;
    } else {
        r = chama(L);
    }
    lua_close(L);
    in_solta_tudo();
    return r;
}

int script_uma_vez_metodo(const char *arquivo, const char *metodo)
{
    metodo_forcado = metodo;
    int r = script_uma_vez(arquivo);
    metodo_forcado = NULL;
    return r;
}

int script_repetir(const char *arquivo)
{
    return script_repetir_com(arquivo, NULL);
}

/* repete o padrão; depois de cada volta completa chama entre(volta, ms da volta)
 * (o Natro faz a correção de deriva ali). entre devolve 0 = interrompido */
int script_repetir_com(const char *arquivo, int (*entre)(int volta, double ms))
{
    lua_State *L = novo_estado();
    if (!L) return -1;
    if (luaL_loadfile(L, arquivo) != LUA_OK) {
        LOG("não consegui carregar %s: %s", arquivo, lua_tostring(L, -1));
        lua_close(L);
        return -1;
    }
    int r = 1;
    for (int volta = 1; r == 1; volta++) {
        double t0 = agora_ms();
        lua_pushvalue(L, -1);          /* guarda o chunk pra próxima volta */
        r = chama(L);
        if (g_seco) break;             /* na simulação, uma volta basta */
        if (r == 1 && entre && !entre(volta, agora_ms() - t0)) r = 0;
    }
    lua_close(L);
    return r;
}

/* roda o padrão uma vez em seco, sem log de teclas, e mede: duração na
 * movespeed do config e o retângulo que ele percorre (tiles; x = lados,
 * y = frente/trás; diagonal com a mesma velocidade, como no Roblox).
 * 1 = ok */
int script_medir_padrao(const char *arquivo, double *ms, double *larg, double *alt)
{
    enum { MAXEV = 20000 };
    Evento *ev = malloc(sizeof *ev * MAXEV);
    if (!ev) return 0;
    int seco0 = g_seco, n0 = g_ngrav, max0 = g_maxgrav;
    double t0 = g_tempo_sim;
    Evento *grav0 = g_grav;
    g_seco = 1; g_tempo_sim = 0; g_grav = ev; g_ngrav = 0; g_maxgrav = MAXEV;
    lua_State *L = novo_estado();
    int r = 0;
    if (L && luaL_loadfile(L, arquivo) == LUA_OK) r = chama(L);
    if (L) lua_close(L);
    double dur = g_tempo_sim;
    int n = g_ngrav;
    g_seco = seco0; g_tempo_sim = t0; g_grav = grav0; g_ngrav = n0; g_maxgrav = max0;
    if (r != 1) { free(ev); return 0; }

    double v = cfg.velocidade / 4000.0;          /* tiles por ms */
    double x = 0, y = 0, x0 = 0, x1 = 0, y0 = 0, y1 = 0, t = 0;
    int w = 0, a = 0, s = 0, d = 0;
    for (int i = 0; i <= n; i++) {
        double ti = i < n ? ev[i].t : dur;
        int dx = d - a, dy = w - s;
        double passo = v * (ti - t) * (dx && dy ? 0.70710678 : 1);
        x += dx * passo; y += dy * passo;
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
        t = ti;
        if (i == n) break;
        int sc = ev[i].sc, desce = ev[i].desce;
        if (sc == SC_W) w = desce;
        else if (sc == SC_S) s = desce;
        else if (sc == SC_A) a = desce;
        else if (sc == SC_D) d = desce;
    }
    free(ev);
    if (ms) *ms = dur;
    if (larg) *larg = x1 - x0;
    if (alt) *alt = y1 - y0;
    return 1;
}
