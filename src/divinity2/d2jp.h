#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
#include <stdlib.h>
extern HMODULE g_self;

void dlog(const char *fmt, ...);
void *iat_hook_mod(HMODULE mod, const char *dll, const char *func, void *repl);
void *iat_hook(const char *dll, const char *func, void *repl);
void patch_bytes(u32 at, const void *b, int n);

void moviesub_init(void);

/* archive.c */
const char *jp_archive_path(void);      /* builds the patch archive on first use; NULL on failure */
extern char g_game_dir[MAX_PATH];        /* ...\divinity2_dev_cut\ (with trailing backslash) */

