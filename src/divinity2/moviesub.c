/* Japanese subtitles for the WMV movies (Data\Video\Story\*.wmv).
   The game plays movies with DirectShow into its own renderer filter (class CTextureRenderer, a
   CBaseVideoRenderer); the player object is VideoPlayerLib::WMVVideoPlayer. Both vtables are found through
   their RTTI names, and three entries are replaced:
     WMVVideoPlayer   [2]  Open(name, ?, ?)        -> which movie is playing (table in moviesub_data.h)
     CTextureRenderer [36] SetMediaType(pmt)       -> pixel format of the frames (YUY2 / UYVY / RGB24)
     CTextureRenderer [43] DoRenderSample(sample)  -> the game copies the sample into its frame buffer; the
                                                       subtitle is drawn into the sample just before that, in
                                                       movie pixels (the texture is scaled to the screen later)
   Text: BIZ UDPGothic Bold (OFL), only the characters used, as RCDATA 101. */
#include "d2jp.h"

typedef struct { int t0, t1; const wchar_t *s; } MSub;          /* times in ms */
typedef struct { const char *name; const MSub *subs; int n; } MMovie;
#include "moviesub_data.h"

/* renderer fields (checked against the code of the two functions before hooking) */
#define R_W      0x168
#define R_H      0x16c
#define R_PITCH  0x170
#define R_BITS   0x178

typedef HRESULT (__fastcall *RenderFn)(void *self, void *edx, void *sample);
typedef HRESULT (__fastcall *SetMtFn)(void *self, void *edx, const u8 *mt);
typedef int (__fastcall *OpenFn)(void *self, void *edx, const char *name, int a, int b);
static RenderFn o_render;
static SetMtFn o_setmt;
static OpenFn o_open;

static const MMovie *volatile g_mv;
static volatile LONG g_gen;           /* bumped on every Open */
static u32 g_fourcc;                  /* subtype Data1 of the frames */
static int g_bottomup;                /* RGB24 rows stored bottom-up */
static DWORD g_tick0; static LONG g_tick_gen = -1;

static int g_cur = -2; static LONG g_cur_gen = -1;
static u8 *g_mask, *g_edge;           /* text / outline alpha, g_mw x g_mh */
static int g_mw, g_mh, g_my0;         /* mask size, top row in the movie */
static int g_bx0, g_bx1, g_by0, g_by1;   /* darkened box, mask coordinates */
static int g_fontreg;

#define FOURCC_YUY2 0x32595559
#define FOURCC_YUYV 0x56595559
#define FOURCC_UYVY 0x59565955

static void font_reg(void)
{
    HRSRC r;
    if (g_fontreg) return;
    g_fontreg = 1;
    r = FindResourceA(g_self, MAKEINTRESOURCEA(101), (LPCSTR)RT_RCDATA);
    if (r) {
        DWORD n = 0;
        AddFontMemResourceEx(LockResource(LoadResource(g_self, r)), SizeofResource(g_self, r), NULL, &n);
    }
}

/* render subtitle k of the current movie into g_mask / g_edge for a w x h movie */
static void render_sub(const MMovie *m, int k, int w, int h)
{
    BITMAPINFO bi; void *bits; HDC dc; HBITMAP bm, obm; HFONT f, of;
    RECT rc;
    int x, y, th, tw, fs = h * 34 / 720, pad, mh;
    free(g_mask); free(g_edge); g_mask = g_edge = NULL;
    g_cur = k;
    if (k < 0 || !m) return;
    if (fs < 12) fs = 12;
    pad = fs / 3;
    font_reg();
    dc = CreateCompatibleDC(NULL);
    f = CreateFontW(-fs, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS,
                    ANTIALIASED_QUALITY, DEFAULT_PITCH, L"BIZ UDPGothic");
    of = (HFONT)SelectObject(dc, f);
    rc.left = 0; rc.top = 0; rc.right = w - 2 * pad; rc.bottom = 0;
    DrawTextW(dc, m->subs[k].s, -1, &rc, DT_CENTER | DT_NOPREFIX | DT_WORDBREAK | DT_CALCRECT);
    th = rc.bottom - rc.top; tw = rc.right - rc.left;
    mh = th + 2 * pad;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -mh;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!bm) { SelectObject(dc, of); DeleteObject(f); DeleteDC(dc); return; }
    obm = (HBITMAP)SelectObject(dc, bm);
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
    memset(bits, 0, (size_t)w * mh * 4);
    rc.left = (w - tw) / 2; rc.right = rc.left + tw; rc.top = pad; rc.bottom = pad + th;
    DrawTextW(dc, m->subs[k].s, -1, &rc, DT_CENTER | DT_NOPREFIX | DT_WORDBREAK);
    GdiFlush();
    g_mask = (u8 *)malloc((size_t)w * mh);
    g_edge = (u8 *)calloc((size_t)w * mh, 1);
    if (g_mask && g_edge) {
        for (y = 0; y < mh; y++)
            for (x = 0; x < w; x++) g_mask[y * w + x] = ((u8 *)bits)[(y * w + x) * 4 + 1];
        /* outline: 2-pixel dilation of the text */
        for (y = 0; y < mh; y++)
            for (x = 0; x < w; x++) {
                int dx, dy, v = 0;
                for (dy = -2; dy <= 2; dy++)
                    for (dx = -2; dx <= 2; dx++) {
                        int xx = x + dx, yy = y + dy;
                        if (xx >= 0 && yy >= 0 && xx < w && yy < mh && g_mask[yy * w + xx] > v) v = g_mask[yy * w + xx];
                    }
                g_edge[y * w + x] = (u8)v;
            }
    }
    g_mw = w; g_mh = mh;
    g_my0 = h - h / 14 - mh;
    if (g_my0 < 0) g_my0 = 0;
    g_bx0 = rc.left - fs / 2; g_bx1 = rc.right + fs / 2;
    if (g_bx0 < 0) g_bx0 = 0;
    if (g_bx1 > w) g_bx1 = w;
    g_by0 = pad - fs / 4; g_by1 = pad + th + fs / 4;
    if (g_by0 < 0) g_by0 = 0;
    if (g_by1 > mh) g_by1 = mh;
    SelectObject(dc, of); DeleteObject(f);
    SelectObject(dc, obm); DeleteObject(bm); DeleteDC(dc);
}

/* per pixel: mul = how much of the old colour stays (0..256), a = text alpha (0..255) */
static void px_factor(int x, int y, int *mul, int *a)
{
    int m = 256, e;
    if (x >= g_bx0 && x < g_bx1 && y >= g_by0 && y < g_by1) m = m * 2 / 5;
    e = g_edge[y * g_mw + x];
    m = m * (255 - e) / 255;
    *mul = m; *a = g_mask[y * g_mw + x];
}

static void draw_sub(u8 *buf, int w, int h, int pitch, int bits)
{
    int x, y;
    if (!g_mask || !g_edge || g_mw != w || g_my0 + g_mh > h) return;
    for (y = 0; y < g_mh; y++) {
        int fy = g_my0 + y;
        u8 *row;
        if (bits == 24 && g_bottomup) fy = h - 1 - fy;
        row = buf + (size_t)fy * pitch;
        if (bits == 24) {
            for (x = 0; x < w; x++) {
                u8 *p = row + x * 3; int m, a, c;
                if (y < g_by0 || y >= g_by1 || x < g_bx0 || x >= g_bx1) {
                    if (!g_edge[y * w + x]) continue;
                }
                px_factor(x, y, &m, &a);
                for (c = 0; c < 3; c++) { int v = p[c] * m >> 8; v += (255 - v) * a / 255; p[c] = (u8)v; }
            }
        } else if (bits == 16) {
            int yo = g_fourcc == FOURCC_UYVY ? 1 : 0, co = 1 - yo;   /* Y at even bytes (YUY2) or odd (UYVY) */
            for (x = 0; x + 1 < w; x += 2) {
                u8 *p = row + x * 2; int m0, a0, m1, a1, l, c;
                if ((y < g_by0 || y >= g_by1 || x + 1 < g_bx0 || x >= g_bx1) && !g_edge[y * w + x] && !g_edge[y * w + x + 1]) continue;
                px_factor(x, y, &m0, &a0); px_factor(x + 1, y, &m1, &a1);
                l = p[yo] - 16; if (l < 0) l = 0;
                l = l * m0 >> 8; l += (219 - l) * a0 / 255; p[yo] = (u8)(16 + l);
                l = p[yo + 2] - 16; if (l < 0) l = 0;
                l = l * m1 >> 8; l += (219 - l) * a1 / 255; p[yo + 2] = (u8)(16 + l);
                {
                    int mm = (m0 + m1) / 2, aa = (a0 + a1) / 2;
                    c = p[co] - 128; c = c * mm >> 8; c = c * (255 - aa) / 255; p[co] = (u8)(128 + c);
                    c = p[co + 2] - 128; c = c * mm >> 8; c = c * (255 - aa) / 255; p[co + 2] = (u8)(128 + c);
                }
            }
        }
    }
}


static int __fastcall h_open(void *self, void *edx, const char *name, int a, int b)
{
    const char *bn = name, *s;
    char nm[64]; int i, n;
    const MMovie *mv = NULL;
    if (name) {
        for (s = name; *s; s++) if (*s == '\\' || *s == '/') bn = s + 1;
        for (n = 0; bn[n] && bn[n] != '.' && n < 63; n++) nm[n] = bn[n];
        nm[n] = 0;
        for (i = 0; i < (int)(sizeof g_movies / sizeof *g_movies); i++)
            if (!_stricmp(nm, g_movies[i].name)) { mv = &g_movies[i]; break; }
    }
    g_mv = mv;
    InterlockedIncrement(&g_gen);
    dlog("movie open %s%s", name ? name : "(null)", mv ? " (subtitled)" : "");
    return o_open(self, edx, name, a, b);
}

static HRESULT __fastcall h_setmt(void *self, void *edx, const u8 *mt)
{
    HRESULT r = o_setmt(self, edx, mt);
    if (mt) {
        const u8 *fmt = *(const u8 *const *)(mt + 0x44);
        u32 ft = *(const u32 *)(mt + 0x2c);
        int bh = 0;
        g_fourcc = *(const u32 *)(mt + 0x10);
        if (fmt) bh = *(const int *)(fmt + (ft == 0xf72a76a0 ? 0x50 : 0x38));   /* VIDEOINFOHEADER2 / VIDEOINFOHEADER */
        g_bottomup = bh > 0;
        dlog("movie format %08x height %d bits %d", g_fourcc, bh, *(int *)((u8 *)self + R_BITS));
    }
    return r;
}

static HRESULT __fastcall h_render(void *self, void *edx, void *sample)
{
    const MMovie *m = g_mv;
    u8 *r = (u8 *)self;
    if (m && sample) {
        void **vt = *(void ***)sample;
        HRESULT (WINAPI *getptr)(void *, u8 **) = (HRESULT (WINAPI *)(void *, u8 **))vt[3];
        long (WINAPI *getsize)(void *) = (long (WINAPI *)(void *))vt[4];
        HRESULT (WINAPI *gettime)(void *, LONGLONG *, LONGLONG *) = (HRESULT (WINAPI *)(void *, LONGLONG *, LONGLONG *))vt[5];
        int w = *(int *)(r + R_W), h = *(int *)(r + R_H), pitch = *(int *)(r + R_PITCH), bits = *(int *)(r + R_BITS);
        LONG gen = g_gen;
        LONGLONG t0 = 0, t1 = 0;
        u8 *buf = NULL;
        int ms, k;
        if (gen != g_tick_gen) { g_tick_gen = gen; g_tick0 = GetTickCount(); }
        if (SUCCEEDED(gettime(sample, &t0, &t1)) && t0 >= 0) ms = (int)(t0 / 10000);
        else ms = (int)(GetTickCount() - g_tick0);
        if (w > 0 && h > 0 && (bits == 16 || bits == 24) && pitch >= w * bits / 8 &&
            SUCCEEDED(getptr(sample, &buf)) && buf && getsize(sample) >= (long)pitch * h) {
            for (k = 0; k < m->n; k++) if (ms >= m->subs[k].t0 && ms < m->subs[k].t1) break;
            if (k == m->n) k = -1;
            if (k != g_cur || gen != g_cur_gen || (k >= 0 && g_mw != w)) { g_cur_gen = gen; render_sub(m, k, w, h); }
            if (k >= 0) draw_sub(buf, w, h, pitch, bits);
        }
    }
    return o_render(self, edx, sample);
}

/* ---------- finding the vtables ---------- */
static u8 *g_img; static u32 g_imgsize;

static const u8 *find_bytes(const u8 *p, const u8 *e, const void *pat, int n)
{
    for (; p + n <= e; p++) if (*p == *(const u8 *)pat && !memcmp(p, pat, n)) return p;
    return NULL;
}

/* primary vtable of the class with this RTTI name (".?AVName@@") */
static void **find_vtable(const char *rtti)
{
    const u8 *e = g_img + g_imgsize, *td, *p;
    u32 v;
    td = find_bytes(g_img, e, rtti, (int)strlen(rtti) + 1);
    if (!td) return NULL;
    v = (u32)(td - 8);
    for (p = g_img; p + 4 <= e; p += 4) {
        if (*(const u32 *)p == v && p >= g_img + 12 && *(const u32 *)(p - 12) == 0 && *(const u32 *)(p - 8) == 0) {
            u32 col = (u32)(p - 12);
            const u8 *q;
            for (q = g_img; q + 4 <= e; q += 4)
                if (*(const u32 *)q == col) return (void **)(q + 4);
        }
    }
    return NULL;
}

static int code_has(void *f, const void *pat, int n, int range)
{
    u8 *p = (u8 *)f;
    if (p < g_img || p + range > g_img + g_imgsize) return 0;
    return find_bytes(p, p + range, pat, n) != NULL;
}

void moviesub_init(void)
{
    static const u8 chk_render[] = {0x83, 0xBF, 0x74, 0x01, 0x00, 0x00, 0x00};   /* cmp [edi+174h],0 */
    static const u8 chk_setmt_w[] = {0x89, 0x86, 0x68, 0x01, 0x00, 0x00};        /* mov [esi+168h],eax */
    static const u8 chk_setmt_b[] = {0x8B, 0x86, 0x78, 0x01, 0x00, 0x00};        /* mov eax,[esi+178h] */
    static const u8 chk_open[] = {0xC2, 0x0C, 0x00};                             /* ret 0Ch */
    IMAGE_NT_HEADERS *nt;
    void **tr, **vp, *f;
    g_img = (u8 *)GetModuleHandleA(NULL);
    nt = (IMAGE_NT_HEADERS *)(g_img + ((IMAGE_DOS_HEADER *)g_img)->e_lfanew);
    g_imgsize = nt->OptionalHeader.SizeOfImage;
    tr = find_vtable(".?AVCTextureRenderer@@");
    vp = find_vtable(".?AVWMVVideoPlayer@VideoPlayerLib@@");
    if (!tr || !vp) { dlog("moviesub: vtables not found %p %p", tr, vp); return; }
    if (!code_has(tr[43], chk_render, sizeof chk_render, 0xc0) ||
        !code_has(tr[36], chk_setmt_w, sizeof chk_setmt_w, 0x80) || !code_has(tr[36], chk_setmt_b, sizeof chk_setmt_b, 0x180) ||
        !code_has(vp[2], chk_open, sizeof chk_open, 0x380)) {
        dlog("moviesub: unexpected code %p %p %p", tr[43], tr[36], vp[2]);
        return;
    }
    o_render = (RenderFn)tr[43]; f = (void *)h_render; patch_bytes((u32)&tr[43], &f, 4);
    o_setmt = (SetMtFn)tr[36]; f = (void *)h_setmt; patch_bytes((u32)&tr[36], &f, 4);
    o_open = (OpenFn)vp[2]; f = (void *)h_open; patch_bytes((u32)&vp[2], &f, 4);
    dlog("moviesub: renderer vtable %p, player vtable %p", tr, vp);
}
