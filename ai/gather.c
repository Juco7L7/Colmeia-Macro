/* gather.c — sessão AI: o laço do AI Gather.
 * Chamado pela EXECUÇÃO em coletar(), no lugar do script_repetir, quando
 * v->padrao começa com "AI Gather". O mouse já está apertado e o monitor da
 * coleta (tempo/mochila) já está ligado: quando ele interrompe, dormir() e
 * in_anda() devolvem 0 e a gente sai.
 *
 * Controle:
 *  - WASD no Roblox é relativo à câmera, que fica parada durante a coleta (como a
 *    rota + girar deixaram): na tela x vira A/D e y vira W/S, seja qual for a
 *    orientação; posição e raio (círculo) ficam no referencial da câmera;
 *  - o ponto da tela vira chão por perspectiva simples (camera{} do .lua);
 *  - a posição é estimada (soma dos passos), com origem onde a coleta começou,
 *    no sprinkler; quando o sprinkler aparece, corrige a posição por ele;
 *  - só persegue alvo dentro do raio do campo; sem alvo, anda num anel pra
 *    seguir coletando; a cada recentrar_s volta pra origem. */
#include "../core/colmeia.h"
#include "lua.h"
#include "lauxlib.h"
#include <math.h>
#include <string.h>
#include <ctype.h>

typedef struct { char chave[32]; float peso; } Peso;
static struct {
    float horiz, pe, zp, f, passo, recentrar, margem, conf, raio;
    Peso p[128]; int np;
} E;

/* ---------- estrategia.lua (sem bibliotecas, com limite de instruções) ---------- */
static void para_hook(lua_State *L, lua_Debug *d) { (void)d; luaL_error(L, "estrategia.lua demorou demais"); }

static float num(lua_State *L, const char *campo, float padrao)
{
    lua_getfield(L, -1, campo);
    float v = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) : padrao;
    lua_pop(L, 1);
    return v;
}

static void soma_pesos(lua_State *L)   /* tabela no topo: chave -> número */
{
    if (!lua_istable(L, -1)) return;
    lua_pushnil(L);
    while (lua_next(L, -2)) {
        if (lua_type(L, -2) == LUA_TSTRING && lua_isnumber(L, -1)) {
            const char *k = lua_tostring(L, -2);
            float w = (float)lua_tonumber(L, -1);
            int i = 0;
            while (i < E.np && strcmp(E.p[i].chave, k)) i++;
            if (i == E.np && E.np < 128) snprintf(E.p[E.np++].chave, sizeof E.p[0].chave, "%s", k), E.p[i].peso = 0;
            if (i < E.np) E.p[i].peso += w;
        }
        lua_pop(L, 1);
    }
}

static void carrega(const char *cor)
{
    E.horiz = 0.30f; E.pe = 0.62f; E.zp = 6; E.f = 0.9f;
    E.passo = 4; E.recentrar = 30; E.margem = 0.85f; E.conf = 0.60f; E.raio = 7; E.np = 0;
    lua_State *L = luaL_newstate();
    if (!L) return;
    lua_sethook(L, para_hook, LUA_MASKCOUNT, 5000000);
    if (luaL_loadfilex(L, "ai\\estrategia.lua", "t") || lua_pcall(L, 0, 1, 0) || !lua_istable(L, -1)) {
        LOG("AI Gather: não li ai/estrategia.lua (%s); uso o padrão.", lua_isstring(L, -1) ? lua_tostring(L, -1) : "?");
        lua_close(L);
        return;
    }
    E.passo = num(L, "passo_max", E.passo); E.recentrar = num(L, "recentrar_s", E.recentrar);
    E.margem = num(L, "margem", E.margem);  E.conf = num(L, "conf_min", E.conf);
    E.raio = num(L, "raio", E.raio);
    lua_getfield(L, -1, "camera");
    if (lua_istable(L, -1)) {
        E.horiz = num(L, "horizonte", E.horiz); E.pe = num(L, "pe", E.pe);
        E.zp = num(L, "zp", E.zp); E.f = num(L, "f", E.f);
    }
    lua_pop(L, 1);
    lua_getfield(L, -1, "pesos"); soma_pesos(L); lua_pop(L, 1);
    lua_getfield(L, -1, "cores");
    if (lua_istable(L, -1)) { lua_getfield(L, -1, cor); soma_pesos(L); lua_pop(L, 1); }
    lua_close(L);
}

/* peso do token pelo nome: a chave mais longa que aparece no nome */
static float peso(const char *nome)
{
    char n[64]; size_t j = 0;
    for (; nome[j] && j + 1 < sizeof n; j++) n[j] = nome[j] == '_' ? ' ' : (char)tolower((unsigned char)nome[j]);
    n[j] = 0;
    float w = 0; size_t melhor = 0;
    for (int i = 0; i < E.np; i++) {
        size_t l = strlen(E.p[i].chave);
        if (l > melhor && strstr(n, E.p[i].chave)) { melhor = l; w = E.p[i].peso; }
    }
    return w;
}

/* tela -> chão, em tiles, relativo ao personagem (gx: direita, gy: frente) */
static int chao(const AiAlvo *a, int W, int H, double *gx, double *gy)
{
    double yh = E.horiz * H, yp = E.pe * H;
    if (a->y <= yh + 2) return 0;
    double z = E.zp * (yp - yh) / (a->y - yh);
    *gy = z - E.zp;
    *gx = (a->x - W / 2.0) / (E.f * W) * z;
    return 1;
}

/* ---------- movimento ---------- */
static double px, py;   /* posição estimada (tiles) a partir da origem */

static int anda(double dx, double dy)
{
    double d = hypot(dx, dy);
    if (d < 0.3) return dormir(30);
    if (d > E.passo) { dx *= E.passo / d; dy *= E.passo / d; }
    int kx = dx > 0 ? SC_D : SC_A, ky = dy > 0 ? SC_W : SC_S;
    double ax = fabs(dx), ay = fabs(dy), diag = ax < ay ? ax : ay;
    /* na diagonal anda d tiles no total: pra avançar 'diag' em cada eixo, segura diag*√2 */
    if (diag > 0.2 && !in_anda(diag * M_SQRT2, kx, ky)) return 0;
    if (diag <= 0.2) diag = 0;
    if (ax - diag > 0.2 && !in_anda(ax - diag, kx, 0)) return 0;
    if (ay - diag > 0.2 && !in_anda(ay - diag, ky, 0)) return 0;
    px += dx; py += dy;
    return 1;
}

static const char *cor_da_variante(const char *padrao)
{
    const char *s = padrao + 9;   /* depois de "AI Gather" */
    while (*s == ' ' || *s == '-' || *s == '_') s++;
    if (!_strnicmp(s, "red", 3)) return "red";
    if (!_strnicmp(s, "blue", 4)) return "blue";
    if (!_strnicmp(s, "white", 5)) return "white";
    return "normal";
}

int ai_gather_rodar(const Viagem *v)
{
    const char *cor = cor_da_variante(v->padrao);
    carrega(cor);
    double tam = v->tamanho > 0 ? v->tamanho : 1;
    double R = E.raio * (tam < 0.5 ? 0.5 : tam > 2 ? 2 : tam) * E.margem;
    if (v->sprinkler_local != SPK_CENTRO) R *= 0.6;   /* origem fora do centro: sem saber pra onde, encolhe */
    LOG("AI Gather (%s): raio %.1f tiles, %d pesos.", cor, R, E.np);
    px = py = 0;
    double ultimo_centro = agora_ms();
    int anel = 0;

    for (;;) {
        RECT r; Img im; AiAlvo a[32]; int n = 0, W = 0, H = 0;
        if (rbx_cliente(&r) && tela_capturar(&im, 0, 0, r.right - r.left, r.bottom - r.top)) {
            W = im.w; H = im.h;
            n = ai_detectar(&im, a, 32);
            img_liberar(&im);
        }
        /* âncora: sprinkler visível corrige a posição (ele está na origem) */
        for (int i = 0; i < n; i++) {
            double gx, gy;
            if (a[i].tipo >= 0 && a[i].conf >= E.conf && strstr(ai_nome(a[i].tipo), "prinkler")
                && chao(&a[i], W, H, &gx, &gy)) {
                px = 0.5 * px - 0.5 * gx; py = 0.5 * py - 0.5 * gy;
                break;
            }
        }
        if (agora_ms() - ultimo_centro > E.recentrar * 1000.0) {
            while (hypot(px, py) > 0.5) if (!anda(-px, -py)) return 0;
            ultimo_centro = agora_ms();
            continue;
        }
        /* melhor alvo: peso / (1 + distância) dentro do raio */
        double bx = 0, by = 0, melhor = 0;
        for (int i = 0; i < n; i++) {
            double gx, gy;
            if (a[i].tipo < 0 || a[i].conf < E.conf || !chao(&a[i], W, H, &gx, &gy)) continue;
            double w = peso(ai_nome(a[i].tipo));
            if (w <= 0 || hypot(px + gx, py + gy) > R) continue;
            double s = w / (1 + 0.15 * hypot(gx, gy));
            if (s > melhor) { melhor = s; bx = gx; by = gy; }
        }
        if (melhor > 0) {
            if (!anda(bx, by)) return 0;
        } else {
            /* sem alvo: anel de 8 pontos a meio raio, pra não parar de coletar */
            double ang = anel++ % 8 * M_PI / 4;
            if (!anda(R * 0.5 * cos(ang) - px, R * 0.5 * sin(ang) - py)) return 0;
        }
        if (!dormir(30)) return 0;
    }
}
