# Portabilidade: Colmeia no Linux (Sober) e no Mac

Isto é só o plano, nada foi implementado. A prioridade agora continua sendo consertar os caminhos no Windows.
Levantamento do `core/` e do `ai/` em 2026-12-16 (cerca de 11,4 mil linhas de C).

## O que já é portátil (fica igual)

- **Lua e o sandbox** (`script.c`, `vendor/lua`), **rotas/**, **padroes/** e o conversor de padrões
  (`importar.c` + `tools/conversor_padrao.lua`). Só muda o jeito de embutir o recurso.
- **Detecção e OCR** (`detecta.c`, `ocr.c`, `buffs.h`, `digitos.h`, `prompts.h`): trabalham sobre `Img`
  (pixels 0x00RRGGBB). Não chamam nada do Windows além de `tela_capturar`.
- **Lógica do macro** (`macro.c`, `extras.c`, `config.c`): é C puro em cima de `in_*`, `rbx_*`, `tela_*`,
  `dormir` e `LOG`. As exceções estão na tabela abaixo.
- **AI** (`ai.c`, `gather.c`): é C puro. O `onnx.c` só muda o carregamento da biblioteca e o *execution provider*.
- **Scancodes**: os `SC_*` são set-1 do PC, e no Linux o evdev usa os mesmos números (KEY_W = 17 = 0x11,
  KEY_SPACE = 57 etc.). Só PgUp/PgDn precisam de tabela. No Mac precisa de tabela pros *virtual keycodes*
  (`kVK_ANSI_W` = 0x0D…).

## O que é Windows, e onde

| Área | Arquivo | API do Windows | Linux | Mac |
|---|---|---|---|---|
| Teclado e mouse | `input.c` | `SendInput`, `GetForegroundWindow` | X11/XWayland: **XTest**. Wayland: **uinput** (`/dev/uinput`, precisa de regra udev ou do grupo `input`) ou **libei** pelo portal RemoteDesktop (pede consentimento) | `CGEventPost` (permissão de **Acessibilidade**) |
| Relógio | `input.c` | `QueryPerformanceCounter`, `timeBeginPeriod`, `Sleep` | `clock_gettime(CLOCK_MONOTONIC)`, `nanosleep` | `mach_absolute_time`, `nanosleep` |
| Captura | `tela.c`, `ai/overlay.c` | `PrintWindow`/`BitBlt` | X11: `XShmGetImage` na janela. Wayland: **xdg-desktop-portal ScreenCast → PipeWire** (escolher a janela do Sober; guardar o `restore_token` pra não perguntar sempre) | **ScreenCaptureKit** (permissão de **Gravação de Tela**; Objective-C) |
| Achar e focar a janela | `tela.c` | `EnumWindows`, `GetClientRect`, `ClientToScreen`, `SetForegroundWindow` | X11: EWMH (`_NET_CLIENT_LIST`, `WM_CLASS` do Sober), `_NET_ACTIVE_WINDOW`. Wayland: **não dá** saber a posição nem focar outra janela. Solução: Sober em tela cheia, e o stream do portal já é só a janela | `CGWindowListCopyWindowInfo` (dono "Roblox"); focar com `NSRunningApplication activate`. **Retina**: dividir pela escala |
| Processo do jogo | `macro.c` | Toolhelp32, `TerminateProcess`, `ShellExecute roblox://` | `/proc` (sober); `flatpak kill org.vinegarhq.Sober`; abrir com `flatpak run org.vinegarhq.Sober <link>` (confirmar se o Sober aceita links `roblox://`) | `pgrep`/`NSRunningApplication`; `open roblox://…` |
| Abrir link/pasta | `config.c`, `ui.c` | `ShellExecute` | `xdg-open` | `open` |
| Threads e travas | vários | `CreateThread`, `Interlocked*`, `CRITICAL_SECTION` | C11 `<threads.h>`/pthreads + `<stdatomic.h>` (`_Thread_local` já é C11) | igual ao Linux |
| Recursos embutidos | `ui.c`, `importar.c` | `.rc` + `FindResource` | gerar `.c` com os bytes (`xxd -i`) ou `.incbin` | igual |
| Atalhos F1/F2/F3 | `ui.c` | `RegisterHotKey` | X11: `XGrabKey`. Wayland: portal **GlobalShortcuts** (KDE, GNOME novo) ou ler o teclado pelo evdev (mesmo grupo `input` do uinput) | Carbon `RegisterEventHotKey` |
| Bandeja | `ui.c` | `Shell_NotifyIcon` | StatusNotifierItem (DBus) ou não ter | `NSStatusItem` |
| Janela e desenho | `ui.c` (4,3 mil linhas) | Win32 + GDI+ + DWM, tudo desenhado à mão (cartões, abas, texto) | ver "UI" | ver "UI" |
| Overlay da AI | `ai/overlay.c` | janela *layered* por cima do jogo | X11: janela ARGB *override-redirect*. Wayland: sem overlay por cima de outro app (desenhar só na janela da Colmeia) | `NSWindow` transparente, nível flutuante |
| Discord | `webhook.c` | WinHTTP + GDI+ (PNG e gráfico) | **libcurl** + `stb_image_write` (PNG) | libcurl (vem no sistema) ou `NSURLSession` |
| ONNX | `ai/onnx.c` | `LoadLibrary` da DLL, DirectML | `dlopen("libonnxruntime.so")`, CPU (CUDA opcional) | `dlopen(".dylib")`, CoreML EP |

## Camada proposta: `core/plataforma.h` + `plataforma_win.c` / `_linux.c` / `_mac.m`

A interface é pequena, e quase toda já existe com outro nome (`rbx_*`, `tela_*`, `in_*`):

```c
double plat_agora_ms(void);            void plat_dormir_ms(double ms);
int    plat_thread(void (*f)(void *), void *arg);
void   plat_tecla(int sc, int desce);  /* sc = SC_* (set-1); cada backend traduz */
void   plat_mouse_botao(int desce);    void plat_mouse_mover(int x, int y);   /* coords do cliente */
int    plat_jogo_janela(RECT *cliente); int plat_jogo_em_foco(void); int plat_jogo_ativar(void);
int    plat_capturar(Img *img, int x, int y, int w, int h);                   /* cliente do jogo */
int    plat_jogo_abrir(const char *url);  int plat_jogo_processos(int matar);
int    plat_abrir_externo(const char *url_ou_pasta);
int    plat_atalhos(void (*cb)(int qual));                                    /* F1/F2/F3 */
int    plat_http_post(const char *url, const char *json, const void *png, size_t n);
const void *plat_recurso(const char *nome, size_t *n);  const char *plat_pasta_base(void);
```

O `input.c` e o `tela.c` passam a chamar só isso. `macro.c`, `extras.c`, `detecta.c`, `ocr.c` e `script.c`
não mudam. Primeiro passo, sem mudar nada de comportamento: extrair o `plataforma_win.c` do que já existe.
O build fica um `build.sh` por sistema (MinGW, gcc/clang, Xcode clang) ou um CMake.

## UI (a parte cara)

O `ui.c` já desenha tudo à mão, e só usa umas 30 primitivas (retângulo arredondado, linha, caminho, texto,
imagem, *clip*). O plano é:

1. Separar essas primitivas num `desenho.h`. O backend GDI+ continua no Windows.
2. Fazer um backend **SDL3** (janela e eventos em X11, Wayland e Mac) com **SDL_ttf/FreeType** pro texto
   e um rasterizador simples (ou nanovg) pros caminhos.
3. Manter a lógica das abas igual.

Diálogos de arquivo: `SDL_ShowOpenFileDialog`. O alternativo seria GTK4 no Linux e AppKit no Mac, o que dá
duas UIs pra manter, e não recomendo.

## Esforço (dias de uma sessão que já conhece o código)

| Parte | Esforço | Observação |
|---|---|---|
| `plataforma.h` + `plataforma_win.c` (refatorar, sem mudar comportamento) | 2–3 | destrava todo o resto |
| Linux via X11/XWayland (XTest, XShm, EWMH, XGrabKey, /proc, curl) | 3–4 | o caminho mais curto: rodar o Sober forçado em XWayland (`flatpak override --nosocket=wayland`) |
| Linux Wayland nativo (uinput + portal ScreenCast/PipeWire, libei opcional) | 5–8 | permissões e diálogos de consentimento; sem posição de janela, então tela cheia |
| Mac (CGEvent, ScreenCaptureKit, keycodes, Retina, permissões) | 4–6 | precisa de um Mac; assinar o app senão o macOS esquece as permissões a cada build |
| UI portátil (desenho.h + SDL3 + texto) | 8–12 | a maior parte |
| Webhook (curl + PNG/gráfico sem GDI+) | 1 | |
| ONNX por sistema (.so/.dylib, CPU/CoreML) | 1 | os modelos `.onnx` são os mesmos |
| Recalibrar detecção/OCR no Sober e no Mac | 2–5 | **risco**: ver abaixo |

Total aproximado: **Linux X11 ≈ 3 semanas**, **+ Wayland nativo ≈ +1,5 semana**, **Mac ≈ +1,5 semana**,
contando a UI uma vez só.

## Riscos a checar antes de começar (só com prints, sem código)

1. **O Sober roda o cliente Android do Roblox.** O HUD pode estar em outro tamanho/layout (botões de toque,
   escala), e aí os gabaritos de `detecta.c`/`ocr.c` e as posições de clique precisam de calibração própria.
   Um print do Sober com o BSS aberto já responde.
2. **O jogo no Sober aceita input sintético?** Testar com `xdotool` (XWayland) e com `ydotool` (uinput)
   antes de escrever a camada.
3. **Wayland não deixa saber a posição de janelas nem focar outra janela.** O macro precisa do jogo em tela
   cheia e com foco. A UI precisa avisar isso.
4. **Mac Retina:** a captura vem em 2×. Normalizar pra pontos antes da detecção.
5. **Empacotamento:** a Colmeia como Flatpak não acessa `/dev/uinput` nem o Sober facilmente. Melhor binário
   solto/AppImage no Linux e `.app` assinado no Mac.
