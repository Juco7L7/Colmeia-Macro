/* extras.c — o que o Natro faz além da coleta, sem ler texto da tela:
 *   - hotbar: slots 1-7 por tempo (sempre / só coletando / só na hive)
 *   - coletáveis com cooldown (Wealth Clock, dispensers, Ant/Robo Pass)
 *   - planters manuais (3 vagas): planta pela hotbar, colhe com E quando vence
 *   - caça por tempo (bug runs do nm_Bugrun): vai pro campo, luta N s, reseta
 *   - field boosters (Blue, Red, Mountain Top) com cooldown
 *   - itens durante a coleta: glitter, micro-converter, enzymes
 *   - Mondo Chick: nada no Mountain Top nos minutos 0-15 de cada hora
 *
 * Tudo parte da hive (câmera OLHANDO PRA HIVE, como no Natro), roda uma rota
 * e volta com o reset + alinhamento do macro (macro_resetar).
 * Sem a tela, não dá pra confirmar que pegou: marca como feito e só tenta de
 * novo quando o cooldown vencer. Último uso e planters ficam em
 * build\estado_extras.ini (sobrevive a fechar o macro). */
#include "colmeia.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <time.h>
#include <stdarg.h>
#include <math.h>

/* cooldowns do Natro (submacros_natro_macro.ahk: nm_Clock, nm_HoneyDis..., BoosterCooldown, nm_Bugrun) */
const ExtraTarefa EXTRAS_TAREFAS[EX_NTAREFAS] = {
    [EX_CLOCK]          = {"clock",          "Wealth Clock",          "coletaveis/clock",         3600,  TIPO_COLETAVEL, NULL},
    [EX_HONEYDIS]       = {"honeydis",       "Honey Dispenser",       "coletaveis/honeydis",      3600,  TIPO_COLETAVEL, NULL},
    [EX_TREATDIS]       = {"treatdis",       "Treat Dispenser",       "coletaveis/treatdis",      3600,  TIPO_COLETAVEL, NULL},
    [EX_BLUEBERRYDIS]   = {"blueberrydis",   "Blueberry Dispenser",   "coletaveis/blueberrydis",  14400, TIPO_COLETAVEL, NULL},
    [EX_STRAWBERRYDIS]  = {"strawberrydis",  "Strawberry Dispenser",  "coletaveis/strawberrydis", 14400, TIPO_COLETAVEL, NULL},
    [EX_COCONUTDIS]     = {"coconutdis",     "Coconut Dispenser",     "coletaveis/coconutdis",    14400, TIPO_COLETAVEL, NULL},
    [EX_GLUEDIS]        = {"gluedis",        "Glue Dispenser",        "coletaveis/gluedis",       79200, TIPO_COLETAVEL, NULL},
    [EX_ROYALJELLYDIS]  = {"royaljellydis",  "Royal Jelly Dispenser", "coletaveis/royaljellydis", 79200, TIPO_COLETAVEL, NULL},
    [EX_ANTPASS]        = {"antpass",        "Ant Pass Dispenser",    "coletaveis/antpass",       7200,  TIPO_COLETAVEL, NULL},
    [EX_ROBOPASS]       = {"robopass",       "Robo Pass Dispenser",   "coletaveis/robopass",      79200, TIPO_COLETAVEL, NULL},
    [EX_BOOST_BLUE]     = {"boost_blue",     "Blue Field Booster",    "boost/blue",               2700,  TIPO_BOOST, NULL},
    [EX_BOOST_RED]      = {"boost_red",      "Red Field Booster",     "boost/red",                2700,  TIPO_BOOST, NULL},
    [EX_BOOST_MOUNTAIN] = {"boost_mountain", "Mountain Top Booster",  "boost/mountain",           2700,  TIPO_BOOST, NULL},
    [EX_CACA_LADYBUG]   = {"caca_ladybug",   "Ladybugs",      NULL, 330,  TIPO_CACA, "strawberry mushroom clover"},
    [EX_CACA_RHINO]     = {"caca_rhino",     "Rhino Beetles", NULL, 330,  TIPO_CACA, "blueflower clover bamboo pineapple"},
    [EX_CACA_SPIDER]    = {"caca_spider",    "Spider",        NULL, 1830, TIPO_CACA, "spider"},
    [EX_CACA_MANTIS]    = {"caca_mantis",    "Mantis",        NULL, 1230, TIPO_CACA, "pineapple pinetree"},
    [EX_CACA_SCORPION]  = {"caca_scorpion",  "Scorpions",     NULL, 1230, TIPO_CACA, "rose"},
    [EX_CACA_WEREWOLF]  = {"caca_werewolf",  "Werewolf",      NULL, 3630, TIPO_CACA, "pumpkin"},
    /* nm_Honeystorm e as funções de Beesmas do Natro: andar + E (+ saque) */
    [EX_HONEYSTORM]     = {"honeystorm",     "Honeystorm",            "coletaveis/honeystorm",  14400, TIPO_COLETAVEL, NULL},
    [EX_STOCKINGS]      = {"stockings",      "Stockings",             "coletaveis/stockings",   3600,  TIPO_COLETAVEL, NULL},
    [EX_WREATH]         = {"wreath",         "Honey Wreath",          "coletaveis/wreath",      1800,  TIPO_COLETAVEL, NULL},
    [EX_FEAST]          = {"feast",          "Beesmas Feast",         "coletaveis/feast",       5400,  TIPO_COLETAVEL, NULL},
    [EX_GINGERBREAD]    = {"gingerbread",    "Gingerbread House",     "coletaveis/gingerbread", 7200,  TIPO_COLETAVEL, NULL},
    [EX_SNOWMACHINE]    = {"snowmachine",    "Snow Machine",          "coletaveis/snowmachine", 7200,  TIPO_COLETAVEL, NULL},
    [EX_CANDLES]        = {"candles",        "Candles",               "coletaveis/candles",     14400, TIPO_COLETAVEL, NULL},
    [EX_SAMOVAR]        = {"samovar",        "Samovar",               "coletaveis/samovar",     21600, TIPO_COLETAVEL, NULL},
    [EX_LIDART]         = {"lidart",         "Lid Art",               "coletaveis/lidart",      28800, TIPO_COLETAVEL, NULL},
    [EX_GUMMYBEACON]    = {"gummybeacon",    "Gummy Beacon",          "coletaveis/gummybeacon", 28800, TIPO_COLETAVEL, NULL},
    [EX_RBPDELEVEL]     = {"rbpdelevel",     "Robo Bear Party Delevel", "coletaveis/rbpdelevel", 10800, TIPO_COLETAVEL, NULL},
    /* bosses do nm_Bugrun (MonsterRespawnTime = 0) */
    [EX_BOSS_KINGBEETLE] = {"boss_kingbeetle", "King Beetle",   NULL, 86400,  TIPO_BOSS, NULL},
    [EX_BOSS_TUNNELBEAR] = {"boss_tunnelbear", "Tunnel Bear",   NULL, 172800, TIPO_BOSS, NULL},
    [EX_BOSS_SNAIL]      = {"boss_snail",      "Stump Snail",   NULL, 345600, TIPO_BOSS, NULL},
    [EX_BOSS_COCOCRAB]   = {"boss_cococrab",   "Coconut Crab",  NULL, 129600, TIPO_BOSS, NULL},
    [EX_HONEYLB]         = {"honeylb",         "Daily Honey LB", "coletaveis/honeylb", 72000, TIPO_FOTO, NULL},
    /* leva 5 */
    [EX_BOSS_COMMANDO]   = {"boss_commando",   "Commando Chick", NULL, 1800, TIPO_BOSS, NULL},
    [EX_MONDO]           = {"mondo",           "Mondo Chick",    "mountaintop", 960, TIPO_ESPECIAL, NULL},
    [EX_ANTCHALLENGE]    = {"antchallenge",    "Ant Challenge",  "coletaveis/antpass", 7200, TIPO_ESPECIAL, NULL},
    [EX_SHRINE]          = {"shrine",          "Wind Shrine",    "coletaveis/windshrine", 3600, TIPO_ESPECIAL, NULL},
    [EX_STICKERPRINTER]  = {"stickerprinter",  "Sticker Printer", "coletaveis/stickerprinter", 3600, TIPO_ESPECIAL, NULL},
    [EX_STICKERSTACK]    = {"stickerstack",    "Sticker Stack",  "coletaveis/stickerstack", 900, TIPO_ESPECIAL, NULL},
    [EX_VICIOUS]         = {"vicious",         "Vicious Bee",    NULL, 600, TIPO_ESPECIAL, NULL},
};

static int boss_rotas_ok(int i);
static void chaser_depois(const Extras *e, int i);
static void afb_tick(const Extras *e, unsigned *feitos);

/* rotas do Natro que só existem de canhão (o Natro pula no método walk) */
static int so_canhao(int i)
{
    return i == EX_ROYALJELLYDIS || i == EX_GUMMYBEACON || i == EX_RBPDELEVEL;
}

/* ordem dos campos na caça (a do nm_Bugrun); campo repetido é visitado uma vez só */
static const char *ORDEM_CACA[] = {
    "spider", "strawberry", "mushroom", "clover", "blueflower", "bamboo",
    "pineapple", "pumpkin", "pinetree", "rose", NULL};

static const char *NOMES_QUANDO[] = {"sempre", "coletando", "hive"};

/* barra de vida do RECONHECIMENTO (o nm_HealthDetection do Natro) */
int (*extras_bicho_vivo)(int qual) = bicho_vivo;
/* detecção do RECONHECIMENTO: prompt com E que não é trade/Claim Hive/Make Honey.
 * Ainda não confere QUAL objeto (falta print de cada um), então só é chamada
 * com o boneco parado no fim da rota, na frente do objeto. */
int (*extras_prompt_ok)(int qual) = prompt_e_objeto;

static int limita(int v, int min, int max) { return v < min ? min : v > max ? max : v; }

/* "pine tree" / "Pine_Tree" -> "pinetree": só letras e números (vira nome de arquivo) */
static void nome_campo(char *dst, size_t n, const char *v)
{
    size_t i = 0;
    for (; *v && i + 1 < n; v++)
        if (isalnum((unsigned char)*v)) dst[i++] = (char)tolower((unsigned char)*v);
    dst[i] = 0;
}

/* palavra inteira numa lista separada por espaço */
static int tem_palavra(const char *lista, const char *p)
{
    size_t n = strlen(p);
    for (const char *s = lista; (s = strstr(s, p)); s += n)
        if ((s == lista || s[-1] == ' ') && (s[n] == ' ' || !s[n])) return 1;
    return 0;
}

/* ------------------------------------------------ config */

void extras_padrao(Extras *e)
{
    memset(e, 0, sizeof *e);
    for (int i = 0; i < EXTRAS_SLOTS; i++) {
        e->hotbar[i].intervalo_s = 60;
        e->hotbar[i].quando = QUANDO_COLETANDO;
    }
    e->tarefa[EX_CLOCK] = 1;           /* Natro vem com o clock ligado */
    e->boost_espaco_min = 15;
    e->glitter.intervalo_s = 900;
    e->micro.intervalo_s = 0;          /* micro: por padrão só pela mochila */
    e->micro_mochila = 90;
    e->enzimas.intervalo_s = 600;
    e->mondo_evitar = 1;
    e->caca_segundos[EX_CACA_LADYBUG] = 15;
    e->caca_segundos[EX_CACA_RHINO] = 15;
    e->caca_segundos[EX_CACA_SPIDER] = 40;
    e->caca_segundos[EX_CACA_MANTIS] = 30;
    e->caca_segundos[EX_CACA_SCORPION] = 30;
    e->caca_segundos[EX_CACA_WEREWOLF] = 60;
    e->caca_segundos[EX_BOSS_KINGBEETLE] = 120;
    e->caca_segundos[EX_BOSS_TUNNELBEAR] = 90;
    e->caca_segundos[EX_BOSS_SNAIL] = 900;
    e->caca_segundos[EX_BOSS_COCOCRAB] = 240;
    e->caca_segundos[EX_BOSS_COMMANDO] = 120;
    e->caca_segundos[EX_MONDO] = 600;           /* no máximo; o Mondo some no minuto 15 */
    e->caca_segundos[EX_ANTCHALLENGE] = 300;    /* Natro: até 300 s */
    e->afb_renovar_s = 150;
    e->ant_sprinkler_slot = 1;
    e->printer_ovo = 0;
    e->stack_intervalo_s = 900;
    e->shrine_qtd = 1;
    e->vicious_campos = VB_SPIDER | VB_CLOVER;
    e->vicious_diario = 1;
    e->vicious_max_trocas = 5;
    for (int v = 0; v < EXTRAS_PLANTERS; v++) e->planter[v].horas = 2;
    webhook_padrao(&e->webhook);
}

static int quando_de(const char *v)
{
    for (int i = 0; i < 3; i++)
        if (!_stricmp(v, NOMES_QUANDO[i])) return i;
    if (!_stricmp(v, "na_hive") || !_stricmp(v, "at hive")) return QUANDO_HIVE;
    if (!_stricmp(v, "gathering")) return QUANDO_COLETANDO;
    if (!_stricmp(v, "always")) return QUANDO_SEMPRE;
    return limita(atoi(v), 0, 2);
}

/* "glitter_slot" / "glitter_intervalo" */
static int chave_item(ItemTempo *it, const char *pre, const char *k, const char *v, int min_int)
{
    size_t n = strlen(pre);
    if (_strnicmp(k, pre, n) || k[n] != '_') return 0;
    if (!_stricmp(k + n + 1, "slot"))           it->slot = limita(atoi(v), 0, EXTRAS_SLOTS);
    else if (!_stricmp(k + n + 1, "intervalo")) it->intervalo_s = limita(atoi(v), min_int, 86400);
    else return 0;
    return 1;
}

int extras_chave(Extras *e, const char *k, const char *v)
{
    /* hotbarN, hotbarN_intervalo, hotbarN_quando */
    if (!_strnicmp(k, "hotbar", 6) && k[6] >= '1' && k[6] < '1' + EXTRAS_SLOTS) {
        HotbarSlot *h = &e->hotbar[k[6] - '1'];
        const char *r = k + 7;
        if (!*r)                             h->ligado = atoi(v) != 0;
        else if (!_stricmp(r, "_intervalo")) h->intervalo_s = limita(atoi(v), 5, 86400);
        else if (!_stricmp(r, "_quando"))    h->quando = quando_de(v);
        else return 0;
        return 1;
    }
    /* planterN_campo, planterN_slot, planterN_horas */
    if (!_strnicmp(k, "planter", 7) && k[7] >= '1' && k[7] < '1' + EXTRAS_PLANTERS) {
        PlanterVaga *p = &e->planter[k[7] - '1'];
        const char *r = k + 8;
        if (!_stricmp(r, "_campo"))      nome_campo(p->campo, sizeof p->campo, v);
        else if (!_stricmp(r, "_slot"))  p->slot = limita(atoi(v), 0, EXTRAS_SLOTS);
        else if (!_stricmp(r, "_horas")) {
            double h = atof(v);
            p->horas = h < 0.25 ? 0.25 : h > 24 ? 24 : h;
        } else return 0;
        return 1;
    }
    for (int i = 0; i < EX_NTAREFAS; i++) {
        const char *c = EXTRAS_TAREFAS[i].chave;
        size_t n = strlen(c);
        if (!_stricmp(k, c)) { e->tarefa[i] = atoi(v) != 0; return 1; }
        int t = EXTRAS_TAREFAS[i].tipo;
        if ((t == TIPO_CACA || t == TIPO_BOSS || i == EX_MONDO || i == EX_ANTCHALLENGE) && !_strnicmp(k, c, n) && !_stricmp(k + n, "_segundos")) {
            e->caca_segundos[i] = limita(atoi(v), 3, t == TIPO_BOSS ? 7200 : 600);
            return 1;
        }
    }
    if (!_stricmp(k, "boost_espaco_min")) { e->boost_espaco_min = limita(atoi(v), 0, 600); return 1; }
    if (!_stricmp(k, "micro_mochila"))    { e->micro_mochila = limita(atoi(v), 0, 100); return 1; }
    if (!_stricmp(k, "mondo_evitar"))     { e->mondo_evitar = atoi(v) != 0; return 1; }
    /* leva 5 */
    struct { const char *k; int *p, min, max; } ints[] = {
        {"boost_chaser", &e->boost_chaser, 0, 1},       {"afb", &e->afb_ligado, 0, 1},
        {"afb_dice_slot", &e->afb_dice_slot, 0, EXTRAS_SLOTS},
        {"afb_glitter_slot", &e->afb_glitter_slot, 0, EXTRAS_SLOTS},
        {"afb_renovar_s", &e->afb_renovar_s, 10, 900},
        {"afb_dice_max", &e->afb_dice_max, 0, 9999},   {"afb_glitter_max", &e->afb_glitter_max, 0, 9999},
        {"mondo_acao", &e->mondo_acao, 0, 2},
        {"ant_sprinkler_slot", &e->ant_sprinkler_slot, 0, EXTRAS_SLOTS},
        {"printer_ovo", &e->printer_ovo, 0, 4},         {"stack_item", &e->stack_item, 0, 1},
        {"stack_intervalo_s", &e->stack_intervalo_s, 60, 86400},
        {"shrine_qtd", &e->shrine_qtd, 1, 999},
        {"vicious_campos", &e->vicious_campos, 0, 63},  {"vicious_diario", &e->vicious_diario, 0, 1},
        {"vicious_trocar", &e->vicious_trocar, 0, 1},   {"vicious_max_trocas", &e->vicious_max_trocas, 1, 50},
    };
    for (size_t q = 0; q < sizeof ints / sizeof ints[0]; q++)
        if (!_stricmp(k, ints[q].k)) { *ints[q].p = limita(atoi(v), ints[q].min, ints[q].max); return 1; }
    if (!_stricmp(k, "shrine_item")) {     /* nome do item: letras, números e espaço */
        size_t j = 0;
        for (; *v && j + 1 < sizeof e->shrine_item; v++)
            if (isalnum((unsigned char)*v) || *v == ' ') e->shrine_item[j++] = *v;
        e->shrine_item[j] = 0;
        return 1;
    }
    if (webhook_chave(&e->webhook, k, v)) return 1;
    return chave_item(&e->glitter, "glitter", k, v, 5)
        || chave_item(&e->micro, "micro", k, v, 0)
        || chave_item(&e->enzimas, "enzimas", k, v, 5);
}

void extras_salvar(FILE *f, const Extras *e)
{
    fprintf(f, "# hotbar: liga (0/1), segundos entre usos, quando = sempre | coletando | hive\n");
    for (int i = 0; i < EXTRAS_SLOTS; i++) {
        const HotbarSlot *h = &e->hotbar[i];
        fprintf(f, "hotbar%d = %d\nhotbar%d_intervalo = %d\nhotbar%d_quando = %s\n",
                i + 1, h->ligado, i + 1, h->intervalo_s, i + 1, NOMES_QUANDO[limita(h->quando, 0, 2)]);
    }
    fprintf(f, "# coletáveis, boosters e caças (0/1); caça: segundos lutando em cada campo\n");
    for (int i = 0; i < EX_NTAREFAS; i++) {
        fprintf(f, "%s = %d\n", EXTRAS_TAREFAS[i].chave, e->tarefa[i]);
        if (EXTRAS_TAREFAS[i].tipo == TIPO_CACA || EXTRAS_TAREFAS[i].tipo == TIPO_BOSS || i == EX_MONDO || i == EX_ANTCHALLENGE)
            fprintf(f,"%s_segundos = %d\n", EXTRAS_TAREFAS[i].chave, e->caca_segundos[i]);
    }
    fprintf(f, "boost_espaco_min = %d\nmondo_evitar = %d\n", e->boost_espaco_min, e->mondo_evitar);
    fprintf(f, "# planters manuais: campo (nome da rota, vazio = desligado), slot 1-7, horas até colher\n");
    for (int v = 0; v < EXTRAS_PLANTERS; v++)
        fprintf(f, "planter%d_campo = %s\nplanter%d_slot = %d\nplanter%d_horas = %g\n",
                v + 1, e->planter[v].campo, v + 1, e->planter[v].slot, v + 1, e->planter[v].horas);
    fprintf(f, "# itens na coleta: slot 1-7 (0 = desligado) e segundos entre usos\n");
    fprintf(f, "glitter_slot = %d\nglitter_intervalo = %d\n", e->glitter.slot, e->glitter.intervalo_s);
    fprintf(f, "micro_slot = %d\nmicro_intervalo = %d\nmicro_mochila = %d\n",
            e->micro.slot, e->micro.intervalo_s, e->micro_mochila);
    fprintf(f, "enzimas_slot = %d\nenzimas_intervalo = %d\n", e->enzimas.slot, e->enzimas.intervalo_s);
    fprintf(f, "# boost: boost_chaser e afb (Auto Field Boost) precisam da detecção de boost\n");
    fprintf(f, "boost_chaser = %d\nafb = %d\nafb_dice_slot = %d\nafb_glitter_slot = %d\nafb_renovar_s = %d\n"
               "afb_dice_max = %d\nafb_glitter_max = %d\n",
            e->boost_chaser, e->afb_ligado, e->afb_dice_slot, e->afb_glitter_slot, e->afb_renovar_s,
            e->afb_dice_max, e->afb_glitter_max);
    fprintf(f, "# especiais: mondo_acao 0 = buff, 1 = matar, 2 = tag; printer_ovo 0-4 (basic..mythic); stack_item 0 = sticker, 1 = tickets\n");
    fprintf(f, "mondo_acao = %d\nant_sprinkler_slot = %d\nprinter_ovo = %d\nstack_item = %d\nstack_intervalo_s = %d\n"
               "shrine_item = %s\nshrine_qtd = %d\n",
            e->mondo_acao, e->ant_sprinkler_slot, e->printer_ovo, e->stack_item, e->stack_intervalo_s,
            e->shrine_item, e->shrine_qtd);
    fprintf(f, "# vicious_campos: 1 pepper, 2 mountaintop, 4 rose, 8 cactus, 16 spider, 32 clover (some)\n");
    fprintf(f, "vicious_campos = %d\nvicious_diario = %d\nvicious_trocar = %d\nvicious_max_trocas = %d\n",
            e->vicious_campos, e->vicious_diario, e->vicious_trocar, e->vicious_max_trocas);
    webhook_salvar(f, &e->webhook);
}

/* ------------------------------------------------ estado (último uso, em unix) */

static long long ultimo[EX_NTAREFAS];
static int avisado[EX_NTAREFAS];              /* 1 = avisou "sem rota", 2 = avisou outro motivo */
static long long plantado[EXTRAS_PLANTERS];   /* unix de quando plantou; 0 = vaga vazia */
static char plantado_campo[EXTRAS_PLANTERS][32];
static INIT_ONCE estado_once = INIT_ONCE_STATIC_INIT;

static void arquivo_estado(char *dst, size_t n)
{
    snprintf(dst, n, "%s\\build\\estado_extras.ini", g_base);
}

static BOOL CALLBACK estado_carregar(PINIT_ONCE o, PVOID p, PVOID *c)
{
    (void)o; (void)p; (void)c;
    char arq[MAX_PATH], linha[256];
    arquivo_estado(arq, sizeof arq);
    FILE *f = fopen(arq, "r");
    if (!f) return TRUE;
    while (fgets(linha, sizeof linha, f)) {
        char *eq = strchr(linha, '=');
        if (!eq || linha[0] == '#') continue;
        *eq = 0;
        char *k = linha, *v = eq + 1;
        while (*k == ' ') k++;
        for (char *z = k + strlen(k); z > k && z[-1] == ' '; ) *--z = 0;
        for (int i = 0; i < EX_NTAREFAS; i++)
            if (!_stricmp(k, EXTRAS_TAREFAS[i].chave)) ultimo[i] = _atoi64(v);
        if (!_strnicmp(k, "planter", 7) && k[7] >= '1' && k[7] < '1' + EXTRAS_PLANTERS) {
            int i = k[7] - '1';
            if (!k[8]) plantado[i] = _atoi64(v);
            else if (!_stricmp(k + 8, "_campo")) nome_campo(plantado_campo[i], sizeof plantado_campo[i], v);
        }
    }
    fclose(f);
    for (int i = 0; i < EXTRAS_PLANTERS; i++)
        if (!plantado_campo[i][0]) plantado[i] = 0;
    return TRUE;
}

static void carrega(void) { InitOnceExecuteOnce(&estado_once, estado_carregar, NULL, NULL); }

static void estado_salvar(void)
{
    if (g_seco) return;                  /* simulação não grava o estado */
    char arq[MAX_PATH], tmp[MAX_PATH + 8], pasta[MAX_PATH];
    snprintf(pasta, sizeof pasta, "%s\\build", g_base);
    CreateDirectoryA(pasta, NULL);
    arquivo_estado(arq, sizeof arq);
    snprintf(tmp, sizeof tmp, "%s.tmp", arq);
    FILE *f = fopen(tmp, "w");
    if (!f) { LOG("Não consegui gravar o estado dos extras."); return; }
    fprintf(f, "# Colmeia — último uso de cada coletável/booster/caça e planters (segundos unix)\n");
    for (int i = 0; i < EX_NTAREFAS; i++)
        fprintf(f, "%s = %lld\n", EXTRAS_TAREFAS[i].chave, ultimo[i]);
    for (int i = 0; i < EXTRAS_PLANTERS; i++)
        fprintf(f, "planter%d = %lld\nplanter%d_campo = %s\n", i + 1, plantado[i], i + 1, plantado_campo[i]);
    fclose(f);
    MoveFileExA(tmp, arq, MOVEFILE_REPLACE_EXISTING);
}

long long extras_falta_s(int i)
{
    if (i < 0 || i >= EX_NTAREFAS) return 0;
    carrega();
    long long cd = i == EX_STICKERSTACK ? cfg.extras.stack_intervalo_s : EXTRAS_TAREFAS[i].cooldown_s;
    long long d = ultimo[i] + cd - (long long)time(NULL);
    return d < 0 ? 0 : d > cd ? cd : d;          /* relógio voltou: no máximo um cooldown */
}

int extras_planter_estado(int v, char *campo, size_t n, long long *falta_s)
{
    if (v < 0 || v >= EXTRAS_PLANTERS) return 0;
    carrega();
    if (!plantado[v]) return 0;
    if (campo && n) snprintf(campo, n, "%s", plantado_campo[v]);
    if (falta_s) {
        long long d = plantado[v] + (long long)(cfg.extras.planter[v].horas * 3600) - (long long)time(NULL);
        *falta_s = d < 0 ? 0 : d;
    }
    return 1;
}

/* ------------------------------------------------ rotas */

static int existe(const char *arq)
{
    DWORD a = GetFileAttributesA(arq);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

/* rotas\<rel>.lua; devolve o caminho relativo (pra log: o g_base é ANSI e estraga o UTF-8) */
static const char *rota_de(char *dst, size_t n, const char *rel)
{
    snprintf(dst, n, "%s\\rotas\\%s.lua", g_base, rel);
    for (char *p = dst; *p; p++) if (*p == '/') *p = '\\';
    return dst + strlen(g_base) + 1;
}

int extras_rota_existe(int i)
{
    if (i < 0 || i >= EX_NTAREFAS) return 0;
    char arq[MAX_PATH], campo[32];
    const ExtraTarefa *x = &EXTRAS_TAREFAS[i];
    if (x->tipo == TIPO_BOSS) return boss_rotas_ok(i);
    if (i == EX_VICIOUS) {                    /* precisa da rota de algum campo marcado */
        static const char *VB[] = {"pepper", "mountaintop", "rose", "cactus", "spider", "clover"};
        for (int b = 0; b < 6; b++) {
            if (!(cfg.extras.vicious_campos & (1 << b))) continue;
            rota_de(arq, sizeof arq, VB[b]);
            if (existe(arq)) return 1;
        }
        return 0;
    }
    if (x->tipo != TIPO_CACA) {
        rota_de(arq, sizeof arq, x->rota);
        return existe(arq);
    }
    for (const char *s = x->campos; *s; ) {          /* caça: todas as rotas de campo */
        size_t k = strcspn(s, " ");
        snprintf(campo, sizeof campo, "%.*s", (int)k, s);
        rota_de(arq, sizeof arq, campo);
        if (!existe(arq)) return 0;
        s += k + (s[k] == ' ');
    }
    return 1;
}

/* ------------------------------------------------ Mondo Chick */

int extras_campo_proibido(const char *campo)
{
    if (!cfg.extras.mondo_evitar || !campo) return 0;
    char c[32];
    nome_campo(c, sizeof c, campo);
    if (strcmp(c, "mountaintop")) return 0;
    SYSTEMTIME t;
    GetSystemTime(&t);                   /* o Mondo nasce na virada da hora (Natro usa UTC) */
    if (t.wMinute >= 15) return 0;
    static int hora_avisada = -1;
    int h = t.wDay * 24 + t.wHour;
    if (h != hora_avisada) {
        hora_avisada = h;
        LOG("Mondo Chick: nada de Mountain Top até o minuto 15 (agora :%02d).", t.wMinute);
    }
    return 1;
}

/* ------------------------------------------------ teclas */

int extras_tecla_slot(int slot)
{
    return slot >= 1 && slot <= 9 ? 0x01 + slot : 0;    /* 1 = 0x02 ... 9 = 0x0A */
}

static double ult_hotbar[EXTRAS_SLOTS];        /* agora_ms() do último aperto (0 = nunca) */
static double ult_glitter, ult_enzimas, ult_micro;
static int    micro_seguidas;                  /* leituras seguidas da mochila acima do limite */

/* aperta a tecla do slot no máximo uma vez por rodada (dois usos do mesmo
 * slot no mesmo segundo gastariam dois itens) */
static int aperta_slot(int slot, unsigned *feitos, const char *motivo)
{
    if (*feitos & (1u << slot)) return 1;
    int sc = extras_tecla_slot(slot);
    if (!sc) return 1;
    *feitos |= 1u << slot;
    if (motivo) LOG("Hotbar %d: %s.", slot, motivo);
    return in_aperta(sc, 1);
}

static int venceu(double ult, int intervalo_s, double t)
{
    return ult <= 0 || t - ult >= intervalo_s * 1000.0;
}

static int hotbar(const Extras *e, int na_hive, unsigned *feitos)
{
    double t = agora_ms();
    for (int i = 0; i < EXTRAS_SLOTS; i++) {
        const HotbarSlot *h = &e->hotbar[i];
        if (!h->ligado) continue;
        if (h->quando == (na_hive ? QUANDO_COLETANDO : QUANDO_HIVE)) continue;
        if (!venceu(ult_hotbar[i], h->intervalo_s, t)) continue;
        ult_hotbar[i] = t;
        /* log só dos lentos, pra não encher o registro com slot de 5 s */
        if (!aperta_slot(i + 1, feitos, h->intervalo_s >= 60 ? "usando" : NULL)) return 0;
    }
    return 1;
}

/* ------------------------------------------------ durante a coleta */

void extras_tick(const Extras *e)
{
    unsigned feitos = 0;
    if (!hotbar(e, 0, &feitos)) return;
    afb_tick(e, &feitos);

    double t = agora_ms();
    if (e->glitter.slot && venceu(ult_glitter, e->glitter.intervalo_s, t)) {
        ult_glitter = t;
        if (!aperta_slot(e->glitter.slot, &feitos, "Glitter")) return;
    }
    if (e->enzimas.slot && venceu(ult_enzimas, e->enzimas.intervalo_s, t)) {
        ult_enzimas = t;
        if (!aperta_slot(e->enzimas.slot, &feitos, "Enzymes")) return;
    }
    if (e->micro.slot) {
        if (ult_micro <= 0) ult_micro = t;     /* por tempo: conta a partir da 1ª coleta */
        int usar = 0;
        if (e->micro_mochila > 0) {
            /* leitura crua (o filtro da mochila é do macro); 2 seguidas pra não errar */
            int p = mochila_ler(NULL);
            micro_seguidas = p >= e->micro_mochila ? micro_seguidas + 1 : 0;
            if (micro_seguidas >= 2 && t - ult_micro >= 20000) usar = 1;
        }
        if (e->micro.intervalo_s > 0 && t - ult_micro >= e->micro.intervalo_s * 1000.0) usar = 1;
        if (usar) {
            ult_micro = t;
            micro_seguidas = 0;
            aperta_slot(e->micro.slot, &feitos, "Micro-Converter");
        }
    }
}

/* ------------------------------------------------ na hive */

/* o personagem precisa estar PARADO: solta as teclas de andar e espera 500 ms */
static int parado(void)
{
    in_solta_tudo();
    return dormir(500);
}

/* E SÓ com o prompt certo confirmado na hora: um E perto de outro jogador abre
 * "Send Trade Request" (aconteceu às 21:06:58). Para, espera o prompt animar
 * (até ~1 s) e aperta logo depois de confirmar (in_aperta segura o E 120 ms).
 * 1 = apertou, 0 = interrompido, -1 = não viu o prompt (não apertou nada). */
static int aperta_e_confirmado(int qual)
{
    if (!parado()) return 0;
    if (!extras_prompt_ok) return -1;
    if (g_seco) return in_aperta(SC_E, 1) ? 1 : 0;   /* simulação: sem tela, nada é mandado */
    for (int t = 0; t < 5; t++) {
        if (extras_prompt_ok(qual) == 1) return in_aperta(SC_E, 1) ? 1 : 0;
        if (!dormir(200)) return 0;
    }
    return -1;
}

/* volta pra hive com o MESMO reset + alinhamento do macro (macro_resetar):
 * a câmera termina OLHANDO PRA HIVE, de onde partem todas as rotas do Natro.
 * Sem a câmera confirmada não roda a próxima rota: devolve 0 e o macro
 * recomeça o ciclo (que reseta e alinha de novo). */
static int clica(int x, int y);
static int gira(int sc, int n);

/* menu/janela aberta (inventário, prompt...): como o nm_OpenMenu() do Natro antes
 * de seguir, clica onde ela fecha (algo_aberto, RECONHECIMENTO). 0 = interrompido */
static int fecha_aberto(void)
{
    if (g_seco) return 1;
    int fechou = 0;
    for (int i = 0; i < 6; i++) {
        int x = 0, y = 0;
        if (algo_aberto(&x, &y) != 1) break;
        LOG("Extras: tem menu/janela aberta (inventário?); clicando pra fechar (%d,%d).", x, y);
        if (!clica(x, y) || !dormir(300)) return 0;
        fechou = 1;
    }
    if (fechou) in_mouse_mover(350, cfg.offset_y + 100);
    return 1;
}

static int volta_hive(void)
{
    if (!fecha_aberto()) return 0;
    if (macro_resetar()) return 1;
    if (!(g_parar || g_pausa || g_interromper))
        LOG("Extras: não confirmei a câmera olhando pra hive; deixo o resto pro próximo ciclo.");
    return 0;
}

static int roda_opcional(const char *rel);

static int tem_rota(const char *rel)
{
    char arq[MAX_PATH];
    rota_de(arq, sizeof arq, rel);
    return existe(arq);
}

/* saque da Honeystorm: o Natro segura o clique da ferramenta na varredura (~70 s) */
static int saque_com_clique(const char *rel)
{
    in_mouse_mover(350, cfg.offset_y + 100);
    in_mouse(1);
    int ok = roda_opcional(rel);
    in_mouse(0);
    return ok;
}

/* depois do E confirmado: saque opcional, rotas/<rota>_saque.lua (FERRAMENTAS),
 * que começa 3 s depois do E. Snow Machine: como no Natro, vai até a Honeystorm,
 * aperta E lá (se ela estiver ligada e vencida, e o prompt confirmar) e faz o saque dela. */
static int saque(const Extras *e, int i)
{
    if (i == EX_SNOWMACHINE && tem_rota("coletaveis/snowmachine_para_honeystorm")) {
        if (!dormir(3000) || !roda_opcional("coletaveis/snowmachine_para_honeystorm")) return 0;
        if (e->tarefa[EX_HONEYSTORM] && extras_falta_s(EX_HONEYSTORM) == 0) {
            int k = aperta_e_confirmado(EX_HONEYSTORM);
            if (k == 0) return 0;
            if (k > 0) {
                ultimo[EX_HONEYSTORM] = (long long)time(NULL);
                LOG("Honeystorm: prompt confirmado, apertei E (junto da Snow Machine).");
                webhook_eventof(WH_SUCESSO, 1, "Pegou: **Honeystorm** (junto da Snow Machine).");
            }
        }
        return dormir(3000) && saque_com_clique("coletaveis/honeystorm_saque");
    }
    char rel[96];
    snprintf(rel, sizeof rel, "%s_saque", EXTRAS_TAREFAS[i].rota);
    if (!tem_rota(rel)) return 1;
    if (!dormir(3000)) return 0;
    return i == EX_HONEYSTORM ? saque_com_clique(rel) : roda_opcional(rel);
}

/* coletável ou booster: rota, E, marca, reseta */
static int pegar(const Extras *e, int i, const char *rota)
{
    const ExtraTarefa *x = &EXTRAS_TAREFAS[i];
    g_fase = x->nome;
    LOG("Indo pegar: %s...", x->nome);
    double e_apertado = 0;
    int r = script_uma_vez(rota);
    if (r == 0) return 0;
    if (r < 0) {
        LOG("A rota de %s deu erro; tento de novo quando o cooldown vencer.", x->nome);
        webhook_eventof(WH_ERRO, 0, "A rota de **%s** deu erro.", x->nome);
    } else {
        int k = aperta_e_confirmado(i);
        if (k == 0) return 0;
        if (k > 0) e_apertado = agora_ms();
        if (k < 0) {
            /* como o Natro depois das tentativas: marca e só volta quando vencer de novo */
            LOG("%s: não vi o prompt na tela; NÃO apertei E (próximo em %d min).", x->nome, x->cooldown_s / 60);
            webhook_eventof(WH_AVISO, 1, "**%s**: não vi o prompt na tela, não apertei E.", x->nome);
        } else {
            if (!dormir(x->tipo == TIPO_BOOST ? 1000 : 500)) return 0;
            LOG("%s: prompt confirmado, apertei E (próximo em %d min).", x->nome, x->cooldown_s / 60);
            webhook_eventof(WH_SUCESSO, 1, "Pegou: **%s** (próximo em %d min).", x->nome, x->cooldown_s / 60);
            webhook_conta(ST_COLETAVEIS);
            if (!saque(e, i)) return 0;
            chaser_depois(e, i);          /* booster: qual campo ganhou o boost? */
        }
    }
    ultimo[i] = (long long)time(NULL);
    estado_salvar();
    if (!volta_hive()) return 0;
    /* o Royal Jelly dá Haste+ (x2 de velocidade por 1 min): as rotas com move() do
     * Natro têm tempo fixo e passariam do ponto. A cada 22 h, esperar o resto do
     * minuto custa pouco; o Walk (anda) já compensa, mas nem toda rota usa ele. */
    if (i == EX_ROYALJELLYDIS && e_apertado > 0) {
        double falta = 62000 - (agora_ms() - e_apertado);
        if (falta > 0) {
            LOG("Royal Jelly: esperando o Haste+ acabar (%.0f s) antes da próxima rota.", falta / 1000);
            if (!dormir(falta)) return 0;
        }
    }
    return 1;
}

/* campo onde a tarefa acontece, pro Mondo (só o Mountain Top importa) */
static const char *campo_da_tarefa(int i)
{
    return i == EX_BOOST_MOUNTAIN ? "mountaintop" : NULL;
}

static int coletaveis(const Extras *e, int tipo)
{
    for (int i = 0; i < EX_NTAREFAS; i++) {
        const ExtraTarefa *x = &EXTRAS_TAREFAS[i];
        if (x->tipo != tipo || !e->tarefa[i] || extras_falta_s(i) > 0) continue;
        if (tipo == TIPO_BOOST && e->boost_espaco_min > 0) {
            long long ult = 0;
            for (int b = 0; b < EX_NTAREFAS; b++)
                if (EXTRAS_TAREFAS[b].tipo == TIPO_BOOST && ultimo[b] > ult) ult = ultimo[b];
            if ((long long)time(NULL) - ult < e->boost_espaco_min * 60LL) continue;
        }
        if (extras_campo_proibido(campo_da_tarefa(i))) continue;
        char rota[MAX_PATH];
        const char *rel = rota_de(rota, sizeof rota, x->rota);
        /* Royal Jelly, Gummy Beacon e RBP Delevel: rota só de canhão (o Natro também pula a pé) */
        if (so_canhao(i) && !_stricmp(cfg.metodo, "walk")) {
            if (avisado[i] != 2) LOG("%s: a rota só vai de canhão; pulando no método walk.", x->nome);
            avisado[i] = 2;
            continue;
        }
        if (!existe(rota)) {
            if (avisado[i] != 1) LOG("%s: ainda não tem rota (%s), pulando.", x->nome, rel);
            avisado[i] = 1;
            continue;
        }
        /* sem detecção do prompt não adianta nem ir: o E não pode ser apertado às cegas */
        if (!extras_prompt_ok) {
            if (avisado[i] != 3) LOG("%s: pulando, ainda sem detecção do prompt (nada de E às cegas).", x->nome);
            avisado[i] = 3;
            continue;
        }
        avisado[i] = 0;
        if (!pegar(e, i, rota)) return 0;
    }
    return 1;
}

/* ---- planters */

static int avisado_planter[EXTRAS_PLANTERS];
static long long planter_erro_ate[EXTRAS_PLANTERS];   /* rota deu erro: espera 1 h */

/* depois de colher, anda um quadrado pra pegar os tokens que caem */
static int recolhe_tokens(void)
{
    return in_anda(3, SC_W, 0) && in_anda(3, SC_D, 0) && in_anda(6, SC_S, 0) &&
           in_anda(6, SC_A, 0) && in_anda(6, SC_W, 0) && in_anda(3, SC_D, 0);
}

static int planters(const Extras *e)
{
    for (int v = 0; v < EXTRAS_PLANTERS; v++) {
        const PlanterVaga *p = &e->planter[v];
        if (!p->slot || !p->campo[0]) continue;
        long long agora = (long long)time(NULL);
        if (agora < planter_erro_ate[v]) continue;
        int colher = plantado[v] != 0;
        if (colher && agora < plantado[v] + (long long)(p->horas * 3600)) continue;
        char campo[32];                  /* cópia: plantado_campo é zerado ao colher */
        snprintf(campo, sizeof campo, "%s", colher ? plantado_campo[v] : p->campo);
        if (extras_campo_proibido(campo)) continue;
        if (colher && !extras_prompt_ok) {          /* colher é com E: só com detecção */
            if (avisado_planter[v] != 3)
                LOG("Planter %d: pronto em %s, mas ainda sem detecção do prompt pra colher (nada de E às cegas).", v + 1, campo);
            avisado_planter[v] = 3;
            continue;
        }

        char rota[MAX_PATH], sub[64];
        snprintf(sub, sizeof sub, "planters/%s", campo);
        const char *rel = rota_de(rota, sizeof rota, sub);
        if (!existe(rota)) {
            if (!avisado_planter[v]) LOG("Planter %d: ainda não tem rota (%s), pulando.", v + 1, rel);
            avisado_planter[v] = 1;
            continue;
        }
        avisado_planter[v] = 0;

        g_fase = colher ? "Colhendo planter" : "Plantando";
        LOG("Planter %d: %s em %s...", v + 1, colher ? "colhendo" : "plantando", campo);
        int r = script_uma_vez(rota);
        if (r == 0) return 0;
        if (r < 0) {
            LOG("Planter %d: a rota deu erro; tento de novo daqui a 1 h.", v + 1);
            planter_erro_ate[v] = agora + 3600;
            if (!volta_hive()) return 0;
            continue;
        }
        if (colher) {
            int k = aperta_e_confirmado(EX_PROMPT_PLANTER);
            if (k == 0) return 0;
            if (k < 0) {
                LOG("Planter %d: não vi o prompt do planter; NÃO apertei E (tento de novo em 15 min).", v + 1);
                planter_erro_ate[v] = agora + 900;
                if (!volta_hive()) return 0;
                continue;
            }
            if (!dormir(1500)) return 0;
            LOG("Planter %d: colhido.", v + 1);
            webhook_eventof(WH_PLANTER, 1, "Planter %d colhido em **%s**.", v + 1, campo);
            webhook_conta(ST_PLANTERS);
            plantado[v] = 0;
            plantado_campo[v][0] = 0;
        }
        /* planta (de novo, no mesmo lugar, se o campo não mudou) */
        if (!colher || !strcmp(campo, p->campo)) {
            if (!parado() || !in_aperta(extras_tecla_slot(p->slot), 1) || !dormir(1000)) return 0;
            plantado[v] = (long long)time(NULL);
            snprintf(plantado_campo[v], sizeof plantado_campo[v], "%s", p->campo);
            LOG("Planter %d: plantado em %s (tecla %d), colhe em %g h.", v + 1, p->campo, p->slot, p->horas);
            webhook_eventof(WH_PLANTER, 0, "Planter %d plantado em **%s** (colhe em %g h).", v + 1, p->campo, p->horas);
        }
        estado_salvar();
        if (colher && !recolhe_tokens()) return 0;
        if (!volta_hive()) return 0;
    }
    return 1;
}

/* ---- caça */

/* jeitos de lutar sem detecção (segurando o clique da ferramenta):
 *  LUTA_LADO:   lado a lado (A/D 1,5 tile por segundo), pulo a cada 4 s
 *  LUTA_RODA:   o desvio do Natro pro lobisomem/escorpiões: anda(6.75)
 *               FRENTE/ESQUERDA/TRAS/DIREITA em volta
 *  LUTA_RECUA:  Tunnel Bear: recua 1 tile por segundo (o Natro anda pra trás)
 *  LUTA_PARADO: Stump Snail: parado, só o clique
 * LADO e RODA terminam no ponto de partida (passos par / múltiplo de 4), que é o
 * que os *_saque esperam (volta_combate = 0).
 * Com extras_bicho_vivo, sai antes quando o bicho morrer (2 leituras seguidas). */
enum { LUTA_LADO, LUTA_RODA, LUTA_RECUA, LUTA_PARADO };

static int combate(int segundos, int modo, int qual)
{
    static const int RODA[4] = {SC_W, SC_A, SC_S, SC_D};
    double vel = cfg.velocidade > 0 ? cfg.velocidade : 28;
    double tiles = modo == LUTA_RODA ? 6.75 : modo == LUTA_LADO ? 1.5 : modo == LUTA_RECUA ? 1 : 0;
    double passo = tiles * 4000.0 / vel;
    int bloco = modo == LUTA_RODA ? 4 : modo == LUTA_LADO ? 2 : 1;
    int passos = (int)(segundos * 1000.0 / (passo > 1000 ? passo : 1000) + 0.5);
    passos = (passos + bloco - 1) / bloco * bloco;
    if (passos < bloco) passos = bloco;
    int ok = 1, zeros = 0, viu = 0;
    in_mouse_mover(350, cfg.offset_y + 100);
    in_mouse(1);
    for (int s = 0; s < passos && ok; s++) {
        if (modo == LUTA_RODA)       ok = in_anda(tiles, RODA[s % 4], 0);
        else if (modo == LUTA_LADO)  ok = in_anda(tiles, (s & 1) ? SC_D : SC_A, 0) &&
                                          (s % 4 != 3 || in_aperta(SC_ESPACO, 1));
        else if (modo == LUTA_RECUA) ok = in_anda(tiles, SC_S, 0);
        ok = ok && dormir(passo < 1000 ? 1000 - passo : 0);
        /* só confere no fim de um bloco: sair no meio deixaria fora do centro.
         * A barra some quando fica coberta (caixa do Pollen) ou cortada pela borda:
         * só 3 leituras 0 seguidas contam (RECONHECIMENTO). Viu e sumiu = morreu;
         * nunca viu em ~6 s = o bicho não está lá (o Natro desiste em 3 s). */
        if (ok && extras_bicho_vivo && !g_seco && s % bloco == bloco - 1) {
            int v = extras_bicho_vivo(qual);
            if (v == 1) { viu = 1; zeros = 0; }
            else if (v == 0) zeros++;
            if (zeros >= 3 && (viu || s >= 5)) {
                LOG(viu ? "Luta: o bicho morreu." : "Luta: nenhum bicho apareceu.");
                break;
            }
        }
    }
    in_mouse(0);
    return ok;
}

/* antes de lutar com boss: com detecção, espera até 5 s ele aparecer.
 * 1 = está lá (ou sem detecção: luta pelo tempo), 0 = não está, -1 = interrompido */
static int boss_presente(int qual)
{
    if (!extras_bicho_vivo || g_seco) return 1;
    int nao_sei = 0;
    for (int t = 0; t < 20; t++) {
        int v = extras_bicho_vivo(qual);
        if (v == 1) return 1;
        if (v < 0) nao_sei++;
        if (!dormir(250)) return -1;
    }
    return nao_sei >= 10 ? 1 : 0;          /* detecção não sabe dizer: luta pelo tempo */
}

/* roda rotas/<rel>.lua se existir; 0 só se foi interrompido */
static int roda_opcional(const char *rel)
{
    char rota[MAX_PATH];
    rota_de(rota, sizeof rota, rel);
    if (!existe(rota)) return 1;
    return script_uma_vez(rota) != 0;
}

/* saque com "token link" (nm_loot(..., 1) do Natro, nos saques de mushroom,
 * blueflower e King Beetle): para cedo, depois de >= 1 s, quando o RECONHECIMENTO
 * vê o Token Link. Sem o gancho, faz o padrão inteiro. */
int (*extras_token_link)(void);
static double saque_inicio;
static volatile LONG viu_link;

static int monitor_link(void)
{
    if (agora_ms() - saque_inicio < 1000 || extras_token_link() != 1) return 0;
    InterlockedExchange(&viu_link, 1);
    return 1;                              /* o dormir() interrompe o script */
}

static int roda_saque_link(const char *rel)
{
    if (!extras_token_link || g_seco) return roda_opcional(rel);
    char rota[MAX_PATH];
    rota_de(rota, sizeof rota, rel);
    if (!existe(rota)) return 1;
    saque_inicio = agora_ms();
    InterlockedExchange(&viu_link, 0);
    in_monitor(monitor_link);
    int r = script_uma_vez(rota);
    in_monitor(NULL);
    if (r == 0 && viu_link && !g_parar && !g_pausa) {    /* parou pelo token link: segue */
        InterlockedExchange(&g_interromper, 0);
        LOG("Saque: Token Link; parei o saque.");
        return 1;
    }
    return r != 0;
}

static int saque_com_link(const char *rel)
{
    return strstr(rel, "mushroom_saque") || strstr(rel, "blueflower_saque") || strstr(rel, "kingbeetle_saque");
}

static int cacar(const Extras *e)
{
    int devida[EX_NTAREFAS] = {0}, alguma = 0;
    for (int i = 0; i < EX_NTAREFAS; i++) {
        if (EXTRAS_TAREFAS[i].tipo != TIPO_CACA || !e->tarefa[i] || extras_falta_s(i) > 0) continue;
        if (!extras_rota_existe(i)) {
            if (avisado[i] != 1) LOG("Caça %s: falta rota de campo (%s), pulando.",
                                     EXTRAS_TAREFAS[i].nome, EXTRAS_TAREFAS[i].campos);
            avisado[i] = 1;
            continue;
        }
        avisado[i] = 0;
        devida[i] = alguma = 1;
    }
    if (!alguma) return 1;

    for (int c = 0; ORDEM_CACA[c]; c++) {
        const char *campo = ORDEM_CACA[c];
        int seg = 0;
        char nomes[128] = "";
        for (int i = 0; i < EX_NTAREFAS; i++) {
            if (!devida[i] || !tem_palavra(EXTRAS_TAREFAS[i].campos, campo)) continue;
            if (e->caca_segundos[i] > seg) seg = e->caca_segundos[i];
            size_t n = strlen(nomes);
            snprintf(nomes + n, sizeof nomes - n, "%s%s", n ? ", " : "", EXTRAS_TAREFAS[i].nome);
        }
        if (!seg || extras_campo_proibido(campo)) continue;
        char rota[MAX_PATH];
        rota_de(rota, sizeof rota, campo);
        g_fase = "Caçando";
        LOG("Caça: %s em %s (%d s)...", nomes, campo, seg);
        webhook_eventof(WH_CACA, 0, "Caça: **%s** em %s (%d s).", nomes, campo, seg);
        int r = script_uma_vez(rota);
        if (r == 0) return 0;
        if (r < 0) {
            LOG("Caça: a rota de %s deu erro.", campo);
        } else {
            /* rotas/caca/ (FERRAMENTAS): posição dos escorpiões e saque de cada campo */
            char saque[64];
            snprintf(saque, sizeof saque, "caca/%s_saque", campo);
            int grande = !strcmp(campo, "pumpkin") || !strcmp(campo, "rose");
            if (!strcmp(campo, "rose") && !roda_opcional("caca/rose_posicao")) return 0;
            /* nm_Bugrun: no Mushroom a câmera gira 2x pra esquerda antes da luta (o
             * mushroom_saque conta com isso); no Strawberry ele espera 1 s */
            if (!strcmp(campo, "mushroom") && !gira(SC_VIRGULA, 2)) return 0;
            if (!strcmp(campo, "strawberry") && !dormir(1000)) return 0;
            if (!combate(seg, grande ? LUTA_RODA : LUTA_LADO, -1)) return 0;
            /* o Natro segura o clique da ferramenta em todo saque de bug run */
            g_fase = "Saqueando";
            if (!fecha_aberto()) return 0;
            in_mouse_mover(350, cfg.offset_y + 100);
            in_mouse(1);
            int ok = saque_com_link(saque) ? roda_saque_link(saque) : roda_opcional(saque);
            in_mouse(0);
            if (!ok) return 0;
        }
        if (!volta_hive()) return 0;
    }
    long long agora = (long long)time(NULL);
    for (int i = 0; i < EX_NTAREFAS; i++)
        if (devida[i]) { ultimo[i] = agora; webhook_conta(ST_CACAS); }
    estado_salvar();
    return 1;
}

/* ---- bosses (nm_Bugrun do Natro, com as rotas/caca/ da FERRAMENTAS) */

static int gira(int sc, int n) { return in_aperta(sc, n); }

/* ---- menus (cliques em coordenadas do cliente, como o Natro) */

int (*extras_menu_achar)(int qual, const char *nome, int *x, int *y);

static int cliente_tam(int *w, int *h)
{
    RECT r;
    if (rbx_cliente(&r)) { *w = r.right - r.left; *h = r.bottom - r.top; return 1; }
    if (g_seco) { *w = 1366; *h = 697; return 1; }   /* simulação: tamanho de referência */
    return 0;
}

static int clica(int x, int y)
{
    in_mouse_mover(x, y);
    if (!dormir(150)) return 0;
    in_mouse(1);
    int ok = dormir(60);
    in_mouse(0);
    return ok && dormir(150);
}

/* procura um elemento de menu por até `ms`; 1 = achou (x,y), 0 = não, -1 = interrompido */
#define NAO_SEI (-2)   /* a detecção só respondeu "não sei" (-1): não decide nada com isso */
static int acha(int qual, const char *nome, int ms, int *x, int *y)
{
    if (!extras_menu_achar || g_seco) return 0;
    int certo = 0;                         /* alguma resposta foi um 0 de verdade */
    for (int t = 0; t <= ms; t += 250) {
        int v = extras_menu_achar(qual, nome, x, y);
        if (v == 1) return 1;
        if (v == 0) certo = 1;
        if (!dormir(250)) return -1;
    }
    return certo ? 0 : NAO_SEI;
}

/* prompt de amuleto (nm_AmuletPrompt(1) do Natro: King Beetle, Snail, Ant Challenge):
 * fica com o antigo, clicando no Keep Old enquanto ele estiver na tela (até 10 vezes),
 * e depois fecha o que tiver sobrado aberto.
 * 2 = tinha prompt (o Natro não faz o saque nesse caso), 1 = não tinha, 0 = interrompido */
static int amuleto_manter(void)
{
    int x, y, k = acha(MENU_AMULETO_MANTER, NULL, 1500, &x, &y);
    if (k == -1) return 0;
    if (k != 1) return fecha_aberto() ? 1 : 0;
    LOG("Amuleto: mantive o antigo (Keep Old).");
    webhook_eventof(WH_AVISO, 1, "Amuleto: mantive o antigo (**Keep Old**).");
    for (int t = 0; t < 10 && k == 1; t++) {
        if (!clica(x, y)) return 0;
        k = acha(MENU_AMULETO_MANTER, NULL, 250, &x, &y);
        if (k == -1) return 0;
    }
    return fecha_aberto() ? 2 : 0;
}

/* clica em todos os "Yes" que aparecerem (até 4 s); devolve quantos */
static int confirma_sim(int max)
{
    int n = 0, x, y;
    for (int t = 0; t < 16 && n < max; t++) {
        int k = acha(MENU_SIM, NULL, 0, &x, &y);
        if (k < 0) return n;
        if (k == 1) { if (!clica(x, y)) return n; n++; continue; }
        if (n > 0) break;
        if (!dormir(250)) return n;
    }
    return n;
}

static int fecha_e(void) { return dormir(500) && in_aperta(SC_E, 1); }

/* passos de cada boss; 0 = interrompido, -1 = rota com erro, 1 = ok */
static int rota_passo(const char *rel)
{
    char arq[MAX_PATH];
    rota_de(arq, sizeof arq, rel);
    int r = script_uma_vez(arq);
    return r;
}

/* rotas que cada boss precisa (pra pular com aviso se faltar alguma) */
static const char *const *rotas_boss(int i)
{
    static const char *KB[] = {"blueflower", "caca/kingbeetle_ida", "caca/kingbeetle_entra", NULL};
    static const char *TB[] = {"caca/tunnelbear_ida", "caca/tunnelbear_procura", NULL};
    static const char *SN[] = {"stump", NULL};
    static const char *CC[] = {"coconut", NULL};
    /* o Natro muda o fim do caminho do Commando com a velocidade (MoveSpeedNum < 34) */
    static const char *CO[] = {"caca/commando_ida", NULL};
    static const char *COL[] = {"caca/commando_ida_lento", NULL};
    static const char *NADA[] = {NULL};
    switch (i) {
    case EX_BOSS_KINGBEETLE: return KB;
    case EX_BOSS_TUNNELBEAR: return TB;
    case EX_BOSS_SNAIL:      return SN;
    case EX_BOSS_COCOCRAB:   return CC;
    case EX_BOSS_COMMANDO:   return cfg.velocidade < 34 ? COL : CO;
    }
    return NADA;
}

static int boss_rotas_ok(int i)
{
    const char *const *rs = rotas_boss(i);
    if (!rs[0]) return 0;
    char arq[MAX_PATH];
    for (const char *const *r = rs; *r; r++) {
        rota_de(arq, sizeof arq, *r);
        if (!existe(arq)) return 0;
    }
    return 1;
}

/* nm_Move do Natro: ms*MoveSpeedFactor (round(18/movespeed, 2)), tempo fixo */
typedef struct { short ms; unsigned short k1, k2; } Mv;

static double fator_move(void)
{
    return cfg.velocidade > 0 ? round(18.0 / cfg.velocidade * 100) / 100 : 0.64;
}

static int roda_mv(const Mv *m, double *t)
{
    for (; m->ms; m++) {
        double ms = m->ms * fator_move();
        in_segura(m->k1);
        if (m->k2) in_segura(m->k2);
        int ok = dormir(ms);
        in_solta(m->k1);
        if (m->k2) in_solta(m->k2);
        if (!ok) return 0;
        if (t) *t += ms;
    }
    return 1;
}

/* o King Beetle morreu? Com a barra de vida (RECONHECIMENTO): 3 leituras 0 seguidas
 * (o "king.png" sumiu do Natro). Sem detecção, ou ela só dizendo "não sei", vale o
 * tempo de luta configurado. 1 = morreu, 0 = não, -1 = interrompido */
static int kb_morto(double t, int seg)
{
    if (!extras_bicho_vivo || g_seco) return t >= seg * 1000.0;
    for (int k = 0; k < 3; k++) {
        int v = extras_bicho_vivo(EX_BOSS_KINGBEETLE);
        if (v == 1) return 0;
        if (v < 0) return t >= seg * 1000.0;
        if (k < 2 && !dormir(150)) return -1;
    }
    return 1;
}

/* luta do King Beetle igual à do Natro (nm_Bugrun): a mesma sequência de desvios
 * dentro da toca e, quando ele morre, o caminho daquele ponto até o canto onde o
 * nm_loot(13.5, 7, "right") começa (o kingbeetle_saque parte de lá, não da entrada).
 * Sem clique, como no Natro. 1 = morreu (já no canto do saque), 0 = não morreu, -1 = interrompido */
static int kb_luta(int seg)
{
    enum { F = SC_W, T = SC_S, E = SC_A, D = SC_D };
    static const Mv P1[] = {{0}}, M1[] = {{1000, T, D}, {2500, T}, {500, D}, {0}};
    static const Mv P2[] = {{2000, T}, {0}}, M2[] = {{1000, T, D}, {1000, T}, {500, D}, {0}};
    static const Mv P3[] = {{2000, D}, {0}}, M3[] = {{1500, T}, {1000, E}, {0}};
    static const Mv P4[] = {{2000, T}, {0}}, M4[] = {{1250, F}, {1000, E}, {0}};
    static const Mv P5[] = {{2000, D}, {0}}, M5[] = {{1250, F}, {2000, E}, {0}};
    static const Mv P6[] = {{2000, T, D}, {0}}, M6[] = {{2500, F, E}, {2500, E}, {0}};
    static const Mv M7[] = {{3500, F, E}, {2500, E}, {0}};
    static const struct { const Mv *ida; int espera; const Mv *morto; } PASSO[] = {
        {P1, 2000, M1}, {P2, 1000, M2}, {P3, 100, M3}, {P4, 1000, M4},
        {P5, 1000, M5}, {P6, 0, M6}, {P6, 0, M6},
    };
    double t = 0;
    for (size_t p = 0; p < sizeof PASSO / sizeof PASSO[0]; p++) {
        if (!roda_mv(PASSO[p].ida, &t) || !dormir(PASSO[p].espera)) return -1;
        t += PASSO[p].espera;
        int m = kb_morto(t, seg);
        if (m < 0) return -1;
        if (m) {
            LOG("Luta: o King Beetle morreu (desvio %d); indo pro canto do saque.", (int)p + 1);
            return roda_mv(PASSO[p].morto, NULL) ? 1 : -1;
        }
    }
    /* parado esperando, até 300 s como o Natro (ou o tempo de luta, se for maior) */
    if (!dormir(500) || !gira(SC_VIRGULA, 1)) return -1;
    t += 500;
    int limite = seg > 300 ? seg : 300;
    for (int s = 0; s < limite; s++) {
        int m = kb_morto(t, seg);
        if (m < 0) return -1;
        if (m) {
            LOG("Luta: o King Beetle morreu (esperando parado); indo pro canto do saque.");
            return gira(SC_PONTO, 1) && roda_mv(M7, NULL) ? 1 : -1;
        }
        if (!dormir(1000)) return -1;
        t += 1000;
    }
    return 0;
}

static int boss(const Extras *e, int i)
{
    const ExtraTarefa *x = &EXTRAS_TAREFAS[i];
    const char *const *rs = rotas_boss(i);
    int seg = e->caca_segundos[i], r = 1;
    g_fase = "Boss";
    LOG("Boss: indo pro %s (luta de até %d s)...", x->nome, seg);
    webhook_eventof(WH_CACA, 0, "Boss: indo pro **%s**.", x->nome);

    /* ida (igual ao nm_Bugrun) */
    for (int k = 0; rs[k] && r > 0; k++) {
        r = rota_passo(rs[k]);
        if (r > 0 && i == EX_BOSS_TUNNELBEAR && k == 0)        /* olha pro túnel */
            r = gira(SC_VIRGULA, 2) && gira(SC_PGDN, 3);
    }
    if (r == 0) return 0;
    if (r < 0) {
        LOG("Boss %s: rota com erro; tento de novo em 2 h.", x->nome);
        ultimo[i] = (long long)time(NULL) - x->cooldown_s + 7200;
        estado_salvar();
        return volta_hive();
    }
    if (i == EX_BOSS_TUNNELBEAR && !gira(SC_PGUP, 3)) return 0;

    int p = boss_presente(i);
    if (p < 0) return 0;
    if (p == 0) {                         /* "Missing" do Natro: tenta de novo em 2 h */
        LOG("Boss %s: não apareceu; tento de novo em 2 h.", x->nome);
        webhook_eventof(WH_AVISO, 1, "**%s** não apareceu (tento de novo em 2 h).", x->nome);
        ultimo[i] = (long long)time(NULL) - x->cooldown_s + 7200;
        estado_salvar();
        return volta_hive();
    }

    g_fase = "Lutando com boss";
    if (i == EX_BOSS_KINGBEETLE) {
        int k = kb_luta(seg);
        if (k < 0) return 0;
        if (k == 0) {                     /* o Natro tenta de novo depois */
            LOG("Boss King Beetle: não vi ele morrer; tento de novo em 2 h.");
            webhook_eventof(WH_AVISO, 1, "**King Beetle** não morreu a tempo (tento de novo em 2 h).");
            ultimo[i] = (long long)time(NULL) - x->cooldown_s + 7200;
            estado_salvar();
            return volta_hive();
        }
    } else {
        int modo = i == EX_BOSS_TUNNELBEAR ? LUTA_RECUA : i == EX_BOSS_SNAIL ? LUTA_PARADO :
                   i == EX_BOSS_COCOCRAB ? LUTA_RODA : LUTA_LADO;
        if (!combate(seg, modo, i)) return 0;
        if (i == EX_BOSS_TUNNELBEAR && !gira(SC_PGDN, 3)) return 0;
    }
    /* King Beetle / Snail podem abrir o prompt de amuleto; com ele, o Natro não saqueia */
    int amu = amuleto_manter();
    if (!amu) return 0;

    /* saque (o do King Beetle parte do canto onde o kb_luta parou, sem espera, como no Natro) */
    const char *saque = i == EX_BOSS_KINGBEETLE ? "caca/kingbeetle_saque" :
                        i == EX_BOSS_TUNNELBEAR ? "caca/tunnelbear_saque" :
                        i == EX_BOSS_COCOCRAB ? "caca/cococrab_saque" : NULL;
    if (saque && amu == 2 && i == EX_BOSS_KINGBEETLE) {
        LOG("Boss King Beetle: tinha prompt de amuleto; sem saque (como o Natro).");
        saque = NULL;
    }
    if (saque) {
        g_fase = "Saqueando";
        LOG("Boss %s: saqueando...", x->nome);
        if (i != EX_BOSS_KINGBEETLE && !dormir(1000)) return 0;
        if (!(saque_com_link(saque) ? roda_saque_link(saque) : roda_opcional(saque))) return 0;
    }

    LOG("Boss %s: luta terminada (próximo em %d min).", x->nome, x->cooldown_s / 60);
    webhook_eventof(WH_CACA, 1, "Boss **%s**: luta terminada.", x->nome);
    webhook_conta(ST_BOSSES);
    ultimo[i] = (long long)time(NULL);
    estado_salvar();
    return volta_hive();
}

static int bosses(const Extras *e)
{
    for (int i = 0; i < EX_NTAREFAS; i++) {
        if (EXTRAS_TAREFAS[i].tipo != TIPO_BOSS || !e->tarefa[i] || extras_falta_s(i) > 0) continue;
        if (!extras_rota_existe(i)) {
            if (avisado[i] != 1) LOG("Boss %s: falta rota, pulando.", EXTRAS_TAREFAS[i].nome);
            avisado[i] = 1;
            continue;
        }
        avisado[i] = 0;
        if (!boss(e, i)) return 0;
    }
    return 1;
}

/* ---- Daily Honey LB (nm_HoneyLB): às 4h UTC vai até o placar e manda o print */
static int honey_lb(const Extras *e)
{
    int i = EX_HONEYLB;
    if (!e->tarefa[i] || extras_falta_s(i) > 0 || g_seco) return 1;
    SYSTEMTIME t;
    GetSystemTime(&t);
    if (t.wHour != 4) return 1;
    if (!e->webhook.url[0]) return 1;     /* sem webhook não tem pra quem mandar */
    char rota[MAX_PATH];
    rota_de(rota, sizeof rota, EXTRAS_TAREFAS[i].rota);
    if (!existe(rota)) return 1;
    g_fase = "Honey LB";
    LOG("Indo tirar o print do Daily Honey LB...");
    int r = script_uma_vez(rota);
    if (r == 0) return 0;
    if (r > 0) {
        if (!parado() || !dormir(1500)) return 0;
        SYSTEMTIME l;
        GetLocalTime(&l);
        webhook_eventof(WH_STATUS, 1, "**Daily Honey LB** — %02d/%02d/%04d", l.wDay, l.wMonth, l.wYear);
    }
    ultimo[i] = (long long)time(NULL);
    estado_salvar();
    return volta_hive();
}

/* ================================================ leva 5 */

/* avisa uma vez (por motivo) que a tarefa i não pode rodar */
static int pula(int i, int motivo, const char *fmt, ...)
{
    if (avisado[i] != motivo) {
        char s[300];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(s, sizeof s, fmt, ap);
        va_end(ap);
        LOG("%s: %s", EXTRAS_TAREFAS[i].nome, s);
    }
    avisado[i] = motivo;
    return 1;
}

static int pronta(const Extras *e, int i) { return e->tarefa[i] && extras_falta_s(i) == 0; }

static int marca(int i)
{
    ultimo[i] = (long long)time(NULL);
    estado_salvar();
    return 1;
}

/* ---- Mondo Chick (nm_Mondo): minutos 0-13 UTC, no Mountain Top */
static int mondo(const Extras *e)
{
    int i = EX_MONDO;
    if (!pronta(e, i)) return 1;
    SYSTEMTIME t;
    GetSystemTime(&t);
    if (t.wMinute >= 14 && !g_seco) return 1;
    /* como o Natro: nm_gotoPlanter("mountain top") + mondo_posicao (14 à direita, gira 1x).
     * Sem as rotas novas, cai no caminho antigo (rota do campo + os mesmos passos). */
    int novas = tem_rota("planters/mountaintop") && tem_rota("caca/mondo_posicao");
    char rota[MAX_PATH];
    rota_de(rota, sizeof rota, novas ? "planters/mountaintop" : "mountaintop");
    if (!existe(rota)) return pula(i, 1, "falta a rota do Mountain Top.");
    avisado[i] = 0;
    static const char *ACAO[] = {"buff", "matar", "tag"};
    int acao = limita(e->mondo_acao, 0, 2);
    int resta = g_seco ? 60 : (14 - t.wMinute) * 60 - t.wSecond;
    if (resta > e->caca_segundos[i]) resta = e->caca_segundos[i];
    g_fase = "Mondo Chick";
    LOG("Mondo Chick: indo pro Mountain Top (%s, até %d s)...", ACAO[acao], resta);
    webhook_eventof(WH_CACA, 0, "Mondo Chick: indo pro Mountain Top (%s).", ACAO[acao]);
    int r = script_uma_vez(rota);
    if (r == 0) return 0;
    if (r > 0) {
        if (novas) { if (!roda_opcional("caca/mondo_posicao")) return 0; }
        else if (!in_anda(14, SC_D, 0) || !gira(SC_VIRGULA, 1)) return 0;
        int p = boss_presente(i);
        if (p < 0) return 0;
        if (p == 0) {
            LOG("Mondo Chick: não apareceu.");
        } else if (acao == 1) {
            if (!combate(resta, LUTA_LADO, i)) return 0;
        } else {
            /* tag: encosta nele (mondo_tag) e espera ~25 s; buff: fica perto enquanto ele estiver vivo */
            if (acao == 2 && !roda_opcional("caca/mondo_tag")) return 0;
            int espera = acao == 2 ? (resta < 25 ? resta : 25) : resta;
            for (int s = 0; s < espera; s += 2) {
                if (!dormir(2000)) return 0;
                if (extras_bicho_vivo && !g_seco && s > 10 && extras_bicho_vivo(i) == 0) break;
            }
        }
        /* saque: MondoLootDirection sorteado (esquerda/direita), com o clique segurado como no Natro */
        const char *lado = (rand() & 1) ? "caca/mondo_saque_esquerda" : "caca/mondo_saque_direita";
        if (tem_rota(lado)) { if (!saque_com_clique(lado)) return 0; }
        else if (!in_anda(7.5, SC_W, SC_D) || !in_anda(7.5, (rand() & 1) ? SC_A : SC_D, 0)) return 0;
        webhook_eventof(WH_CACA, 1, "Mondo Chick: terminei.");
    }
    marca(i);
    return volta_hive();
}

/* ---- Ant Pass + Ant Challenge (nm_Ant) */
static int ant(const Extras *e)
{
    int i = EX_ANTCHALLENGE;
    if (!pronta(e, i)) return 1;
    if (!extras_prompt_ok) return pula(i, 3, "pulando, ainda sem detecção do prompt (nada de E às cegas).");
    char rota[MAX_PATH];
    rota_de(rota, sizeof rota, EXTRAS_TAREFAS[i].rota);
    if (!existe(rota)) return pula(i, 1, "falta a rota do Ant Pass.");
    avisado[i] = 0;
    g_fase = "Ant Challenge";
    LOG("Ant Challenge: indo...");
    int r = script_uma_vez(rota);
    if (r == 0) return 0;
    if (r > 0) {
        int k = aperta_e_confirmado(EX_ANTPASS);          /* pega o Ant Pass, se tiver */
        if (k == 0) return 0;
        if (k > 0) { ultimo[EX_ANTPASS] = (long long)time(NULL); LOG("Ant Pass: peguei."); }
        if (!in_anda(12, SC_W, SC_D) || !in_anda(4, SC_W, 0)) return 0;
        k = aperta_e_confirmado(i);
        if (k == 0) return 0;
        if (k < 0) {
            LOG("Ant Challenge: sem o prompt do desafio (acabaram os Ant Passes?).");
        } else {
            if (!dormir(500)) return 0;
            if (e->ant_sprinkler_slot && !in_aperta(extras_tecla_slot(e->ant_sprinkler_slot), 1)) return 0;
            if (!in_anda(9, SC_S, 0) || !in_anda(3, SC_D, SC_W) || !in_anda(1, SC_W, 0)) return 0;
            LOG("Ant Challenge: lutando (até %d s)...", e->caca_segundos[i]);
            webhook_eventof(WH_CACA, 0, "Ant Challenge: começou.");
            in_mouse_mover(350, cfg.offset_y + 100);
            in_mouse(1);
            int x, y, fim = 0;
            for (int s = 0; s < e->caca_segundos[i] && !fim; s += 2) {
                if (!dormir(2000)) { in_mouse(0); return 0; }
                fim = acha(MENU_AMULETO_MANTER, NULL, 0, &x, &y) == 1;   /* acabou: veio o amuleto */
            }
            in_mouse(0);
            if (fim && !amuleto_manter()) return 0;
            webhook_eventof(WH_CACA, 1, "Ant Challenge: terminou.");
            webhook_conta(ST_CACAS);
        }
    }
    marca(i);
    return volta_hive();
}

/* ---- menus: Wind Shrine, Sticker Printer, Sticker Stack */

static int precisa_menu(int i)
{
    if (!extras_prompt_ok) return !pula(i, 3, "pulando, ainda sem detecção do prompt (nada de E às cegas).");
    if (!extras_menu_achar && !g_seco) return !pula(i, 4, "pulando, ainda sem detecção do menu (RECONHECIMENTO).");
    return 1;
}

/* vai até o objeto e abre com E; 1 = menu aberto, 0 = interrompido, -1 = não abriu */
static int abre(int i)
{
    char rota[MAX_PATH];
    rota_de(rota, sizeof rota, EXTRAS_TAREFAS[i].rota);
    if (!existe(rota)) { pula(i, 1, "falta a rota."); return -1; }
    avisado[i] = 0;
    g_fase = EXTRAS_TAREFAS[i].nome;
    LOG("Indo pro %s...", EXTRAS_TAREFAS[i].nome);
    int r = script_uma_vez(rota);
    if (r <= 0) return r == 0 ? 0 : -1;
    int k = aperta_e_confirmado(i);
    if (k == 0) return 0;
    if (k < 0) LOG("%s: não vi o prompt; NÃO apertei E.", EXTRAS_TAREFAS[i].nome);
    return k > 0 ? 1 : -1;
}

static int shrine(const Extras *e)
{
    int i = EX_SHRINE;
    if (!pronta(e, i)) return 1;
    if (!e->shrine_item[0]) return pula(i, 2, "escolha o item a doar (shrine_item).");
    if (!precisa_menu(i)) return 1;
    int k = abre(i);
    if (k == 0) return 0;
    if (k > 0) {
        int w, h, x, y;
        if (!cliente_tam(&w, &h) || !dormir(2000) || !clica(w / 2, (int)(0.74 * h) - 5) || !dormir(300)) return 0;
        int px = (int)(0.515 * w), py = (int)(0.535 * h), achou = g_seco;
        for (int t = 0; t < 60 && !achou; t++) {       /* procura o item; "próximo" até achar */
            int a = acha(MENU_SHRINE_ITEM, e->shrine_item, 300, &x, &y);
            if (a == -1) return 0;
            if (a == 1) { achou = 1; break; }
            if (a == NAO_SEI) break;      /* detecção em dúvida: não sai clicando às cegas */
            if (!clica(px + 157, py - 45)) return 0;
        }
        if (!achou) {
            LOG("Wind Shrine: não achei \"%s\" na lista.", e->shrine_item);
        } else {
            for (int q = 1; q < e->shrine_qtd; q++)
                if (!clica(px + 157, py + 40)) return 0;
            if (!clica(px - 72, py + 116) || !dormir(2000)) return 0;
            for (int q = 0; q < 4; q++)                    /* passa o diálogo */
                if (!clica(w / 2, (int)(0.74 * h) - 5) || !dormir(500)) return 0;
            LOG("Wind Shrine: doei %d %s.", e->shrine_qtd, e->shrine_item);
            webhook_eventof(WH_SUCESSO, 1, "Wind Shrine: doei **%d %s**.", e->shrine_qtd, e->shrine_item);
            /* saque (gatherloot do nm_shrine, resumido) */
            if (!in_anda(7, SC_D, SC_W) || !in_anda(10, SC_W, 0) || !in_anda(10, SC_W, SC_D) ||
                !in_anda(7, SC_S, 0) || !in_anda(2, SC_D, 0) || !in_anda(3.75, SC_S, 0) || !in_anda(3, SC_A, 0))
                return 0;
            for (int q = 0; q < 2; q++)
                if (!in_anda(15, SC_A, 0) || !in_anda(1, SC_W, 0) || !in_anda(15, SC_D, 0) || !in_anda(1, SC_W, 0))
                    return 0;
        }
    }
    marca(i);
    return volta_hive();
}

static int sticker_printer(const Extras *e)
{
    static int sem_ovo;                    /* acabaram os ovos: desliga até reiniciar */
    int i = EX_STICKERPRINTER;
    if (!pronta(e, i) || sem_ovo) return 1;
    if (!precisa_menu(i)) return 1;
    int k = abre(i);
    if (k == 0) return 0;
    if (k > 0) {
        int w, h, x, y;
        if (!cliente_tam(&w, &h) || !dormir(500)) return 0;
        int a = acha(MENU_PRINTER_CD, NULL, 0, &x, &y);
        if (a == -1) return 0;
        if (a == NAO_SEI || a == 1) {     /* em cooldown, ou não deu pra ver: fecha */
            LOG(a == 1 ? "Sticker Printer: em cooldown." : "Sticker Printer: não deu pra ver se está em cooldown; fecho.");
            if (!fecha_e()) return 0;
        } else {
            static const int POS[] = {-95, -40, 15, 70, 125};   /* basic, silver, gold, diamond, mythic */
            if (!clica(w / 2 + POS[limita(e->printer_ovo, 0, 4)], 4 * h / 10 - 20)) return 0;
            a = g_seco ? 1 : acha(MENU_PRINTER_OK, NULL, 500, &x, &y);
            if (a == -1) return 0;
            if (a == NAO_SEI) {
                LOG("Sticker Printer: não deu pra confirmar o ovo; fecho e tento na próxima.");
                if (!fecha_e()) return 0;
            } else if (a == 0) {
                LOG("Sticker Printer: sem ovo desse tipo; desligado até reiniciar o macro.");
                webhook_eventof(WH_AVISO, 0, "Sticker Printer: acabaram os ovos.");
                sem_ovo = 1;
                if (!fecha_e()) return 0;
            } else {
                if (!clica(w / 2 + 225, 4 * h / 10 + 195)) return 0;
                confirma_sim(4);
                if (!dormir(8000)) return 0;              /* a impressora imprime */
                LOG("Sticker Printer: imprimi.");
                webhook_eventof(WH_SUCESSO, 1, "Sticker Printer: imprimi um sticker.");
                webhook_conta(ST_COLETAVEIS);
            }
        }
    }
    marca(i);
    return volta_hive();
}

static int sticker_stack(const Extras *e)
{
    int i = EX_STICKERSTACK;
    if (!pronta(e, i)) return 1;
    if (!precisa_menu(i)) return 1;
    int k = abre(i);
    if (k == 0) return 0;
    if (k > 0) {
        int w, h, x, y, ok = 0;
        if (!cliente_tam(&w, &h) || !dormir(500)) return 0;
        if (e->stack_item == 1) {
            ok = clica(w / 2 + 105, 4 * h / 10 - 78);    /* tickets */
            if (!ok) return 0;
        } else {
            int a = g_seco ? 0 : acha(MENU_STACK_STICKER, NULL, 500, &x, &y);
            if (a == -1) return 0;
            if (a == 1) { if (!clica(x, y)) return 0; ok = 1; }
            else LOG("Sticker Stack: não achei sticker comum.");
        }
        if (ok) {
            int n = confirma_sim(4);
            if (n >= 4 && !fecha_e()) return 0;          /* muitos Yes: não era sticker comum */
            if (!dormir(2000)) return 0;
            LOG("Sticker Stack: empilhei (%s).", e->stack_item ? "tickets" : "sticker");
            webhook_eventof(WH_SUCESSO, 1, "Sticker Stack: empilhei (%s).", e->stack_item ? "tickets" : "sticker");
        } else if (!fecha_e()) return 0;
    }
    marca(i);
    return volta_hive();
}

/* ---- Vicious Bee (nm_locateVB): à noite, procura nos campos */

int (*extras_vicious)(void);
int (*extras_trocar_servidor)(void);

/* dados do VBData do Natro */
static const struct { int bit; const char *campo; int abelhas, reps; double lr, fb, ir, ifw; } VBD[] = {
    {VB_PEPPER,      "pepper",      35, 1, 20, 7,   10,   7},
    {VB_MOUNTAINTOP, "mountaintop", 25, 2, 17, 5.5, 8.5,  10.5},
    {VB_ROSE,        "rose",        15, 2, 13, 6,   6.5,  12},
    {VB_CACTUS,      "cactus",      15, 1, 26, 5.5, 13,   3.7},
    {VB_SPIDER,      "spider",      5,  2, 21, 5.7, 10.5, 9.5},
    {VB_CLOVER,      "clover",      0,  2, 22, 5.7, 11,   10},
};

/* um passo andando com a checagem do chat; 1 = seguiu, 2 = achou, 3 = morreu, 0 = interrompido */
static int vb_anda(double tiles, int k1, int k2)
{
    if (!in_anda(tiles, k1, k2)) return 0;
    if (!extras_vicious || g_seco) return 1;
    int v = extras_vicious();
    return v == 1 ? 2 : v == 2 ? 3 : 1;
}

/* luta: quadrado de 4 tiles com 1 s de pausa (o padrão do nm_killVB), até 5 min */
static int vb_mata(void)
{
    static const int Q[4] = {SC_W, SC_D, SC_S, SC_A};
    for (int s = 0; s < 75; s++) {
        int r = vb_anda(4, Q[s % 4], 0);
        if (r == 0) return 0;
        if (r == 3) return 1;
        if (!dormir(1000)) return 0;
    }
    return 2;                              /* tempo esgotado */
}

static int vicious(const Extras *e)
{
    int i = EX_VICIOUS;
    static long long morta;                /* última Vicious morta (bônus diário) */
    if (!e->tarefa[i] || extras_falta_s(i) > 0) return 1;
    if (e->vicious_diario && morta && (long long)time(NULL) - morta < 79200) return 1;
    if (!g_seco && !noite()) {
        if (!e->vicious_trocar) return 1;
        if (!extras_trocar_servidor) return pula(i, 5, "troca de servidor ainda não existe (EXECUÇÃO).");
        /* procura noite em outros servidores */
        for (int t = 0; t < e->vicious_max_trocas; t++) {
            LOG("Vicious Bee: não é noite; trocando de servidor (%d/%d)...", t + 1, e->vicious_max_trocas);
            if (!extras_trocar_servidor()) return 0;
            if (noite()) break;
            if (t == e->vicious_max_trocas - 1) { marca(i); return 1; }
        }
    }
    if (!extras_vicious && !g_seco) return pula(i, 4, "pulando, ainda sem detecção da Vicious no chat (RECONHECIMENTO).");
    avisado[i] = 0;
    g_fase = "Vicious Bee";
    webhook_eventof(WH_CACA, 0, "Vicious Bee: noite! Procurando.");
    for (size_t c = 0; c < sizeof VBD / sizeof VBD[0]; c++) {
        if (!(e->vicious_campos & VBD[c].bit) || cfg.hive_slots < VBD[c].abelhas) continue;
        char rota[MAX_PATH];
        rota_de(rota, sizeof rota, VBD[c].campo);
        if (!existe(rota)) continue;
        LOG("Vicious Bee: procurando em %s...", VBD[c].campo);
        int r = script_uma_vez(rota);
        if (r == 0) return 0;
        if (r < 0) { if (!volta_hive()) return 0; continue; }
        in_mouse_mover(350, cfg.offset_y + 100);
        in_mouse(1);
        /* alinhamento + varredura (os padrões do nm_locateVB) */
        int achou = 0;
        struct { double t; int k1, k2; } passos[] = {
            {VBD[c].ir, SC_D, 0}, {VBD[c].ifw, SC_W, 0},
            {VBD[c].lr, SC_A, 0}, {VBD[c].fb, SC_S, 0}, {VBD[c].lr, SC_D, 0}, {VBD[c].fb, SC_S, 0},
        };
        for (int p = 0; p < 2 && !achou; p++) {
            int v = vb_anda(passos[p].t, passos[p].k1, 0);
            if (v == 0) { in_mouse(0); return 0; }
            achou = v >= 2 ? v : 0;
        }
        for (int rep = 0; rep < VBD[c].reps && !achou; rep++)
            for (int p = 2; p < 6 && !achou; p++) {
                int v = vb_anda(passos[p].t, passos[p].k1, 0);
                if (v == 0) { in_mouse(0); return 0; }
                achou = v >= 2 ? v : 0;
            }
        if (achou == 2) {
            LOG("Vicious Bee: achei em %s! Lutando...", VBD[c].campo);
            webhook_eventof(WH_CRITICO, 1, "Vicious Bee achada em **%s**!", VBD[c].campo);
            int m = vb_mata();
            if (m == 0) { in_mouse(0); return 0; }
            achou = m == 1 ? 3 : 0;
            if (m == 2) LOG("Vicious Bee: tempo esgotado.");
        }
        in_mouse(0);
        if (achou == 3) {
            morta = (long long)time(NULL);
            LOG("Vicious Bee: morta!");
            webhook_eventof(WH_SUCESSO, 1, "Vicious Bee: **morta** em %s.", VBD[c].campo);
            webhook_conta(ST_BOSSES);
            marca(i);
            return volta_hive();
        }
        if (!volta_hive()) return 0;
    }
    marca(i);
    return 1;
}

/* ---- boost: chaser e Auto Field Boost */

int (*extras_boost_campo)(const char *campo, int *mult, int *seg);

static char chaser_campo[32];
static double chaser_ate;                  /* agora_ms() até quando coletar no campo boostado */

/* campos de cada booster (FieldBooster do Natro); o Coconut Dispenser boosta o Coconut */
static const char *campos_do_booster(int i)
{
    switch (i) {
    case EX_BOOST_BLUE:     return "pinetree bamboo blueflower stump";
    case EX_BOOST_RED:      return "rose strawberry mushroom pepper";
    case EX_BOOST_MOUNTAIN: return "cactus pumpkin pineapple spider clover dandelion sunflower";
    case EX_COCONUTDIS:     return "coconut";
    }
    return NULL;
}

/* depois de usar um booster: qual campo ganhou o boost? (15 min de coleta lá) */
static void chaser_depois(const Extras *e, int i)
{
    const char *lista = campos_do_booster(i);
    if (!e->boost_chaser || !lista) return;
    if (!extras_boost_campo || g_seco) { if (!g_seco) LOG("Boost chaser: sem detecção do boost; sigo a rotação."); return; }
    if (!dormir(3000)) return;
    int melhor = 0;
    char campo[32];
    for (const char *s = lista; *s; ) {
        size_t n = strcspn(s, " ");
        snprintf(campo, sizeof campo, "%.*s", (int)n, s);
        int mult = 0, seg = 0;
        if (extras_boost_campo(campo, &mult, &seg) == 1 && mult > melhor && !extras_campo_proibido(campo)) {
            melhor = mult;
            snprintf(chaser_campo, sizeof chaser_campo, "%s", campo);
        }
        s += n + (s[n] == ' ');
    }
    if (melhor) {
        chaser_ate = agora_ms() + 15 * 60000.0;
        LOG("Boost chaser: %s ganhou o boost (x%d); coleto lá por 15 min.", chaser_campo, melhor);
        webhook_eventof(WH_SUCESSO, 0, "Boost chaser: **%s** boostado (x%d).", chaser_campo, melhor);
    }
}

const char *extras_campo_forcado(void)
{
    if (!chaser_campo[0] || agora_ms() > chaser_ate) return NULL;
    if (extras_campo_proibido(chaser_campo)) return NULL;
    return chaser_campo;
}

/* Auto Field Boost, a cada tick da coleta: se o campo não tem boost ou falta
 * pouco, usa Field Dice e Glitter alternados (como o FieldNextBoostedBy do Natro).
 * O Dice cai em campo aleatório: repete até pegar este campo (com limite). */
static void afb_tick(const Extras *e, unsigned *feitos)
{
    static double prox;
    static int ultimo_item, dados, glitters;     /* 1 = dice, 2 = glitter */
    static double desta_execucao;
    if (!e->afb_ligado || (!e->afb_dice_slot && !e->afb_glitter_slot)) return;
    if (desta_execucao != g_inicio_ms) { desta_execucao = g_inicio_ms; dados = glitters = 0; ultimo_item = 0; }
    if (!extras_boost_campo) {
        static int avisou;
        if (!avisou++) LOG("Auto Field Boost: sem detecção do boost do campo (RECONHECIMENTO); desligado por enquanto.");
        return;
    }
    double t = agora_ms();
    if (t < prox || !g_viagem) return;
    prox = t + 5000;
    const char *campo = extras_campo_forcado() ? extras_campo_forcado() : g_viagem->campo;
    int mult = 0, seg = 0, b = extras_boost_campo(campo, &mult, &seg);
    if (b < 0 || (b == 1 && seg > e->afb_renovar_s)) return;
    int pode_dado = e->afb_dice_slot && (!e->afb_dice_max || dados < e->afb_dice_max);
    int pode_glit = e->afb_glitter_slot && (!e->afb_glitter_max || glitters < e->afb_glitter_max);
    int usa = 0;
    if (pode_dado && (ultimo_item != 1 || !pode_glit)) usa = 1;
    else if (pode_glit) usa = 2;
    if (!usa) return;
    ultimo_item = usa;
    if (usa == 1) dados++; else glitters++;
    char motivo[80];
    snprintf(motivo, sizeof motivo, "Auto Field Boost (%s em %s, %s)", usa == 1 ? "Field Dice" : "Glitter", campo,
             b == 1 ? "acabando" : "sem boost");
    aperta_slot(usa == 1 ? e->afb_dice_slot : e->afb_glitter_slot, feitos, motivo);
    prox = t + (usa == 1 ? 4000 : 20000);       /* dice: confere logo se caiu aqui */
}

/* em g_seco (simulação) tudo só vai pro log, nenhuma tecla é mandada.
 * Ordem: Vicious (só à noite), Mondo (minutos 0-13), hotbar, coletáveis, menus
 * (printer, shrine, stack), Ant Challenge, planters, caça, bosses, Honey LB e
 * boosters (boost por último pra valer na coleta que vem logo depois).
 * Coletando no campo boostado (boost chaser), só o essencial: como o
 * nm_GatherBoostInterrupt do Natro, nada de passeio nesses 15 min. */
int extras_na_hive(const Extras *e)
{
    webhook_iniciar();
    unsigned feitos = 0;
    if (!hotbar(e, 1, &feitos)) return 0;
    carrega();
    if (extras_campo_forcado()) return 1;
    return vicious(e) && mondo(e) &&
           coletaveis(e, TIPO_COLETAVEL) && sticker_printer(e) && shrine(e) && sticker_stack(e) && ant(e) &&
           planters(e) && cacar(e) && bosses(e) && honey_lb(e) && coletaveis(e, TIPO_BOOST);
}
