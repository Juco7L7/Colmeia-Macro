#!/bin/sh
# Compila colmeia.exe no WSL com MinGW (Windows x64, estático, sem DLL extra).
set -e
cd "$(dirname "$0")"
CC=x86_64-w64-mingw32-gcc
mkdir -p build/lua
LUA_SRC=$(ls vendor/lua/*.c | grep -v -e '/lua\.c$' -e '/luac\.c$' -e '/onelua\.c$')
for f in $LUA_SRC; do
  o=build/lua/$(basename "$f" .c).o
  [ "$o" -nt "$f" ] || $CC -O2 -std=gnu99 -DLUA_COMPAT_5_3 -c "$f" -o "$o"
done
x86_64-w64-mingw32-windres -I core core/colmeia.rc -O coff -o build/icone.o
x86_64-w64-mingw32-windres core/importar.rc -O coff -o build/importar_rc.o   # FERRAMENTAS: conversor de padrões embutido
$CC -O2 -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Ivendor/lua -isystem vendor/onnxruntime/include -mwindows \
  core/main.c core/config.c core/input.c core/tela.c core/detecta.c core/ocr.c core/script.c core/macro.c core/ui.c core/extras.c core/deteccoes2.c \
  core/importar.c ai/ai.c ai/overlay.c ai/onnx.c ai/gather.c \
  core/webhook.c \
  build/lua/*.o build/icone.o build/importar_rc.o -o "${OUT:-colmeia.exe}" -static \
  -luser32 -lgdi32 -lwinmm -lcomctl32 -luxtheme -ldwmapi -lmsimg32 -lgdiplus -lshell32 \
  -lwinhttp -lole32
echo "ok: ${OUT:-colmeia.exe}"
