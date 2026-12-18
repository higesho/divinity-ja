/* Strategy-map labels (3D text).
 * The labels are stored in the levels as Text3D .lsb files with the English text inline, and drawn with the
 * bitmap font TextCountry.fnt (BMFont v3 binary) on RM_Text_Country.tga (1024x1024).
 *  - Text3D .lsb: every "Text" string found in DragonCommander_JP\text3d_ja.txt (english<TAB>japanese) is
 *    replaced by the Japanese one, written to %LOCALAPPDATA%\DragonCommanderJP\map\.
 *  - RM_Text_Country.tga: a 2048x2048 copy with the original atlas at the top left and
 *    DragonCommander_JP\country_glyphs.tga (1024x1024, our glyphs) at the top right.
 *  - TextCountry.fnt: the same font with scaleW/H 2048 and the glyphs of country_glyphs.txt added (x + 1024).
 * Nothing in the game folder is changed. */
#include "dcjp.h"

static wchar_t g_out[MAX_PATH];

static int out_dir(void)
{
    wchar_t d[MAX_PATH];
    if (g_out[0]) return 1;
    if (!GetEnvironmentVariableW(L"LOCALAPPDATA", d, MAX_PATH)) GetTempPathW(MAX_PATH, d);
    wcscat(d, L"\\DragonCommanderJP");
    CreateDirectoryW(d, NULL);
    wcscat(d, L"\\map");
    CreateDirectoryW(d, NULL);
    wcscpy(g_out, d);
    return 1;
}

static void jp_file(wchar_t *out, const wchar_t *name)
{
    MultiByteToWideChar(CP_ACP, 0, g_jp_dir, -1, out, MAX_PATH);
    wcscat(out, name);
}

static int write_file(const wchar_t *p, const void *b, size_t n)
{
    FILE *f = _wfopen(p, L"wb");
    if (!f) return 0;
    fwrite(b, 1, n, f);
    fclose(f);
    return 1;
}

/* ---------- Text3D .lsb ---------- */
typedef struct { char *en; char *ja; } Pair;
static Pair *g_pairs;
static int g_npairs = -1;

static void load_pairs(void)
{
    wchar_t p[MAX_PATH];
    char *b, *s;
    int cap = 0;
    if (g_npairs >= 0) return;
    g_npairs = 0;
    jp_file(p, L"text3d_ja.txt");
    if (!(b = read_all(p, NULL))) return;
    if ((u8)b[0] == 0xEF && (u8)b[1] == 0xBB && (u8)b[2] == 0xBF) b += 3;
    s = b;
    while (*s) {
        char *line = s, *tab, *e = strchr(s, '\n');
        if (e) { *e = 0; s = e + 1; } else s += strlen(s);
        if (e && e > line && e[-1] == '\r') e[-1] = 0;
        if (line[0] == '#' || !(tab = strchr(line, '\t')) || !tab[1]) continue;
        *tab = 0;
        if (g_npairs == cap) {
            Pair *np = (Pair *)realloc(g_pairs, (cap = cap ? cap * 2 : 256) * sizeof(Pair));
            if (!np) return;
            g_pairs = np;
        }
        g_pairs[g_npairs].en = line;
        g_pairs[g_npairs].ja = tab + 1;
        g_npairs++;
    }
}

static const char *pair_ja(const char *en, size_t n)
{
    int i;
    for (i = 0; i < g_npairs; i++)
        if (strlen(g_pairs[i].en) == n && !memcmp(g_pairs[i].en, en, n)) return g_pairs[i].ja;
    return NULL;
}

static const wchar_t *text3d(const wchar_t *p)
{
    static wchar_t out[MAX_PATH];
    wchar_t name[MAX_PATH];
    const wchar_t *q;
    DWORD n;
    u8 *d, *o;
    u32 nstr, pos, i, tid = 0xffffffff, op = 0;
    int seps = 0, rep = 0;

    load_pairs();
    if (!g_npairs || !out_dir()) return NULL;
    if (!(d = (u8 *)read_all(p, &n)) || n < 48 || *(u32 *)d != 0x40000000) { free(d); return NULL; }
    /* string table: count, {len, bytes, id} */
    nstr = *(u32 *)(d + 40);
    pos = 44;
    for (i = 0; i < nstr && pos + 8 <= n; i++) {
        u32 len = *(u32 *)(d + pos);
        if (pos + 8 + len > n) break;
        if (len == 4 && !memcmp(d + pos + 4, "Text", 4)) tid = *(u32 *)(d + pos + 4 + len);
        pos += 8 + len;
    }
    if (tid == 0xffffffff) { free(d); return NULL; }
    o = (u8 *)malloc(n * 4 + 4096);
    if (!o) { free(d); return NULL; }
    /* attribute: nameId, type (0x16/0x17 string), len (with NUL), bytes */
    for (i = 0; i < n;) {
        if (i >= pos && i + 12 < n && *(u32 *)(d + i) == tid) {
            u32 typ = *(u32 *)(d + i + 4), len = *(u32 *)(d + i + 8);
            const char *ja;
            if ((typ == 0x16 || typ == 0x17) && len > 1 && len < 256 && i + 12 + len <= n && d[i + 12 + len - 1] == 0 &&
                (ja = pair_ja((char *)d + i + 12, len - 1))) {
                u32 jl = (u32)strlen(ja) + 1;
                memcpy(o + op, d + i, 8);
                memcpy(o + op + 8, &jl, 4);
                memcpy(o + op + 12, ja, jl);
                op += 12 + jl;
                i += 12 + len;
                rep++;
                continue;
            }
        }
        o[op++] = d[i++];
    }
    *(u32 *)(o + 4) = op;
    /* name: last three path parts (level\Text3D\file) */
    for (q = p + wcslen(p); q > p; q--)
        if ((q[-1] == '\\' || q[-1] == '/') && ++seps == 3) break;
    swprintf(name, MAX_PATH, L"%ls", q);
    for (i = 0; name[i]; i++) if (name[i] == '\\' || name[i] == '/' || name[i] == ' ' || name[i] == '\'') name[i] = '_';
    swprintf(out, MAX_PATH, L"%ls\\%ls", g_out, name);
    i = write_file(out, o, op);
    free(o); free(d);
    dlog("text3d %d labels: %ls", rep, out);
    return i && rep ? out : NULL;
}

/* ---------- font ---------- */
typedef struct { u32 id; u16 x, y, w, h; s16 xo, yo, xa; u8 page, chnl; } BmChar;

static BmChar *load_glyphs(int *count)
{
    wchar_t p[MAX_PATH];
    char *b, *s;
    BmChar *g = NULL;
    int n = 0, cap = 0;
    jp_file(p, L"country_glyphs.txt");
    if (!(b = read_all(p, NULL))) return NULL;
    for (s = b; *s;) {
        char *e = strchr(s, '\n');
        unsigned id; int x, y, w, h, xo, yo, xa;
        if (e) *e = 0;
        if (s[0] != '#' && sscanf(s, "%u %d %d %d %d %d %d %d", &id, &x, &y, &w, &h, &xo, &yo, &xa) == 8) {
            if (n == cap) {
                BmChar *ng = (BmChar *)realloc(g, (cap = cap ? cap * 2 : 128) * sizeof(BmChar));
                if (!ng) break;
                g = ng;
            }
            g[n].id = id; g[n].x = (u16)(x + 1024); g[n].y = (u16)y; g[n].w = (u16)w; g[n].h = (u16)h;
            g[n].xo = (s16)xo; g[n].yo = (s16)yo; g[n].xa = (s16)xa; g[n].page = 0; g[n].chnl = 15;
            n++;
        }
        if (!e) break;
        s = e + 1;
    }
    free(b);
    *count = n;
    return g;
}

static const wchar_t *font_fnt(const wchar_t *p)
{
    static wchar_t out[MAX_PATH];
    static int done;
    DWORD n;
    u8 *d, *o;
    u32 pos = 4, op = 4;
    BmChar *g;
    int ng = 0, i;
    if (done) return done > 0 ? out : NULL;
    done = -1;
    if (!out_dir() || !(g = load_glyphs(&ng)) || !ng) return NULL;
    if (!(d = (u8 *)read_all(p, &n)) || n < 4 || memcmp(d, "BMF\3", 4)) { free(d); free(g); return NULL; }
    o = (u8 *)malloc(n + ng * 20 + 64);
    if (!o) { free(d); free(g); return NULL; }
    memcpy(o, d, 4);
    while (pos + 5 <= n) {
        u8 bt = d[pos];
        u32 sz = *(u32 *)(d + pos + 1);
        if (pos + 5 + sz > n) break;
        if (bt == 4) {
            u32 nsz = sz + ng * 20;
            o[op] = 4; memcpy(o + op + 1, &nsz, 4);
            memcpy(o + op + 5, d + pos + 5, sz);
            for (i = 0; i < ng; i++) {
                u8 *c = o + op + 5 + sz + i * 20;
                memcpy(c, &g[i].id, 4); memcpy(c + 4, &g[i].x, 2); memcpy(c + 6, &g[i].y, 2);
                memcpy(c + 8, &g[i].w, 2); memcpy(c + 10, &g[i].h, 2); memcpy(c + 12, &g[i].xo, 2);
                memcpy(c + 14, &g[i].yo, 2); memcpy(c + 16, &g[i].xa, 2); c[18] = g[i].page; c[19] = g[i].chnl;
            }
            op += 5 + nsz;
        } else {
            memcpy(o + op, d + pos, 5 + sz);
            if (bt == 2 && sz >= 8) { u16 v = 2048; memcpy(o + op + 9, &v, 2); memcpy(o + op + 11, &v, 2); }
            op += 5 + sz;
        }
        pos += 5 + sz;
    }
    swprintf(out, MAX_PATH, L"%ls\\TextCountry.fnt", g_out);
    if (write_file(out, o, op)) done = 1;
    dlog("fnt +%d glyphs: %ls", ng, out);
    free(o); free(d); free(g);
    return done > 0 ? out : NULL;
}

/* TGA (type 2 or 10, 32bpp) -> top-down BGRA */
static u8 *tga_load(const wchar_t *p, int *W, int *H)
{
    DWORD n;
    u8 *d = (u8 *)read_all(p, &n), *img, *s, *e;
    int w, h, type, bpp, desc, px, i, total;
    if (!d || n < 18) { free(d); return NULL; }
    type = d[2]; w = d[12] | d[13] << 8; h = d[14] | d[15] << 8; bpp = d[16]; desc = d[17];
    if ((type != 2 && type != 10) || bpp != 32 || w <= 0 || h <= 0) { free(d); return NULL; }
    img = (u8 *)malloc((size_t)w * h * 4);
    if (!img) { free(d); return NULL; }
    s = d + 18 + d[0]; e = d + n; total = w * h; px = 0;
    if (type == 2) {
        if (s + (size_t)total * 4 > e) { free(d); free(img); return NULL; }
        memcpy(img, s, (size_t)total * 4);
    } else {
        while (px < total && s < e) {
            int c = *s++, k = (c & 127) + 1;
            if (px + k > total) k = total - px;
            if (c & 128) {
                if (s + 4 > e) break;
                for (i = 0; i < k; i++) memcpy(img + (px + i) * 4, s, 4);
                s += 4;
            } else {
                if (s + k * 4 > e) break;
                memcpy(img + px * 4, s, k * 4);
                s += k * 4;
            }
            px += k;
        }
    }
    free(d);
    if (!(desc & 0x20)) {  /* bottom-up -> top-down */
        u8 *row = (u8 *)malloc(w * 4);
        if (row) {
            for (i = 0; i < h / 2; i++) {
                memcpy(row, img + (size_t)i * w * 4, w * 4);
                memcpy(img + (size_t)i * w * 4, img + (size_t)(h - 1 - i) * w * 4, w * 4);
                memcpy(img + (size_t)(h - 1 - i) * w * 4, row, w * 4);
            }
            free(row);
        }
    }
    *W = w; *H = h;
    return img;
}

static const wchar_t *font_tga(const wchar_t *p)
{
    static wchar_t out[MAX_PATH];
    static int done;
    wchar_t gp[MAX_PATH];
    u8 *a, *b, *o;
    int aw, ah, bw, bh, y;
    FILE *f;
    if (done) return done > 0 ? out : NULL;
    done = -1;
    if (!out_dir()) return NULL;
    jp_file(gp, L"country_glyphs.tga");
    a = tga_load(p, &aw, &ah);
    b = tga_load(gp, &bw, &bh);
    if (!a || !b || aw > 1024 || ah > 2048 || bw > 1024 || bh > 2048) { free(a); free(b); return NULL; }
    o = (u8 *)calloc(2048 * 2048, 4);
    if (!o) { free(a); free(b); return NULL; }
    for (y = 0; y < ah; y++) memcpy(o + (size_t)y * 2048 * 4, a + (size_t)y * aw * 4, aw * 4);
    for (y = 0; y < bh; y++) memcpy(o + ((size_t)y * 2048 + 1024) * 4, b + (size_t)y * bw * 4, bw * 4);
    swprintf(out, MAX_PATH, L"%ls\\RM_Text_Country.tga", g_out);
    if ((f = _wfopen(out, L"wb"))) {
        static const u8 hdr[18] = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0, 8, 32, 8};  /* 2048x2048, bottom-up */
        fwrite(hdr, 1, 18, f);
        for (y = 2047; y >= 0; y--) fwrite(o + (size_t)y * 2048 * 4, 1, 2048 * 4, f);
        fclose(f);
        done = 1;
    }
    dlog("tga %dx%d + %dx%d: %ls", aw, ah, bw, bh, out);
    free(a); free(b); free(o);
    return done > 0 ? out : NULL;
}

static int has_text3d(const wchar_t *p)
{
    for (; *p; p++)
        if ((p[0] == '\\' || p[0] == '/') && !_wcsnicmp(p + 1, L"text3d", 6) && (p[7] == '\\' || p[7] == '/')) return 1;
    return 0;
}

const wchar_t *country_redirect(const wchar_t *p)
{
    size_t n = wcslen(p);
    if (tail_is(p, "localization/english/fonts/textcountry.fnt") || tail_is(p, "data/fonts/blackcastlemf.fnt"))
        return font_fnt(p);
    if (tail_is(p, "localization/english/textures/rm_text_country.tga")) return font_tga(p);
    if (n > 4 && !_wcsicmp(p + n - 4, L".lsb") && has_text3d(p)) return text3d(p);
    return NULL;
}
