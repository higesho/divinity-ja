#!/bin/sh
# sh src/build.sh        -> build/dinput8.dll       (配布版)
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw32/bin:$PATH
O=../build
mkdir -p $O
windres -O coff dcjp.rc -o $O/dcjp.res.o
gcc -O2 -Wall -Wno-unused-function -shared -static -s -o $O/dinput8.dll main.c text.c video.c country.c $O/dcjp.res.o \
    -Wl,--kill-at -Wl,--enable-stdcall-fixup -luser32 -lgdi32 -lkernel32 -ldxguid
echo built $O/dinput8.dll
