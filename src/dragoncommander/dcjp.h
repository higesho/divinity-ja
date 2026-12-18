#ifndef DCJP_H
#define DCJP_H
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef short s16;

extern char g_jp_dir[MAX_PATH];

void dlog(const char *fmt, ...);
void *iat_hook_mod(HMODULE mod, const char *dll, const char *func, void *repl);
int tail_is(const wchar_t *p, const char *tail);

/* text.c */
const wchar_t *jp_text_path(const wchar_t *orig);
char *read_all(const wchar_t *path, DWORD *size);

/* country.c */
const wchar_t *country_redirect(const wchar_t *p);

/* video.c */
void video_init(void);
const wchar_t *video_redirect(const wchar_t *p);

#ifdef DCJP_TEST
void test_init(void);
void test_on_open(const wchar_t *p);
void test_on_dinput(void **o);
void *iat_hook(const char *dll, const char *func, void *repl);
#endif

#endif
