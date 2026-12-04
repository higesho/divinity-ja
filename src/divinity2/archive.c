/* Builds %TEMP%\Divinity2JP\DKS_Patch.dv2 from the game's own archives:
 *  - binary XML files (dialogs, Localisation\English, books, font mapping) with their strings replaced by the
 *    Japanese ones embedded in this DLL (resource 100),
 *  - the game's Japanese font GUI\Win32\fonts_jp.gfx stored as fonts_en.gfx.
 * The archive is rebuilt only when this DLL or one of the source archives changes. */
#include "d2jp.h"
#include <zlib.h>

HMODULE g_self;

/* ---------- .dv2 reading ---------- */
typedef struct { const char *name; u32 off, cs, us; } Ent;
typedef struct { HANDLE h; u32 data_start; u32 n; Ent *e; char *names; } Arch;

static int rd_at(HANDLE h, u64 off, void *buf, u32 n)
{
    LARGE_INTEGER li; DWORD got;
    li.QuadPart = (LONGLONG)off;
    if (!SetFilePointerEx(h, li, NULL, FILE_BEGIN)) return 0;
    return ReadFile(h, buf, n, &got, NULL) && got == n;
}

static int arch_open(Arch *a, const char *path)
{
    u8 hdr[0x16]; u32 nsize, i, *tab; char *p;
    memset(a, 0, sizeof *a);
    a->h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (a->h == INVALID_HANDLE_VALUE) { a->h = NULL; return 0; }
    if (!rd_at(a->h, 0, hdr, sizeof hdr) || *(u32 *)hdr != 5) return 0;
    a->data_start = *(u32 *)(hdr + 0x0e);
    nsize = *(u32 *)(hdr + 0x12);
    a->names = malloc(nsize + 1);
    if (!rd_at(a->h, 0x16, a->names, nsize) || !rd_at(a->h, 0x16 + nsize, &a->n, 4)) return 0;
    a->names[nsize] = 0;
    tab = malloc(a->n * 12);
    a->e = malloc(a->n * sizeof(Ent));
    if (!rd_at(a->h, 0x16 + nsize + 4, tab, a->n * 12)) return 0;
    for (i = 0, p = a->names; i < a->n; i++) {
        a->e[i].name = p; p += strlen(p) + 1;
        a->e[i].off = tab[i * 3]; a->e[i].cs = tab[i * 3 + 1]; a->e[i].us = tab[i * 3 + 2];
    }
    free(tab);
    return 1;
}

static void arch_close(Arch *a)
{
    if (a->h) CloseHandle(a->h);
    free(a->e); free(a->names);
    memset(a, 0, sizeof *a);
}

static Ent *arch_find(Arch *a, const char *name)
{
    u32 i;
    for (i = 0; i < a->n; i++) if (!_stricmp(a->e[i].name, name)) return &a->e[i];
    return NULL;
}

static u8 *arch_read(Arch *a, Ent *e, u32 *len)
{
    u8 *raw = malloc(e->cs ? e->cs : 1), *out;
    uLongf n;
    if (!rd_at(a->h, (u64)a->data_start + e->off, raw, e->cs)) { free(raw); return NULL; }
    if (!e->us) { *len = e->cs; return raw; }
    out = malloc(e->us);
    n = e->us;
    if (uncompress(out, &n, raw, e->cs) == Z_OK && n == e->us) { free(raw); *len = n; return out; }
    free(out);
    if (e->cs == e->us) { *len = e->cs; return raw; }
    free(raw);
    return NULL;
}

/* ---------- embedded data ---------- */
static u8 *g_data; static u32 g_dlen;
static const u8 *g_p;
static u32 g_nstr; static const u32 *g_soff; static const char *g_sblob;

static u32 rd32(void) { u32 v; memcpy(&v, g_p, 4); g_p += 4; return v; }
static u32 rd16(void) { u32 v = g_p[0] | g_p[1] << 8; g_p += 2; return v; }

static int load_data(u32 *crc)
{
    HRSRC r = FindResourceA(g_self, MAKEINTRESOURCEA(100), (LPCSTR)RT_RCDATA);
    HGLOBAL g; const u8 *z; u32 zl; uLongf n;
    if (!r || !(g = LoadResource(g_self, r))) return 0;
    z = LockResource(g); zl = SizeofResource(g_self, r);
    *crc = crc32(0, z, zl);
    n = 64 << 20;
    g_data = malloc(n);
    if (uncompress(g_data, &n, z, zl) != Z_OK) return 0;
    g_dlen = n;
    if (memcmp(g_data, "D2JP", 4)) return 0;
    g_p = g_data + 8;
    g_nstr = rd32();
    g_soff = (const u32 *)g_p; g_p += 4 * (g_nstr + 1);
    g_sblob = (const char *)g_p; g_p += g_soff[g_nstr];
    return 1;
}

/* ---------- binary XML string replacement ---------- */
static const char MAGIC[] = "xml::dom::CStreamableNode";

/* reps: n * (idx, str, crc) */
static u8 *rewrite_xml(const u8 *d, u32 len, const u32 *reps, u32 nrep, u32 *olen)
{
    u32 i, base = 0, rest, psize, pstart, nstr = 0, k, outn;
    const u8 *pool; u32 *map;
    const char **sp; u32 *sl;
    u8 *out, *w;
    for (i = 0; i + sizeof MAGIC < len && i < 0x80; i++)
        if (!memcmp(d + i, MAGIC, sizeof MAGIC)) { base = i + sizeof MAGIC + 1; break; }
    if (!base) return NULL;
    rest = *(u32 *)(d + base);
    psize = *(u32 *)(d + base + 24);
    pstart = base + 28;
    if (pstart + psize > len) return NULL;
    pool = d + pstart;
    for (i = 0; i < psize; i++) if (!pool[i]) nstr++;
    sp = malloc(nstr * sizeof *sp); sl = malloc(nstr * 4); map = malloc(nstr * 4);
    for (i = 0, k = 0; k < nstr; k++) {
        sp[k] = (const char *)pool + i; sl[k] = strlen(sp[k]); i += sl[k] + 1; map[k] = 0xffffffff;
    }
    for (i = 0; i < nrep; i++) {
        u32 idx = reps[i * 3], s = reps[i * 3 + 1], c = reps[i * 3 + 2];
        if (idx < nstr && s < g_nstr && (crc32(0, (const u8 *)sp[idx], sl[idx]) & 0xffffffff) == c) map[idx] = s;
    }
    outn = 0;
    for (k = 0; k < nstr; k++) outn += (map[k] != 0xffffffff ? g_soff[map[k] + 1] - g_soff[map[k]] - 1 : sl[k]) + 1;
    out = malloc(pstart + outn + (len - pstart - psize));
    memcpy(out, d, pstart);
    w = out + pstart;
    for (k = 0; k < nstr; k++) {
        const char *s = map[k] != 0xffffffff ? g_sblob + g_soff[map[k]] : sp[k];
        u32 l = map[k] != 0xffffffff ? g_soff[map[k] + 1] - g_soff[map[k]] - 1 : sl[k];
        memcpy(w, s, l); w[l] = 0; w += l + 1;
    }
    memcpy(w, d + pstart + psize, len - pstart - psize);
    *(u32 *)(out + base) = rest - psize + outn;
    *(u32 *)(out + base + 24) = outn;
    *olen = pstart + outn + (len - pstart - psize);
    free(sp); free(sl); free(map);
    return out;
}

/* ---------- output archive ---------- */
typedef struct { char *name; u8 *z; u32 cs, us; } Out;

static int write_dv2(const char *path, Out *o, u32 n)
{
    u32 i, nsize = 0, ds, off = 0;
    DWORD wr;
    HANDLE h;
    u8 hdr[0x16] = { 5, 0, 0, 0, 1, 0, 0, 0, 4, 0, 0, 0, 1, 1 };
    for (i = 0; i < n; i++) nsize += strlen(o[i].name) + 1;
    ds = 0x16 + nsize + 4 + 12 * n;
    *(u32 *)(hdr + 0x0e) = ds; *(u32 *)(hdr + 0x12) = nsize;
    h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    WriteFile(h, hdr, sizeof hdr, &wr, NULL);
    for (i = 0; i < n; i++) WriteFile(h, o[i].name, strlen(o[i].name) + 1, &wr, NULL);
    WriteFile(h, &n, 4, &wr, NULL);
    for (i = 0; i < n; i++) {
        u32 t[3] = { off, o[i].cs, o[i].us };
        WriteFile(h, t, 12, &wr, NULL); off += o[i].cs;
    }
    for (i = 0; i < n; i++) if (!WriteFile(h, o[i].z, o[i].cs, &wr, NULL) || wr != o[i].cs) { CloseHandle(h); return 0; }
    CloseHandle(h);
    return 1;
}

static int add_out(Out *o, const char *name, const u8 *d, u32 len)
{
    uLongf zl = compressBound(len);
    o->z = malloc(zl);
    if (compress2(o->z, &zl, d, len, 6) != Z_OK) return 0;
    o->name = _strdup(name); o->cs = zl; o->us = len;
    return 1;
}

static int build(const char *out_path, const char *key_path, const char *key)
{
    char packed[MAX_PATH], p[MAX_PATH], tmp[MAX_PATH + 8];
    u32 narch, nfile, i, nout = 0, ok = 0, bad = 0;
    Arch *ar; Out *out;
    FILE *f;
    sprintf(packed, "%sData\\Win32\\Packed\\", g_game_dir);
    narch = rd32();
    ar = calloc(narch, sizeof *ar);
    for (i = 0; i < narch; i++) {
        u32 l = *g_p++;
        sprintf(p, "%s%.*s", packed, (int)l, (const char *)g_p); g_p += l;
        if (!arch_open(&ar[i], p)) dlog("cannot open %s", p);
    }
    nfile = rd32();
    out = calloc(nfile, sizeof *out);
    for (i = 0; i < nfile; i++) {
        u32 type = *g_p++, ai = rd16(), sl, dl, nrep, len;
        char src[300], dst[300];
        const u32 *reps;
        Ent *e;
        u8 *d;
        sl = rd16(); memcpy(src, g_p, sl); src[sl] = 0; g_p += sl;
        dl = rd16(); memcpy(dst, g_p, dl); dst[dl] = 0; g_p += dl;
        nrep = rd32(); reps = (const u32 *)g_p; g_p += nrep * 12;
        if (ai >= narch || !ar[ai].h || !(e = arch_find(&ar[ai], src)) || !(d = arch_read(&ar[ai], e, &len))) {
            bad++; dlog("missing %s", src); continue;
        }
        if (type == 0) {
            u32 nl; u8 *n = rewrite_xml(d, len, reps, nrep, &nl);
            if (n) { if (add_out(&out[nout], dst, n, nl)) nout++, ok++; free(n); }
            else bad++;
        } else if (add_out(&out[nout], dst, d, len)) nout++, ok++;
        free(d);
    }
    for (i = 0; i < narch; i++) arch_close(&ar[i]);
    free(ar);
    dlog("built %u files (%u failed)", ok, bad);
    sprintf(tmp, "%s.tmp", out_path);
    if (!nout || !write_dv2(tmp, out, nout)) ok = 0;
    for (i = 0; i < nout; i++) { free(out[i].z); free(out[i].name); }
    free(out);
    if (!ok) { DeleteFileA(tmp); return 0; }
    DeleteFileA(out_path);
    if (!MoveFileA(tmp, out_path)) return 0;
    if ((f = fopen(key_path, "w"))) { fputs(key, f); fclose(f); }
    return 1;
}

/* key: this DLL's data + size/time of every source archive */
static void make_key(char *key, u32 crc)
{
    const u8 *save = g_p;
    u32 narch = rd32(), i;
    char packed[MAX_PATH], p[MAX_PATH];
    sprintf(key, "%08x", crc);
    sprintf(packed, "%sData\\Win32\\Packed\\", g_game_dir);
    for (i = 0; i < narch; i++) {
        WIN32_FILE_ATTRIBUTE_DATA fa;
        u32 l = *g_p++;
        sprintf(p, "%s%.*s", packed, (int)l, (const char *)g_p); g_p += l;
        if (GetFileAttributesExA(p, GetFileExInfoStandard, &fa))
            sprintf(key + strlen(key), " %lx-%lx-%lx", fa.nFileSizeLow, fa.ftLastWriteTime.dwLowDateTime, fa.ftLastWriteTime.dwHighDateTime);
    }
    g_p = save;
}

const char *jp_archive_path(void)
{
    static char path[MAX_PATH];
    static int done;
    static CRITICAL_SECTION cs;
    static LONG once;
    char dir[MAX_PATH], keyp[MAX_PATH], key[4096], old[4096] = "";
    u32 crc;
    FILE *f;
    if (InterlockedCompareExchange(&once, 1, 0) == 0) InitializeCriticalSection(&cs), once = 2;
    while (once != 2) Sleep(1);
    EnterCriticalSection(&cs);
    if (done) goto out;
    done = 1;
    path[0] = 0;
    if (!load_data(&crc)) { dlog("no data"); goto out; }
    GetTempPathA(sizeof dir, dir);
    strcat(dir, "Divinity2JP");
    CreateDirectoryA(dir, NULL);
    sprintf(keyp, "%s\\DKS_Patch.key", dir);
    sprintf(path, "%s\\DKS_Patch.dv2", dir);
    make_key(key, crc);
    if ((f = fopen(keyp, "r"))) { if (!fgets(old, sizeof old, f)) old[0] = 0; fclose(f); }
    if (strcmp(old, key) || GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        DWORD t = GetTickCount();
        DeleteFileA(keyp);
        if (!build(path, keyp, key)) { dlog("build failed"); path[0] = 0; }
        dlog("build %lu ms", GetTickCount() - t);
    }
    free(g_data); g_data = NULL;
out:
    LeaveCriticalSection(&cs);
    return path[0] ? path : NULL;
}
