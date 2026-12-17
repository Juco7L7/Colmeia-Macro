/* importar.c — sessão FERRAMENTAS: importar padrão .ahk (Natro Macro / comunidade)
 * dentro do app, sem Python. O conversor é tools/conversor_padrao.lua (porte fiel
 * do tools/converter.py), embutido no exe pelo core/importar.rc e rodado num Lua
 * próprio só com base/string/table/math (sem io, sem as funções de movimento).
 * Depois de converter, o padrão roda numa simulação seca (igual à prévia da UI);
 * só se ela terminar bem e fizer alguma coisa (tecla ou espera) é que vira
 * padroes\<nome>.lua. */
#include "colmeia.h"
#include <stdlib.h>
#include <string.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#define MAX_AHK (1 << 20)        /* padrão com mais de 1 MiB não é padrão */
#define MAX_EVENTOS 20000

static void msg(char *erro, int n, const char *fmt, const char *a)
{
    if (erro && n > 0) snprintf(erro, n, fmt, a ? a : "");
}

int padrao_nome_ok(const char *nome)
{
    size_t n = nome ? strlen(nome) : 0;
    if (n < 1 || n > 60) return 0;
    for (size_t i = 0; i < n; i++) {
        char c = nome[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
            return 0;
    }
    return 1;
}

int padrao_existe(const char *nome)
{
    if (!padrao_nome_ok(nome)) return 0;
    char arq[MAX_PATH];
    snprintf(arq, sizeof arq, "%s\\padroes\\%s.lua", g_base, nome);
    return GetFileAttributesA(arq) != INVALID_FILE_ATTRIBUTES;
}

/* caminho em UTF-8 (o que a UI costuma ter); se não for UTF-8 válido, tenta ANSI */
static FILE *abre(const char *arq, const char *modo)
{
    wchar_t w[MAX_PATH], wm[8];
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, arq, -1, w, MAX_PATH) > 0) {
        MultiByteToWideChar(CP_UTF8, 0, modo, -1, wm, 8);
        FILE *f = _wfopen(w, wm);
        if (f) return f;
    }
    return fopen(arq, modo);
}

static char *le_arquivo(const char *arq, size_t *n, char *erro, int ne)
{
    FILE *f = abre(arq, "rb");
    if (!f) { msg(erro, ne, "não consegui abrir %s", arq); return NULL; }
    char *buf = malloc(MAX_AHK + 1);
    size_t lido = buf ? fread(buf, 1, MAX_AHK + 1, f) : 0;
    fclose(f);
    if (!buf) { msg(erro, ne, "sem memória%s", NULL); return NULL; }
    if (lido > MAX_AHK) { free(buf); msg(erro, ne, "arquivo grande demais pra ser um padrão%s", NULL); return NULL; }
    buf[lido] = 0;
    if (memchr(buf, 0, lido)) { free(buf); msg(erro, ne, "%s não é texto", arq); return NULL; }
    *n = lido;
    return buf;
}

/* AHK -> texto Lua (malloc) ou NULL com o motivo em erro */
char *padrao_converter_ahk(const char *texto, size_t n, char *erro, int ne)
{
    HRSRC r = FindResourceA(NULL, "CONVERSOR_PADRAO", (LPCSTR)RT_RCDATA);
    HGLOBAL g = r ? LoadResource(NULL, r) : NULL;
    const char *src = g ? LockResource(g) : NULL;
    if (!src) { msg(erro, ne, "o conversor não está embutido no exe%s", NULL); return NULL; }
    DWORD tam = SizeofResource(NULL, r);

    lua_State *L = luaL_newstate();
    if (!L) { msg(erro, ne, "sem memória%s", NULL); return NULL; }
    static const luaL_Reg libs[] = {
        {LUA_GNAME, luaopen_base}, {LUA_MATHLIBNAME, luaopen_math},
        {LUA_STRLIBNAME, luaopen_string}, {LUA_TABLIBNAME, luaopen_table}, {NULL, NULL}};
    for (const luaL_Reg *l = libs; l->func; l++) {
        luaL_requiref(L, l->name, l->func, 1);
        lua_pop(L, 1);
    }
    static const char *proibidos[] = {"dofile", "loadfile", "load", "require", "collectgarbage", NULL};
    for (int i = 0; proibidos[i]; i++) { lua_pushnil(L); lua_setglobal(L, proibidos[i]); }

    char *saida = NULL;
    if (luaL_loadbuffer(L, src, tam, "=conversor_padrao") != LUA_OK || lua_pcall(L, 0, 1, 0) != LUA_OK) {
        msg(erro, ne, "conversor quebrado: %s", lua_tostring(L, -1));
    } else {
        lua_pushlstring(L, texto, n);
        if (lua_pcall(L, 1, 2, 0) != LUA_OK) {
            msg(erro, ne, "erro no conversor: %s", lua_tostring(L, -1));
        } else if (lua_isstring(L, -2)) {
            size_t k;
            const char *s = lua_tolstring(L, -2, &k);
            saida = malloc(k + 1);
            if (saida) { memcpy(saida, s, k); saida[k] = 0; }
            else msg(erro, ne, "sem memória%s", NULL);
        } else {
            msg(erro, ne, "não sei converter: %s", lua_tostring(L, -1));
        }
    }
    lua_close(L);
    return saida;
}

static const char *base_nome(const char *p)
{
    const char *b = p;
    for (const char *s = p; *s; s++) if (*s == '\\' || *s == '/') b = s + 1;
    return b;
}

int padrao_importar_ahk(const char *arquivo_ahk, const char *nome, char *erro, int n)
{
    if (erro && n > 0) erro[0] = 0;
    if (!padrao_nome_ok(nome)) {
        msg(erro, n, "nome inválido: use só letras, números, _ e - (até 60)%s", NULL);
        return 0;
    }
    size_t tam;
    char *ahk = le_arquivo(arquivo_ahk, &tam, erro, n);
    if (!ahk) return 0;
    char *lua = padrao_converter_ahk(ahk, tam, erro, n);
    free(ahk);
    if (!lua) return 0;

    char pasta[MAX_PATH], tmp[MAX_PATH], final[MAX_PATH];
    snprintf(pasta, sizeof pasta, "%s\\padroes", g_base);
    CreateDirectoryA(pasta, NULL);
    snprintf(tmp, sizeof tmp, "%s\\~importando_%s.lua", pasta, nome);
    snprintf(final, sizeof final, "%s\\%s.lua", pasta, nome);
    FILE *f = fopen(tmp, "wb");
    if (!f) { free(lua); msg(erro, n, "não consegui gravar em %s", pasta); return 0; }
    fprintf(f, "-- importado de %s (AHK convertido pela Colmeia; vale a licença do arquivo original)\n%s\n",
            base_nome(arquivo_ahk), lua);
    fclose(f);
    free(lua);

    /* simulação seca, como a prévia: nada é apertado, os eventos vão pro buffer */
    Evento *ev = malloc(sizeof(Evento) * MAX_EVENTOS);
    if (!ev) { DeleteFileA(tmp); msg(erro, n, "sem memória%s", NULL); return 0; }
    int seco = g_seco, ngrav = g_ngrav, maxgrav = g_maxgrav;
    double tsim = g_tempo_sim;
    Evento *grav = g_grav;
    g_seco = 1; g_tempo_sim = 0;
    g_grav = ev; g_ngrav = 0; g_maxgrav = MAX_EVENTOS;
    int r = script_uma_vez(tmp);
    int eventos = g_ngrav;
    double ms = g_tempo_sim;
    g_seco = seco; g_tempo_sim = tsim; g_grav = grav; g_ngrav = ngrav; g_maxgrav = maxgrav;
    free(ev);

    if (r != 1) {
        DeleteFileA(tmp);
        msg(erro, n, r == 0 ? "a simulação passou de 30 min ou foi interrompida%s"
                            : "a simulação do padrão deu erro (detalhes no log)%s", NULL);
        return 0;
    }
    if (eventos == 0 && ms <= 0) {         /* parado de propósito (Stationary) vale; vazio não */
        DeleteFileA(tmp);
        msg(erro, n, "o padrão convertido não faz nada (sem tecla e sem espera)%s", NULL);
        return 0;
    }
    if (!MoveFileExA(tmp, final, MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileA(tmp);
        msg(erro, n, "não consegui gravar %s", final);
        return 0;
    }
    LOG("Padrão importado: %s -> padroes\\%s.lua (%.1f s por volta na simulação)",
        base_nome(arquivo_ahk), nome, ms / 1000);
    return 1;
}
