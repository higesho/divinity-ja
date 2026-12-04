/* Divinity II - Developer's Cut 日本語化 (dinput8.dll)
 * The game registers Win32\Packed\DKS_Patch.dv2 first (that file is not shipped), and the first archive
 * that holds a path wins.  We build a DKS_Patch.dv2 in %TEMP% from the game's own data with the Japanese
 * text and the Japanese font of the game, and send every open of that path there. */
#include "d2jp.h"
#include <stdarg.h>
#include <sys/stat.h>

char g_game_dir[MAX_PATH];
static HMODULE g_real;

/* ---------- log ---------- */
void dlog(const char *fmt, ...)
{
    (void)fmt;
}

/* ---------- hooks ---------- */
void patch_bytes(u32 at, const void *b, int n)
{
    DWORD old;
    VirtualProtect((void *)at, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy((void *)at, b, n);
    VirtualProtect((void *)at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)at, n);
}

void *iat_hook_mod(HMODULE mod, const char *dll, const char *func, void *repl)
{
    u8 *base = (u8 *)mod;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY *dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    IMAGE_IMPORT_DESCRIPTOR *imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress);
    for (; imp->Name; imp++) {
        IMAGE_THUNK_DATA *names, *addrs;
        if (_stricmp((char *)(base + imp->Name), dll)) continue;
        names = (IMAGE_THUNK_DATA *)(base + imp->OriginalFirstThunk);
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

void *iat_hook(const char *dll, const char *func, void *repl)
{
    return iat_hook_mod(GetModuleHandleA(NULL), dll, func, repl);
}

/* ---------- path redirect ---------- */
static const char *redirect(const char *p)
{
    static const char tail[] = "packed\\dks_patch.dv2";
    size_t n, t = sizeof tail - 1;
    size_t i;
    if (!p) return p;
    n = strlen(p);
    if (n < t) return p;
    for (i = 0; i < t; i++) {
        char c = p[n - t + i];
        if (c == '/') c = '\\';
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c != tail[i]) return p;
    }
    {
        const char *r = jp_archive_path();
        dlog("redirect %s -> %s", p, r ? r : "(none)");
        return r ? r : p;
    }
}

static HANDLE (WINAPI *o_CreateFileA)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static HANDLE WINAPI h_CreateFileA(LPCSTR p, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD f, HANDLE t)
{
    return o_CreateFileA(redirect(p), a, s, sa, c, f, t);
}
static DWORD (WINAPI *o_GetFileAttributesA)(LPCSTR);
static DWORD WINAPI h_GetFileAttributesA(LPCSTR p) { return o_GetFileAttributesA(redirect(p)); }
static HANDLE (WINAPI *o_FindFirstFileA)(LPCSTR, LPWIN32_FIND_DATAA);
static HANDLE WINAPI h_FindFirstFileA(LPCSTR p, LPWIN32_FIND_DATAA d) { return o_FindFirstFileA(redirect(p), d); }
static FILE *(__cdecl *o_fopen)(const char *, const char *);
static FILE *__cdecl h_fopen(const char *p, const char *m) { return o_fopen(redirect(p), m); }
static int (__cdecl *o_fopen_s)(FILE **, const char *, const char *);
static int __cdecl h_fopen_s(FILE **f, const char *p, const char *m) { return o_fopen_s(f, redirect(p), m); }
static int (__cdecl *o_access)(const char *, int);
static int __cdecl h_access(const char *p, int m) { return o_access(redirect(p), m); }
static int (__cdecl *o_stat64i32)(const char *, void *);
static int __cdecl h_stat64i32(const char *p, void *b) { return o_stat64i32(redirect(p), b); }
static int (__cdecl *o_stat64)(const char *, void *);
static int __cdecl h_stat64(const char *p, void *b) { return o_stat64(redirect(p), b); }


static int is_target(void)
{
    char path[MAX_PATH], *p;
    GetModuleFileNameA(NULL, path, sizeof path);
    p = strrchr(path, '\\');
    if (!p || _stricmp(p + 1, "Divinity2.exe")) return 0;
    *p = 0;
    p = strrchr(path, '\\');          /* ...\bin */
    if (p) p[1] = 0;
    strcpy(g_game_dir, path);
    return 1;
}

/* The dialog/text code replaces byte 0x85 (cp1252 "...") and "…" with "..." unless the language is
   one of 6, 8, 12 (12 = Japanese). UTF-8 Japanese has 0x85 inside many characters (公 具 入 ゅ ...),
   so the replacement must always be skipped:
     83 F8 06 0F 84 rel32   cmp eax,6 / je skip   ->   83 F8 06 90 E9 rel32   jmp skip
   followed by the same test for 8 and 0C and then "push 0 / push 85h". */
static void patch_ellipsis(void)
{
    static const u8 pat[] = {0x83, 0xF8, 0x06, 0x0F, 0x84, 0, 0, 0, 0, 0x83, 0xF8, 0x08, 0x0F, 0x84, 0, 0, 0, 0,
                             0x83, 0xF8, 0x0C, 0x0F, 0x84, 0, 0, 0, 0, 0x6A, 0x00, 0x6A, 0x85};
    static const u8 any[sizeof pat] = {0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 1, 1,
                                       0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0};
    u8 *base = (u8 *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    int i, n = 0;
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++, s++) {
        u8 *p, *e;
        if (!(s->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        p = base + s->VirtualAddress;
        e = p + s->Misc.VirtualSize - sizeof pat;
        for (; p < e; p++) {
            size_t k;
            for (k = 0; k < sizeof pat; k++)
                if (!any[k] && p[k] != pat[k]) break;
            if (k == sizeof pat) {
                static const u8 jmp[2] = {0x90, 0xE9};
                patch_bytes((u32)(p + 3), jmp, 2);
                dlog("ellipsis patch at %p", p);
                n++;
            }
        }
    }
    if (!n) dlog("ellipsis patch: pattern not found");
}

static void init(void)
{
    if (!is_target()) return;
    patch_ellipsis();
    moviesub_init();
    o_CreateFileA = iat_hook("KERNEL32.dll", "CreateFileA", h_CreateFileA);
    o_GetFileAttributesA = iat_hook("KERNEL32.dll", "GetFileAttributesA", h_GetFileAttributesA);
    o_FindFirstFileA = iat_hook("KERNEL32.dll", "FindFirstFileA", h_FindFirstFileA);
    o_fopen = iat_hook("MSVCR90.dll", "fopen", h_fopen);
    o_fopen_s = iat_hook("MSVCR90.dll", "fopen_s", h_fopen_s);
    o_access = iat_hook("MSVCR90.dll", "_access", h_access);
    o_stat64i32 = iat_hook("MSVCR90.dll", "_stat64i32", h_stat64i32);
    o_stat64 = iat_hook("MSVCR90.dll", "_stat64", h_stat64);
    dlog("init %s", g_game_dir);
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

__declspec(dllexport) HRESULT WINAPI DirectInput8Create(HINSTANCE h, DWORD v, REFIID r, LPVOID *o, void *u)
{
    typedef HRESULT (WINAPI *F)(HINSTANCE, DWORD, REFIID, LPVOID *, void *);
    F f = (F)real("DirectInput8Create");
    HRESULT hr = f ? f(h, v, r, o, u) : E_FAIL;
    return hr;
}
__declspec(dllexport) HRESULT WINAPI DllCanUnloadNow(void)
{
    typedef HRESULT (WINAPI *F)(void); F f = (F)real("DllCanUnloadNow"); return f ? f() : S_FALSE;
}
__declspec(dllexport) HRESULT WINAPI DllGetClassObject(REFCLSID c, REFIID r, LPVOID *o)
{
    typedef HRESULT (WINAPI *F)(REFCLSID, REFIID, LPVOID *); F f = (F)real("DllGetClassObject");
    return f ? f(c, r, o) : CLASS_E_CLASSNOTAVAILABLE;
}
__declspec(dllexport) HRESULT WINAPI DllRegisterServer(void)
{
    typedef HRESULT (WINAPI *F)(void); F f = (F)real("DllRegisterServer"); return f ? f() : E_FAIL;
}
__declspec(dllexport) HRESULT WINAPI DllUnregisterServer(void)
{
    typedef HRESULT (WINAPI *F)(void); F f = (F)real("DllUnregisterServer"); return f ? f() : E_FAIL;
}
__declspec(dllexport) LPCVOID WINAPI GetdfDIJoystick(void)
{
    typedef LPCVOID (WINAPI *F)(void); F f = (F)real("GetdfDIJoystick"); return f ? f() : NULL;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID l)
{
    (void)l;
    if (r == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        g_self = h;
        init();
    }
    return TRUE;
}
