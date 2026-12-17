/* Ciclo: (abre o jogo e pega a hive) -> reset -> alinha câmera -> converte
 *        -> vai pro próximo campo da rotação -> coleta -> repete */
#include "colmeia.h"
#include <shellapi.h>
#include <tlhelp32.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

volatile int g_ciclo, g_viagem_idx;
const char *volatile g_fase = "Parado";
volatile double g_inicio_ms, g_coleta_inicio_ms;
volatile LONG g_pausa;
static HANDLE th;
static double proxima_mochila;
static int precisa_hive;              /* nasceu no spawn: pegar hive */
static int verificar_hive;            /* início/entrou no jogo: reset e ver se nasce na hive */
static int pular_reset;               /* a verificação acabou de resetar: o ciclo não reseta de novo */
static int falhas_prep;               /* preparações do ciclo seguidas que falharam (na_hive/alinhar) */
static int repegou_hive;              /* já tentou pegar a hive de novo nesta sequência de falhas */
static int avisou_sem_mochila;        /* já avisou que a coleta vai só por tempo */
static int estava_no_jogo;            /* já esteve no BSS nesta execução (cair = reconectar) */
static int reconexoes;                /* reconexões seguidas sem completar uma viagem */
static int rotacao;                   /* próximo índice da rotação (só anda quando a viagem termina) */
static int tentativas_hive;           /* tentativas de pegar hive neste servidor */
static int hive_pega;                 /* hive que o macro pegou neste servidor (0 = vale a do config) */
static const char *motivo_parada;     /* parou sozinho por isto (NULL = F3 / fim normal) */
static int morreu_viagem;             /* morreu nesta viagem (youDied): recomeça a viagem */
static int morreu_antes;              /* o próximo reset espera 20 s (nm_Reset do Natro) */
static double ultimo_reset_ms;        /* hora do último Esc+R+Enter do macro */
static int falhas_hive;               /* tentativas que não confirmaram a hive */
static int noite_estado = -1;
static double proxima_noite, proximo_desc;

#define ABRIR_TENTATIVAS 3            /* aberturas do Roblox por entrar_no_jogo */
#define JANELA_MAX_S     180          /* espera a janela aparecer (atualização do Roblox) */
#define CARREGAR_MAX_S   150          /* loading: sem ficar pronto nisso, fecha e tenta de novo */
#define PRONTO_SEGUIDAS  6            /* 6 leituras x 0.5 s = pronto estável por 3 s */
#define ASSENTAR_MS      4000         /* depois de pronto: intro/câmera assentar */
#define CONFERIR_ABERTO_S 10          /* F1 com Roblox aberto: tempo pra ver o HUD */
#define CONVERTER_CEGO_S 30           /* conversão sem ler a mochila: no máximo isso */
#define RECONECTAR_MAX   5            /* reconexões seguidas antes de desistir */
#define HIVES            6            /* hives por servidor */
#define HIVE_TENTATIVAS  3            /* tentativas de pegar hive antes de parar */
#define LADO_CONF        0.6          /* colmeia_lado(): confiança mínima pro plano B do alinhar */

/* segura a tecla tempo suficiente pro Roblox pegar mesmo com FPS baixo */
static int aperta_longo(int sc, int ms)
{
    in_segura(sc);
    int ok = dormir(ms);
    in_solta(sc);
    return ok;
}

/* traz o Roblox pra frente; espera o usuário clicar nele se o Windows negar */
static int garantir_foco(void)
{
    for (int i = 0; i < 60; i++) {           /* até ~30 s */
        if (g_parar || g_pausa) return 0;
        if (rbx_ativar()) return 1;
        if (i == 0) LOG("O Windows não deixou focar o Roblox; clique na janela dele.");
        Sleep(500);
    }
    LOG("O Roblox não ficou em foco em 30 s; parando.");
    motivo_parada = "o Roblox não ficou em foco";
    return 0;
}

/* acrescenta ", texto" na lista de mudanças */
static void junta(char *buf, size_t n, const char *fmt, ...)
{
    size_t k = strlen(buf);
    if (k + 3 >= n) return;
    if (k) { buf[k++] = ','; buf[k++] = ' '; buf[k] = 0; }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf + k, n - k, fmt, ap);
    va_end(ap);
}

/* relê o config.ini no começo de cada viagem (ponto seguro, na thread do
 * macro, antes do reset): o que o usuário muda na janela vale na próxima viagem */
static void recarregar_config(void)
{
    Config n;
    cfg_padrao(&n);
    if (!cfg_carregar(&n, g_conf)) return;
    static int hive_arquivo;                 /* pra avisar só quando o config muda */
    if (hive_pega) {                         /* a hive que o macro pegou neste servidor manda */
        if (n.hive != hive_pega && n.hive != hive_arquivo)
            LOG("O config diz hive %d, mas sigo na hive %d que peguei neste servidor.", n.hive, hive_pega);
        hive_arquivo = n.hive;
        n.hive = hive_pega;
    }
    char m[600] = "";
    if (strcmp(n.metodo, cfg.metodo)) junta(m, sizeof m, "método %s → %s", cfg.metodo, n.metodo);
    if (n.velocidade != cfg.velocidade) junta(m, sizeof m, "movespeed %.2f → %.2f", cfg.velocidade, n.velocidade);
    if (n.hive != cfg.hive) junta(m, sizeof m, "hive %d → %d", cfg.hive, n.hive);
    if (n.hive_slots != cfg.hive_slots) junta(m, sizeof m, "abelhas %d → %d", cfg.hive_slots, n.hive_slots);
    if (n.offset_y != cfg.offset_y) junta(m, sizeof m, "offset_y %d → %d", cfg.offset_y, n.offset_y);
    if (n.espera_reset_ms != cfg.espera_reset_ms) junta(m, sizeof m, "espera do reset %d → %d ms", cfg.espera_reset_ms, n.espera_reset_ms);
    if (n.max_conversao_s != cfg.max_conversao_s) junta(m, sizeof m, "conversão máx %d → %d s", cfg.max_conversao_s, n.max_conversao_s);
    if (n.abrir_jogo != cfg.abrir_jogo) junta(m, sizeof m, "abrir o jogo %s", n.abrir_jogo ? "ligado" : "desligado");
    if (n.reconectar != cfg.reconectar) junta(m, sizeof m, "reconectar %s", n.reconectar ? "ligado" : "desligado");
    if (n.corrigir_deriva != cfg.corrigir_deriva) junta(m, sizeof m, "correção de deriva %s", n.corrigir_deriva ? "ligada" : "desligada");
    if (n.abrir_navegador != cfg.abrir_navegador) junta(m, sizeof m, "abrir %s", n.abrir_navegador ? "pelo navegador" : "pelo app");
    if (strcmp(n.servidor, cfg.servidor)) junta(m, sizeof m, "link do servidor");
    if (n.sprinkler_tipo != cfg.sprinkler_tipo) junta(m, sizeof m, "sprinkler %s → %s", spk_tipo_nome(cfg.sprinkler_tipo), spk_tipo_nome(n.sprinkler_tipo));
    if (n.sprinkler_slot != cfg.sprinkler_slot) junta(m, sizeof m, "tecla do sprinkler %d → %d", cfg.sprinkler_slot, n.sprinkler_slot);
    if (strcmp(n.preset, cfg.preset)) junta(m, sizeof m, "preset '%s' → '%s'", cfg.preset, n.preset);
    if (n.ncampos != cfg.ncampos) junta(m, sizeof m, "rotação com %d campo(s)", n.ncampos);
    else for (int i = 0; i < n.ncampos; i++)
        if (memcmp(&n.campos[i], &cfg.campos[i], sizeof n.campos[i])) junta(m, sizeof m, "campo %d (%s)", i + 1, n.campos[i].campo);
    if (memcmp(&n.extras, &cfg.extras, sizeof n.extras)) junta(m, sizeof m, "extras");
    if (!*m) return;
    cfg = n;
    LOG("Config atualizada: %s.", m);
}

static void caminho(char *dst, size_t n, const char *pasta, const char *nome)
{
    snprintf(dst, n, "%s\\%s\\%s.lua", g_base, pasta, nome);
}

/* espera fora do jogo (sem checar foco): 0 se mandaram parar/pausar */
static int aguarda(int ms)
{
    for (int t = 0; t < ms; t += 100) {
        if (g_parar || g_pausa) return 0;
        Sleep(100);
    }
    return 1;
}

/* tela de desconexão do Roblox (checada no máx a cada 5 s: é uma captura de tela).
 * 1 = caiu; marca g_caiu e solta tudo, aí dormir() para até o macro reconectar */
static int caiu_agora(void)
{
    if (g_seco) return 0;
    if (g_caiu) return 1;
    double t = agora_ms();
    if (t < proximo_desc) return 0;
    proximo_desc = t + 5000;
    if (!desconectado()) return 0;
    InterlockedExchange(&g_caiu, 1);
    in_soltar_agora();
    LOG("O Roblox mostrou a tela de desconexão.");
    webhook_eventof(WH_CRITICO, 1, "Desconectado do servidor");
    return 1;
}

/* por enquanto só avisa quando vira noite/dia (checa a cada 10 s) */
static void checa_noite(void)
{
    if (g_seco) return;
    double t = agora_ms();
    if (t < proxima_noite) return;
    proxima_noite = t + 10000;
    int n = noite() ? 1 : 0;
    if (n == noite_estado) return;
    if (n) LOG("Anoiteceu no Bee Swarm.");
    else if (noite_estado == 1) LOG("Amanheceu no Bee Swarm.");
    noite_estado = n;
}

/* processos do RobloxPlayerBeta; matar != 0 encerra todos */
static int roblox_processos(int matar)
{
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32 pe;
    pe.dwSize = sizeof pe;
    int n = 0;
    for (BOOL ok = Process32First(s, &pe); ok; ok = Process32Next(s, &pe)) {
        if (_stricmp(pe.szExeFile, "RobloxPlayerBeta.exe")) continue;
        n++;
        if (!matar) continue;
        HANDLE p = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pe.th32ProcessID);
        if (!p) continue;
        TerminateProcess(p, 0);
        WaitForSingleObject(p, 5000);
        CloseHandle(p);
    }
    CloseHandle(s);
    return n;
}

/* fecha o Roblox: pede pra fechar a janela e mata o que sobrar do RobloxPlayerBeta */
static void fechar_roblox(void)
{
    HWND h = rbx_janela();
    if (h) PostMessageA(h, WM_CLOSE, 0, 0);
    for (int i = 0; i < 50 && rbx_janela(); i++) Sleep(100);
    int n = roblox_processos(1);
    LOG("[abrir] Roblox fechado%s.", n ? " (processo encerrado)" : "");
}

/* ------------------------------------------------ abrir o jogo */

/* um quadro de "jogo pronto": hud_carregado() é o teste rígido da RECONHECIMENTO
 * (OCR do Pollen atual/máximo válido + OCR do Honey + moldura creme). A estabilidade
 * (PRONTO_SEGUIDAS leituras com a janela parada) é feita aqui em esperar_pronto();
 * por isso não usa jogo_pronto(), que é o mesmo teste com 3 s embutidos. */
static int pronto_agora(void)
{
    return hud_carregado();
}

static double seg_desde(double t0) { return (agora_ms() - t0) / 1000; }

static void log_janela(const char *o_que, double t0)
{
    RECT r;
    HWND h = rbx_janela();
    if (h && rbx_cliente(&r))
        LOG("[abrir] %s (%.0f s): cliente %ldx%ld em (%ld,%ld)%s.", o_que, seg_desde(t0),
            r.right - r.left, r.bottom - r.top, r.left, r.top, IsZoomed(h) ? ", maximizada" : "");
    else
        LOG("[abrir] %s (%.0f s): janela %s.", o_que, seg_desde(t0), h ? "minimizada" : "sumiu");
}

/* espera o jogo ficar pronto SEM apertar nada (nem focar/clicar): pronto em
 * PRONTO_SEGUIDAS leituras seguidas com a janela parada. Registra cada mudança.
 * 1 = pronto, 0 = tempo esgotado, -1 = parar/pausa, -2 = janela sumiu, -3 = desconexão */
static int esperar_pronto(int limite_s, double t0)
{
    RECT ant = {0, 0, 0, 0};
    int tem_ant = 0, seguidas = 0, estado = -1, minim = 0;
    double fim = agora_ms() + limite_s * 1000.0, prox_aviso = agora_ms() + 15000, sumiu = 0;
    while (agora_ms() < fim) {
        if (g_parar || g_pausa) return -1;
        if (!rbx_janela()) {          /* o Roblox às vezes troca de janela no loading */
            if (!sumiu) { sumiu = agora_ms(); LOG("[abrir] a janela do Roblox sumiu (%.0f s); esperando até 20 s ela voltar.", seg_desde(t0)); }
            else if (agora_ms() - sumiu > 20000) { LOG("[abrir] a janela não voltou."); return -2; }
            seguidas = 0;
            tem_ant = 0;
            if (!aguarda(500)) return -1;
            continue;
        }
        if (sumiu) { log_janela("a janela voltou", t0); sumiu = 0; }
        RECT r;
        if (!rbx_cliente(&r)) {
            if (!minim) LOG("[abrir] janela minimizada (%.0f s); esperando ela voltar, sem mexer.", seg_desde(t0));
            minim = 1;
            seguidas = 0;
            if (!aguarda(500)) return -1;
            continue;
        }
        minim = 0;
        if (tem_ant && (r.left != ant.left || r.top != ant.top || r.right != ant.right || r.bottom != ant.bottom)) {
            log_janela("a janela mudou de tamanho/posição; recontando", t0);
            seguidas = 0;
        }
        ant = r;
        tem_ant = 1;
        if (desconectado()) { LOG("[abrir] tela de erro/desconexão do Roblox (%.0f s).", seg_desde(t0)); return -3; }
        int p = pronto_agora() ? 1 : 0;
        if (p != estado) {
            if (p) LOG("[abrir] HUD do Bee Swarm visível (%.0f s); conferindo se fica estável por %d s...",
                       seg_desde(t0), PRONTO_SEGUIDAS / 2);
            else if (estado == 1) LOG("[abrir] o HUD sumiu de novo (%.0f s); continuo esperando.", seg_desde(t0));
            else LOG("[abrir] carregando (%.0f s), sem apertar nada...", seg_desde(t0));
            estado = p;
        }
        seguidas = p ? seguidas + 1 : 0;
        if (seguidas >= PRONTO_SEGUIDAS) return 1;
        if (agora_ms() >= prox_aviso) {
            LOG("[abrir] ainda carregando (%.0f s de %d).", seg_desde(t0), limite_s);
            prox_aviso = agora_ms() + 15000;
        }
        if (!aguarda(500)) return -1;
    }
    return 0;
}

/* abre o Bee Swarm pelo link e só devolve 1 com o jogo pronto, focado e o
 * mouse no centro. Nada de tecla durante o loading. Até ABRIR_TENTATIVAS:
 * se não ficar pronto no tempo, fecha o Roblox e abre de novo. */
static int entrar_no_jogo_em(int publico);
static int entrar_no_jogo(void) { return entrar_no_jogo_em(0); }

/* publico = 1: ignora o link de servidor privado (troca de servidor da Vicious Bee) */
static int entrar_no_jogo_em(int publico)
{
    char url[400];
    static Config c;                         /* cópia: só o link muda */
    c = cfg;
    if (publico) c.servidor[0] = 0;
    int privado = cfg_url_servidor(&c, url, sizeof url) == 2;
    for (int tent = 1; tent <= ABRIR_TENTATIVAS; tent++) {
        if (g_parar || g_pausa) return 0;
        g_fase = "Abrindo o Roblox";
        int procs = roblox_processos(0);
        if (procs) {
            LOG("[abrir] já havia %d processo(s) do Roblox sem o jogo pronto; fechando antes de abrir.", procs);
            fechar_roblox();
            if (!aguarda(2000)) return 0;
        }
        LOG("[abrir] tentativa %d/%d: abrindo o Bee Swarm pelo link%s, %s.", tent, ABRIR_TENTATIVAS,
            privado ? " (servidor privado)" : "",
            cfg.abrir_navegador ? "pelo NAVEGADOR (se ele perguntar \"Abrir Roblox?\", confirme uma vez com \"sempre permitir\")"
                                : "direto no app (roblox://)");
        double t0 = agora_ms();
        if ((INT_PTR)ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL) <= 32) {
            LOG("[abrir] o Windows não abriu o link do Roblox. O Roblox está instalado?");
            webhook_eventof(WH_ERRO, 0, "O Windows não abriu o link do Roblox");
            return 0;
        }
        int i;
        for (i = 0; i < JANELA_MAX_S && !rbx_janela(); i++)
            if (!aguarda(1000)) return 0;
        if (!rbx_janela()) {
            LOG("[abrir] a janela do Roblox não apareceu em %d s.", JANELA_MAX_S);
            continue;                                   /* a próxima tentativa fecha o que sobrou */
        }
        log_janela("janela do Roblox apareceu; esperando o loading", t0);
        g_fase = "Carregando o jogo";
        int e = esperar_pronto(CARREGAR_MAX_S, t0);
        if (e == 1) {
            LOG("[abrir] jogo pronto (%.0f s). Esperando %d s a intro/câmera assentar.",
                seg_desde(t0), ASSENTAR_MS / 1000);
            g_fase = "Jogo pronto";
            if (!aguarda(ASSENTAR_MS)) return 0;
            if (!pronto_agora()) {
                LOG("[abrir] o HUD sumiu durante a espera; conferindo de novo.");
                e = esperar_pronto(30, t0);
            }
        }
        if (e == -1) return 0;
        if (e != 1) {
            if (e == 0) LOG("[abrir] o jogo não ficou pronto em %d s; fechando e tentando de novo (nenhuma tecla foi apertada).", CARREGAR_MAX_S);
            else LOG("[abrir] fechando e tentando de novo (nenhuma tecla foi apertada).");
            fechar_roblox();
            if (!aguarda(3000)) return 0;
            continue;
        }
        if (!garantir_foco()) return 0;
        RECT c;
        if (rbx_cliente(&c)) {
            in_mouse_mover((c.right - c.left) / 2, (c.bottom - c.top) / 2);
            LOG("[abrir] Roblox em foco, mouse no centro (cliente %ldx%ld).",
                c.right - c.left, c.bottom - c.top);
        }
        if (!dormir(500)) return 0;
        verificar_hive = 1;                  /* reset e vê onde nasce antes de pegar hive */
        return 1;
    }
    LOG("[abrir] desisti depois de %d tentativas sem o jogo ficar pronto.", ABRIR_TENTATIVAS);
    webhook_eventof(WH_ERRO, 1, "O jogo não ficou pronto em %d tentativas de abrir", ABRIR_TENTATIVAS);
    return 0;
}

/* F1 com o Roblox já aberto: confere que é o Bee Swarm carregado antes da
 * primeira tecla (pode ser só a janela da Store / tela inicial).
 * 1 = pronto, 0 = não vi o HUD, -1 = parar/pausa */
static int conferir_jogo_aberto(void)
{
    double t0 = agora_ms();
    for (int i = 0; i < CONFERIR_ABERTO_S * 2; i++) {
        if (pronto_agora()) {
            if (i) LOG("[início] HUD do Bee Swarm reconhecido em %.0f s.", seg_desde(t0));
            return 1;
        }
        if (i == 0) log_janela("Roblox aberto, mas ainda não vejo o HUD do Bee Swarm; esperando", t0);
        if (!aguarda(500)) return -1;
        if (!rbx_janela()) return 0;
    }
    return 0;
}

#define HIVE_LARGURA 9.2     /* tiles entre uma hive e a próxima */
#define PARADA_MS    500     /* teclas soltas e personagem parado antes de olhar/apertar */
#define OLHA_MS      150     /* intervalo entre leituras do prompt */

/* personagem parado: consulta o "Claim Hive" a cada 150 ms por até 1,5 s e
 * aceita com 2 leituras seguidas (combinado com a RECONHECIMENTO).
 * 1 = viu, 0 = não, -1 = interrompido */
static int ve_prompt_hive(void)
{
    in_solta_tudo();
    if (!dormir(PARADA_MS)) return -1;
    int seguidas = 0;
    for (int i = 0; i < 1500 / OLHA_MS; i++) {
        if (i && !dormir(OLHA_MS)) return -1;
        seguidas = prompt_claim_hive() ? seguidas + 1 : 0;
        if (seguidas >= 2) return 1;
    }
    return 0;
}

/* de uma hive pra outra de uma vez (9.2 tiles por hive; pra esquerda o número sobe) */
static int vai_hive(int *aqui, int para)
{
    int d = para - *aqui;
    if (!d) return 1;
    int ok = in_anda((d > 0 ? d : -d) * HIVE_LARGURA, d > 0 ? SC_A : SC_D, 0);
    *aqui = para;
    return ok;
}

/* 3 leituras seguidas sem o "Claim Hive" em até 2 s. 1 = sumiu, 0 = continua, -1 = interrompido */
static int claim_sumiu(void)
{
    int sem = 0;
    for (int i = 0; i < 2000 / OLHA_MS && sem < 3; i++) {
        if (!dormir(OLHA_MS)) return -1;
        sem = prompt_claim_hive() ? 0 : sem + 1;
    }
    return sem >= 3;
}

/* E SÓ com o "Claim Hive" na tela no mesmo instante: o "Send Trade Request"
 * de jogador perto tem a mesma tecla E e caixa azul (21:06:58 saiu um pedido
 * de troca assim). prompt_claim_hive() descarta o trade. */
static int aperta_claim(void)
{
    for (int vez = 1; vez <= 2; vez++) {
        if (!prompt_claim_hive()) {
            if (vez == 1) { LOG("O prompt de Claim Hive sumiu antes do E; não apertei."); return 0; }
            return claim_sumiu();            /* sumiu sozinho depois do 1º E: confere */
        }
        if (!in_aperta(SC_E, 1)) return -1;
        int s = claim_sumiu();
        if (s) return s;
        LOG("O prompt de Claim Hive continua na tela depois do E (%dª vez).", vez);
        if (!dormir(PARADA_MS)) return -1;
    }
    return 0;
}

/* Caminho do spawn = o "old system" do Natro (o usuário confirmou que passa
 * certinho pela hive): zoom out 8, direita 4 tiles, direita+frente 20 = hive 1,
 * e 9.2 tiles pra esquerda por hive até a escolhida, de uma vez. Lá PARA
 * (teclas soltas, 500 ms), espera o prompt "Claim Hive", E de 120 ms e
 * confere que o prompt sumiu. Ocupada: vai pra próxima hive andando 9.2
 * tiles de uma vez, para e confere (escolhida → 6, depois as de antes dela,
 * da mais perto pra mais longe). Nada de passinho.
 * Só devolve 1 com a hive confirmada. 0 = interrompido, -1 = não pegou. */
static int pegar_hive(void)
{
    g_fase = "Pegando a hive";
    int alvo = cfg.hive;
    LOG("Indo pra hive %d (caminho do spawn), Walk do Natro (movespeed %.2f + buffs)...", alvo, cfg.velocidade);
    in_mouse_mover(350, cfg.offset_y + 100);
    int ok = in_aperta(SC_O, 8);
    if (ok) {
        in_segura(SC_D);
        ok = in_tiles(4) && in_anda(20, SC_W, 0);
        in_solta(SC_D);
    }
    int aqui = 1;
    if (ok) ok = vai_hive(&aqui, alvo);
    if (!ok) { in_solta_tudo(); return 0; }

    int ordem[HIVES], n = 0;
    for (int h = alvo; h <= HIVES; h++) ordem[n++] = h;
    for (int h = alvo - 1; h >= 1; h--) ordem[n++] = h;

    int pega = 0, viu_prompt = 0;
    for (int i = 0; i < n && !pega; i++) {
        if (!vai_hive(&aqui, ordem[i])) { in_solta_tudo(); return 0; }
        LOG("Na hive %d: parado, esperando o prompt de Claim Hive.", aqui);
        int v = ve_prompt_hive();
        if (v < 0) { in_solta_tudo(); return 0; }
        if (!v) { LOG("Hive %d sem o prompt (ocupada?).", aqui); continue; }
        viu_prompt = 1;
        int c = aperta_claim();
        if (c < 0) { in_solta_tudo(); return 0; }
        if (c) pega = aqui;
    }
    in_solta_tudo();
    if (!pega) {
        LOG(viu_prompt ? "Vi o prompt de Claim Hive, mas ele não sumiu com o E: não confirmei a hive."
                       : "Nenhuma das 6 hives mostrou o prompt de Claim Hive: não peguei hive.");
        return -1;
    }
    if (pega != alvo)
        LOG("Hive %d pega e confirmada (a %d não estava livre). "
            "Vale até o próximo Iniciar; troque em Ajustes se quiser fixar.", pega, alvo);
    else
        LOG("Hive %d pega e confirmada (o prompt sumiu depois do E).", pega);
    cfg.hive = pega;                         /* as rotas usam 'slot' = cfg.hive */
    hive_pega = pega;
    precisa_hive = 0;
    return 1;
}

/* ------------------------------------------------ ciclo normal */

/* como o nm_Reset do Natro antes do Esc+R+Enter (nm_OpenMenu() e as checagens
 * de diálogo, Yes/No, feed, blender, sticker, loja e janela com X): enquanto
 * algo_aberto() achar alguma coisa, clica onde ela fecha. 0 = interrompido */
static int fecha_menus(void)
{
    for (int i = 0; i < 10; i++) {
        int x = 0, y = 0;
        if (!algo_aberto(&x, &y)) break;
        LOG("Tem menu/janela aberta na tela; clicando pra fechar (%d,%d).", x, y);
        in_mouse_mover(x, y);
        if (!dormir(150)) return 0;
        in_mouse(1);
        int ok = dormir(50);
        in_mouse(0);
        if (!ok || !dormir(400)) return 0;
    }
    in_mouse_mover(350, cfg.offset_y + 100);   /* MouseMove windowX+350, windowY+offsetY+100 */
    return 1;
}

static int resetar(void)
{
    g_fase = "Resetando";
    LOG("Resetando o personagem...");
    in_solta_tudo();
    if (!fecha_menus()) return 0;
    if (!aperta_longo(SC_ESC, 50)   || !dormir(250) ||
        !aperta_longo(SC_R, 50)     || !dormir(250) ||
        !aperta_longo(SC_ENTER, 50))
        return 0;
    /* nm_Reset: if (youDied) wait := max(wait, 20000) */
    int espera = cfg.espera_reset_ms;
    if (morreu_antes && espera < 20000) {
        LOG("Morri antes deste reset: espero 20 s, como o Natro.");
        espera = 20000;
    }
    morreu_antes = 0;
    ultimo_reset_ms = agora_ms();            /* a faixa "You died!" também aparece depois do reset */
    int ok = dormir(espera);
    ultimo_reset_ms = agora_ms();            /* e conta de novo a partir do fim da espera (a rota começa aqui) */
    return ok;
}

/* aperta E na hive e espera a mochila esvaziar (não usa o texto "Make Honey").
 * Sem leitura da mochila (HUD novo ainda sem detecção) converte às cegas
 * por no máximo 30 s e segue. */
static int converter(void)
{
    g_fase = "Convertendo";
    mochila_zerar_filtro();
    int p = mochila_filtrada();
    if (p == 0) { LOG("Mochila vazia, nada pra converter."); return 1; }
    int limite_s = cfg.max_conversao_s > 0 ? cfg.max_conversao_s : 300;
    int leu = p >= 0;
    /* E só com a própria hive confirmada no mesmo instante ("Make Honey"):
     * nada de E com o "Send Trade Request" de alguém perto na tela */
    if (!na_hive()) {
        LOG("Não vejo o \"Make Honey\" da minha hive; não apertei E (sem conversão neste ciclo).");
        return 1;
    }
    if (!leu) {
        if (limite_s > CONVERTER_CEGO_S) limite_s = CONVERTER_CEGO_S;
        LOG("Aviso: não consegui ler a mochila; apertando E e esperando %d s.", limite_s);
    } else {
        LOG("Convertendo (mochila em %d%%, máx %d s)...", p, limite_s);
        webhook_eventof(WH_CONVERTE, 0, "Convertendo (mochila %d%%)", p);
    }

    if (!in_aperta(SC_E, 1)) return 0;
    double ini = agora_ms(), mudou = ini;
    int menor = leu ? p : 101, zeros = 0, reapertou = 0;
    while (agora_ms() - ini < limite_s * 1000.0) {
        if (!dormir(1000) || caiu_agora()) return 0;
        checa_noite();
        int v = mochila_ler(NULL);
        if (v >= 0 && !leu) {                /* voltou a ler: usa o limite normal */
            leu = 1;
            limite_s = cfg.max_conversao_s > 0 ? cfg.max_conversao_s : 300;
        }
        if (v == 0 && ++zeros >= 2) {
            LOG("Mochila convertida em %.0f s.", (agora_ms() - ini) / 1000);
            webhook_eventof(WH_CONVERTE, 1, "Convertido em %.0fs", (agora_ms() - ini) / 1000);
            return 1;
        }
        if (v != 0) zeros = 0;
        if (v >= 0 && v < menor) { menor = v; mudou = agora_ms(); }
        /* se nada mudou em 8 s o E não pegou: tenta mais uma vez só
         * (E de novo durante a conversão PARA a conversão) */
        if (!reapertou && v > 0 && agora_ms() - mudou > 8000) {
            reapertou = 1;
            mudou = agora_ms();
            if (na_hive()) {
                LOG("A conversão não começou; apertando E de novo.");
                if (!in_aperta(SC_E, 1)) return 0;
            } else {
                LOG("A conversão não começou e não vejo o \"Make Honey\"; não aperto E de novo.");
            }
        }
    }
    if (leu) LOG("Conversão: tempo máximo (%d s) atingido; seguindo.", limite_s);
    else LOG("Conversão às cegas: %d s passaram sem ler a mochila; seguindo.", limite_s);
    return 1;
}

/* depois do reset: a faixa "To Make Honey..." ou o "Make Honey" aparecem
 * ~5 s depois de renascer, e só na PRÓPRIA hive. Confere por até ~6 s.
 * 1 = na hive, 0 = não, -1 = interrompido */
static int espera_na_hive(void)
{
    if (g_seco) return 1;
    for (int i = 0; i < 20; i++) {
        if (na_hive()) return 1;
        if (!dormir(300)) return -1;
    }
    return 0;
}

/* câmera de costas pra hive. Rota de campo SÓ com isso confirmado (21:07:08:
 * seguiu sem alinhar e parou numa cerca). 1 = confirmou, 0 = não, -1 = interrompido */
/* Direção da câmera que as rotas do Natro esperam (vai_rampa: frente 5,
 * direita 9.2*slot-4; nm_gotoCannon: pula pra direita): a do
 * nm_SetHiveCameraDirection, que gira até ver o laranja da hive embaixo
 * (bitmaps "hive" d28f0c..., = câmera de costas pra hive, encostada nela) e
 * aí dá RotRight 4 + ZoomOut 5: termina OLHANDO PRA HIVE (almofada branca).
 * O colmeia_alinhar() termina no lado sem almofada (o contrário: às 22:25 o
 * canhão saiu espelhado, pra esquerda), então aqui gira 180° pra ficar igual
 * ao Natro. 1 = ok, 0 = não confirmou, -1 = interrompido */
static int alinhar(void)
{
    g_fase = "Procurando a hive";
    if (!fecha_menus()) return -1;            /* menu aberto tapa a almofada (02:25:49, depois do King Beetle: 26%) */
    if (colmeia_alinhar()) {
        if (!in_aperta(SC_PONTO, 4)) return -1;
        LOG("Câmera olhando pra hive (direção do Natro).");
        return 1;
    }
    if (g_parar || g_pausa || g_caiu) return -1;
    /* plano B: o colmeia_alinhar voltou a câmera onde estava; colmeia_lado()
     * lê um quadro só: +1 = olhando pra hive (almofada), -1 = de costas (chão laranja) */
    double conf = 0;
    int lado = colmeia_lado(&conf);
    if (lado == -1 && conf >= LADO_CONF) {
        if (!in_aperta(SC_PONTO, 4) || !dormir(300)) return -1;
        double c2 = 0;
        if (colmeia_lado(&c2) == 1) {
            if (!in_aperta(SC_O, 5)) return -1;
            LOG("Câmera olhando pra hive pelo lado provável (de costas %.0f%% → almofada %.0f%%); seguindo.",
                conf * 100, c2 * 100);
            return 1;
        }
        if (!in_aperta(SC_PONTO, 4)) return -1;  /* não confirmou: desfaz o giro */
    } else if (lado == 1 && conf >= LADO_CONF) {
        if (!in_aperta(SC_O, 5)) return -1;
        LOG("Câmera já olhando pra hive pelo lado provável (almofada %.0f%%); seguindo.", conf * 100);
        return 1;
    }
    LOG("Nem o lado provável deu certeza (lado %+d, %.0f%%).", lado, conf * 100);
    return 0;
}

/* a preparação do ciclo (na_hive depois do reset + câmera alinhada) falhou.
 * Até 3 vezes: reseta de novo. Na 3ª, se o problema é não se ver na hive,
 * pega uma hive do spawn (uma vez). Depois disso, para. 1 = parar o macro */
static int prep_falhou(const char *motivo, int sem_hive)
{
    if (++falhas_prep < HIVE_TENTATIVAS) {
        LOG("%s; não vou pro campo assim. Resetando de novo (%d/%d).", motivo, falhas_prep, HIVE_TENTATIVAS);
        return 0;
    }
    if (sem_hive && !repegou_hive) {
        LOG("%s em %d resets seguidos: talvez perdi a hive. Vou pegar uma a partir do spawn.",
            motivo, HIVE_TENTATIVAS);
        repegou_hive = 1;
        falhas_prep = 0;
        precisa_hive = 1;
        tentativas_hive = 0;                 /* sem hive o reset já deixou no spawn */
        return 0;
    }
    LOG("PAREI: %s em %d resets seguidos%s. Não rodo rota de campo sem a câmera confirmada de costas "
        "pra hive. Deixe o topo do Roblox sem janela por cima e aperte F1.",
        motivo, HIVE_TENTATIVAS, repegou_hive ? " (mesmo depois de pegar a hive de novo)" : "");
    motivo_parada = sem_hive ? "não me vi na hive depois do reset" : "não confirmei a câmera de costas pra hive";
    return 1;
}

static double proximo_log_buffs;
static double padrao_ms_esperado;     /* uma volta do padrão na movespeed do config (medida em seco) */
static int padrao_parado;             /* padrão Stationary: o Natro não corrige deriva nele */

/* buffs lidos e a velocidade que o Walk está usando (a cada ~10 s de coleta) */
static void log_buffs(void)
{
    BuffsVel b;
    if (!buffs_velocidade(&b)) return;
    double v = velocidade_agora();
    char haste[16];
    if (b.haste < 0) snprintf(haste, sizeof haste, "?(conta 0)");
    else snprintf(haste, sizeof haste, "%d", b.haste);
    LOG("Buffs: haste %s, coconut %d, urso %d, melody %d, haste+ %d, oil %d, smoothie %d → velocidade %.1f "
        "(config %.1f sem buffs).", haste, b.coconut, b.urso == 1, b.melody, b.haste_mais == 1,
        b.oleo == 1, b.smoothie == 1, v > 0 ? v : cfg.velocidade, cfg.velocidade);
}

/* nm_fieldDriftCompensation do Natro: se o sprinkler está fora do miolo da
 * tela, anda na direção dele até ele voltar pro miolo (máx 300 x 20 ms);
 * perdeu de vista, espera até 0,5 s ele reaparecer. 0 = interrompido */
static int corrige_deriva(void)
{
    RECT r;
    int x, y;
    if (!rbx_cliente(&r) || !sprinkler_na_tela(&x, &y)) return 1;
    int w = r.right - r.left, h = r.bottom - r.top, topo = cfg.offset_y + 75;   /* y do Natro começa aqui */
    double cima = h / 2.14, baixo = h / 1.88, esq = w / 2.14, dir = w / 1.88;
    y -= topo;
    if (x >= esq && x <= dir && y >= cima && y <= baixo) return 1;
    int hk = x < esq ? SC_A : x > dir ? SC_D : 0;
    int vk = y < cima ? SC_W : y > baixo ? SC_S : 0;
    LOG("Deriva: o sprinkler está fora do centro (%d,%d); voltando pra ele.", x, y + topo);
    if (hk) in_segura(hk);
    if (vk) in_segura(vk);
    int ok = 1;
    for (int i = 0; hk || vk; i++) {
        if (hk && ((hk == SC_A && x >= esq) || (hk == SC_D && x <= dir))) { in_solta(hk); hk = 0; }
        if (vk && ((vk == SC_W && y >= cima) || (vk == SC_S && y <= baixo))) { in_solta(vk); vk = 0; }
        if (!hk && !vk) break;
        if (!dormir(20)) { ok = 0; break; }
        if (i >= 300) break;
        if (!sprinkler_na_tela(&x, &y)) {    /* sumiu: solta e espera ele voltar */
            if (hk) in_solta(hk);
            if (vk) in_solta(vk);
            int voltou = 0;
            for (int k = 0; k < 25 && !voltou; k++) {
                if (!dormir(20)) { ok = 0; break; }
                voltou = sprinkler_na_tela(&x, &y);
            }
            if (!ok || !voltou) { hk = vk = 0; break; }
            if (hk) in_segura(hk);
            if (vk) in_segura(vk);
        }
        y -= topo;
    }
    if (hk) in_solta(hk);
    if (vk) in_solta(vk);
    return ok;
}

/* entre uma volta e outra do padrão: tempo real x esperado, e a deriva */
static int entre_voltas(int volta, double ms)
{
    if (padrao_ms_esperado > 0)
        LOG("Volta %d do padrão: %.1f s (esperado %.1f s na movespeed %.1f do config: %+.0f%%).", volta,
            ms / 1000, padrao_ms_esperado / 1000, cfg.velocidade, (ms / padrao_ms_esperado - 1) * 100);
    /* o nm_LocateSprinkler do Natro só procura o Supreme Saturator (sprinklerImages := ["saturator"]) */
    if (cfg.corrigir_deriva && cfg.sprinkler_tipo == SPK_SUPREME && !padrao_parado) return corrige_deriva();
    return 1;
}

/* youDied do Natro: checado a cada ~250 ms (o dormir chama o monitor nesse ritmo)
 * na coleta e nas rotas de ida/volta. 1 = morreu (interrompe o que estava fazendo) */
static int checa_morte(void)
{
    static int estava = 0;                   /* a faixa fica ~4 s: só a subida 0 → 1 conta */
    if (morreu_viagem) return 1;
    int m = morreu();
    int subiu = m && !estava;
    estava = m;
    if (!subiu) return 0;
    /* a mesma faixa "You died!" aparece depois de cada reset (Esc+R+Enter): ignora por 8 s */
    if (agora_ms() - ultimo_reset_ms < 8000) return 0;
    morreu_viagem = 1;
    in_soltar_agora();
    LOG("Morri (\"You Died\") em '%s' durante: %s.", g_viagem ? g_viagem->campo : "?", g_fase);
    webhook_eventof(WH_AVISO, 1, "Morri em %s (%s)", g_viagem ? g_viagem->campo : "?", g_fase);
    return 1;
}

static int monitor_rota(void) { return checa_morte(); }

static int monitor_coleta(void)
{
    const Viagem *v = g_viagem;
    double t = agora_ms();
    if (checa_morte()) return 1;
    if (t - g_coleta_inicio_ms > v->minutos * 60000.0) {
        LOG("Tempo no campo esgotado (%d min).", v->minutos);
        webhook_eventof(WH_STATUS, 0, "Voltando: tempo no campo esgotado (%d min)", v->minutos);
        return 1;
    }
    if (t < proxima_mochila) return 0;
    proxima_mochila = t + 1000;
    if (caiu_agora()) return 1;
    checa_noite();
    if (t >= proximo_log_buffs) {            /* pra ver se a velocidade está certa */
        proximo_log_buffs = t + 10000;
        log_buffs();
    }
    extras_tick(&cfg.extras);
    int p = mochila_filtrada();
    if (p < 0 && !avisou_sem_mochila && t - g_coleta_inicio_ms > 10000) {
        LOG("Sem leitura da mochila: volto do campo só pelo tempo (%d min).", v->minutos);
        avisou_sem_mochila = 1;
    }
    if (p >= v->mochila) {
        LOG("Mochila em %d%%, voltando.", p);
        webhook_eventof(WH_STATUS, 0, "Voltando: mochila em %d%%", p);
        return 1;
    }
    return 0;
}

/* ------------------------------------------------ sprinkler (nm_setSprinkler do Natro) */

/* medidas do Natro (ms de andar a movespeed 18 com dist = 10): comprimento (frente/trás), largura (lados) */
static const struct { const char *campo; int len, wid; } CAMPO_DIM[] = {
    {"sunflower", 1250, 2000}, {"dandelion", 2500, 1000}, {"mushroom", 1250, 1750},
    {"blueflower", 2750, 750}, {"clover", 2000, 1500},    {"spider", 2000, 2000},
    {"strawberry", 1500, 2000}, {"bamboo", 3000, 1250},   {"pineapple", 1750, 3000},
    {"stump", 1500, 1500},     {"cactus", 1500, 2500},    {"pumpkin", 1500, 2500},
    {"pinetree", 2500, 1750},  {"rose", 2500, 1500},      {"mountaintop", 2250, 1500},
    {"pepper", 1500, 2250},    {"coconut", 1500, 2250},
};

/* nm_Move: segura as teclas por ms_base * 18 / movespeed */
static int move_natro(double ms_base, int k1, int k2)
{
    in_segura(k1);
    if (k2) in_segura(k2);
    int ok = dormir(ms_base * (round(18.0 / cfg.velocidade * 100) / 100));   /* MoveSpeedFactor := round(18/MoveSpeedNum, 2) */
    in_solta(k1);
    if (k2) in_solta(k2);
    return ok;
}

/* nm_JumpSprinkler sem a correção de altura por imagem: segura o pulo 200 ms,
 * aperta a tecla do sprinkler no ar, solta e espera assentar (500 + 400 ms) */
static int pula_sprinkler(int sc)
{
    in_segura(SC_ESPACO);
    int ok = dormir(200);                /* Send "{Space down}" / Sleep JumpDelay(200) */
    if (ok) in_toque(sc, 1);             /* Send "{1}{Space up}" (SendMode Event: 10 ms entre as teclas) */
    ok = ok && dormir(10);
    in_solta(SC_ESPACO);
    return ok && dormir(500) && dormir(600 - 200);   /* Sleep 500 ... Sleep 600-JumpDelay */
}

/* chegando no campo, antes de girar e do padrão (mesma ordem do Natro: o
 * local é relativo à frente padrão do campo e o padrão começa ali mesmo,
 * em volta do sprinkler). basic/supreme = 1; silver 2; golden 3; diamond 4. */
static int por_sprinkler(const Viagem *v)
{
    int tipo = cfg.sprinkler_tipo;
    if (tipo == SPK_NENHUM) return 1;
    char nome[64];
    size_t j = 0;
    for (const char *s = v->campo; *s && j + 1 < sizeof nome; s++)
        if (*s != ' ' && *s != '_') nome[j++] = (char)tolower((unsigned char)*s);
    nome[j] = 0;
    int loc = v->sprinkler_local, len = 0, wid = 0;
    for (size_t i = 0; i < sizeof CAMPO_DIM / sizeof *CAMPO_DIM; i++)
        if (!strcmp(nome, CAMPO_DIM[i].campo)) { len = CAMPO_DIM[i].len; wid = CAMPO_DIM[i].wid; }
    if (!len && loc != SPK_CENTRO) {
        LOG("Sem as medidas do campo '%s' pro sprinkler; vou pôr no centro.", v->campo);
        loc = SPK_CENTRO;
    }
    double flen = len * v->sprinkler_dist / 10.0, fwid = wid * v->sprinkler_dist / 10.0;
    int cima = loc == SPK_CIMA || loc == SPK_CIMA_ESQ || loc == SPK_CIMA_DIR;
    int baixo = loc == SPK_BAIXO || loc == SPK_BAIXO_ESQ || loc == SPK_BAIXO_DIR;
    int esq = loc == SPK_ESQ || loc == SPK_CIMA_ESQ || loc == SPK_BAIXO_ESQ;
    int dir = loc == SPK_DIR || loc == SPK_CIMA_DIR || loc == SPK_BAIXO_DIR;
    int sc = extras_tecla_slot(cfg.sprinkler_slot);

    g_fase = "Pondo o sprinkler";
    LOG("Sprinkler %s na tecla %d: %s (distância %d).", spk_tipo_nome(tipo), cfg.sprinkler_slot,
        spk_local_nome(loc), v->sprinkler_dist);
    if (cima && !move_natro(flen, SC_W, 0)) return 0;
    if (baixo && !move_natro(flen, SC_S, 0)) return 0;
    if (esq && !move_natro(fwid, SC_A, 0)) return 0;
    if (dir && !move_natro(fwid, SC_D, 0)) return 0;
    if (loc == SPK_CENTRO && !dormir(1000)) return 0;

    if (tipo == SPK_BASIC || tipo == SPK_SUPREME) return in_aperta(sc, 1);
    if (!pula_sprinkler(sc)) return 0;
    /* silver, golden, diamond: o 2º um pouco pra dentro do campo */
    if (!move_natro(1000, cima ? SC_S : SC_W, 0) || !dormir(500) || !pula_sprinkler(sc)) return 0;
    if (tipo == SPK_SILVER) return move_natro(1000, cima ? SC_W : SC_S, 0);
    /* golden, diamond: o 3º pro lado */
    if (!move_natro(1000, esq ? SC_D : SC_A, 0) || !dormir(500) || !pula_sprinkler(sc)) return 0;
    if (tipo == SPK_GOLDEN) return move_natro(1400, cima ? SC_W : SC_S, esq ? SC_A : SC_D);
    /* diamond: o 4º e volta pro canto */
    if (!move_natro(1000, cima ? SC_W : SC_S, 0) || !dormir(500) || !pula_sprinkler(sc)) return 0;
    return move_natro(1000, esq ? SC_A : SC_D, 0);
}

/* mede o padrão em seco (duração de uma volta e o retângulo que percorre) e
 * avisa se ele passa do campo. Medida do campo: as distâncias de sprinkler
 * do Natro com dist 10 (perto da borda) = metade do campo, então é uma
 * estimativa por baixo. Não muda a config. */
static void medir_padrao(const Viagem *v, const char *padrao)
{
    double ms = 0, larg = 0, alt = 0;
    padrao_ms_esperado = 0;
    if (!script_medir_padrao(padrao, &ms, &larg, &alt)) return;
    padrao_ms_esperado = ms;
    int g = v->girar < 0 ? -v->girar : v->girar;
    if (g % 4 == 2) { double t = larg; larg = alt; alt = t; }   /* girou 90°: troca os eixos */
    LOG("Padrão %s (tamanho %.2f, reps %d): uma volta ~%.1f s na movespeed %.1f; percorre %.0f x %.0f tiles.",
        v->padrao, v->tamanho, v->reps, ms / 1000, cfg.velocidade, larg, alt);
    char nome[64];
    size_t j = 0;
    for (const char *s = v->campo; *s && j + 1 < sizeof nome; s++)
        if (*s != ' ' && *s != '_') nome[j++] = (char)tolower((unsigned char)*s);
    nome[j] = 0;
    for (size_t i = 0; i < sizeof CAMPO_DIM / sizeof *CAMPO_DIM; i++) {
        if (strcmp(nome, CAMPO_DIM[i].campo)) continue;
        double c_alt = 2 * CAMPO_DIM[i].len * 18.0 / 4000, c_larg = 2 * CAMPO_DIM[i].wid * 18.0 / 4000;
        if (larg > c_larg || alt > c_alt)
            LOG("Aviso: tamanho grande pro campo: o padrão (%.0f x %.0f tiles) pode passar da borda do %s "
                "(~%.0f x %.0f tiles, estimativa). A config não foi mudada; se ele sair do campo, diminua o tamanho.",
                larg, alt, v->campo, c_larg, c_alt);
        break;
    }
}

static int coletar(const Viagem *v)
{
    char rota[MAX_PATH], padrao[MAX_PATH];
    caminho(rota, sizeof rota, "rotas", v->campo);
    caminho(padrao, sizeof padrao, "padroes", v->padrao);

    g_fase = "Indo pro campo";
    LOG("Indo pro campo '%s' (%s)...", v->campo, !strcmp(cfg.metodo, "cannon") ? "de canhão" : "andando");
    LOG("Ida: Walk do Natro, movespeed %.2f sem buffs → %.0f ms por tile; rampa = 5 tiles pra frente (%.0f ms) "
        "+ %.1f tiles pra direita (%.0f ms) a partir da hive %d.",
        cfg.velocidade, 4000.0 / cfg.velocidade, 5 * 4000.0 / cfg.velocidade,
        9.2 * cfg.hive - 4, (9.2 * cfg.hive - 4) * 4000.0 / cfg.velocidade, cfg.hive);
    in_monitor(monitor_rota);                /* youDied também na ida */
    int r = script_uma_vez(rota);
    if (r == SCRIPT_CANHAO_FALHOU) {
        LOG("Não achei o canhão em 10 tentativas (o Natro abandona a rota aqui); esta viagem vai andando.");
        if (!resetar() || alinhar() != 1) { in_monitor(NULL); return 0; }
        r = script_uma_vez_metodo(rota, "walk");
    }
    if (r <= 0) { in_monitor(NULL); return r; }

    if (!por_sprinkler(v)) { in_monitor(NULL); in_solta_tudo(); return 0; }
    in_monitor(NULL);

    if (v->girar && !in_toque(v->girar > 0 ? SC_PONTO : SC_VIRGULA, v->girar > 0 ? v->girar : -v->girar))
        return 0;

    if (_strnicmp(v->padrao, "AI Gather", 9)) medir_padrao(v, padrao);   /* AI Gather não tem .lua */
    g_fase = "Coletando";
    LOG("Coletando: %s (até %d%% ou %d min).", v->padrao, v->mochila, v->minutos);
    webhook_eventof(WH_COLETA, 0, "Coletando em **%s** (%s)", v->campo, v->padrao);
    in_mouse_mover(350, cfg.offset_y + 100);
    in_mouse(1);
    mochila_zerar_filtro();
    g_coleta_inicio_ms = agora_ms();
    proxima_mochila = 0;
    proximo_log_buffs = 0;
    padrao_parado = !_stricmp(v->padrao, "Stationary");
    if (cfg.corrigir_deriva && cfg.sprinkler_tipo != SPK_SUPREME && !padrao_parado)
        LOG("Correção de deriva: só funciona com o Supreme Saturator (como no Natro); com o %s ela fica parada.",
            spk_tipo_nome(cfg.sprinkler_tipo));
    in_monitor(monitor_coleta);
    LOG("Velocidade na coleta: Walk do Natro (movespeed %.2f da config + buffs lidos na barra).", cfg.velocidade);
    /* AI Gather (sessão AI): roda até o monitor_coleta interromper; 0 = interrompido, -1 = erro */
    r = !_strnicmp(v->padrao, "AI Gather", 9) ? ai_gather_rodar(v) : script_repetir_com(padrao, entre_voltas);
    in_monitor(NULL);
    in_solta_tudo();
    g_coleta_inicio_ms = 0;
    int fim_normal = g_interromper && !g_parar && !g_pausa && !g_caiu && !morreu_viagem;
    InterlockedExchange(&g_interromper, 0);
    if (r < 0) return -1;
    return fim_normal || r == 1;
}

/* nm_findHiveSlot do Natro: já na hive ("Make Honey"/faixa = na_hive)? senão
 * segura a ESQUERDA até ela aparecer (máx 15 s) e confere que não passou
 * (até 9x: 0,5 s parado e, sem ela, volta 1,5 tile pra direita).
 * 1 = na hive, 0 = não achou, -1 = interrompido */
static int achar_hive(void)
{
    g_fase = "Procurando a hive";
    in_mouse_mover(350, cfg.offset_y + 100);
    if (!na_hive()) {
        int achou = 0;
        in_segura(SC_A);
        for (double fim = agora_ms() + 15000; agora_ms() < fim; ) {
            if (na_hive()) { achou = 1; break; }
            if (!dormir(50)) { in_solta(SC_A); return -1; }
        }
        in_solta(SC_A);
        if (!achou) return 0;
    }
    for (int i = 1; i < 10; i++) {
        if (!dormir(500)) return -1;
        if (na_hive()) return 1;
        if (!in_anda(1.5, SC_D, 0)) return -1;
    }
    return 0;
}

/* FieldReturnType = "walk" do Natro (o padrão dele): desfaz o giro do
 * campo, rotas/volta/<campo>.lua (nm_walkFrom), acha a hive
 * (nm_findHiveSlot) e converte. Sem isso o reset do próximo ciclo perde
 * o pólen. 1 = convertido, 0 = não deu (avisa), -1 = interrompido */
static int voltar_do_campo(const Viagem *v)
{
    char rota[MAX_PATH];
    caminho(rota, sizeof rota, "rotas\\volta", v->campo);
    if (GetFileAttributesA(rota) == INVALID_FILE_ATTRIBUTES) {
        LOG("Sem rotas\\volta\\%s.lua: volto pelo reset (o pólen da mochila se perde).", v->campo);
        return 0;
    }
    g_fase = "Voltando pra hive";
    if (v->girar && !in_toque(v->girar > 0 ? SC_VIRGULA : SC_PONTO, v->girar > 0 ? v->girar : -v->girar))
        return -1;
    LOG("Voltando andando pra hive (rotas\\volta\\%s.lua), Walk do Natro (movespeed %.2f + buffs), sem reset pra não perder o pólen...", v->campo, cfg.velocidade);
    in_monitor(monitor_rota);                /* youDied também na volta */
    int r = script_uma_vez(rota);
    in_monitor(NULL);
    if (r == 0) return -1;
    if (r < 0) {
        LOG("A rota de volta deu erro: o reset do próximo ciclo vai perder o pólen da mochila.");
        return 0;
    }
    int h = achar_hive();
    if (h < 0) return -1;
    if (!h) {
        LOG("Não achei a hive na volta (sem \"Make Honey\" em 15 s): o reset do próximo ciclo vai perder o pólen da mochila.");
        webhook_eventof(WH_AVISO, 1, "Não achei a hive na volta: o pólen se perde no reset");
        return 0;
    }
    LOG("Na hive depois da volta; convertendo antes do reset.");
    return converter() ? 1 : -1;
}

int macro_resetar(void)
{
    return resetar() && alinhar() == 1;
}

/* Roblox fora do ar: na primeira vez abre (abrir_jogo); se caiu depois de já
 * estar no jogo, fecha o que sobrou e entra de novo (reconectar).
 * 0 = desistir (o macro para); 1 = segue o laço */
static int voltar_pro_jogo(void)
{
    int caiu = estava_no_jogo;
    pular_reset = 0;
    InterlockedExchange(&g_caiu, 0);
    morreu_viagem = morreu_antes = 0;
    in_monitor(NULL);
    in_solta_tudo();
    in_soltar_agora();
    if (caiu) {
        if (!cfg.reconectar) {
            LOG("O Roblox caiu/fechou e \"reconectar\" está desligado; parando.");
            motivo_parada = "o Roblox caiu e reconectar está desligado";
            return 0;
        }
        if (++reconexoes > RECONECTAR_MAX) {
            LOG("Já tentei reconectar %d vezes seguidas sem completar uma viagem; parando.", RECONECTAR_MAX);
            motivo_parada = "reconexões demais seguidas";
            return 0;
        }
        LOG("Reconectando (tentativa %d/%d): fechando o Roblox...", reconexoes, RECONECTAR_MAX);
        g_fase = "Reconectando";
        fechar_roblox();
        if (!aguarda(3000)) return !g_parar;
    } else if (!cfg.abrir_jogo) {
        LOG("Não achei o Roblox e \"abrir o jogo\" está desligado.");
        motivo_parada = "Roblox fechado e abrir o jogo desligado";
        return 0;
    }
    if (entrar_no_jogo()) {
        webhook_eventof(WH_SUCESSO, 1, caiu ? "Reconectei e entrei no jogo" : "Entrei no jogo");
        estava_no_jogo = 1;
        hive_pega = 0;                      /* servidor novo: a hive vem do pegar_hive */
        tentativas_hive = 0;
        falhas_hive = 0;
        return 1;
    }
    if (g_parar) return 0;
    if (g_pausa) return 1;
    if (!caiu) { motivo_parada = "o jogo não abriu"; return 0; }   /* nem abriu da primeira vez: para */
    InterlockedExchange(&g_caiu, 1);        /* tenta de novo na próxima volta */
    return aguarda(5000) || !g_parar;
}

/* extras_trocar_servidor (FUNÇÕES, Vicious Bee procurando noite): sai do
 * servidor, entra num público, espera carregar, confere/pega a hive e volta
 * pra hive com a câmera alinhada. 1 = pronto, 0 = interrompido/falhou */
static int trocar_servidor(void)
{
    LOG("Trocando de servidor (Vicious Bee): saindo e entrando num servidor público...");
    webhook_eventof(WH_STATUS, 0, "Trocando de servidor (procurando noite pra Vicious Bee)");
    in_monitor(NULL);
    in_solta_tudo();
    in_soltar_agora();
    fechar_roblox();
    if (!aguarda(3000)) return 0;
    if (!entrar_no_jogo_em(1)) return 0;
    verificar_hive = 0;
    hive_pega = 0;
    if (!resetar()) return 0;
    int nh = espera_na_hive();
    if (nh < 0) return 0;
    if (!nh) {
        LOG("Servidor novo: nasci no spawn, vou pegar uma hive.");
        int h = -1;
        for (int t = 1; t <= HIVE_TENTATIVAS && h < 0; t++) {
            if (t > 1 && !resetar()) return 0;
            h = pegar_hive();
            if (h == 0) return 0;
        }
        if (h < 0) { LOG("Servidor novo: não consegui pegar hive."); return 0; }
        if (!resetar()) return 0;
        if (espera_na_hive() <= 0) { LOG("Servidor novo: não me vi na hive depois do reset."); return 0; }
    }
    if (alinhar() != 1) { LOG("Servidor novo: não confirmei a câmera na hive."); return 0; }
    LOG("Servidor novo pronto: na hive %d, câmera alinhada.", cfg.hive);
    return 1;
}

/* depois de morrer (youDied do Natro): solta tudo, o próximo reset espera
 * 20 s (respawn) e a viagem recomeça; no Mountain Top ou no Coconut pula pro
 * próximo campo (nm_currentFieldDown: "mondo or coconut crab likely killed you").
 * repetir = 1: a rotação ainda não andou (morreu na ida/coleta) */
static void trata_morte(const Viagem *v, int idx, int repetir)
{
    morreu_viagem = 0;
    morreu_antes = 1;
    InterlockedExchange(&g_interromper, 0);
    in_monitor(NULL);
    in_solta_tudo();
    in_soltar_agora();
    char nome[64];
    size_t j = 0;
    for (const char *s = v->campo; *s && j + 1 < sizeof nome; s++)
        if (*s != ' ' && *s != '_') nome[j++] = (char)tolower((unsigned char)*s);
    nome[j] = 0;
    if (!strcmp(nome, "mountaintop") || !strcmp(nome, "coconut")) {
        if (repetir) rotacao = idx + 1;
        LOG("Morri no '%s': na próxima viagem pulo pro campo seguinte (Mondo/Coconut Crab, como o Natro).", v->campo);
    } else if (repetir) {
        LOG("Vou resetar, esperar o respawn e voltar pro '%s'.", v->campo);
    } else {
        LOG("Morri na volta; o reset espera o respawn e o ciclo segue.");
    }
}

/* próximo campo da rotação que não está proibido agora (ex.: Mountain Top
 * nos minutos 0-15 por causa do Mondo). -1 = todos proibidos */
static int escolher_campo(void)
{
    for (int k = 0; k < cfg.ncampos; k++) {
        int idx = (rotacao + k) % cfg.ncampos;
        if (extras_campo_proibido(cfg.campos[idx].campo)) {
            LOG("Pulando o campo '%s' (proibido agora).", cfg.campos[idx].campo);
            continue;
        }
        return idx;
    }
    return -1;
}

static DWORD WINAPI macro_thread(LPVOID arg)
{
    (void)arg;
    LOG("Macro iniciado: %d campo(s) na rotação, hive %d, movespeed %.2f",
        cfg.ncampos, cfg.hive, cfg.velocidade);
    webhook_eventof(WH_STATUS, 1, "Macro iniciado: %d campo(s), hive %d, %s",
                    cfg.ncampos, cfg.hive, !strcmp(cfg.metodo, "cannon") ? "de canhão" : "andando");
    motivo_parada = NULL;
    g_ciclo = 0;
    precisa_hive = 0;
    falhas_prep = 0;
    repegou_hive = 0;
    avisou_sem_mochila = 0;
    tentativas_hive = 0;
    falhas_hive = 0;
    reconexoes = 0;
    rotacao = 0;
    hive_pega = 0;
    verificar_hive = 0;
    pular_reset = 0;
    extras_trocar_servidor = trocar_servidor;   /* FUNÇÕES: Vicious Bee procurando noite */
    noite_estado = -1;
    proxima_noite = proximo_desc = 0;
    InterlockedExchange(&g_caiu, 0);
    morreu_viagem = morreu_antes = 0;
    estava_no_jogo = rbx_janela() != NULL;
    LOG("Método: %s. Reconectar: %s. Abrir o jogo: %s.", cfg.metodo,
        cfg.reconectar ? "ligado" : "desligado", cfg.abrir_jogo ? "ligado" : "desligado");
    if (estava_no_jogo) {
        /* Roblox já aberto: confere que é o BSS carregado (e não a janela da
         * Store / tela inicial) antes de qualquer tecla */
        int c = conferir_jogo_aberto();
        if (c < 0) goto fim;
        if (c == 0) {
            if (!cfg.abrir_jogo) {
                LOG("[início] Não reconheci o Bee Swarm na janela do Roblox. Entre no jogo e aperte F1 "
                    "(ou ligue \"Abrir o jogo\" pro macro entrar sozinho).");
                motivo_parada = "não reconheci o Bee Swarm na janela do Roblox";
                goto fim;
            }
            LOG("[início] Não reconheci o Bee Swarm em %d s (pode ser a Store ou a tela inicial do Roblox). "
                "Vou fechar o Roblox e entrar pelo link.", CONFERIR_ABERTO_S);
            fechar_roblox();
            estava_no_jogo = 0;
        } else {
            LOG("[início] Bee Swarm aberto e reconhecido.");
            /* F1 apertado dentro do Roblox: dá tempo de soltar o F1 e confere o foco */
            if (!garantir_foco() || (!dormir(400) && !g_caiu)) goto fim;
            verificar_hive = 1;              /* nem todo mundo já tem hive: reset e confere */
        }
    }
    while (!g_parar) {
        if (g_pausa) {
            g_fase = "Pausado";
            pular_reset = 0;
            in_monitor(NULL);
            in_solta_tudo();
            while (g_pausa && !g_parar) Sleep(100);
            if (g_parar) break;
            LOG("Continuando...");
            if (rbx_janela() && !garantir_foco()) break;
            continue;
        }
        if (g_caiu || !rbx_janela() || caiu_agora()) {
            if (!voltar_pro_jogo()) break;
            continue;
        }
        if (verificar_hive) {
            /* "verifica se o cara tem hive: reseta. Nasceu numa hive, vai direto;
             * nasceu no spawn, pega uma" (usuário) */
            g_fase = "Conferindo a hive";
            LOG("Conferindo se você já tem hive: reset e vejo onde nasce.");
            if (!resetar()) continue;
            int nh = espera_na_hive();
            if (nh < 0) continue;
            verificar_hive = 0;
            if (nh) {
                LOG("Nasci na minha hive: já tenho hive (as rotas usam a hive %d do config).", cfg.hive);
                pular_reset = 1;
            } else {
                LOG("Nasci no spawn: sem hive, vou pegar uma.");
                precisa_hive = 1;
                tentativas_hive = 0;         /* já está no spawn: sem reset extra */
            }
        }
        if (precisa_hive) {
            /* sem hive o reset leva pro spawn e o ciclo inteiro dá errado:
             * só segue com a hive confirmada. 2ª tentativa em diante: reset
             * (sem hive, volta pro spawn) e refaz o caminho. */
            if (tentativas_hive > 0) {
                LOG("Pegar hive: tentativa %d/%d (reset pra voltar pro spawn).", falhas_hive + 1, HIVE_TENTATIVAS);
                if (!resetar()) continue;
            }
            tentativas_hive++;
            int h = pegar_hive();
            if (h == 0) continue;                       /* pausa/parada/queda */
            if (h < 0) {
                if (++falhas_hive >= HIVE_TENTATIVAS) {
                    LOG("PAREI: não consegui pegar uma hive em %d tentativas. Confira se o servidor tem hive "
                        "livre e se a janela do Roblox está do tamanho de sempre; aí aperte F1.", HIVE_TENTATIVAS);
                    motivo_parada = "não consegui pegar uma hive";
                    break;
                }
                webhook_eventof(WH_ERRO, 1, "Não peguei a hive (tentativa %d/%d)", falhas_hive, HIVE_TENTATIVAS);
                continue;
            }
            falhas_hive = 0;
        }

        /* a rotação só anda quando a viagem termina: pausa/queda repetem o campo */
        recarregar_config();
        g_ciclo++;
        LOG("=== ciclo %d ===", g_ciclo);
        checa_noite();
        if (pular_reset) pular_reset = 0;    /* acabou de resetar na verificação */
        else if (!resetar()) continue;
        int nh = espera_na_hive();
        if (nh < 0) continue;
        if (!nh) {
            if (prep_falhou("Depois do reset não me vi na minha hive (nem \"Make Honey\" nem a faixa "
                            "\"To Make Honey...\")", 1)) break;
            continue;
        }
        int al = alinhar();
        if (al < 0) continue;
        if (!al) {
            if (prep_falhou("Não confirmei a câmera de costas pra hive", 0)) break;
            continue;
        }
        if (falhas_prep) LOG("Hive e câmera confirmadas.");
        falhas_prep = 0;
        repegou_hive = 0;
        if (!converter()) continue;
        g_fase = "Extras na hive";
        if (!extras_na_hive(&cfg.extras)) continue;

        int idx = escolher_campo();
        if (idx < 0) {
            LOG("Todos os campos da rotação estão proibidos agora; esperando na hive (confiro a cada 30 s).");
            g_fase = "Esperando campo liberar";
            while (idx < 0 && dormir(30000)) idx = escolher_campo();
            if (idx < 0) continue;           /* pausa/parada/queda */
            LOG("Campo liberado.");
        }
        g_viagem_idx = idx;
        g_viagem = &cfg.campos[idx];
        /* boost chaser do Natro (FUNÇÕES): 15 min no campo que ganhou o booster.
         * Usa o bloco desse campo se ele estiver na rotação; senão o da 1ª, trocando o campo. */
        static Viagem forcada;
        const char *forc = extras_campo_forcado();
        int forcou = 0;
        if (forc && *forc && !extras_campo_proibido(forc)) {
            int achou = -1;
            for (int i = 0; i < cfg.ncampos; i++)
                if (!_stricmp(cfg.campos[i].campo, forc)) { achou = i; break; }
            forcada = cfg.campos[achou >= 0 ? achou : 0];
            if (achou < 0) {
                snprintf(forcada.campo, sizeof forcada.campo, "%s", forc);
                forcada.sprinkler_local = SPK_CENTRO;   /* o local de outro campo não serve aqui */
            }
            g_viagem = &forcada;
            forcou = 1;
            LOG("Campo com boost: coletando em '%s' (boost chaser do Natro) em vez da rotação.", forc);
        }
        int r = coletar(g_viagem);
        if (morreu_viagem) {                 /* morreu na ida ou na coleta: mesma viagem de novo */
            trata_morte(g_viagem, idx, !forcou);
            continue;
        }
        if (r < 0) { LOG("Erro no script, parando."); motivo_parada = "erro no script"; break; }
        if (r == 1 && !g_caiu) {             /* viagem completa */
            reconexoes = 0;
            if (!forcou) rotacao = idx + 1;  /* a viagem forçada não anda a rotação */
            /* volta andando e converte ANTES de qualquer reset: o reset joga o pólen fora */
            voltar_do_campo(g_viagem);
            if (morreu_viagem) trata_morte(g_viagem, idx, 0);   /* morreu na volta: a coleta já valeu */
        }
    }
fim:
    in_monitor(NULL);
    in_solta_tudo();
    in_soltar_agora();
    g_fase = "Parado";
    LOG(g_perdeu_foco ? "Macro parado (perda de foco do Roblox)." : "Macro parado.");
    if (g_perdeu_foco) motivo_parada = "o Roblox perdeu o foco";
    /* parou sozinho (não foi o F3) = crítico, menciona o usuário */
    webhook_eventof(motivo_parada ? WH_CRITICO : WH_STATUS, 1, "Macro parado%s%s",
                    motivo_parada ? ": " : "", motivo_parada ? motivo_parada : "");
    return 0;
}

int macro_rodando(void)
{
    return th && WaitForSingleObject(th, 0) == WAIT_TIMEOUT;
}

int macro_iniciar(void)
{
    if (macro_rodando()) return 0;
    cfg_padrao(&cfg);
    if (!cfg_carregar(&cfg, g_conf)) LOG("Sem %s, usando valores padrão.", g_conf);
    if (rbx_janela()) {
        if (!rbx_ativar()) { LOG("Não consegui focar o Roblox; clique nele e aperte F1."); return 0; }
    } else if (!cfg.abrir_jogo) {
        LOG("Não achei a janela do Roblox. Abra o Bee Swarm ou ligue \"Abrir o jogo\" em Ajustes.");
        return 0;
    }
    if (th) CloseHandle(th);
    InterlockedExchange(&g_parar, 0);
    InterlockedExchange(&g_pausa, 0);
    InterlockedExchange(&g_interromper, 0);
    InterlockedExchange(&g_perdeu_foco, 0);
    g_inicio_ms = agora_ms();
    g_coleta_inicio_ms = 0;
    g_fase = "Iniciando";
    th = CreateThread(NULL, 0, macro_thread, NULL, 0, NULL);
    return th != NULL;
}

void macro_parar(void)
{
    if (!macro_rodando()) return;
    InterlockedExchange(&g_pausa, 0);
    InterlockedExchange(&g_parar, 1);
    in_soltar_agora();                 /* na hora, sem esperar a thread do macro */
    LOG("Parando (teclas e mouse soltos)...");
}

void macro_pausar(void)
{
    if (!macro_rodando()) return;
    if (g_pausa) {
        if (rbx_janela()) rbx_ativar();   /* daqui o Windows deixa trocar o foco */
        InterlockedExchange(&g_pausa, 0);
        webhook_evento("Continuando", 0);
    } else {
        InterlockedExchange(&g_pausa, 1);
        in_soltar_agora();
        LOG("Pausado (teclas e mouse soltos). F2 continua (recomeça a viagem do zero).");
        webhook_evento("Pausado", 0);
    }
}

void macro_encerrar(void)
{
    macro_parar();
    if (th) WaitForSingleObject(th, 3000);
    in_solta_tudo();
}
