#!/bin/sh
# sh build.sh -> build/dinput8.dll  (MSYS2 mingw32: gcc, windres, zlib)
# d2jp.rc embeds ../build/jpdata.bin (the Japanese text data) and ../build/subfont.ttf (the subtitle font),
# and moviesub.c includes ../build/moviesub_data.h (the movie subtitles); these are not included here.
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw32/bin:$PATH
O=../build
mkdir -p $O
windres -O coff d2jp.rc -o $O/d2jp.res.o
gcc -O2 -Wall -Wno-unused-function -shared -static -s -o $O/dinput8.dll -I../build main.c archive.c moviesub.c $O/d2jp.res.o \
    -Wl,--kill-at -Wl,--enable-stdcall-fixup -lz -luser32 -lgdi32 -lkernel32 -ldxguid
echo built $O/dinput8.dll
