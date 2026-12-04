#!/bin/sh
# sh build.sh -> build/dinput8.dll  (MSYS2 mingw32: gcc, windres, zlib)
# d2jp.rc embeds ../build/jpdata.bin (the Japanese text data, not included here).
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw32/bin:$PATH
O=../build
mkdir -p $O
windres -O coff d2jp.rc -o $O/d2jp.res.o
gcc -O2 -Wall -Wno-unused-function -shared -static -s -o $O/dinput8.dll main.c archive.c $O/d2jp.res.o     -Wl,--kill-at -Wl,--enable-stdcall-fixup -lz -luser32 -lkernel32 -ldxguid
echo built $O/dinput8.dll
