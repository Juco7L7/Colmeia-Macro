/* config.ini: chaves gerais no topo, depois um bloco [campo] por parada da rotação.
 *   hive = 3
 *   velocidade = 28
 *   [campo]
 *   nome = pinetree
 *   padrao = Snake
 *   ... */
#include "colmeia.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

Config cfg;

void viagem_padrao(Viagem *v, const char *campo)
{
    memset(v, 0, sizeof *v);
    snprintf(v->campo, sizeof v->campo, "%s", campo);
    strcpy(v->padrao, "Snake");
    v->tamanho = 1.0;
    v->reps = 2;
    v->minutos = 15;
    v->mochila = 95;
    v->sprinkler_local = SPK_CENTRO;   /* Natro: FieldSprinklerLoc = Center */
    v->sprinkler_dist = 10;            /* Natro: FieldSprinklerDist = 10    */
}

/* nomes gravados no config.ini (o Natro usa Center/Upper Left/...) */
static const char *const NOMES_LOCAL[] = {
    "centro", "cima", "baixo", "esquerda", "direita",
    "cima_esquerda", "cima_direita", "baixo_esquerda", "baixo_direita"};
static const char *const NOMES_TIPO[] = {
    "nenhum", "basic", "silver", "golden", "diamond", "supreme"};
#define NNOMES(a) ((int)(sizeof a / sizeof *a))

const char *spk_local_nome(int l) { return l >= 0 && l < NNOMES(NOMES_LOCAL) ? NOMES_LOCAL[l] : "centro"; }
const char *spk_tipo_nome(int t)  { return t >= 0 && t < NNOMES(NOMES_TIPO) ? NOMES_TIPO[t] : "nenhum"; }

/* aceita o nome (com _ ou espaço, e os do Natro: Upper Left...) ou o número */
static int nome_ou_numero(const char *v, const char *const *nomes, int n, int padrao)
{
    if (isdigit((unsigned char)*v)) { int i = atoi(v); return i >= 0 && i < n ? i : padrao; }
    char s[32];
    size_t j = 0;
    for (; *v && j + 1 < sizeof s; v++) s[j++] = (*v == ' ' || *v == '-') ? '_' : (char)tolower((unsigned char)*v);
    s[j] = 0;
    static const struct { const char *natro, *nosso; } TRAD[] = {
        {"center", "centro"}, {"upper", "cima"}, {"lower", "baixo"}, {"left", "esquerda"}, {"right", "direita"},
        {"upper_left", "cima_esquerda"}, {"upper_right", "cima_direita"},
        {"lower_left", "baixo_esquerda"}, {"lower_right", "baixo_direita"}, {"none", "nenhum"}};
    for (size_t t = 0; t < sizeof TRAD / sizeof *TRAD; t++)
        if (!strcmp(s, TRAD[t].natro)) { snprintf(s, sizeof s, "%s", TRAD[t].nosso); break; }
    for (int i = 0; i < n; i++) if (!strcmp(s, nomes[i])) return i;
    return padrao;
}

void cfg_padrao(Config *c)
{
    memset(c, 0, sizeof *c);
    viagem_padrao(&c->campos[0], "pinetree");
    c->ncampos = 1;
    strcpy(c->metodo, "walk");
    c->velocidade = 28.0;
    c->hive = 1;
    c->hive_slots = 50;
    c->espera_reset_ms = 7000;
    c->max_conversao_s = 300;
    c->abrir_jogo = 1;
    c->reconectar = 1;
    c->corrigir_deriva = 1;            /* Natro: FieldDriftCheck = 1 */
    c->sprinkler_tipo = SPK_BASIC;     /* todo mundo começa com o Basic (o Natro vem com Supreme) */
    c->sprinkler_slot = 1;             /* Natro: tecla 1 */
    extras_padrao(&c->extras);
}

static char *apara(char *s)
{
    while (isspace((unsigned char)*s)) s++;
    char *f = s + strlen(s);
    while (f > s && isspace((unsigned char)f[-1])) *--f = 0;
    return s;
}

static double tamanho(const char *v)
{
    if (!_stricmp(v, "XS")) return 0.25;
    if (!_stricmp(v, "S"))  return 0.5;
    if (!_stricmp(v, "M"))  return 1.0;
    if (!_stricmp(v, "L"))  return 1.5;
    if (!_stricmp(v, "XL")) return 2.0;
    double d = atof(v);
    return d > 0 ? d : 1.0;
}

#define COPIA(dst, v) snprintf(dst, sizeof dst, "%s", v)

/* chave de um campo; devolve 0 se não for chave de campo */
static int chave_viagem(Viagem *w, const char *k, const char *v)
{
    if      (!_stricmp(k, "nome") || !_stricmp(k, "campo")) COPIA(w->campo, v);
    else if (!_stricmp(k, "padrao"))      COPIA(w->padrao, v);
    else if (!_stricmp(k, "tamanho"))     w->tamanho = tamanho(v);
    else if (!_stricmp(k, "reps"))        w->reps = atoi(v);
    else if (!_stricmp(k, "minutos") || !_stricmp(k, "ate_minutos")) w->minutos = atoi(v);
    else if (!_stricmp(k, "mochila") || !_stricmp(k, "ate_mochila")) w->mochila = atoi(v);
    else if (!_stricmp(k, "girar"))       w->girar = atoi(v);
    else if (!_stricmp(k, "inverter_fb")) w->inverter_fb = atoi(v);
    else if (!_stricmp(k, "inverter_lr")) w->inverter_lr = atoi(v);
    else if (!_stricmp(k, "canto"))       w->canto = atoi(v);
    else if (!_stricmp(k, "sprinkler_local")) w->sprinkler_local = nome_ou_numero(v, NOMES_LOCAL, NNOMES(NOMES_LOCAL), SPK_CENTRO);
    else if (!_stricmp(k, "sprinkler_dist"))  w->sprinkler_dist = atoi(v);
    else return 0;
    return 1;
}

static int limita(int v, int min, int max) { return v < min ? min : v > max ? max : v; }

int cfg_carregar(Config *c, const char *arquivo)
{
    FILE *f = fopen(arquivo, "r");
    if (!f) return 0;
    Viagem antigo;                       /* config velha, sem [campo] */
    viagem_padrao(&antigo, "pinetree");
    int tem_antigo = 0;
    c->ncampos = 0;
    Viagem *atual = NULL;
    int em_extras = 0;

    char linha[512];
    while (fgets(linha, sizeof linha, f)) {
        char *s = apara(linha);
        if (!strncmp(s, "\xEF\xBB\xBF", 3)) s += 3;
        if (!*s || *s == '#' || *s == ';') continue;
        if (*s == '[') {
            atual = NULL;
            em_extras = !_strnicmp(s, "[extras]", 8);
            if (!_strnicmp(s, "[campo]", 7) && c->ncampos < MAX_CAMPOS) {
                atual = &c->campos[c->ncampos++];
                viagem_padrao(atual, "pinetree");
            }
            continue;
        }
        char *eq = strchr(s, '=');
        if (!eq) continue;
        *eq = 0;
        char *k = apara(s), *v = apara(eq + 1);
        if (atual) { chave_viagem(atual, k, v); continue; }
        if (em_extras) { extras_chave(&c->extras, k, v); continue; }
        if      (!_stricmp(k, "metodo"))          { COPIA(c->metodo, v); _strlwr(c->metodo); }
        else if (!_stricmp(k, "velocidade"))      c->velocidade = atof(v);
        else if (!_stricmp(k, "hive") || !_stricmp(k, "slot")) c->hive = atoi(v);
        else if (!_stricmp(k, "abelhas") || !_stricmp(k, "hive_slots")) c->hive_slots = atoi(v);
        else if (!_stricmp(k, "offset_y"))        c->offset_y = atoi(v);
        else if (!_stricmp(k, "espera_reset_ms")) c->espera_reset_ms = atoi(v);
        else if (!_stricmp(k, "max_conversao_s")) c->max_conversao_s = atoi(v);
        else if (!_stricmp(k, "abrir_jogo"))      c->abrir_jogo = atoi(v);
        else if (!_stricmp(k, "reconectar"))      c->reconectar = atoi(v) != 0;
        else if (!_stricmp(k, "corrigir_deriva")) c->corrigir_deriva = atoi(v) != 0;
        else if (!_stricmp(k, "abrir_navegador")) c->abrir_navegador = atoi(v) != 0;
        else if (!_stricmp(k, "servidor"))        COPIA(c->servidor, v);
        else if (!_stricmp(k, "sprinkler") || !_stricmp(k, "sprinkler_tipo"))
            c->sprinkler_tipo = nome_ou_numero(v, NOMES_TIPO, NNOMES(NOMES_TIPO), SPK_BASIC);
        else if (!_stricmp(k, "sprinkler_slot"))  c->sprinkler_slot = atoi(v);
        else if (!_stricmp(k, "preset"))          COPIA(c->preset, v);
        else if (chave_viagem(&antigo, k, v))     tem_antigo = 1;
    }
    fclose(f);

    if (c->ncampos == 0) {
        c->campos[0] = antigo;
        c->ncampos = 1;
        (void)tem_antigo;
    }
    for (int i = 0; i < c->ncampos; i++) {
        Viagem *w = &c->campos[i];
        w->reps = limita(w->reps, 1, 20);
        w->minutos = limita(w->minutos, 1, 600);
        w->mochila = limita(w->mochila, 5, 100);
        w->girar = limita(w->girar, -8, 8);
        w->sprinkler_dist = limita(w->sprinkler_dist, 1, 10);
    }
    c->sprinkler_slot = limita(c->sprinkler_slot, 1, 7);
    if (strcmp(c->metodo, "walk") && strcmp(c->metodo, "cannon"))
        strcpy(c->metodo, "walk");               /* só esses dois existem nas rotas */
    c->hive = limita(c->hive, 1, 6);
    c->hive_slots = limita(c->hive_slots, 1, 50);
    if (c->velocidade <= 0) c->velocidade = 28.0;
    return 1;
}

int cfg_salvar(const Config *c, const char *arquivo)
{
    char tmp[MAX_PATH];
    snprintf(tmp, sizeof tmp, "%s.tmp", arquivo);
    FILE *f = fopen(tmp, "w");
    if (!f) return 0;
    fprintf(f, "# Colmeia — salvo pela janela\n"
               "hive = %d\nabelhas = %d\nvelocidade = %g\nmetodo = %s\n"
               "abrir_jogo = %d\nabrir_navegador = %d\nreconectar = %d\ncorrigir_deriva = %d\nservidor = %s\n"
               "offset_y = %d\nespera_reset_ms = %d\nmax_conversao_s = %d\n"
               "sprinkler = %s\nsprinkler_slot = %d\npreset = %s\n",
            c->hive, c->hive_slots, c->velocidade, c->metodo,
            c->abrir_jogo, c->abrir_navegador, c->reconectar, c->corrigir_deriva, c->servidor,
            c->offset_y, c->espera_reset_ms, c->max_conversao_s,
            spk_tipo_nome(c->sprinkler_tipo), c->sprinkler_slot, c->preset);
    for (int i = 0; i < c->ncampos; i++) {
        const Viagem *w = &c->campos[i];
        fprintf(f, "\n[campo]\nnome = %s\npadrao = %s\ntamanho = %g\nreps = %d\nminutos = %d\n"
                   "mochila = %d\ngirar = %d\ninverter_fb = %d\ninverter_lr = %d\ncanto = %d\n"
                   "sprinkler_local = %s\nsprinkler_dist = %d\n",
                w->campo, w->padrao, w->tamanho, w->reps, w->minutos,
                w->mochila, w->girar, w->inverter_fb, w->inverter_lr, w->canto,
                spk_local_nome(w->sprinkler_local), w->sprinkler_dist);
    }
    fprintf(f, "\n[extras]\n");
    extras_salvar(f, &c->extras);
    fclose(f);
    return MoveFileExA(tmp, arquivo, MOVEFILE_REPLACE_EXISTING) != 0;
}

/* pega só o código alfanumérico do link: nada do texto colado vai pro ShellExecute */
static int codigo_depois(const char *s, const char *marca, char *out, size_t n)
{
    const char *p = strstr(s, marca);
    if (!p) return 0;
    p += strlen(marca);
    size_t i = 0;
    while (*p && isalnum((unsigned char)*p) && i + 1 < n) out[i++] = *p++;
    out[i] = 0;
    return i >= 8;
}

/* "roblox://placeID=..." só abre o app na tela inicial; "experiences/start"
 * entra direto no jogo (deep link documentado pelo Roblox, aceita linkCode).
 * Devolve 1 = servidor público, 2 = privado/compartilhado. */
int cfg_url_servidor(const Config *c, char *url, size_t n)
{
    char cod[80];
    int nav = c->abrir_navegador;
    /* abrir_navegador: o link https do site (o RunBrowser do Natro), que o navegador
     * passa pro Roblox; senão o deep link roblox:// direto pro app */
    if (codigo_depois(c->servidor, "privateServerLinkCode=", cod, sizeof cod)) {
        if (nav) snprintf(url, n, "https://www.roblox.com/games/" PLACE_BSS "/?privateServerLinkCode=%s", cod);
        else snprintf(url, n, "roblox://experiences/start?placeId=" PLACE_BSS "&linkCode=%s", cod);
        return 2;
    }
    if (codigo_depois(c->servidor, "code=", cod, sizeof cod)) {   /* roblox.com/share?code=...&type=Server */
        if (nav) snprintf(url, n, "https://www.roblox.com/share?code=%s&type=Server", cod);
        else snprintf(url, n, "roblox://navigation/share_links?code=%s&type=Server", cod);
        return 2;
    }
    if (nav) snprintf(url, n, "https://www.roblox.com/games/start?placeId=" PLACE_BSS);
    else snprintf(url, n, "roblox://experiences/start?placeId=" PLACE_BSS);
    return 1;
}
