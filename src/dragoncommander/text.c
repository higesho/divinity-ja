/* english.xml + text_ja.txt -> %LOCALAPPDATA%\DragonCommanderJP\english.xml
 * text_ja.txt: UTF-8, one entry per line "contentuid<TAB>text"; "\n" in the text is a line break,
 * lines starting with '#' are comments.  The text is written into the XML escaped (&amp; &lt; &gt; &apos; &quot;).
 * The copy is rebuilt when the size or time of either file changes. */
#include "dcjp.h"

typedef struct { char *uid; char *text; } Ent;
static Ent *g_tab;
static u32 g_cap;

static u32 hash(const char *s, size_t n)
{
    u32 h = 2166136261u;
    while (n--) h = (h ^ (u8)*s++) * 16777619u;
    return h;
}

static void put(char *uid, char *text)
{
    u32 i = hash(uid, strlen(uid)) & (g_cap - 1);
    while (g_tab[i].uid) {
        if (!strcmp(g_tab[i].uid, uid)) { g_tab[i].text = text; return; }
        i = (i + 1) & (g_cap - 1);
    }
    g_tab[i].uid = uid; g_tab[i].text = text;
}

static const char *get(const char *uid, size_t n)
{
    u32 i = hash(uid, n) & (g_cap - 1);
    while (g_tab[i].uid) {
        if (strlen(g_tab[i].uid) == n && !memcmp(g_tab[i].uid, uid, n)) return g_tab[i].text;
        i = (i + 1) & (g_cap - 1);
    }
    return NULL;
}

char *read_all(const wchar_t *path, DWORD *size)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD n, got = 0;
    char *b;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    n = GetFileSize(h, NULL);
    b = (char *)malloc(n + 1);
    if (b && !ReadFile(h, b, n, &got, NULL)) got = 0;
    CloseHandle(h);
    if (!b) return NULL;
    b[got] = 0;
    if (size) *size = got;
    return b;
}

static void file_key(const wchar_t *path, char *out)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &a)) { strcat(out, "-;"); return; }
    sprintf(out + strlen(out), "%lu:%lu:%lu;", a.nFileSizeLow, a.ftLastWriteTime.dwLowDateTime,
            a.ftLastWriteTime.dwHighDateTime);
}

/* parse text_ja.txt in place */
static int load_ja(char *b)
{
    int n = 0, lines = 1;
    char *p;
    for (p = b; *p; p++) if (*p == '\n') lines++;
    for (g_cap = 1024; g_cap < (u32)lines * 2; g_cap <<= 1) ;
    g_tab = (Ent *)calloc(g_cap, sizeof(Ent));
    if (!g_tab) return 0;
    if ((u8)b[0] == 0xEF && (u8)b[1] == 0xBB && (u8)b[2] == 0xBF) b += 3;
    p = b;
    while (*p) {
        char *line = p, *tab, *e = strchr(p, '\n');
        if (e) { *e = 0; p = e + 1; } else p += strlen(p);
        if (e && e > line && e[-1] == '\r') e[-1] = 0;
        if (line[0] == '#' || !(tab = strchr(line, '\t'))) continue;
        *tab = 0;
        if (!tab[1]) continue;
        put(line, tab + 1);
        n++;
    }
    return n;
}

static void put_escaped(FILE *f, const char *s)
{
    for (; *s; s++) {
        switch (*s) {
        case '&': fputs("&amp;", f); break;
        case '<': fputs("&lt;", f); break;
        case '>': fputs("&gt;", f); break;
        case '\'': fputs("&apos;", f); break;
        case '"': fputs("&quot;", f); break;
        case '\\':
            if (s[1] == 'n') { fputc('\n', f); s++; break; }
            fputc('\\', f); break;
        default: fputc(*s, f);
        }
    }
}

const wchar_t *jp_text_path(const wchar_t *orig)
{
    static wchar_t out[MAX_PATH];
    wchar_t ja[MAX_PATH], dir[MAX_PATH], keyp[MAX_PATH];
    char key[512] = "v1;", oldkey[512] = "";
    char *src, *jab, *p;
    DWORD srcn;
    FILE *f;
    int n, rep = 0;

    MultiByteToWideChar(CP_ACP, 0, g_jp_dir, -1, ja, MAX_PATH);
    wcscat(ja, L"text_ja.txt");
    if (GetFileAttributesW(ja) == INVALID_FILE_ATTRIBUTES) return NULL;
    if (!GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH)) GetTempPathW(MAX_PATH, dir);
    wcscat(dir, L"\\DragonCommanderJP");
    CreateDirectoryW(dir, NULL);
    swprintf(out, MAX_PATH, L"%ls\\english.xml", dir);
    swprintf(keyp, MAX_PATH, L"%ls\\english.key", dir);
    file_key(orig, key);
    file_key(ja, key);
    if ((f = _wfopen(keyp, L"rb"))) { fgets(oldkey, sizeof oldkey, f); fclose(f); }
    if (!strcmp(key, oldkey) && GetFileAttributesW(out) != INVALID_FILE_ATTRIBUTES) return out;

    src = read_all(orig, &srcn);
    jab = read_all(ja, NULL);
    if (!src || !jab) { free(src); free(jab); return NULL; }
    n = load_ja(jab);
    f = _wfopen(out, L"wb");
    if (!f) { free(src); free(jab); return NULL; }
    p = src;
    for (;;) {
        static const char tag[] = "<content contentuid=\"";
        char *a = strstr(p, tag), *u, *ue, *t, *te;
        const char *jt;
        if (!a) break;
        u = a + sizeof tag - 1;
        ue = strchr(u, '"');
        if (!ue) break;
        t = strchr(ue, '>');
        if (!t) break;
        t++;
        te = strstr(t, "</content>");
        if (!te) break;
        jt = get(u, ue - u);
        fwrite(p, 1, t - p, f);
        if (jt) { put_escaped(f, jt); rep++; }
        else fwrite(t, 1, te - t, f);
        p = te;
    }
    fputs(p, f);
    fclose(f);
    free(src);
    free(g_tab); g_tab = NULL;
    free(jab);
    dlog("text: %d entries, %d replaced", n, rep);
    if ((f = _wfopen(keyp, L"wb"))) { fputs(key, f); fclose(f); }
    return out;
}
