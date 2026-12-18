/* Divinity: Dragon Commander 日本語化 (dinput8.dll)
 * CoreLib.dll imports DINPUT8.dll, so this DLL is loaded from Shipping\ at startup.
 * All text is in Data\Localization\English\english.xml (contentuid -> text).  When the game opens it, we
 * hand it a copy (in %LOCALAPPDATA%\DragonCommanderJP) where every uid found in
 * Shipping\DragonCommander_JP\text_ja.txt has the Japanese text.  The UI fonts (TTF, fonts.lsx) are
 * sent to the Japanese fonts in the same folder.  Nothing in the game folder is changed. */
#include "dcjp.h"
#include <stdarg.h>

char g_jp_dir[MAX_PATH];      /* ...\Shipping\DragonCommander_JP\ */
static HMODULE g_real;

void dlog(const char *fmt, ...)
{
#ifdef DCJP_TEST
    static char path[MAX_PATH];
    va_list ap; FILE *f;
    if (!path[0] && !GetEnvironmentVariableA("DCJP_LOG", path, sizeof path)) return;
    if (!path[0]) return;
    f = fopen(path, "a");
    if (!f) return;
    va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f);
    fclose(f);
#else
    (void)fmt;
#endif
}

void *iat_hook_mod(HMODULE mod, const char *dll, const char *func, void *repl)
{
    u8 *base = (u8 *)mod;
    IMAGE_NT_HEADERS *nt;
    IMAGE_DATA_DIRECTORY *dir;
    IMAGE_IMPORT_DESCRIPTOR *imp;
    if (!mod) return NULL;
    nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir->VirtualAddress) return NULL;
    imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress);
    for (; imp->Name; imp++) {
        IMAGE_THUNK_DATA *names, *addrs;
        if (_stricmp((char *)(base + imp->Name), dll)) continue;
        names = (IMAGE_THUNK_DATA *)(base + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk));
        addrs = (IMAGE_THUNK_DATA *)(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; names++, addrs++) {
            IMAGE_IMPORT_BY_NAME *ibn;
            if (names->u1.Ordinal & IMAGE_ORDINAL_FLAG) continue;
            ibn = (IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData);
            if (!strcmp((char *)ibn->Name, func)) {
                void *old = (void *)addrs->u1.Function;
                DWORD prot;
                VirtualProtect(&addrs->u1.Function, 4, PAGE_READWRITE, &prot);
                addrs->u1.Function = (ULONG_PTR)repl;
                VirtualProtect(&addrs->u1.Function, 4, prot, &prot);
                return old;
            }
        }
    }
    return NULL;
}

/* ---------- path redirect ---------- */
int tail_is(const wchar_t *p, const char *tail)
{
    size_t n = wcslen(p), t = strlen(tail), i;
    if (n < t) return 0;
    if (n > t && p[n - t - 1] != '/' && p[n - t - 1] != '\\') return 0;
    for (i = 0; i < t; i++) {
        wchar_t c = p[n - t + i];
        if (c == '\\') c = '/';
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c != (wchar_t)tail[i]) return 0;
    }
    return 1;
}

static wchar_t g_font_reg[MAX_PATH], g_font_bold[MAX_PATH];

/* Subtitles are off by default; the movies are only understandable in Japanese with them.  The first time
   the game reads config.lsx with this patch, it gets a copy with ShowSubtitles = 1 (or a config with only
   that entry when there is none yet).  The game keeps it and saves it; later the player's choice stands. */
static const wchar_t *subs_config(const wchar_t *p)
{
    static wchar_t out[MAX_PATH];
    wchar_t dir[MAX_PATH], mark[MAX_PATH];
    char *b = NULL, *k, *v;
    DWORD n = 0;
    HANDLE h;
    FILE *f;
    static const char key[] = "value=\"ShowSubtitles\"";
    static const char minimal[] =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" ?>\r\n<save>\r\n    <header version=\"2\" time=\"0\" />\r\n"
        "    <version major=\"1\" minor=\"3\" revision=\"0\" build=\"0\" />\r\n    <region id=\"Config\">\r\n"
        "        <node id=\"root\">\r\n            <children>\r\n                <node id=\"ConfigEntry\">\r\n"
        "                    <attribute id=\"MapKey\" value=\"ShowSubtitles\" type=\"22\" />\r\n"
        "                    <attribute id=\"Type\" value=\"0\" type=\"5\" />\r\n"
        "                    <attribute id=\"Value\" value=\"1\" type=\"4\" />\r\n"
        "                </node>\r\n            </children>\r\n        </node>\r\n    </region>\r\n</save>\r\n";

    if (!GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH)) GetTempPathW(MAX_PATH, dir);
    wcscat(dir, L"\\DragonCommanderJP");
    CreateDirectoryW(dir, NULL);
    swprintf(mark, MAX_PATH, L"%ls\\subtitles_on.txt", dir);
    if (GetFileAttributesW(mark) != INVALID_FILE_ATTRIBUTES) return NULL;
    swprintf(out, MAX_PATH, L"%ls\\config.lsx", dir);
    h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD sz = GetFileSize(h, NULL);
        b = (char *)malloc(sz + 1);
        if (b && !ReadFile(h, b, sz, &n, NULL)) n = 0;
        CloseHandle(h);
        if (!b) return NULL;
        b[n] = 0;
    }
    f = _wfopen(out, L"wb");
    if (!f) { free(b); return NULL; }
    if (b && (k = strstr(b, key)) && (v = strstr(k, "id=\"Value\" value=\"")) && v - k < 300) {
        v += strlen("id=\"Value\" value=\"");
        fwrite(b, 1, v - b, f);
        fputc('1', f);
        fputs(v + 1, f);
    } else if (b && (k = strstr(b, "<children>"))) {
        /* no ShowSubtitles entry yet: insert the one from `minimal` */
        const char *e1 = strstr(minimal, "\r\n                <node id=\"ConfigEntry\">");
        const char *e2 = strstr(e1, "</node>") + 7;
        k += 10;
        fwrite(b, 1, k - b, f);
        fwrite(e1, 1, e2 - e1, f);
        fputs(k, f);
    } else {
        fputs(minimal, f);
    }
    fclose(f);
    free(b);
    if ((f = _wfopen(mark, L"wb"))) { fputs("ShowSubtitles set to 1 by the Japanese patch\r\n", f); fclose(f); }
    dlog("subtitles forced on (%ls)", out);
    return out;
}

static const wchar_t *redirect(const wchar_t *p)
{
    const wchar_t *r = NULL;
    if (!p) return p;
    if (tail_is(p, "localization/english/english.xml")) r = jp_text_path(p);
    else if (tail_is(p, "localization/english/fonts/liberationsans-regular.ttf")) r = g_font_reg;
    else if (tail_is(p, "localization/english/fonts/liberationsans-bold.ttf")) r = g_font_bold;
    else if (tail_is(p, "localization/english/fonts/pt_serif-bold.ttf")) r = g_font_bold;
    else if (tail_is(p, "larian studios/dragon commander/config.lsx")) r = subs_config(p);
    else if (!(r = country_redirect(p))) r = video_redirect(p);
    if (r && r[0] && GetFileAttributesW(r) != INVALID_FILE_ATTRIBUTES) {
        dlog("redirect %ls -> %ls", p, r);
        return r;
    }
    return p;
}

static HANDLE (WINAPI *o_CreateFileW)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static HANDLE WINAPI h_CreateFileW(LPCWSTR p, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD f, HANDLE t)
{
#ifdef DCJP_TEST
    test_on_open(p);
#endif
    if (!(a & GENERIC_WRITE)) p = redirect(p);
    return o_CreateFileW(p, a, s, sa, c, f, t);
}

static FILE *(__cdecl *o_wfopen)(const wchar_t *, const wchar_t *);
static FILE *__cdecl h_wfopen(const wchar_t *p, const wchar_t *m)
{
#ifdef DCJP_TEST
    test_on_open(p);
#endif
    if (m && !wcschr(m, 'w') && !wcschr(m, 'a') && !wcschr(m, '+')) p = redirect(p);
    return o_wfopen(p, m);
}
static int (__cdecl *o_wfopen_s)(FILE **, const wchar_t *, const wchar_t *);
static int __cdecl h_wfopen_s(FILE **f, const wchar_t *p, const wchar_t *m)
{
#ifdef DCJP_TEST
    test_on_open(p);
#endif
    if (m && !wcschr(m, 'w') && !wcschr(m, 'a') && !wcschr(m, '+')) p = redirect(p);
    return o_wfopen_s(f, p, m);
}
static FILE *(__cdecl *o_wfsopen)(const wchar_t *, const wchar_t *, int);
static FILE *__cdecl h_wfsopen(const wchar_t *p, const wchar_t *m, int sh)
{
#ifdef DCJP_TEST
    test_on_open(p);
#endif
    if (m && !wcschr(m, 'w') && !wcschr(m, 'a') && !wcschr(m, '+')) p = redirect(p);
    return o_wfsopen(p, m, sh);
}

static void hook_module(HMODULE m)
{
    void *o = iat_hook_mod(m, "KERNEL32.dll", "CreateFileW", h_CreateFileW);
    if (o && !o_CreateFileW) o_CreateFileW = o;
    o = iat_hook_mod(m, "MSVCR90.dll", "_wfopen", h_wfopen);
    if (o) o_wfopen = o;
    o = iat_hook_mod(m, "MSVCR90.dll", "_wfopen_s", h_wfopen_s);
    if (o) o_wfopen_s = o;
    o = iat_hook_mod(m, "MSVCR90.dll", "_wfsopen", h_wfsopen);
    if (o) o_wfsopen = o;
}

static int is_target(void)
{
    char path[MAX_PATH], *p;
    GetModuleFileNameA(NULL, path, sizeof path);
    p = strrchr(path, '\\');
    if (!p || _stricmp(p + 1, "DCApp.exe")) return 0;
    p[1] = 0;
    strcpy(g_jp_dir, path);
    strcat(g_jp_dir, "DragonCommander_JP\\");
    return 1;
}

static void init(void)
{
    static const char *mods[] = {NULL, "CoreLib.dll", "GameEngine.dll", "RenderFramework.dll", "DX9Binding.dll"};
    int i;
    if (!is_target()) return;
    o_CreateFileW = (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateFileW");
    for (i = 0; i < (int)(sizeof mods / sizeof mods[0]); i++)
        hook_module(mods[i] ? GetModuleHandleA(mods[i]) : GetModuleHandleA(NULL));
    MultiByteToWideChar(CP_ACP, 0, g_jp_dir, -1, g_font_reg, MAX_PATH);
    wcscpy(g_font_bold, g_font_reg);
    wcscat(g_font_reg, L"font_regular.ttf");
    wcscat(g_font_bold, L"font_bold.ttf");
    video_init();
#ifdef DCJP_TEST
    test_init();
#endif
    dlog("init %s", g_jp_dir);
}

/* ---------- dinput8 proxy ---------- */
static FARPROC real(const char *name)
{
    if (!g_real) {
        char p[MAX_PATH];
        GetSystemDirectoryA(p, MAX_PATH);
        strcat(p, "\\dinput8.dll");
        g_real = LoadLibraryA(p);
        if (!g_real) return NULL;
    }
    return GetProcAddress(g_real, name);
}

typedef HRESULT (WINAPI *pDI8C)(HINSTANCE, DWORD, REFIID, LPVOID *, LPUNKNOWN);
__declspec(dllexport) HRESULT WINAPI DirectInput8Create(HINSTANCE h, DWORD v, REFIID r, LPVOID *o, LPUNKNOWN u)
{
    pDI8C f = (pDI8C)real("DirectInput8Create");
    HRESULT hr;
    if (!f) return E_FAIL;
    hr = f(h, v, r, o, u);
#ifdef DCJP_TEST
    if (hr == 0) test_on_dinput(o);
#endif
    return hr;
}
typedef HRESULT (WINAPI *pV)(void);
__declspec(dllexport) HRESULT WINAPI DllCanUnloadNow(void) { pV f = (pV)real("DllCanUnloadNow"); return f ? f() : S_FALSE; }
typedef HRESULT (WINAPI *pGCO)(REFCLSID, REFIID, LPVOID *);
__declspec(dllexport) HRESULT WINAPI DllGetClassObject(REFCLSID c, REFIID r, LPVOID *o)
{ pGCO f = (pGCO)real("DllGetClassObject"); return f ? f(c, r, o) : E_FAIL; }
__declspec(dllexport) HRESULT WINAPI DllRegisterServer(void) { pV f = (pV)real("DllRegisterServer"); return f ? f() : E_FAIL; }
__declspec(dllexport) HRESULT WINAPI DllUnregisterServer(void) { pV f = (pV)real("DllUnregisterServer"); return f ? f() : E_FAIL; }
typedef LPCVOID (WINAPI *pGJ)(void);
__declspec(dllexport) LPCVOID WINAPI GetdfDIJoystick(void) { pGJ f = (pGJ)real("GetdfDIJoystick"); return f ? f() : NULL; }

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r)
{
    (void)h; (void)r;
    if (why == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        init();
    }
    return TRUE;
}
