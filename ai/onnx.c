/* onnx.c — sessão AI: detector YOLO (ai/tokens.onnx) pelo onnxruntime.
 * A DLL é carregada na hora (LoadLibrary, caminho completo, nunca a do System32):
 * sem onnxruntime.dll ou sem modelo, devolve -1 e o ai.c usa o detector clássico.
 * GPU pelo DirectML quando der (qualquer placa DX12); senão CPU com poucas threads.
 * COLMEIA_SEM_GPU=1 no ambiente força a CPU. */
#include "../core/colmeia.h"
#include "onnxruntime_c_api.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MAXCL 256
static const OrtApi *A;
static OrtEnv *env;
static OrtSession *ses;
static OrtMemoryInfo *mem;
static char *nome_in, *nome_out;
static char nomes[MAXCL][48];
static int ncl, lado = 640, gpu;
static float limiar = 0.35f;   /* padrão do macro; o Gravar usa um mais baixo */
int ai_yolo_detectar_lim(const Img *img, AiAlvo *out, int max, float lim);
static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
static int pronto;

typedef const OrtApiBase *(ORT_API_CALL *PegaBase)(void);
typedef OrtStatus *(ORT_API_CALL *PoeDml)(OrtSessionOptions *, int);

static int ok(OrtStatus *s, const char *onde)
{
    if (!s) return 1;
    LOG("AI/ONNX: %s: %s", onde, A->GetErrorMessage(s));
    A->ReleaseStatus(s);
    return 0;
}

static HMODULE abre_dll(void)
{
    char dir[MAX_PATH], arq[MAX_PATH + 32];
    DWORD n = GetModuleFileNameA(NULL, dir, MAX_PATH);
    if (!n || n >= MAX_PATH) return NULL;
    char *b = strrchr(dir, '\\');
    if (b) *b = 0;
    const char *lugares[] = {"%s\\onnxruntime.dll", "%s\\ai\\onnxruntime.dll", "%s\\vendor\\onnxruntime\\onnxruntime.dll"};
    for (int i = 0; i < 3; i++) {
        snprintf(arq, sizeof arq, lugares[i], dir);
        if (GetFileAttributesA(arq) == INVALID_FILE_ATTRIBUTES) continue;
        HMODULE h = LoadLibraryExA(arq, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (h) return h;
        LOG("AI/ONNX: não abri %s (erro %lu; falta o Visual C++ runtime?)", arq, GetLastError());
    }
    return NULL;
}

static OrtSession *cria_sessao(int com_gpu, HMODULE h)
{
    OrtSessionOptions *so = NULL; OrtSession *s = NULL;
    if (!ok(A->CreateSessionOptions(&so), "opções")) return NULL;
    SYSTEM_INFO si; GetSystemInfo(&si);
    int th = (int)si.dwNumberOfProcessors / 2;
    A->SetIntraOpNumThreads(so, th < 1 ? 1 : th > 4 ? 4 : th);
    A->SetSessionGraphOptimizationLevel(so, ORT_ENABLE_ALL);
    if (com_gpu) {
        PoeDml dml = (PoeDml)(void *)GetProcAddress(h, "OrtSessionOptionsAppendExecutionProvider_DML");
        A->DisableMemPattern(so);
        A->SetSessionExecutionMode(so, ORT_SEQUENTIAL);
        if (!dml || !ok(dml(so, 0), "DirectML")) { A->ReleaseSessionOptions(so); return NULL; }
    }
    if (!ok(A->CreateSession(env, L"ai\\tokens.onnx", so, &s), "modelo")) s = NULL;
    A->ReleaseSessionOptions(so);
    return s;
}

static BOOL CALLBACK inicia(PINIT_ONCE o, PVOID p, PVOID *c)
{
    (void)o; (void)p; (void)c;
    if (GetFileAttributesA("ai\\tokens.onnx") == INVALID_FILE_ATTRIBUTES) return TRUE;
    FILE *f = fopen("ai\\tokens.names", "r");
    if (!f) { LOG("AI/ONNX: falta ai/tokens.names; uso o detector clássico."); return TRUE; }
    while (ncl < MAXCL && fgets(nomes[ncl], sizeof nomes[0], f)) {
        nomes[ncl][strcspn(nomes[ncl], "\r\n")] = 0;
        if (nomes[ncl][0]) ncl++;
    }
    fclose(f);
    HMODULE h = abre_dll();
    if (!h) { LOG("AI/ONNX: sem onnxruntime.dll ao lado do exe; uso o detector clássico."); return TRUE; }
    PegaBase pb = (PegaBase)(void *)GetProcAddress(h, "OrtGetApiBase");
    if (!pb || !(A = pb()->GetApi(ORT_API_VERSION))) { LOG("AI/ONNX: versão do onnxruntime.dll incompatível."); return TRUE; }
    if (!ok(A->CreateEnv(ORT_LOGGING_LEVEL_ERROR, "colmeia", &env), "ambiente")) return TRUE;
    const char *sem = getenv("COLMEIA_SEM_GPU");
    if (!(sem && *sem == '1') && (ses = cria_sessao(1, h))) gpu = 1;
    else if (!(ses = cria_sessao(0, h))) return TRUE;
    OrtAllocator *al;
    if (!ok(A->GetAllocatorWithDefaultOptions(&al), "alocador")
        || !ok(A->SessionGetInputName(ses, 0, al, &nome_in), "entrada")
        || !ok(A->SessionGetOutputName(ses, 0, al, &nome_out), "saída")
        || !ok(A->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &mem), "memória")) return TRUE;
    OrtTypeInfo *ti; const OrtTensorTypeAndShapeInfo *tt; int64_t d[4] = {0};
    if (!A->SessionGetInputTypeInfo(ses, 0, &ti)) {
        if (!A->CastTypeInfoToTensorInfo(ti, &tt) && !A->GetDimensions(tt, d, 4) && d[2] > 0) lado = (int)d[2];
        A->ReleaseTypeInfo(ti);
    }
    pronto = 1;
    LOG("AI: modelo YOLO pronto (%d classes, %dx%d, %s).", ncl, lado, lado, gpu ? "GPU DirectML" : "CPU");
    return TRUE;
}

const char *ai_yolo_nome(int i) { return i >= 0 && i < ncl ? nomes[i] : "?"; }

static float iou(const AiAlvo *a, const AiAlvo *b)
{
    float x0 = fmaxf(a->x - a->r, b->x - b->r), x1 = fminf(a->x + a->r, b->x + b->r);
    float y0 = fmaxf(a->y - a->r, b->y - b->r), y1 = fminf(a->y + a->r, b->y + b->r);
    float in = fmaxf(0, x1 - x0) * fmaxf(0, y1 - y0);
    float u = 4.0f * a->r * a->r + 4.0f * b->r * b->r - in;
    return u > 0 ? in / u : 0;
}

/* -1 = sem modelo (use o clássico); senão quantas detecções. tipo = classe do modelo. */
int ai_yolo_detectar(const Img *img, AiAlvo *out, int max) { return ai_yolo_detectar_lim(img, out, max, limiar); }

int ai_yolo_detectar_lim(const Img *img, AiAlvo *out, int max, float lim)
{
    InitOnceExecuteOnce(&once, inicia, NULL, NULL);
    if (!pronto) return -1;
    if (!img || !img->px || img->w <= 0 || img->h <= 0 || max <= 0) return 0;
    size_t plano = (size_t)lado * lado;
    float *in = malloc(plano * 3 * sizeof(float));
    if (!in) return 0;
    /* letterbox: escala pra caber em lado x lado, centraliza, cinza 114 */
    float esc = fminf((float)lado / img->w, (float)lado / img->h);
    int nw = (int)(img->w * esc), nh = (int)(img->h * esc), ox = (lado - nw) / 2, oy = (lado - nh) / 2;
    for (size_t i = 0; i < plano * 3; i++) in[i] = 114 / 255.0f;
    for (int y = 0; y < nh; y++) {
        const uint32_t *lin = img->px + (size_t)(int)(y / esc) * img->w;
        for (int x = 0; x < nw; x++) {
            uint32_t p = lin[(int)(x / esc)];
            size_t k = (size_t)(y + oy) * lado + x + ox;
            in[k] = (p >> 16 & 255) / 255.0f;
            in[plano + k] = (p >> 8 & 255) / 255.0f;
            in[2 * plano + k] = (p & 255) / 255.0f;
        }
    }
    int64_t forma[4] = {1, 3, lado, lado};
    OrtValue *vin = NULL, *vout = NULL;
    int n = 0;
    const char *ni[1] = {nome_in}, *no[1] = {nome_out};
    if (!ok(A->CreateTensorWithDataAsOrtValue(mem, in, plano * 3 * sizeof(float), forma, 4,
                                              ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &vin), "tensor")
        || !ok(A->Run(ses, NULL, ni, (const OrtValue *const *)&vin, 1, no, 1, &vout), "inferência"))
        goto fim;
    /* saída YOLO11: [1, 4+nc, N] com cx,cy,w,h em px da entrada */
    OrtTensorTypeAndShapeInfo *info; int64_t d[3] = {0};
    float *o;
    if (A->GetTensorTypeAndShape(vout, &info)) goto fim;
    A->GetDimensions(info, d, 3);
    A->ReleaseTensorTypeAndShapeInfo(info);
    if (A->GetTensorMutableData(vout, (void **)&o) || d[1] < 5) goto fim;
    int nc = (int)d[1] - 4; long N = (long)d[2];
    AiAlvo cand[256]; int nca = 0;
    for (long j = 0; j < N; j++) {
        int melhor = -1; float s = lim;
        for (int c = 0; c < nc; c++) if (o[(4 + c) * N + j] > s) { s = o[(4 + c) * N + j]; melhor = c; }
        if (melhor < 0) continue;
        float cx = (o[j] - ox) / esc, cy = (o[N + j] - oy) / esc;
        float r = fmaxf(o[2 * N + j], o[3 * N + j]) / esc / 2;
        AiAlvo a = {(int)cx, (int)cy, (int)(r < 2 ? 2 : r), melhor, s};
        if (nca < 256) cand[nca++] = a;
        else for (int k = 0; k < 256; k++) if (cand[k].conf < s) { cand[k] = a; break; }
    }
    /* NMS guloso */
    for (int i = 1; i < nca; i++)
        for (int k = i; k > 0 && cand[k].conf > cand[k - 1].conf; k--) { AiAlvo t = cand[k]; cand[k] = cand[k - 1]; cand[k - 1] = t; }
    for (int i = 0; i < nca && n < max; i++) {
        int dup = 0;
        for (int k = 0; k < n && !dup; k++) dup = iou(&cand[i], &out[k]) > 0.5f;
        if (!dup) out[n++] = cand[i];
    }
fim:
    if (vout) A->ReleaseValue(vout);
    if (vin) A->ReleaseValue(vin);
    free(in);
    return n;
}

int ai_yolo_gpu(void) { return pronto ? 1 + gpu : 0; }   /* 0 = sem modelo, 1 = CPU, 2 = GPU */
