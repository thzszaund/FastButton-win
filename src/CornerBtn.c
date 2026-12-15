/* CornerBtn v2 - маленькая полупрозрачная кнопка поверх всех окон (Windows 10)
 * Своя кнопка на каждом мониторе, настройки в CornerBtn.ini рядом с программой.
 */
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WINVER 0x0601
#define _WIN32_WINNT 0x0601
#define _WIN32_IE 0x0600
#include <windows.h>
#include <winhttp.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <servprov.h>
#include <oleauto.h>
#include <dwmapi.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <stdarg.h>

#define APPNAME L"CornerBtn"
#define APPVER L"2.22.0"
#define IDI_APP 100
#define MAXE 300
#define NSEC 5
#define ID_ENT0 1000
enum { SEC_PROG = 0, SEC_SCRIPT = 1, SEC_FOLDER = 2, SEC_FILES = 3, SEC_BOOK = 4 };
#define MAXD 7
#define MAXMON 8
#define MAXLIST 64
#define WSZ(a) (sizeof(a) / sizeof((a)[0]))

/* ---------- данные ---------- */
typedef struct { wchar_t action[520]; wchar_t args[260]; int hide; } Act; /* hide: запускать без окна */
typedef struct { int depth, type, flags; wchar_t name[128], action[520], args[260], icon[260], note[300], interp[260]; } Entry; /* type: 0 пункт, 1 категория, 2 разделитель; flags: 1 админ, 2 скрытое окно */

typedef struct MonBtn {
    HWND hwnd;
    HMONITOR mon;
    wchar_t dev[40], key[48];
    RECT rc;
    int primary, enabled, corner, dx, dy; /* corner: 0 ЛВ, 1 ПВ, 2 ЛН, 3 ПН; dx,dy - отступ от угла внутрь */
    int hidden, alive, drag, hover, skipUp;
    POINT dp, wo;
    HWND saved[128];
    unsigned char savedMax[128];
    int nsaved;
} MonBtn;

static HINSTANCE g_hinst;
static HWND g_ctl;          /* скрытое управляющее окно */
static HFONT g_font;
static int g_dpi = 96;
static wchar_t g_ini[MAX_PATH], g_dir[MAX_PATH];
static COLORREF g_cust[16];
static struct { int show, size, opacity, pos, dur, outw, bold, showName, capSize, capPos; COLORREF col, outc; wchar_t font[64]; } g_ov;
static struct { int on, fallback, proxyMode, timeout; wchar_t proxy[260]; } g_fav; /* proxyMode: 0 напрямую, 1 только через прокси, 2 сначала напрямую, при неудаче через прокси */
static int g_favDirty;
static wchar_t g_hotkey[80]; /* горячая клавиша поиска, например Ctrl+Alt+F */
static wchar_t g_deskNames[512]; /* свои названия столов через «;» */ /* оверлей с номером рабочего стола */

static MonBtn *g_mb[MAXMON];
static int g_nmb;

static Entry g_ent[NSEC][MAXE]; /* разделы меню: Программы, Скрипты и команды, Папки, Файлы, Закладки */
typedef struct { wchar_t name[80], path[520], args[260]; } Browser; /* args: шаблон параметров запуска, {url} — адрес */
static Browser g_br[48]; /* все браузеры: сначала найденные в системе, затем свои (портабельные) */
static int g_nbr, g_nbrInst;
static Browser g_brMan[16]; /* свои (портабельные) браузеры из настроек */
static int g_nbrMan;
static int g_cnt[NSEC];
static int g_cur;               /* раздел, с которым сейчас работают функции редактора */
#define g_e g_ent[g_cur]
#define g_n g_cnt[g_cur]
static HWND g_trees[NSEC];
static HTREEITEM g_htis[NSEC][MAXE];
#define g_tree g_trees[g_cur]
#define g_hti g_htis[g_cur]
static Act g_click, g_dbl, g_mid;
static Act g_tclick, g_tdbl, g_tmid; /* действия на клики по значку в трее */
static struct { int size, opacity, hover, shape, localKeys, pinTop, pinAll, keepTop, raisePinned, show; COLORREF color; wchar_t icon[MAX_PATH]; wchar_t editor[MAX_PATH * 2]; int midItem; wchar_t bookBrowser[520]; int content, numBold, numScale, trayNum, trayBold, trayDup, trayByDesk; wchar_t numFont[64], trayFont[64]; COLORREF numFg, numFgH, numBg, numBgH, trayFg, trayBg; } g_cfg; /* content: 0 цвет, 1 иконка, 2 номер стола */
static wchar_t g_excl[MAXLIST][64], g_remote[MAXLIST][64];
static int g_nexcl, g_nremote;
static HICON g_icon;
static struct { int on, delay, bold, size, bgA, hl, titles, nameMode; wchar_t font[64]; COLORREF fg, bg, hlc, hlFg; } g_trayInfo; /* всплывающее окно у значка в трее */
static COLORREF g_trayBgN[8], g_trayFgN[8]; /* цвета значка в трее для столов 1..8 (дальше по кругу) */
static int g_deskNum; /* номер текущего виртуального стола (0 = неизвестен) */
static int g_inMenu, g_modal, g_debug;
static wchar_t g_log[MAX_PATH];
static HWND g_prevFg, g_lastFg;
static int g_lastFgEx;

#define S(x) MulDiv((x), g_dpi, 96)

static const struct { const wchar_t *id, *label; } BI[] = {
    { L"@mondesk",  L"Свернуть / вернуть окна на ЭТОМ мониторе" },
    { L"@desktop",  L"Свернуть / вернуть окна на ВСЕХ мониторах" },
    { L"@minall",   L"Свернуть все окна (без возврата)" },
    { L"@taskview", L"Обзор задач (Win+Tab)" },
    { L"@pin",      L"Закрепить / открепить активное окно" },
    { L"@taskmgr",  L"Диспетчер задач" },
    { L"@lock",     L"Заблокировать компьютер" },
    { L"@nextdesk", L"Следующий виртуальный рабочий стол (по кругу)" },
    { L"@toggleshow", L"Показать / скрыть кнопку в углу экрана" },
    { L"@search", L"Поиск по меню…" },
    { L"@none",     L"Нет действия" },
};
#define NBI ((int)WSZ(BI))

/* ---------- утилиты ---------- */
static void cp(wchar_t *d, size_t n, const wchar_t *s) { wcsncpy(d, s, n - 1); d[n - 1] = 0; }
static void Trim(wchar_t *s) {
    size_t n = wcslen(s);
    while (n && iswspace(s[n - 1])) s[--n] = 0;
    wchar_t *p = s;
    while (*p && iswspace(*p)) p++;
    if (p != s) memmove(s, p, (wcslen(p) + 1) * sizeof(wchar_t));
}
static COLORREF ParseColor(const wchar_t *s, COLORREF def) {
    while (*s == L' ' || *s == L'#') s++;
    wchar_t *e;
    unsigned long v = wcstoul(s, &e, 16);
    if (e == s) return def;
    return RGB((v >> 16) & 255, (v >> 8) & 255, v & 255);
}
static int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* журнал диагностики (UTF-16, CornerBtn.log рядом с программой) */
static void Log(const wchar_t *fmt, ...) {
    if (!g_debug || !g_log[0]) return;
    wchar_t msg[1000], line[1100];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(msg, 999, fmt, ap);
    va_end(ap);
    msg[999] = 0;
    SYSTEMTIME st;
    GetLocalTime(&st);
    _snwprintf(line, 1100, L"%02d:%02d:%02d.%03d  %ls\r\n", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, msg);
    line[1099] = 0;
    HANDLE h = CreateFileW(g_log, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD w;
    if (GetLastError() != ERROR_ALREADY_EXISTS) { WORD bom = 0xFEFF; WriteFile(h, &bom, 2, &w, NULL); }
    WriteFile(h, line, (DWORD)(wcslen(line) * sizeof(wchar_t)), &w, NULL);
    CloseHandle(h);
}
static void WinBuild(wchar_t *out, int n) {
    HKEY k;
    wchar_t b[64] = L"?", v[64] = L"";
    DWORD sz, ubr = 0;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", 0, KEY_READ | KEY_WOW64_64KEY, &k) == ERROR_SUCCESS) {
        sz = sizeof b; RegQueryValueExW(k, L"CurrentBuildNumber", NULL, NULL, (BYTE *)b, &sz);
        sz = sizeof v; if (RegQueryValueExW(k, L"DisplayVersion", NULL, NULL, (BYTE *)v, &sz) != ERROR_SUCCESS) { sz = sizeof v; RegQueryValueExW(k, L"ReleaseId", NULL, NULL, (BYTE *)v, &sz); }
        sz = sizeof ubr; RegQueryValueExW(k, L"UBR", NULL, NULL, (BYTE *)&ubr, &sz);
        RegCloseKey(k);
    }
    _snwprintf(out, (size_t)n, L"Windows: сборка %ls.%lu %ls", b, (unsigned long)ubr, v);
    out[n - 1] = 0;
}

/* ---------- ini ---------- */
static int EnsureIni(void) { /* 1 если файл только что создан */
    if (GetFileAttributesW(g_ini) != INVALID_FILE_ATTRIBUTES) return 0;
    HANDLE h = CreateFileW(g_ini, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        BYTE bom[2] = { 0xFF, 0xFE }; /* UTF-16 LE BOM: Win32 тогда хранит кириллицу правильно */
        DWORD w;
        WriteFile(h, bom, 2, &w, NULL);
        CloseHandle(h);
    }
    return 1;
}
static void GetS(const wchar_t *sec, const wchar_t *key, const wchar_t *def, wchar_t *out, DWORD n) {
    GetPrivateProfileStringW(sec, key, def, out, n, g_ini);
}
static int GetI(const wchar_t *sec, const wchar_t *key, int def) {
    wchar_t b[32];
    GetS(sec, key, L"", b, 32);
    if (!b[0]) return def;
    return (int)wcstol(b, NULL, 10);
}
static void PutS(const wchar_t *sec, const wchar_t *key, const wchar_t *v) { WritePrivateProfileStringW(sec, key, v, g_ini); }
static void PutI(const wchar_t *sec, const wchar_t *key, int v) {
    wchar_t b[32];
    _snwprintf(b, 32, L"%d", v);
    b[31] = 0;
    PutS(sec, key, b);
}

static void AddE(int d, int t, const wchar_t *n, const wchar_t *a, const wchar_t *ar) {
    if (g_n >= MAXE) return;
    Entry *e = &g_e[g_n++];
    memset(e, 0, sizeof *e);
    e->depth = d;
    e->type = t;
    cp(e->name, WSZ(e->name), n);
    cp(e->action, WSZ(e->action), a);
    cp(e->args, WSZ(e->args), ar);
}
static void Normalize(void) {
    for (int i = 0; i < g_n; i++) {
        int mx = (i == 0) ? 0 : (g_e[i - 1].type == 1 ? g_e[i - 1].depth + 1 : g_e[i - 1].depth);
        if (mx > MAXD) mx = MAXD;
        if (g_e[i].depth < 0) g_e[i].depth = 0;
        if (g_e[i].depth > mx) g_e[i].depth = mx;
    }
}
static wchar_t *Fld(wchar_t **pp) {
    wchar_t *s = *pp;
    if (!s) return (wchar_t *)L"";
    wchar_t *q = wcschr(s, L'|');
    if (q) { *q = 0; *pp = q + 1; } else *pp = NULL;
    return s;
}

static void LoadList(const wchar_t *sec, wchar_t (*arr)[64], int *n, const wchar_t **defs, int ndefs) {
    *n = 0;
    int cnt = GetI(sec, L"Count", -1);
    if (cnt < 0) {
        for (int i = 0; i < ndefs && *n < MAXLIST; i++) cp(arr[(*n)++], 64, defs[i]);
        return;
    }
    for (int i = 1; i <= cnt && *n < MAXLIST; i++) {
        wchar_t key[16], v[64];
        _snwprintf(key, 16, L"E%d", i);
        key[15] = 0;
        GetS(sec, key, L"", v, 64);
        Trim(v);
        if (v[0]) cp(arr[(*n)++], 64, v);
    }
}
static void SaveList(const wchar_t *sec, wchar_t (*arr)[64], int n) {
    WritePrivateProfileStringW(sec, NULL, NULL, g_ini);
    PutI(sec, L"Count", n);
    for (int i = 0; i < n; i++) {
        wchar_t key[16];
        _snwprintf(key, 16, L"E%d", i + 1);
        key[15] = 0;
        PutS(sec, key, arr[i]);
    }
}

/* ---------- разделы меню (Программы / Скрипты / Папки): хранение в ini ---------- */
static const wchar_t *g_secName[NSEC] = { L"Programs", L"Scripts", L"Folders", L"Files", L"Bookmarks" };
static wchar_t g_line[7000];

static void EscCat(wchar_t *dst, size_t n, const wchar_t *s) {
    size_t l = wcslen(dst);
    for (; *s && l + 4 < n; s++) {
        const wchar_t *r = NULL;
        if (*s == L'%') r = L"%25";
        else if (*s == L'|') r = L"%7C";
        else if (*s == L'\r') r = L"%0D";
        else if (*s == L'\n') r = L"%0A";
        if (r) { wcscpy(dst + l, r); l += 3; } else dst[l++] = *s;
    }
    dst[l] = 0;
}
static void Bar(wchar_t *dst, size_t n) {
    size_t l = wcslen(dst);
    if (l + 2 < n) { dst[l] = L'|'; dst[l + 1] = 0; }
}
static void Unesc(wchar_t *s) {
    wchar_t *w = s;
    if (!*s) return;
    while (*s) {
        if (s[0] == L'%' && s[1] && s[2]) {
            if (!_wcsnicmp(s, L"%25", 3)) { *w++ = L'%'; s += 3; continue; }
            if (!_wcsnicmp(s, L"%7C", 3)) { *w++ = L'|'; s += 3; continue; }
            if (!_wcsnicmp(s, L"%0D", 3)) { *w++ = L'\r'; s += 3; continue; }
            if (!_wcsnicmp(s, L"%0A", 3)) { *w++ = L'\n'; s += 3; continue; }
        }
        *w++ = *s++;
    }
    *w = 0;
}
static void SaveSection(int s) {
    int keep = g_cur;
    g_cur = s;
    const wchar_t *sec = g_secName[s];
    WritePrivateProfileStringW(sec, NULL, NULL, g_ini); /* удалить секцию */
    PutI(sec, L"Count", g_n);
    for (int i = 0; i < g_n; i++) {
        Entry *e = &g_e[i];
        wchar_t key[16];
        _snwprintf(key, 16, L"I%d", i + 1);
        key[15] = 0;
        _snwprintf(g_line, 7000, L"%d|%d|%d|", e->depth, e->type, e->flags);
        g_line[6999] = 0;
        EscCat(g_line, 7000, e->name);   Bar(g_line, 7000);
        EscCat(g_line, 7000, e->action); Bar(g_line, 7000);
        EscCat(g_line, 7000, e->args);   Bar(g_line, 7000);
        EscCat(g_line, 7000, e->icon);   Bar(g_line, 7000);
        EscCat(g_line, 7000, e->note);   Bar(g_line, 7000);
        EscCat(g_line, 7000, e->interp);
        PutS(sec, key, g_line);
    }
    g_cur = keep;
}
static void SaveSections(void) {
    for (int s = 0; s < NSEC; s++) SaveSection(s);
}
static void LoadLegacy(int cnt) { /* старый формат [Menu] из версий до 2.5 */
    for (int i = 1; i <= cnt && g_n < MAXE; i++) {
        wchar_t key[16];
        _snwprintf(key, 16, L"I%d", i);
        key[15] = 0;
        GetS(L"Menu", key, L"", g_line, 1500);
        if (!g_line[0]) continue;
        wchar_t *p = g_line;
        wchar_t *d = Fld(&p), *t = Fld(&p), *n = Fld(&p), *a = Fld(&p);
        AddE(_wtoi(d), _wtoi(t), n, a, p ? p : L"");
        if (g_e[g_n - 1].type < 0 || g_e[g_n - 1].type > 2) g_e[g_n - 1].type = 0;
    }
    /* убрать папку-обёртку "Программы" из старого стартового меню: раздел и так называется "Программы" */
    if (g_n > 0 && g_e[0].type == 1 && !wcscmp(g_e[0].name, L"Программы")) {
        int e = 1;
        while (e < g_n && g_e[e].depth > g_e[0].depth) e++;
        for (int k = 1; k < e; k++) g_e[k].depth--;
        memmove(&g_e[0], &g_e[1], (size_t)(g_n - 1) * sizeof(Entry));
        g_n--;
    }
}
static int LoadSections(void) { /* 1, если нужно сохранить (первый запуск или миграция) */
    int need = 0, legacy = GetI(L"Menu", L"Count", -1);
    for (int s = 0; s < NSEC; s++) {
        g_cur = s;
        g_n = 0;
        int cnt = GetI(g_secName[s], L"Count", -1);
        if (cnt < 0) {
            need = 1;
            if (s == SEC_PROG && legacy >= 0) LoadLegacy(legacy);
            else if (s == SEC_PROG) {
                AddE(0, 0, L"Блокнот", L"notepad.exe", L"");
                AddE(0, 0, L"Калькулятор", L"calc.exe", L"");
                AddE(0, 0, L"Диспетчер задач", L"@taskmgr", L"");
                AddE(0, 2, L"", L"", L"");
                AddE(0, 0, L"Заблокировать компьютер", L"@lock", L"");
            } else if (s == SEC_FOLDER) {
                AddE(0, 0, L"Рабочий стол", L"%USERPROFILE%\\Desktop", L"");
                AddE(0, 0, L"Загрузки", L"%USERPROFILE%\\Downloads", L"");
                AddE(0, 0, L"Документы", L"%USERPROFILE%\\Documents", L"");
            }
        } else {
            for (int i = 1; i <= cnt && g_n < MAXE; i++) {
                wchar_t key[16];
                _snwprintf(key, 16, L"I%d", i);
                key[15] = 0;
                GetS(g_secName[s], key, L"", g_line, 7000);
                if (!g_line[0]) continue;
                wchar_t *p = g_line;
                wchar_t *d = Fld(&p), *t = Fld(&p), *f = Fld(&p), *n = Fld(&p), *a = Fld(&p), *ar = Fld(&p), *ic = Fld(&p), *no = Fld(&p), *ip = Fld(&p);
                Unesc(n); Unesc(a); Unesc(ar); Unesc(ic); Unesc(no); Unesc(ip);
                AddE(_wtoi(d), _wtoi(t), n, a, ar);
                Entry *e = &g_e[g_n - 1];
                e->flags = _wtoi(f);
                cp(e->icon, WSZ(e->icon), ic);
                cp(e->note, WSZ(e->note), no);
                cp(e->interp, WSZ(e->interp), ip);
                if (e->type < 0 || e->type > 2) e->type = 0;
            }
        }
        Normalize();
    }
    g_cur = 0;
    return need;
}

static void SaveActs(void) {
    PutS(L"Click", L"Action", g_click.action);
    PutS(L"Click", L"Args", g_click.args);
    PutI(L"Click", L"Hide", g_click.hide);
    PutS(L"DoubleClick", L"Action", g_dbl.action);
    PutS(L"DoubleClick", L"Args", g_dbl.args);
    PutI(L"DoubleClick", L"Hide", g_dbl.hide);
    PutS(L"MiddleClick", L"Action", g_mid.action);
    PutS(L"MiddleClick", L"Args", g_mid.args);
    PutI(L"MiddleClick", L"Hide", g_mid.hide);
    PutI(L"Options", L"TrayDupActions", g_cfg.trayDup);
    PutS(L"TrayClick", L"Action", g_tclick.action);
    PutS(L"TrayClick", L"Args", g_tclick.args);
    PutI(L"TrayClick", L"Hide", g_tclick.hide);
    PutS(L"TrayDoubleClick", L"Action", g_tdbl.action);
    PutS(L"TrayDoubleClick", L"Args", g_tdbl.args);
    PutI(L"TrayDoubleClick", L"Hide", g_tdbl.hide);
    PutS(L"TrayMiddleClick", L"Action", g_tmid.action);
    PutS(L"TrayMiddleClick", L"Args", g_tmid.args);
    PutI(L"TrayMiddleClick", L"Hide", g_tmid.hide);
}

static void LoadAll(void) {
    static const wchar_t *remDefs[] = { L"mstsc.exe", L"msrdc.exe", L"vncviewer.exe", L"tvnviewer.exe", L"vmconnect.exe" };
    wchar_t b[64];
    g_cfg.size = Clamp(GetI(L"Button", L"Size", 8), 2, 200);
    g_cfg.opacity = Clamp(GetI(L"Button", L"Opacity", 35), 5, 100);
    g_cfg.hover = Clamp(GetI(L"Button", L"HoverOpacity", 90), 5, 100);
    g_cfg.shape = GetI(L"Button", L"Shape", 0) ? 1 : 0;
    g_cfg.localKeys = GetI(L"Options", L"LocalKeys", 1) ? 1 : 0;
    g_cfg.pinTop = GetI(L"Options", L"PinTopmost", 1) ? 1 : 0;
    g_cfg.pinAll = GetI(L"Options", L"PinAllDesktops", 1) ? 1 : 0;
    g_cfg.keepTop = GetI(L"Options", L"KeepTopmost", 0) ? 1 : 0;
    g_cfg.raisePinned = GetI(L"Options", L"RaisePinned", 1) ? 1 : 0;
    g_cfg.show = GetI(L"Options", L"ShowButtons", 1) ? 1 : 0;
    GetS(L"Options", L"TextEditor", L"", g_cfg.editor, MAX_PATH * 2);
    g_ov.show = GetI(L"DeskOverlay", L"Show", 1) ? 1 : 0;
    g_ov.showName = GetI(L"DeskOverlay", L"ShowName", 1) ? 1 : 0;
    g_ov.capSize = Clamp(GetI(L"DeskOverlay", L"NameSize", 40), 10, 400);
    g_ov.capPos = Clamp(GetI(L"DeskOverlay", L"NamePosition", 0), 0, 10);
    GetS(L"DeskNames", L"List", L"", g_deskNames, 512);
    GetS(L"DeskOverlay", L"Font", L"Segoe UI", g_ov.font, 64);
    g_ov.size = Clamp(GetI(L"DeskOverlay", L"Size", 120), 20, 600);
    g_ov.bold = GetI(L"DeskOverlay", L"Bold", 1) ? 1 : 0;
    g_ov.opacity = Clamp(GetI(L"DeskOverlay", L"Opacity", 75), 5, 100);
    g_ov.pos = Clamp(GetI(L"DeskOverlay", L"Position", 4), 0, 8);
    g_ov.dur = Clamp(GetI(L"DeskOverlay", L"DurationMs", 900), 200, 5000);
    g_ov.outw = Clamp(GetI(L"DeskOverlay", L"OutlineWidth", 6), 0, 40);
    GetS(L"DeskOverlay", L"Color", L"FFFFFF", b, 64);
    g_ov.col = ParseColor(b, RGB(255, 255, 255));
    GetS(L"DeskOverlay", L"OutlineColor", L"000000", b, 64);
    g_ov.outc = ParseColor(b, RGB(0, 0, 0));
    g_cfg.midItem = Clamp(GetI(L"Options", L"MenuMiddleClick", 1), 0, 6);
    g_debug = GetI(L"Options", L"Debug", 0) ? 1 : 0;
    GetS(L"Button", L"Color", L"3399FF", b, 64);
    g_cfg.color = ParseColor(b, RGB(0x33, 0x99, 0xFF));
    GetS(L"Button", L"Icon", L"", g_cfg.icon, MAX_PATH);
    g_cfg.content = Clamp(GetI(L"Button", L"Content", g_cfg.icon[0] ? 1 : 0), 0, 2);
    GetS(L"Bookmarks", L"DefaultBrowser", L"", g_cfg.bookBrowser, 520);
    GetS(L"Search", L"Hotkey", L"", g_hotkey, 80);
    g_fav.on = GetI(L"FavIcons", L"Auto", 1) ? 1 : 0;
    g_fav.fallback = GetI(L"FavIcons", L"Fallback", 0) ? 1 : 0;
    g_fav.proxyMode = Clamp(GetI(L"FavIcons", L"ProxyMode", 2), 0, 2);
    GetS(L"FavIcons", L"Proxy", L"", g_fav.proxy, 260);
    g_fav.timeout = Clamp(GetI(L"FavIcons", L"TimeoutMs", 6000), 1000, 60000);
    g_nbrMan = Clamp(GetI(L"Browsers", L"Count", 0), 0, 16);
    for (int i = 0; i < g_nbrMan; i++) {
        wchar_t kn[16], kp[16];
        _snwprintf(kn, 16, L"Name%d", i + 1); _snwprintf(kp, 16, L"Path%d", i + 1);
        GetS(L"Browsers", kn, L"", g_brMan[i].name, 80);
        GetS(L"Browsers", kp, L"", g_brMan[i].path, 520);
        wchar_t ka[16];
        _snwprintf(ka, 16, L"Args%d", i + 1);
        GetS(L"Browsers", ka, L"", g_brMan[i].args, 260);
    }
    GetS(L"NumButton", L"Font", L"Segoe UI", g_cfg.numFont, 64);
    g_cfg.numBold = GetI(L"NumButton", L"Bold", 1) ? 1 : 0;
    g_cfg.numScale = Clamp(GetI(L"NumButton", L"ScalePercent", 75), 20, 100);
    GetS(L"NumButton", L"TextColor", L"FFFFFF", b, 64);       g_cfg.numFg = ParseColor(b, RGB(255, 255, 255));
    GetS(L"NumButton", L"TextColorHover", L"FFFFFF", b, 64);  g_cfg.numFgH = ParseColor(b, RGB(255, 255, 255));
    GetS(L"NumButton", L"BgColor", L"3399FF", b, 64);         g_cfg.numBg = ParseColor(b, RGB(0x33, 0x99, 0xFF));
    GetS(L"NumButton", L"BgColorHover", L"1166CC", b, 64);    g_cfg.numBgH = ParseColor(b, RGB(0x11, 0x66, 0xCC));
    g_cfg.trayNum = GetI(L"NumTray", L"Enabled", 0) ? 1 : 0;
    GetS(L"NumTray", L"Font", L"Segoe UI", g_cfg.trayFont, 64);
    g_cfg.trayBold = GetI(L"NumTray", L"Bold", 1) ? 1 : 0;
    GetS(L"NumTray", L"TextColor", L"FFFFFF", b, 64);  g_cfg.trayFg = ParseColor(b, RGB(255, 255, 255));
    GetS(L"NumTray", L"BgColor", L"3399FF", b, 64);    g_cfg.trayBg = ParseColor(b, RGB(0x33, 0x99, 0xFF));
    g_cfg.trayByDesk = GetI(L"NumTray", L"ColorByDesktop", 0) ? 1 : 0;
    g_trayInfo.on = GetI(L"TrayInfo", L"Enabled", 1) ? 1 : 0;
    g_trayInfo.delay = Clamp(GetI(L"TrayInfo", L"DelayMs", 400), 0, 5000);
    GetS(L"TrayInfo", L"Font", L"Segoe UI", g_trayInfo.font, 64);
    g_trayInfo.bold = GetI(L"TrayInfo", L"Bold", 1) ? 1 : 0;
    g_trayInfo.size = Clamp(GetI(L"TrayInfo", L"Size", 15), 8, 60);
    GetS(L"TrayInfo", L"TextColor", L"FFFFFF", b, 64);  g_trayInfo.fg = ParseColor(b, RGB(255, 255, 255));
    GetS(L"TrayInfo", L"BgColor", L"202020", b, 64);    g_trayInfo.bg = ParseColor(b, RGB(0x20, 0x20, 0x20));
    g_trayInfo.bgA = Clamp(GetI(L"TrayInfo", L"BgOpacity", 88), 0, 100);
    g_trayInfo.hl = GetI(L"TrayInfo", L"HighlightCurrent", 1) ? 1 : 0;
    GetS(L"TrayInfo", L"HighlightColor", L"2B6CB0", b, 64); g_trayInfo.hlc = ParseColor(b, RGB(0x2B, 0x6C, 0xB0));
    g_trayInfo.titles = GetI(L"TrayInfo", L"ShowWindowTitles", 0) ? 1 : 0;
    GetS(L"TrayInfo", L"HighlightTextColor", L"FFFFFF", b, 64); g_trayInfo.hlFg = ParseColor(b, RGB(255, 255, 255));
    g_trayInfo.nameMode = Clamp(GetI(L"TrayInfo", L"NameMode", 1), 0, 2);
    {
        static const wchar_t *defBg[8] = { L"3399FF", L"2E9E4F", L"F28C28", L"D9435B", L"8E5BD9", L"1FA8A0", L"E05CA8", L"6B7280" };
        for (int i = 0; i < 8; i++) {
            wchar_t kb[16], kf[16];
            _snwprintf(kb, 16, L"Bg%d", i + 1); _snwprintf(kf, 16, L"Fg%d", i + 1);
            GetS(L"NumTray", kb, defBg[i], b, 64);     g_trayBgN[i] = ParseColor(b, RGB(0x33, 0x99, 0xFF));
            GetS(L"NumTray", kf, L"FFFFFF", b, 64);    g_trayFgN[i] = ParseColor(b, RGB(255, 255, 255));
        }
    }

    GetS(L"Click", L"Action", L"@mondesk", g_click.action, 520);
    GetS(L"Click", L"Args", L"", g_click.args, 260);
    g_click.hide = GetI(L"Click", L"Hide", 0) ? 1 : 0;
    GetS(L"DoubleClick", L"Action", L"@taskview", g_dbl.action, 520);
    GetS(L"DoubleClick", L"Args", L"", g_dbl.args, 260);
    g_dbl.hide = GetI(L"DoubleClick", L"Hide", 0) ? 1 : 0;
    GetS(L"MiddleClick", L"Action", L"@none", g_mid.action, 520);
    GetS(L"MiddleClick", L"Args", L"", g_mid.args, 260);
    g_mid.hide = GetI(L"MiddleClick", L"Hide", 0) ? 1 : 0;
    g_cfg.trayDup = GetI(L"Options", L"TrayDupActions", 0) ? 1 : 0;
    GetS(L"TrayClick", L"Action", L"@toggleshow", g_tclick.action, 520);
    GetS(L"TrayClick", L"Args", L"", g_tclick.args, 260);
    g_tclick.hide = GetI(L"TrayClick", L"Hide", 0) ? 1 : 0;
    GetS(L"TrayDoubleClick", L"Action", L"@none", g_tdbl.action, 520);
    GetS(L"TrayDoubleClick", L"Args", L"", g_tdbl.args, 260);
    g_tdbl.hide = GetI(L"TrayDoubleClick", L"Hide", 0) ? 1 : 0;
    GetS(L"TrayMiddleClick", L"Action", L"@none", g_tmid.action, 520);
    GetS(L"TrayMiddleClick", L"Args", L"", g_tmid.args, 260);
    g_tmid.hide = GetI(L"TrayMiddleClick", L"Hide", 0) ? 1 : 0;

    if (GetI(L"Button", L"Version", 1) < 2) { /* миграция с v1: "@desktop" теперь значит "все мониторы" */
        if (!wcscmp(g_click.action, L"@desktop")) cp(g_click.action, WSZ(g_click.action), L"@mondesk");
        PutI(L"Button", L"Version", 2);
        SaveActs();
    }

    LoadList(L"Exclude", g_excl, &g_nexcl, NULL, 0);
    LoadList(L"Remote", g_remote, &g_nremote, remDefs, (int)WSZ(remDefs));
    g_lastFg = NULL;

    if (LoadSections()) {
        SaveSections();
        WritePrivateProfileStringW(L"Menu", NULL, NULL, g_ini); /* старый формат больше не нужен */
    }
}

static void SaveCfg(void) {
    wchar_t b[32];
    PutI(L"Button", L"Version", 2);
    PutI(L"Button", L"Size", g_cfg.size);
    PutI(L"Button", L"Opacity", g_cfg.opacity);
    PutI(L"Button", L"HoverOpacity", g_cfg.hover);
    PutI(L"Button", L"Shape", g_cfg.shape);
    _snwprintf(b, 32, L"%02X%02X%02X", GetRValue(g_cfg.color), GetGValue(g_cfg.color), GetBValue(g_cfg.color));
    b[31] = 0;
    PutS(L"Button", L"Color", b);
    PutS(L"Button", L"Icon", g_cfg.icon);
    PutI(L"Options", L"LocalKeys", g_cfg.localKeys);
    PutI(L"Options", L"PinTopmost", g_cfg.pinTop);
    PutI(L"Options", L"PinAllDesktops", g_cfg.pinAll);
    PutI(L"Options", L"KeepTopmost", g_cfg.keepTop);
    PutI(L"Options", L"RaisePinned", g_cfg.raisePinned);
    PutI(L"Options", L"Debug", g_debug);
    PutI(L"Options", L"ShowButtons", g_cfg.show);
    PutS(L"Options", L"TextEditor", g_cfg.editor);
    PutI(L"Options", L"MenuMiddleClick", g_cfg.midItem);
    PutI(L"Button", L"Content", g_cfg.content);
    PutS(L"Bookmarks", L"DefaultBrowser", g_cfg.bookBrowser);
    PutS(L"Search", L"Hotkey", g_hotkey);
    PutI(L"FavIcons", L"Auto", g_fav.on);
    PutI(L"FavIcons", L"Fallback", g_fav.fallback);
    PutI(L"FavIcons", L"ProxyMode", g_fav.proxyMode);
    PutS(L"FavIcons", L"Proxy", g_fav.proxy);
    PutI(L"FavIcons", L"TimeoutMs", g_fav.timeout);
    PutI(L"Browsers", L"Count", g_nbrMan);
    for (int i = 0; i < g_nbrMan; i++) {
        wchar_t kn[16], kp[16];
        _snwprintf(kn, 16, L"Name%d", i + 1); _snwprintf(kp, 16, L"Path%d", i + 1);
        PutS(L"Browsers", kn, g_brMan[i].name);
        PutS(L"Browsers", kp, g_brMan[i].path);
        wchar_t ka[16];
        _snwprintf(ka, 16, L"Args%d", i + 1);
        PutS(L"Browsers", ka, g_brMan[i].args);
    }
    PutS(L"NumButton", L"Font", g_cfg.numFont);
    PutI(L"NumButton", L"Bold", g_cfg.numBold);
    PutI(L"NumButton", L"ScalePercent", g_cfg.numScale);
    PutI(L"NumTray", L"Enabled", g_cfg.trayNum);
    PutS(L"NumTray", L"Font", g_cfg.trayFont);
    PutI(L"NumTray", L"Bold", g_cfg.trayBold);
#define PUTCOL(sec, key, c) do { _snwprintf(b, 32, L"%02X%02X%02X", GetRValue(c), GetGValue(c), GetBValue(c)); b[31] = 0; PutS(sec, key, b); } while (0)
    PUTCOL(L"NumButton", L"TextColor", g_cfg.numFg);
    PUTCOL(L"NumButton", L"TextColorHover", g_cfg.numFgH);
    PUTCOL(L"NumButton", L"BgColor", g_cfg.numBg);
    PUTCOL(L"NumButton", L"BgColorHover", g_cfg.numBgH);
    PUTCOL(L"NumTray", L"TextColor", g_cfg.trayFg);
    PUTCOL(L"NumTray", L"BgColor", g_cfg.trayBg);
    PutI(L"NumTray", L"ColorByDesktop", g_cfg.trayByDesk);
    PutI(L"TrayInfo", L"Enabled", g_trayInfo.on);
    PutI(L"TrayInfo", L"DelayMs", g_trayInfo.delay);
    PutS(L"TrayInfo", L"Font", g_trayInfo.font);
    PutI(L"TrayInfo", L"Bold", g_trayInfo.bold);
    PutI(L"TrayInfo", L"Size", g_trayInfo.size);
    PUTCOL(L"TrayInfo", L"TextColor", g_trayInfo.fg);
    PUTCOL(L"TrayInfo", L"BgColor", g_trayInfo.bg);
    PutI(L"TrayInfo", L"BgOpacity", g_trayInfo.bgA);
    PutI(L"TrayInfo", L"HighlightCurrent", g_trayInfo.hl);
    PUTCOL(L"TrayInfo", L"HighlightColor", g_trayInfo.hlc);
    PutI(L"TrayInfo", L"ShowWindowTitles", g_trayInfo.titles);
    PUTCOL(L"TrayInfo", L"HighlightTextColor", g_trayInfo.hlFg);
    PutI(L"TrayInfo", L"NameMode", g_trayInfo.nameMode);
    for (int i = 0; i < 8; i++) {
        wchar_t kb[16], kf[16];
        _snwprintf(kb, 16, L"Bg%d", i + 1); _snwprintf(kf, 16, L"Fg%d", i + 1);
        PUTCOL(L"NumTray", kb, g_trayBgN[i]);
        PUTCOL(L"NumTray", kf, g_trayFgN[i]);
    }
#undef PUTCOL
    PutI(L"DeskOverlay", L"Show", g_ov.show);
    PutI(L"DeskOverlay", L"ShowName", g_ov.showName);
    PutI(L"DeskOverlay", L"NameSize", g_ov.capSize);
    PutI(L"DeskOverlay", L"NamePosition", g_ov.capPos);
    PutS(L"DeskNames", L"List", g_deskNames);
    PutS(L"DeskOverlay", L"Font", g_ov.font);
    PutI(L"DeskOverlay", L"Size", g_ov.size);
    PutI(L"DeskOverlay", L"Bold", g_ov.bold);
    PutI(L"DeskOverlay", L"Opacity", g_ov.opacity);
    PutI(L"DeskOverlay", L"Position", g_ov.pos);
    PutI(L"DeskOverlay", L"DurationMs", g_ov.dur);
    PutI(L"DeskOverlay", L"OutlineWidth", g_ov.outw);
    _snwprintf(b, 32, L"%02X%02X%02X", GetRValue(g_ov.col), GetGValue(g_ov.col), GetBValue(g_ov.col)); b[31] = 0;
    PutS(L"DeskOverlay", L"Color", b);
    _snwprintf(b, 32, L"%02X%02X%02X", GetRValue(g_ov.outc), GetGValue(g_ov.outc), GetBValue(g_ov.outc)); b[31] = 0;
    PutS(L"DeskOverlay", L"OutlineColor", b);
}
/* ---------- настройки мониторов ---------- */
static void MonKey(const wchar_t *dev, wchar_t *out) {
    const wchar_t *p = dev;
    while (*p == L'\\' || *p == L'.') p++;
    _snwprintf(out, 48, L"Mon.%ls", p);
    out[47] = 0;
}
static void MonLoad(MonBtn *b) {
    b->enabled = GetI(b->key, L"Enabled", 1) ? 1 : 0;
    b->corner = GetI(b->key, L"Corner", b->primary ? 0 : 1) & 3;
    b->dx = Clamp(GetI(b->key, L"DX", 0), 0, 5000);
    b->dy = Clamp(GetI(b->key, L"DY", 0), 0, 5000);
}
static void MonSave(MonBtn *b) {
    PutI(b->key, L"Enabled", b->enabled);
    PutI(b->key, L"Corner", b->corner);
    PutI(b->key, L"DX", b->dx);
    PutI(b->key, L"DY", b->dy);
}
static void SaveAll(void) {
    SaveCfg();
    SaveActs();
    SaveSections();
    SaveList(L"Exclude", g_excl, g_nexcl);
    SaveList(L"Remote", g_remote, g_nremote);
    for (int i = 0; i < g_nmb; i++) MonSave(g_mb[i]);
}

/* ---------- автозапуск ---------- */
#define RUNKEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
static int AutoGet(void) {
    HKEY k;
    int r = 0;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUNKEY, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        r = RegQueryValueExW(k, APPNAME, NULL, NULL, NULL, NULL) == ERROR_SUCCESS;
        RegCloseKey(k);
    }
    return r;
}
static void AutoSet(int on) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUNKEY, 0, KEY_WRITE, &k) != ERROR_SUCCESS) return;
    if (on) {
        wchar_t exe[MAX_PATH], v[MAX_PATH + 4];
        GetModuleFileNameW(NULL, exe, MAX_PATH);
        _snwprintf(v, MAX_PATH + 4, L"\"%ls\"", exe);
        v[MAX_PATH + 3] = 0;
        RegSetValueExW(k, APPNAME, 0, REG_SZ, (BYTE *)v, (DWORD)((wcslen(v) + 1) * sizeof(wchar_t)));
    } else RegDeleteValueW(k, APPNAME);
    RegCloseKey(k);
}

/* ---------- окна, процессы ---------- */
static int IsOurs(HWND w) {
    DWORD pid = 0;
    if (!w) return 0;
    GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}
static void ExeOf(HWND w, wchar_t *out, int n) {
    out[0] = 0;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (h) {
        wchar_t p[MAX_PATH];
        DWORD sz = MAX_PATH;
        if (QueryFullProcessImageNameW(h, 0, p, &sz)) {
            wchar_t *s = wcsrchr(p, L'\\');
            cp(out, (size_t)n, s ? s + 1 : p);
        }
        CloseHandle(h);
    }
}
static int InList(wchar_t (*arr)[64], int n, const wchar_t *exe) {
    if (!exe[0]) return 0;
    for (int i = 0; i < n; i++) if (!_wcsicmp(arr[i], exe)) return 1;
    return 0;
}
static int BadClass(HWND w) {
    wchar_t c[64];
    GetClassNameW(w, c, 64);
    return !wcscmp(c, L"Shell_TrayWnd") || !wcscmp(c, L"Shell_SecondaryTrayWnd") || !wcscmp(c, L"Progman") || !wcscmp(c, L"WorkerW");
}
static void DescWin(HWND w, wchar_t *out, int n) {
    wchar_t cls[64] = L"", title[48] = L"", exe[MAX_PATH] = L"";
    GetClassNameW(w, cls, 64);
    GetWindowTextW(w, title, 48);
    ExeOf(w, exe, MAX_PATH);
    DWORD cl = 0;
    DwmGetWindowAttribute(w, 13 /* DWMWA_CLOAKED */, &cl, sizeof cl);
    _snwprintf(out, (size_t)n, L"hwnd=%p exe=%ls class=%ls cloaked=%lu title=\"%ls\"", (void *)w, exe, cls, (unsigned long)cl, title);
    out[n - 1] = 0;
}

/* IVirtualDesktopManager (документированный): принадлежит ли окно текущему виртуальному рабочему столу */
static const GUID G_ClsidVDM = { 0xAA509086, 0x5CA9, 0x4C25, { 0x8F, 0x95, 0x58, 0x9D, 0x3C, 0x07, 0xB4, 0x8A } };
static const GUID G_IidVDM   = { 0xA5CD92FF, 0x29BE, 0x454C, { 0x8D, 0x04, 0xD8, 0x28, 0x79, 0xFB, 0x3F, 0x1B } };
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QI)(void *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG (STDMETHODCALLTYPE *Release)(void *);
    HRESULT (STDMETHODCALLTYPE *IsWindowOnCurrentVirtualDesktop)(void *, HWND, BOOL *);
    HRESULT (STDMETHODCALLTYPE *GetWindowDesktopId)(void *, HWND, GUID *);
    void *MoveWindowToDesktop;
} VDMVtbl;
typedef struct { VDMVtbl *v; } VDM;
static VDM *g_vdm;
static HRESULT g_vdmHr;
static HWND g_pinned[32];
static int g_npinned, g_haveDesk;
static GUID g_lastDesk;
static int OnCurDesk(HWND w) {
    BOOL on = TRUE;
    if (!g_vdm) return 1;
    if (FAILED(g_vdm->v->IsWindowOnCurrentVirtualDesktop(g_vdm, w, &on))) return 1;
    return on ? 1 : 0;
}

/* закреплённые нами окна: поднимаем наверх после смены виртуального стола */
static void PinnedAdd(HWND w) {
    for (int i = 0; i < g_npinned; i++) if (g_pinned[i] == w) return;
    if (g_npinned < 32) g_pinned[g_npinned++] = w;
}
static void PinnedRemove(HWND w) {
    for (int i = 0; i < g_npinned; i++)
        if (g_pinned[i] == w) { g_pinned[i] = g_pinned[--g_npinned]; return; }
}
/* сколько видимых обычных окон лежит выше w и пересекается с ним (по z-порядку) */
static int CountAbove(HWND w) {
    RECT r;
    if (!GetWindowRect(w, &r)) return -1;
    int n = 0;
    for (HWND h = GetWindow(w, GW_HWNDPREV); h; h = GetWindow(h, GW_HWNDPREV)) {
        if (!IsWindowVisible(h) || IsIconic(h)) continue;
        LONG ex = GetWindowLongW(h, GWL_EXSTYLE);
        if (ex & (WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) continue;
        if (IsOurs(h) || BadClass(h)) continue;
        DWORD cl = 0;
        DwmGetWindowAttribute(h, 13 /* DWMWA_CLOAKED */, &cl, sizeof cl);
        if (cl) continue;
        RECT hr, x;
        if (!GetWindowRect(h, &hr)) continue;
        if (IntersectRect(&x, &r, &hr)) n++;
    }
    return n;
}
/* поднять окно без активации; результат проверяется по z-порядку */
static void RaiseWin(HWND w) {
    const UINT f = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
    if (GetWindowLongW(w, GWL_EXSTYLE) & WS_EX_TOPMOST) return; /* уже "поверх всех" */
    int before = CountAbove(w);
    if (before <= 0) return;
    BOOL ok1 = SetWindowPos(w, HWND_TOP, 0, 0, 0, 0, f);
    DWORD e1 = ok1 ? 0 : GetLastError();
    int a1 = CountAbove(w);
    if (a1 > 0) { /* HWND_TOP не помог: кратко делаем "поверх всех" и сразу возвращаем */
        BOOL ok2 = SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, f);
        DWORD e2 = ok2 ? 0 : GetLastError();
        BOOL ok3 = SetWindowPos(w, HWND_NOTOPMOST, 0, 0, 0, 0, f);
        DWORD e3 = ok3 ? 0 : GetLastError();
        int a2 = CountAbove(w);
        Log(L"  raise hwnd=%p: выше было %d; HWND_TOP ok=%d err=%lu -> выше %d; TOPMOST ok=%d err=%lu, NOTOPMOST ok=%d err=%lu -> выше %d",
            (void *)w, before, (int)ok1, (unsigned long)e1, a1, (int)ok2, (unsigned long)e2, (int)ok3, (unsigned long)e3, a2);
    } else Log(L"  raise hwnd=%p: выше было %d; HWND_TOP ok=%d -> выше %d", (void *)w, before, (int)ok1, a1);
}
static void RaisePinned(void) {
    for (int i = g_npinned - 1; i >= 0; i--) {
        HWND w = g_pinned[i];
        if (!IsWindow(w)) { g_pinned[i] = g_pinned[--g_npinned]; continue; }
        if (IsIconic(w)) continue;
        RaiseWin(w);
    }
}
static int g_raiseTicks, g_haveReg;
static GUID g_regDesk;
/* номер текущего виртуального стола из реестра (обновляется проводником при переключении) */
static int ReadCurDesk(GUID *g) {
    DWORD sid = 0;
    wchar_t path[260];
    ProcessIdToSessionId(GetCurrentProcessId(), &sid);
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 0) _snwprintf(path, 260, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\SessionInfo\\%lu\\VirtualDesktops", (unsigned long)sid);
        else cp(path, 260, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VirtualDesktops");
        path[259] = 0;
        HKEY k;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_READ, &k) == ERROR_SUCCESS) {
            BYTE b[16];
            DWORD sz = 16;
            LONG r = RegQueryValueExW(k, L"CurrentVirtualDesktop", NULL, NULL, b, &sz);
            RegCloseKey(k);
            if (r == ERROR_SUCCESS && sz == 16) { memcpy(g, b, 16); return pass + 1; }
        }
    }
    return 0;
}

/* ---------- переключение виртуальных столов по кругу + оверлей с номером ---------- */
static int DeskName(int num, wchar_t *out, int n) { /* своё название стола №num; 0 если не задано */
    const wchar_t *p = g_deskNames;
    int i = 1;
    out[0] = 0;
    while (i < num) { p = wcschr(p, L';'); if (!p) return 0; p++; i++; }
    const wchar_t *e = wcschr(p, L';');
    int len = e ? (int)(e - p) : (int)wcslen(p);
    if (len >= n) len = n - 1;
    memcpy(out, p, (size_t)len * sizeof(wchar_t));
    out[len] = 0;
    Trim(out);
    return out[0] != 0;
}
static void LocalizeFocus(MonBtn *b);
static void DeskNumChanged(void);
static int g_ovTick, g_ovNum;
static wchar_t g_ovCap[128];
static HWND g_ovCapWnd;
static HWND g_ovWnd;
static struct { const BYTE *ids; int n, votes[64]; } g_dv;
static BOOL CALLBACK DeskVoteEnum(HWND h, LPARAM l) { /* каждое обычное окно на текущем столе «голосует» за свой стол */
    (void)l;
    if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
    LONG ex = GetWindowLongW(h, GWL_EXSTYLE);
    if ((ex & WS_EX_TOOLWINDOW) && !(ex & WS_EX_APPWINDOW)) return TRUE;
    if (IsOurs(h) || BadClass(h)) return TRUE;
    wchar_t cls[80];
    GetClassNameW(h, cls, 80);
    if (!wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW") || !wcscmp(cls, L"Shell_TrayWnd") || !wcscmp(cls, L"Shell_SecondaryTrayWnd") || !wcscmp(cls, L"Windows.UI.Core.CoreWindow")) return TRUE;
    if (GetWindowTextLengthW(h) == 0) return TRUE;
    DWORD ck = 0;
    DwmGetWindowAttribute(h, 14 /* DWMWA_CLOAKED */, &ck, sizeof ck);
    if (ck || !g_vdm) return TRUE;
    BOOL on = FALSE;
    GUID id;
    if (FAILED(g_vdm->v->IsWindowOnCurrentVirtualDesktop(g_vdm, h, &on)) || !on) return TRUE;
    if (FAILED(g_vdm->v->GetWindowDesktopId(g_vdm, h, &id))) return TRUE;
    for (int i = 0; i < g_dv.n; i++) if (!memcmp(g_dv.ids + i * 16, &id, 16)) { g_dv.votes[i]++; break; }
    return TRUE;
}
static int DeskIdxByWindows(const BYTE *ids, int n) { /* текущий стол по окнам: в реестре его нет, пока стол реально не переключали */
    int best = -1, mx = 0;
    memset(&g_dv, 0, sizeof g_dv);
    g_dv.ids = ids;
    g_dv.n = n > 64 ? 64 : n;
    EnumWindows(DeskVoteEnum, 0);
    for (int i = 0; i < g_dv.n; i++) if (g_dv.votes[i] > mx) { mx = g_dv.votes[i]; best = i; }
    return best;
}
static int ReadCurDeskSession(GUID *g) { /* только запись этой сессии: она появляется после первого переключения стола */
    DWORD sid = 0;
    wchar_t path[260];
    ProcessIdToSessionId(GetCurrentProcessId(), &sid);
    _snwprintf(path, 260, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\SessionInfo\\%lu\\VirtualDesktops", (unsigned long)sid);
    path[259] = 0;
    HKEY k;
    int ok = 0;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        BYTE b[16];
        DWORD sz = 16;
        if (RegQueryValueExW(k, L"CurrentVirtualDesktop", NULL, NULL, b, &sz) == ERROR_SUCCESS && sz == 16) { memcpy(g, b, 16); ok = 1; }
        RegCloseKey(k);
    }
    return ok;
}
static int DeskInfo(int *idx) { /* число столов и индекс текущего (из реестра); idx=-1 если не определён */
    BYTE ids[16 * 64];
    int n = 0;
    *idx = -1;
    for (int pass = 0; pass < 2 && !n; pass++) {
        wchar_t path[260];
        DWORD sid = 0;
        ProcessIdToSessionId(GetCurrentProcessId(), &sid);
        if (pass == 0) cp(path, 260, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VirtualDesktops");
        else _snwprintf(path, 260, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\SessionInfo\\%lu\\VirtualDesktops", (unsigned long)sid);
        path[259] = 0;
        HKEY k;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_READ, &k) == ERROR_SUCCESS) {
            DWORD sz = sizeof ids;
            if (RegQueryValueExW(k, L"VirtualDesktopIDs", NULL, NULL, ids, &sz) == ERROR_SUCCESS && sz >= 16) n = (int)(sz / 16);
            RegCloseKey(k);
        }
    }
    if (n < 1) return 0;
    GUID cur;
    if (ReadCurDeskSession(&cur)) {
        for (int i = 0; i < n; i++) if (!memcmp(ids + i * 16, &cur, 16)) { *idx = i; break; }
        if (*idx < 0) { int w = DeskIdxByWindows(ids, n); if (w >= 0) *idx = w; } /* записанного стола нет в списке — смотрим по окнам */
    } else *idx = 0; /* в этой сессии стол ещё не переключали, а сессия всегда начинается с первого стола */
    return n;
}
static LRESULT CALLBACK OvProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_TIMER: KillTimer(h, 1); ShowWindow(h, SW_HIDE); return 0;
    case WM_NCHITTEST: return HTTRANSPARENT;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT rc;
        GetClientRect(h, &rc);
        COLORREF key = RGB(255, 0, 254);
        HBRUSH kb = CreateSolidBrush(key);
        FillRect(dc, &rc, kb);
        DeleteObject(kb);
        int cap = (int)GetWindowLongPtrW(h, GWLP_USERDATA); /* 1 = окно с названием стола */
        wchar_t t[128];
        if (cap) cp(t, 128, g_ovCap); else { _snwprintf(t, 16, L"%d", g_ovNum); t[15] = 0; }
        HFONT f = CreateFontW(-S(cap ? g_ov.capSize : g_ov.size), 0, 0, 0, g_ov.bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, g_ov.font);
        HFONT of = (HFONT)SelectObject(dc, f);
        SetBkMode(dc, TRANSPARENT);
        int pad = S(g_ov.outw) + S(6);
        if (g_ov.outw > 0) {
            LOGBRUSH lb;
            lb.lbStyle = BS_SOLID; lb.lbColor = g_ov.outc; lb.lbHatch = 0;
            HPEN pen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_JOIN_ROUND | PS_ENDCAP_ROUND, S(g_ov.outw) * 2, &lb, 0, NULL);
            HPEN op = (HPEN)SelectObject(dc, pen);
            BeginPath(dc); TextOutW(dc, pad, pad, t, (int)wcslen(t)); EndPath(dc);
            StrokePath(dc);
            SelectObject(dc, op);
            DeleteObject(pen);
        }
        HBRUSH fb = CreateSolidBrush(g_ov.col);
        HBRUSH ob = (HBRUSH)SelectObject(dc, fb);
        BeginPath(dc); TextOutW(dc, pad, pad, t, (int)wcslen(t)); EndPath(dc);
        FillPath(dc);
        SelectObject(dc, ob);
        DeleteObject(fb);
        SelectObject(dc, of);
        DeleteObject(f);
        EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}
static void ShowDeskOverlay(int num) { /* num <= 0: показать номер текущего стола */
    if (num <= 0) {
        int idx;
        if (DeskInfo(&idx) < 1 || idx < 0) return;
        num = idx + 1;
    }
    g_ovNum = num;
    if (!g_ovWnd) {
        g_ovWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, L"CBOverlay", L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, g_hinst, NULL);
        if (!g_ovWnd) return;
    }
    wchar_t t[16];
    _snwprintf(t, 16, L"%d", num);
    t[15] = 0;
    HDC dc = GetDC(NULL);
    HFONT f = CreateFontW(-S(g_ov.size), 0, 0, 0, g_ov.bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, g_ov.font);
    HFONT of = (HFONT)SelectObject(dc, f);
    SIZE sz;
    TEXTMETRICW tmN;
    GetTextMetricsW(dc, &tmN);
    GetTextExtentPoint32W(dc, t, (int)wcslen(t), &sz);
    SelectObject(dc, of);
    DeleteObject(f);
    ReleaseDC(NULL, dc);
    int pad = S(g_ov.outw) + S(6);
    int w = sz.cx + 2 * pad, h = sz.cy + 2 * pad;
    POINT pt;
    GetCursorPos(&pt);
    MONITORINFO mi;
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi);
    RECT r = mi.rcMonitor;
    int mx = (r.right - r.left) / 30, my = (r.bottom - r.top) / 30;
    int col = g_ov.pos % 3, row = g_ov.pos / 3;
    int x = col == 0 ? r.left + mx : (col == 1 ? (r.left + r.right - w) / 2 : r.right - w - mx);
    int y = row == 0 ? r.top + my : (row == 1 ? (r.top + r.bottom - h) / 2 : r.bottom - h - my);
    SetLayeredWindowAttributes(g_ovWnd, RGB(255, 0, 254), (BYTE)(g_ov.opacity * 255 / 100), LWA_COLORKEY | LWA_ALPHA);
    SetWindowPos(g_ovWnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(g_ovWnd, NULL, TRUE);
    UpdateWindow(g_ovWnd);
    SetTimer(g_ovWnd, 1, (UINT)g_ov.dur, NULL);
    wchar_t nm[64];
    if (g_ov.showName && DeskName(num, nm, 64)) { /* надпись с названием: свой размер шрифта и положение */
        cp(g_ovCap, 128, nm);
        if (!g_ovCapWnd) {
            g_ovCapWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, L"CBOverlay", L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, g_hinst, NULL);
            if (g_ovCapWnd) SetWindowLongPtrW(g_ovCapWnd, GWLP_USERDATA, 1);
        }
        if (g_ovCapWnd) {
            HDC dc2 = GetDC(NULL);
            HFONT f2 = CreateFontW(-S(g_ov.capSize), 0, 0, 0, g_ov.bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, g_ov.font);
            HFONT of2 = (HFONT)SelectObject(dc2, f2);
            SIZE sz2;
            TEXTMETRICW tmC;
            GetTextMetricsW(dc2, &tmC);
            GetTextExtentPoint32W(dc2, nm, (int)wcslen(nm), &sz2);
            SelectObject(dc2, of2);
            DeleteObject(f2);
            ReleaseDC(NULL, dc2);
            int cw2 = sz2.cx + 2 * pad, ch2 = sz2.cy + 2 * pad;
            if (cw2 > r.right - r.left) cw2 = r.right - r.left;
            int cx2, cy2;
            if (g_ov.capPos <= 1) { /* вплотную к цифре: считаем по видимым границам глифов, а не по краям окон */
                int gap = S(4);
                int capHN = (tmN.tmHeight - tmN.tmInternalLeading) * 72 / 100; /* высота цифр */
                int capHC = (tmC.tmHeight - tmC.tmInternalLeading) * 72 / 100; /* высота заглавных у надписи */
                cx2 = x + w / 2 - cw2 / 2;
                if (g_ov.capPos == 0) cy2 = y + tmN.tmAscent + gap - (tmC.tmAscent - capHC);
                else cy2 = y + tmN.tmAscent - capHN - gap - tmC.tmAscent;
            }
            else {
                int gp = g_ov.capPos - 2, gc = gp % 3, gr = gp / 3;
                cx2 = gc == 0 ? r.left + mx : (gc == 1 ? (r.left + r.right - cw2) / 2 : r.right - cw2 - mx);
                cy2 = gr == 0 ? r.top + my : (gr == 1 ? (r.top + r.bottom - ch2) / 2 : r.bottom - ch2 - my);
            }
            if (cx2 + cw2 > r.right) cx2 = r.right - cw2;
            if (cx2 < r.left) cx2 = r.left;
            if (cy2 + ch2 > r.bottom) cy2 = r.bottom - ch2;
            if (cy2 < r.top) cy2 = r.top;
            SetLayeredWindowAttributes(g_ovCapWnd, RGB(255, 0, 254), (BYTE)(g_ov.opacity * 255 / 100), LWA_COLORKEY | LWA_ALPHA);
            SetWindowPos(g_ovCapWnd, HWND_TOPMOST, cx2, cy2, cw2, ch2, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            InvalidateRect(g_ovCapWnd, NULL, TRUE);
            UpdateWindow(g_ovCapWnd);
            SetTimer(g_ovCapWnd, 1, (UINT)g_ov.dur, NULL);
        }
    } else if (g_ovCapWnd) ShowWindow(g_ovCapWnd, SW_HIDE);
}
/* Ctrl+Win+стрелка как nircmd sendkeypress: keybd_event, скан-коды, короткие паузы */
static void DeskKeys(WORD vk, int cnt) {
    #define KE(k, ext, up) keybd_event((BYTE)(k), (BYTE)MapVirtualKeyW((k), MAPVK_VK_TO_VSC), (DWORD)((ext ? KEYEVENTF_EXTENDEDKEY : 0) | ((up) ? KEYEVENTF_KEYUP : 0)), 0)
    for (int i = 0; i < cnt; i++) {
        KE(VK_CONTROL, 0, 0); Sleep(15);
        KE(VK_LWIN, 1, 0); Sleep(15);
        KE(vk, 1, 0); Sleep(15);
        KE(vk, 1, 1); Sleep(15);
        KE(VK_LWIN, 1, 1); Sleep(15);
        KE(VK_CONTROL, 0, 1);
        if (i + 1 < cnt) Sleep(120);
    }
    #undef KE
}
static void DeskNext(MonBtn *b) { /* следующий стол; с последнего возвращаемся на первый */
    int idx, n = DeskInfo(&idx);
    if (n < 2) { Log(L"@nextdesk: столов меньше двух (n=%d)", n); if (g_ov.show) ShowDeskOverlay(1); return; }
    int wrap = (idx >= 0 && idx == n - 1); /* последний стол: возвращаемся на первый шагами влево */
    int cnt = wrap ? n - 1 : 1;
    WORD vk = wrap ? VK_LEFT : VK_RIGHT;
    LocalizeFocus(b);
    DeskKeys(vk, cnt);
    Log(L"@nextdesk: стол %d из %d, шагов %ls x%d", idx + 1, n, vk == VK_RIGHT ? L"вправо" : L"влево", cnt);
}
static void CheckDesktopSwitch(void) {
    if (g_inMenu || g_modal) return;
    if (g_ovTick > 0 && --g_ovTick == 0 && g_ov.show) ShowDeskOverlay(0);
    if (g_deskNum <= 0) DeskNumChanged(); /* номер ещё не определён (например, при автозагрузке реестр был не готов) — пробуем снова */
    GUID cur;
    int src = ReadCurDesk(&cur);
    if (src) {
        if (!g_haveReg) { g_regDesk = cur; g_haveReg = 1; Log(L"текущий виртуальный стол определён по реестру (источник %d)", src); DeskNumChanged(); }
        else if (memcmp(&cur, &g_regDesk, sizeof cur)) {
            g_regDesk = cur;
            Log(L"смена виртуального стола (реестр)");
            if (g_debug) { HWND fg = GetForegroundWindow(); wchar_t dd[700]; if (fg) { DescWin(fg, dd, 700); Log(L"  активное окно сейчас: %ls", dd); } }
            g_raiseTicks = 5;
            g_ovTick = 1;
            DeskNumChanged();
        }
    } else if (g_vdm && g_npinned) { /* запасной способ: по активному окну */
        HWND fg = GetForegroundWindow();
        if (fg && !IsOurs(fg) && !BadClass(fg)) {
            int mine = 0;
            for (int i = 0; i < g_npinned; i++) if (g_pinned[i] == fg) mine = 1;
            GUID id;
            if (!mine && SUCCEEDED(g_vdm->v->GetWindowDesktopId(g_vdm, fg, &id))) {
                if (!g_haveDesk) { g_lastDesk = id; g_haveDesk = 1; }
                else if (memcmp(&id, &g_lastDesk, sizeof id)) { g_lastDesk = id; Log(L"смена виртуального стола (по активному окну)"); g_raiseTicks = 5; }
            }
        }
    }
    if (g_raiseTicks > 0) {
        g_raiseTicks--;
        if (g_npinned && g_cfg.raisePinned) RaisePinned();
    }
}

static HWND FgTarget(void) { /* активное окно "до нас" */
    HWND f = GetForegroundWindow();
    if (!f || IsOurs(f)) f = g_prevFg;
    return f;
}

/* свернуть окна только на одном мониторе */
static BOOL Candidate(HWND w) {
    if (!IsWindowVisible(w) || IsIconic(w)) return FALSE;
    LONG st = GetWindowLongW(w, GWL_STYLE), ex = GetWindowLongW(w, GWL_EXSTYLE);
    if (!(st & WS_MINIMIZEBOX)) return FALSE;
    if (ex & WS_EX_TOOLWINDOW) return FALSE;
    if ((ex & WS_EX_TOPMOST) && g_cfg.keepTop) return FALSE; /* по настройке: окна "поверх всех" не трогаем */
    if (GetWindow(w, GW_OWNER) && !(ex & WS_EX_APPWINDOW)) return FALSE;
    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(w, 13 /* DWMWA_CLOAKED */, &cloaked, sizeof cloaked)) && cloaked) return FALSE; /* другой рабочий стол */
    if (IsOurs(w) || BadClass(w)) return FALSE;
    if (!OnCurDesk(w)) return FALSE; /* окно другого рабочего стола */
    return TRUE;
}
typedef struct { HMONITOR mon; HWND *out; int n, max; } EW;
static BOOL CALLBACK EnumMin(HWND w, LPARAM l) {
    EW *e = (EW *)l;
    if (e->n >= e->max) return FALSE;
    if (!Candidate(w)) return TRUE;
    if (MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST) != e->mon) return TRUE;
    e->out[e->n++] = w;
    return TRUE;
}
static void RestoreWin(HWND w, int wasMax) {
    ShowWindow(w, SW_SHOWNOACTIVATE); /* без активации: не вызывает переключение рабочего стола */
    if (IsIconic(w)) ShowWindow(w, SW_RESTORE);
    if (wasMax && !IsZoomed(w)) ShowWindow(w, SW_SHOWMAXIMIZED);
}
static void MonDeskToggle(MonBtn *b) {
    wchar_t d[700];
    if (!b) return;
    if (b->nsaved) {
        int any = 0;
        Log(L"[%ls] восстановление, запомнено окон: %d", b->dev, b->nsaved);
        for (int i = b->nsaved - 1; i >= 0; i--) {
            HWND w = b->saved[i];
            if (!IsWindow(w) || !IsIconic(w)) continue;
            int on = OnCurDesk(w);
            if (g_debug) { DescWin(w, d, 700); Log(L"  restore onCurrentDesktop=%d %ls", on, d); }
            if (!on) continue;
            RestoreWin(w, b->savedMax[i]);
            any = 1;
        }
        b->nsaved = 0;
        if (any) return;
    }
    EW e = { b->mon, b->saved, 0, 128 };
    EnumWindows(EnumMin, (LPARAM)&e);
    b->nsaved = e.n;
    Log(L"[%ls] сворачивание, окон: %d", b->dev, e.n);
    for (int i = 0; i < e.n; i++) {
        b->savedMax[i] = IsZoomed(b->saved[i]) ? 1 : 0;
        if (g_debug) { DescWin(b->saved[i], d, 700); Log(L"  minimize max=%d %ls", b->savedMax[i], d); }
        ShowWindow(b->saved[i], SW_SHOWMINNOACTIVE);
    }
}

/* оболочка Windows через COM: работает локально и не зависит от того, куда идут клавиши */
static void ShellCall(const wchar_t *method) {
    CLSID clsid;
    IDispatch *d = NULL;
    if (FAILED(CLSIDFromProgID(L"Shell.Application", &clsid))) return;
    if (FAILED(CoCreateInstance(&clsid, NULL, CLSCTX_ALL, &IID_IDispatch, (void **)&d)) || !d) return;
    DISPID id;
    LPOLESTR n = (LPOLESTR)method;
    if (SUCCEEDED(d->lpVtbl->GetIDsOfNames(d, &IID_NULL, &n, 1, LOCALE_USER_DEFAULT, &id))) {
        DISPPARAMS dp;
        memset(&dp, 0, sizeof dp);
        d->lpVtbl->Invoke(d, id, &IID_NULL, LOCALE_USER_DEFAULT, DISPATCH_METHOD, &dp, NULL, NULL, NULL);
    }
    d->lpVtbl->Release(d);
}

/* клавиши: если активен RDP/VNC - сначала забрать фокус на локальную сторону */
static void LocalizeFocus(MonBtn *b) {
    if (!g_cfg.localKeys) return;
    HWND fg = GetForegroundWindow();
    if (!fg || IsOurs(fg)) return;
    wchar_t exe[MAX_PATH];
    ExeOf(fg, exe, MAX_PATH);
    if (!InList(g_remote, g_nremote, exe)) return;
    HWND me = b ? b->hwnd : NULL;
    if (me) SetForegroundWindow(me);
    if (!me || GetForegroundWindow() != me) {
        HWND tr = FindWindowW(L"Shell_TrayWnd", NULL);
        if (tr) SetForegroundWindow(tr);
    }
    Sleep(60);
}
static void SendWinKey(WORD vk, MonBtn *b) {
    LocalizeFocus(b);
    INPUT in[4];
    ZeroMemory(in, sizeof in);
    in[0].type = INPUT_KEYBOARD; in[0].ki.wVk = VK_LWIN;
    in[1].type = INPUT_KEYBOARD; in[1].ki.wVk = vk;
    in[2] = in[1]; in[2].ki.dwFlags = KEYEVENTF_KEYUP;
    in[3] = in[0]; in[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, in, sizeof(INPUT));
}

/* закрепление окна: поверх всех + на всех виртуальных рабочих столах (недокументированный COM Windows 10) */
static const GUID G_ImmersiveShell = { 0xC2F03A33, 0x21F5, 0x47FA, { 0xB4, 0xBB, 0x15, 0x63, 0x62, 0xA2, 0xF2, 0x39 } };
static const GUID G_SidPinned      = { 0xB5A399E7, 0x1C87, 0x46B8, { 0x88, 0xE9, 0xFC, 0x57, 0x47, 0xB1, 0x71, 0xBD } };
static const GUID G_IidPinned      = { 0x4CE81583, 0x1E4C, 0x4632, { 0xA6, 0x21, 0x07, 0xA5, 0x35, 0x43, 0x14, 0x8F } };
static const GUID G_IidViewColl    = { 0x1841C6D7, 0x4F9D, 0x42C0, { 0xAF, 0x41, 0x87, 0x47, 0x53, 0x8F, 0x10, 0xE5 } };
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QI)(void *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG (STDMETHODCALLTYPE *Release)(void *);
    void *GetViews, *GetViewsByZOrder, *GetViewsByAppUserModelId;
    HRESULT (STDMETHODCALLTYPE *GetViewForHwnd)(void *, HWND, void **);
} AVCVtbl;
typedef struct { AVCVtbl *v; } AVC;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QI)(void *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(void *);
    ULONG (STDMETHODCALLTYPE *Release)(void *);
    void *IsAppIdPinned, *PinAppID, *UnpinAppID;
    HRESULT (STDMETHODCALLTYPE *IsViewPinned)(void *, void *, BOOL *);
    HRESULT (STDMETHODCALLTYPE *PinView)(void *, void *);
    HRESULT (STDMETHODCALLTYPE *UnpinView)(void *, void *);
} PAVtbl;
typedef struct { PAVtbl *v; } PA;

static const GUID G_IidView = { 0x372E1D3B, 0x38D3, 0x42E4, { 0xA1, 0x5B, 0x8A, 0xB2, 0xB1, 0x78, 0xF5, 0x13 } };
static void SetErr(wchar_t *err, int en, const wchar_t *step, HRESULT hr) {
    if (!err) return;
    _snwprintf(err, (size_t)en, L"%ls: HRESULT 0x%08lX", step, (unsigned long)hr);
    err[en - 1] = 0;
}
/* op: 0 открепить, 1 закрепить, 2 спросить (1 = закреплено, 0 = нет); при ошибке -1 и текст в err */
static int PinWin(HWND w, int op, wchar_t *err, int en) {
    IServiceProvider *sp = NULL;
    AVC *coll = NULL;
    PA *pa = NULL;
    void *view = NULL, *view2 = NULL, *v = NULL;
    int res = -1;
    BOOL pinned = FALSE;
    HRESULT hr;
    if (err) err[0] = 0;
    hr = CoCreateInstance(&G_ImmersiveShell, NULL, CLSCTX_LOCAL_SERVER, &IID_IServiceProvider, (void **)&sp);
    Log(L"pin op=%d hwnd=%p: ImmersiveShell hr=0x%08lX", op, (void *)w, (unsigned long)hr);
    if (FAILED(hr) || !sp) { SetErr(err, en, L"шаг 1 (оболочка Windows)", hr); return -1; }
    hr = sp->lpVtbl->QueryService(sp, &G_IidViewColl, &G_IidViewColl, (void **)&coll);
    Log(L"pin: ApplicationViewCollection hr=0x%08lX", (unsigned long)hr);
    if (FAILED(hr) || !coll) { SetErr(err, en, L"шаг 2 (список окон)", hr); goto done; }
    hr = sp->lpVtbl->QueryService(sp, &G_SidPinned, &G_IidPinned, (void **)&pa);
    Log(L"pin: VirtualDesktopPinnedApps hr=0x%08lX", (unsigned long)hr);
    if (FAILED(hr) || !pa) { SetErr(err, en, L"шаг 3 (закрепление)", hr); goto done; }
    hr = coll->v->GetViewForHwnd(coll, w, &view);
    Log(L"pin: GetViewForHwnd hr=0x%08lX view=%p", (unsigned long)hr, view);
    if (FAILED(hr) || !view) {
        HWND ro = GetAncestor(w, GA_ROOTOWNER);
        if (ro && ro != w) {
            view = NULL;
            hr = coll->v->GetViewForHwnd(coll, ro, &view);
            Log(L"pin: повтор для окна-владельца hwnd=%p hr=0x%08lX view=%p", (void *)ro, (unsigned long)hr, view);
        }
    }
    if (FAILED(hr) || !view) { SetErr(err, en, L"шаг 4 (окно в списке)", FAILED(hr) ? hr : E_POINTER); goto done; }
    hr = ((IUnknown *)view)->lpVtbl->QueryInterface((IUnknown *)view, &G_IidView, &view2);
    Log(L"pin: QueryInterface(IApplicationView) hr=0x%08lX", (unsigned long)hr);
    v = (SUCCEEDED(hr) && view2) ? view2 : view;
    hr = pa->v->IsViewPinned(pa, v, &pinned);
    Log(L"pin: IsViewPinned hr=0x%08lX pinned=%d", (unsigned long)hr, (int)pinned);
    if (FAILED(hr)) { SetErr(err, en, L"шаг 5 (проверка закрепления)", hr); goto done; }
    if (op == 2) { res = pinned ? 1 : 0; goto done; }
    hr = S_OK;
    if (op == 1 && !pinned) hr = pa->v->PinView(pa, v);
    else if (op == 0 && pinned) hr = pa->v->UnpinView(pa, v);
    Log(L"pin: Pin/UnpinView hr=0x%08lX", (unsigned long)hr);
    if (FAILED(hr)) { SetErr(err, en, op ? L"шаг 6 (закрепить)" : L"шаг 6 (открепить)", hr); goto done; }
    res = 1;
done:
    if (view2) ((IUnknown *)view2)->lpVtbl->Release((IUnknown *)view2);
    if (view) ((IUnknown *)view)->lpVtbl->Release((IUnknown *)view);
    if (pa) pa->v->Release(pa);
    if (coll) coll->v->Release(coll);
    if (sp) sp->lpVtbl->Release(sp);
    return res;
}
static int IsPinned(HWND w) {
    if (GetWindowLongW(w, GWL_EXSTYLE) & WS_EX_TOPMOST) return 1;
    if (g_cfg.pinAll && PinWin(w, 2, NULL, 0) == 1) return 1;
    return 0;
}
static void PinToggle(HWND w) {
    if (w) w = GetAncestor(w, GA_ROOT);
    if (!w || !IsWindow(w) || IsOurs(w) || BadClass(w)) {
        MessageBoxW(NULL, L"Нет подходящего активного окна.", APPNAME, MB_ICONINFORMATION);
        return;
    }
    if (!g_cfg.pinTop && !g_cfg.pinAll) {
        MessageBoxW(NULL, L"В настройках отключены оба режима закрепления.\nВключите хотя бы один: Настройки → Закрепление окна.", APPNAME, MB_ICONINFORMATION);
        return;
    }
    if (g_debug) { wchar_t dd[700]; DescWin(w, dd, 700); Log(L"pin target: %ls", dd); }
    if (!IsPinned(w)) {
        int ok = 1;
        wchar_t err[300] = L"", build[120], msg[900];
        if (g_cfg.pinAll) ok = (PinWin(w, 1, err, 300) == 1);
        if (ok) {
            if (g_cfg.pinAll) PinnedAdd(w);
            if (g_cfg.pinTop) SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        } else {
            WinBuild(build, 120);
            _snwprintf(msg, 900, L"Не удалось закрепить окно на всех рабочих столах.\n\n%ls\n%ls\n\n"
                       L"Окно не изменено. Закреплять только «поверх всех окон» можно так: Настройки → Закрепление окна → снять галочку «На всех рабочих столах».",
                       err, build);
            msg[899] = 0;
            MessageBoxW(NULL, msg, APPNAME, MB_ICONWARNING);
        }
    } else {
        if (GetWindowLongW(w, GWL_EXSTYLE) & WS_EX_TOPMOST) SetWindowPos(w, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        PinWin(w, 0, NULL, 0);
        PinnedRemove(w);
    }
}

/* ---------- действия ---------- */
static void ToggleShow(void);
static void ShowSearch(void);
static int g_runHide; /* 1 = запускать программу/скрипт без окна */
static void RunSpec(const wchar_t *a, const wchar_t *args, MonBtn *b) {
    if (!a || !*a) return;
    if (a[0] == L'@') {
        if (!wcscmp(a, L"@mondesk")) MonDeskToggle(b ? b : (g_nmb ? g_mb[0] : NULL));
        else if (!wcscmp(a, L"@desktop")) ShellCall(L"ToggleDesktop");
        else if (!wcscmp(a, L"@minall")) ShellCall(L"MinimizeAll");
        else if (!wcscmp(a, L"@taskview")) SendWinKey(VK_TAB, b);
        else if (!wcscmp(a, L"@pin")) PinToggle(FgTarget());
        else if (!wcscmp(a, L"@taskmgr")) ShellExecuteW(NULL, L"open", L"taskmgr.exe", NULL, NULL, SW_SHOWNORMAL);
        else if (!wcscmp(a, L"@lock")) LockWorkStation();
        else if (!wcscmp(a, L"@nextdesk")) DeskNext(b);
        else if (!wcscmp(a, L"@toggleshow")) ToggleShow();
        else if (!wcscmp(a, L"@search")) ShowSearch();
        return;
    }
    wchar_t ex[1100], ea[1100];
    ExpandEnvironmentStringsW(a, ex, 1100);
    ea[0] = 0;
    if (args && *args) ExpandEnvironmentStringsW(args, ea, 1100);
    int sw = g_runHide ? SW_HIDE : SW_SHOWNORMAL;
    const wchar_t *dot = wcsrchr(ex, L'.');
    HINSTANCE r;
    if (dot && !_wcsicmp(dot, L".ps1")) { /* PowerShell-скрипт: по умолчанию «открывается» в блокноте, поэтому запускаем явно */
        wchar_t pp[2400];
        _snwprintf(pp, 2400, L"-NoProfile -ExecutionPolicy Bypass -File \"%ls\" %ls", ex, ea);
        pp[2399] = 0;
        r = ShellExecuteW(NULL, L"open", L"powershell.exe", pp, g_dir, sw);
    } else r = ShellExecuteW(NULL, L"open", ex, ea[0] ? ea : NULL, g_dir, sw);
    if ((INT_PTR)r <= 32) {
        wchar_t msg[1300];
        _snwprintf(msg, 1300, L"Не удалось запустить:\n%ls", ex);
        msg[1299] = 0;
        MessageBoxW(NULL, msg, APPNAME, MB_ICONWARNING);
    }
}
static void RunAct(const Act *a, MonBtn *b) { g_runHide = a->hide; RunSpec(a->action, a->args, b); g_runHide = 0; }

/* ---------- кнопки на мониторах ---------- */
static void LoadIconCfg(void) {
    if (g_icon) { DestroyIcon(g_icon); g_icon = NULL; }
    if (g_cfg.content != 1 || !g_cfg.icon[0] || g_cfg.size < 10) return;
    if (!wcscmp(g_cfg.icon, L"@app")) { /* значок самой программы */
        g_icon = (HICON)LoadImageW(g_hinst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, g_cfg.size, g_cfg.size, 0);
        return;
    }
    wchar_t raw[MAX_PATH], p[MAX_PATH * 2];
    ExpandEnvironmentStringsW(g_cfg.icon, raw, MAX_PATH);
    if (raw[1] != L':' && raw[0] != L'\\') _snwprintf(p, MAX_PATH * 2, L"%ls%ls", g_dir, raw);
    else cp(p, WSZ(p), raw);
    p[MAX_PATH * 2 - 1] = 0;
    wchar_t *dot = wcsrchr(p, L'.');
    if (dot && !_wcsicmp(dot, L".ico"))
        g_icon = (HICON)LoadImageW(NULL, p, IMAGE_ICON, g_cfg.size, g_cfg.size, LR_LOADFROMFILE);
    else {
        HICON big = NULL;
        if (ExtractIconExW(p, 0, &big, NULL, 1) >= 1) g_icon = big;
    }
}
static void ApplyAlpha(MonBtn *b) {
    int pct = b->hover ? g_cfg.hover : g_cfg.opacity;
    SetLayeredWindowAttributes(b->hwnd, 0, (BYTE)(255 * pct / 100), LWA_ALPHA);
}
static void UpdateVis(MonBtn *b) {
    int want = g_cfg.show && b->enabled && !b->hidden;
    if (want) { if (!IsWindowVisible(b->hwnd)) ShowWindow(b->hwnd, SW_SHOWNOACTIVATE); }
    else if (IsWindowVisible(b->hwnd)) ShowWindow(b->hwnd, SW_HIDE);
}
static void ApplyBtn(MonBtn *b) {
    int s = g_cfg.size;
    int mw = b->rc.right - b->rc.left, mh = b->rc.bottom - b->rc.top;
    int dx = Clamp(b->dx, 0, mw > s ? mw - s : 0), dy = Clamp(b->dy, 0, mh > s ? mh - s : 0);
    int x = (b->corner & 1) ? b->rc.right - s - dx : b->rc.left + dx;
    int y = (b->corner & 2) ? b->rc.bottom - s - dy : b->rc.top + dy;
    SetWindowPos(b->hwnd, HWND_TOPMOST, x, y, s, s, SWP_NOACTIVATE);
    if (g_cfg.shape == 1) SetWindowRgn(b->hwnd, CreateEllipticRgn(0, 0, s + 1, s + 1), TRUE);
    else SetWindowRgn(b->hwnd, NULL, TRUE);
    ApplyAlpha(b);
    InvalidateRect(b->hwnd, NULL, TRUE);
    UpdateVis(b);
}
static void ApplyAll(void) {
    LoadIconCfg();
    for (int i = 0; i < g_nmb; i++) ApplyBtn(g_mb[i]);
}
static void EnableButtons(BOOL en) {
    for (int i = 0; i < g_nmb; i++) EnableWindow(g_mb[i]->hwnd, en);
}
static void EndDrag(MonBtn *b) {
    RECT r;
    GetWindowRect(b->hwnd, &r);
    int s = g_cfg.size;
    int cx = r.left + s / 2, cy = r.top + s / 2;
    int right = cx > (b->rc.left + b->rc.right) / 2, bottom = cy > (b->rc.top + b->rc.bottom) / 2;
    b->corner = (right ? 1 : 0) | (bottom ? 2 : 0);
    b->dx = right ? b->rc.right - r.right : r.left - b->rc.left;
    b->dy = bottom ? b->rc.bottom - r.bottom : r.top - b->rc.top;
    if (b->dx < 0) b->dx = 0;
    if (b->dy < 0) b->dy = 0;
    MonSave(b);
    ApplyBtn(b);
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l);
typedef struct { MONITORINFOEXW mi[MAXMON]; HMONITOR h[MAXMON]; int n; } MonEnum;
static BOOL CALLBACK MEnum(HMONITOR hm, HDC dc, LPRECT r, LPARAM l) {
    MonEnum *e = (MonEnum *)l;
    (void)dc; (void)r;
    if (e->n >= MAXMON) return TRUE;
    memset(&e->mi[e->n], 0, sizeof(MONITORINFOEXW));
    e->mi[e->n].cbSize = sizeof(MONITORINFOEXW);
    GetMonitorInfoW(hm, (MONITORINFO *)&e->mi[e->n]);
    e->h[e->n] = hm;
    e->n++;
    return TRUE;
}
static void SyncMonitors(void) {
    static MonEnum e;
    e.n = 0;
    EnumDisplayMonitors(NULL, NULL, MEnum, (LPARAM)&e);
    for (int i = 0; i < g_nmb; i++) g_mb[i]->alive = 0;
    for (int k = 0; k < e.n; k++) {
        MonBtn *b = NULL;
        for (int i = 0; i < g_nmb; i++) if (!wcscmp(g_mb[i]->dev, e.mi[k].szDevice)) b = g_mb[i];
        if (!b) {
            if (g_nmb >= MAXMON) continue;
            b = (MonBtn *)calloc(1, sizeof(MonBtn));
            if (!b) continue;
            cp(b->dev, WSZ(b->dev), e.mi[k].szDevice);
            MonKey(b->dev, b->key);
            b->primary = (e.mi[k].dwFlags & MONITORINFOF_PRIMARY) ? 1 : 0;
            MonLoad(b);
            b->mon = e.h[k];
            b->rc = e.mi[k].rcMonitor;
            b->hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"CBBtn", APPNAME, WS_POPUP,
                                      b->rc.left, b->rc.top, g_cfg.size, g_cfg.size, NULL, NULL, g_hinst, b);
            if (!b->hwnd) { free(b); continue; }
            g_mb[g_nmb++] = b;
        }
        b->alive = 1;
        b->mon = e.h[k];
        b->rc = e.mi[k].rcMonitor;
        b->primary = (e.mi[k].dwFlags & MONITORINFOF_PRIMARY) ? 1 : 0;
    }
    for (int i = g_nmb - 1; i >= 0; i--) {
        if (!g_mb[i]->alive) {
            DestroyWindow(g_mb[i]->hwnd);
            free(g_mb[i]);
            for (int j = i; j < g_nmb - 1; j++) g_mb[j] = g_mb[j + 1];
            g_nmb--;
        }
    }
    ApplyAll();
}
static void ReloadMonSettings(void) {
    for (int i = 0; i < g_nmb; i++) MonLoad(g_mb[i]);
}

/* исключения и поверх всех */
static void UpdateExclusion(void) {
    if (g_inMenu || g_modal) return;
    HWND fg = GetForegroundWindow();
    if (!fg || IsOurs(fg)) return;
    if (fg != g_lastFg) {
        wchar_t exe[MAX_PATH];
        g_lastFg = fg;
        ExeOf(fg, exe, MAX_PATH);
        g_lastFgEx = InList(g_excl, g_nexcl, exe);
    }
    HMONITOR m = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    for (int i = 0; i < g_nmb; i++) {
        int hid = g_lastFgEx && g_mb[i]->mon == m;
        if (hid != g_mb[i]->hidden) { g_mb[i]->hidden = hid; UpdateVis(g_mb[i]); }
    }
}
static void Reassert(void) {
    if (g_inMenu || g_modal) return;
    for (int i = 0; i < g_nmb; i++)
        if (!g_mb[i]->drag && IsWindowVisible(g_mb[i]->hwnd))
            SetWindowPos(g_mb[i]->hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

/* ---------- запуск записей меню, иконки в меню, подсказки-аннотации ---------- */
static int IsElevated(void) {
    HANDLE tk;
    TOKEN_ELEVATION te;
    DWORD sz = 0;
    int r = 0;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tk)) {
        if (GetTokenInformation(tk, TokenElevation, &te, sizeof te, &sz)) r = te.TokenIsElevated ? 1 : 0;
        CloseHandle(tk);
    }
    return r;
}
static int TokenSplit(const wchar_t *s, wchar_t *tok, int n, const wchar_t **rest) {
    int k = 0;
    while (*s && iswspace(*s)) s++;
    if (*s == L'"') {
        s++;
        while (*s && *s != L'"') { if (k < n - 1) tok[k++] = *s; s++; }
        if (*s) s++;
    } else {
        while (*s && !iswspace(*s)) { if (k < n - 1) tok[k++] = *s; s++; }
    }
    tok[k] = 0;
    while (*s && iswspace(*s)) s++;
    if (rest) *rest = s;
    return k;
}
static int ExtIn(const wchar_t *ext, const wchar_t *const *list) {
    for (; *list; list++) if (!wcscmp(ext, *list)) return 1;
    return 0;
}
static void RunScript(const Entry *e) {
    static const wchar_t *const wshExt[] = { L".vbs", L".vbe", L".js", L".jse", L".wsf", L".wsh", NULL };
    static const wchar_t *const cmdExt[] = { L".bat", L".cmd", NULL };
    wchar_t path[1100], args[1300], dir[MAX_PATH * 2], exe[1100], params[3000], ext[16] = L"";
    const wchar_t *pre = L"";
    int mode = 0; /* 0 - по ассоциации, 1 - exe + параметры, 2 - cmd /c */
    ExpandEnvironmentStringsW(e->action, path, 1100);
    ExpandEnvironmentStringsW(e->args, args, 1300);
    if (!path[0]) return;
    cp(dir, WSZ(dir), path);
    wchar_t *sl = wcsrchr(dir, L'\\');
    if (sl) *sl = 0; else cp(dir, WSZ(dir), g_dir);
    const wchar_t *dot = wcsrchr(path, L'.');
    if (dot && wcslen(dot) < 15) { cp(ext, 16, dot); for (wchar_t *c = ext; *c; c++) *c = (wchar_t)towlower(*c); }
    exe[0] = 0;
    if (e->interp[0]) {
        wchar_t tok[1100];
        const wchar_t *rest = L"";
        TokenSplit(e->interp, tok, 1100, &rest);
        ExpandEnvironmentStringsW(tok, exe, 1100);
        pre = rest;
        mode = 1;
    } else if (ExtIn(ext, cmdExt)) mode = 2;
    else if (ExtIn(ext, wshExt)) { cp(exe, WSZ(exe), L"wscript.exe"); mode = 1; }
    else if (!wcscmp(ext, L".ps1")) { cp(exe, WSZ(exe), L"powershell.exe"); pre = L"-NoProfile -ExecutionPolicy Bypass -File"; mode = 1; }
    if (mode == 2) { cp(exe, WSZ(exe), L"cmd.exe"); _snwprintf(params, 3000, L"/c \"\"%ls\" %ls\"", path, args); }
    else if (mode == 1) _snwprintf(params, 3000, L"%ls \"%ls\" %ls", pre, path, args);
    else { cp(exe, WSZ(exe), path); cp(params, WSZ(params), args); }
    params[2999] = 0;
    Trim(params);
    HINSTANCE r = ShellExecuteW(NULL, (e->flags & 1) ? L"runas" : L"open", exe, params[0] ? params : NULL, dir, (e->flags & 2) ? SW_HIDE : SW_SHOWNORMAL);
    if ((INT_PTR)r <= 32 && (INT_PTR)r != 5 /* отказ в UAC */) {
        wchar_t msg[1300];
        _snwprintf(msg, 1300, L"Не удалось запустить скрипт:\n%ls", path);
        msg[1299] = 0;
        MessageBoxW(NULL, msg, APPNAME, MB_ICONWARNING);
    }
}
static void RunFolder(const Entry *e) {
    wchar_t path[1100];
    ExpandEnvironmentStringsW(e->action, path, 1100);
    if (!path[0]) return;
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) {
        wchar_t msg[1300];
        _snwprintf(msg, 1300, L"Папка не найдена:\n%ls", path);
        msg[1299] = 0;
        MessageBoxW(NULL, msg, APPNAME, MB_ICONWARNING);
        return;
    }
    ShellExecuteW(NULL, L"open", path, NULL, NULL, SW_SHOWNORMAL);
}
static int IsScriptExt(const wchar_t *path) {
    static const wchar_t *const ext[] = { L".bat", L".cmd", L".vbs", L".vbe", L".js", L".jse", L".wsf", L".wsh", L".ps1", L".py", L".pyw", L".reg", NULL };
    const wchar_t *dot = wcsrchr(path, L'.');
    wchar_t e[16];
    if (!dot || wcslen(dot) > 8) return 0;
    cp(e, 16, dot);
    for (wchar_t *c = e; *c; c++) *c = (wchar_t)towlower(*c);
    return ExtIn(e, ext);
}
static void ShellRun(const wchar_t *progSpec, const wchar_t *file) { /* "программа [параметры]" + файл */
    wchar_t tok[1100], exe[1100], params[1700];
    const wchar_t *rest = L"";
    TokenSplit(progSpec, tok, 1100, &rest);
    ExpandEnvironmentStringsW(tok, exe, 1100);
    _snwprintf(params, 1700, L"%ls \"%ls\"", rest, file);
    params[1699] = 0;
    Trim(params);
    HINSTANCE r = ShellExecuteW(NULL, L"open", exe, params, NULL, SW_SHOWNORMAL);
    if ((INT_PTR)r <= 32) {
        wchar_t msg[1400];
        _snwprintf(msg, 1400, L"Не удалось запустить программу:\n%ls", exe);
        msg[1399] = 0;
        MessageBoxW(NULL, msg, APPNAME, MB_ICONWARNING);
    }
}
static void OpenInEditor(const wchar_t *path) { /* текстовый редактор из настроек, по умолчанию Блокнот */
    ShellRun(g_cfg.editor[0] ? g_cfg.editor : L"notepad.exe", path);
}
static void RunFileEntry(const Entry *e) {
    wchar_t path[1100];
    ExpandEnvironmentStringsW(e->action, path, 1100);
    if (!path[0]) return;
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) {
        wchar_t msg[1300];
        _snwprintf(msg, 1300, L"Файл не найден:\n%ls", path);
        msg[1299] = 0;
        MessageBoxW(NULL, msg, APPNAME, MB_ICONWARNING);
        return;
    }
    if (e->interp[0]) { ShellRun(e->interp, path); return; } /* открыть заданной программой */
    if (IsScriptExt(path)) { OpenInEditor(path); return; }   /* скрипты из «Файлов» открываем в редакторе, а не запускаем */
    ShellExecuteW(NULL, L"open", path, NULL, NULL, SW_SHOWNORMAL);
}
/* ---------- закладки: браузеры и открытие ссылок ---------- */
static void ExeFromCmd(const wchar_t *cmd, wchar_t *out, int n) { /* путь к exe из строки команды реестра */
    wchar_t t[1100];
    out[0] = 0;
    ExpandEnvironmentStringsW(cmd, t, 1100);
    wchar_t *p = t;
    while (*p == L' ') p++;
    if (*p == L'"') {
        p++;
        wchar_t *q = wcschr(p, L'"');
        if (q) *q = 0;
    } else {
        wchar_t low[1100];
        cp(low, 1100, p);
        _wcslwr(low);
        wchar_t *x = wcsstr(low, L".exe");
        if (x) p[(x - low) + 4] = 0;
        else { wchar_t *sp = wcschr(p, L' '); if (sp) *sp = 0; }
    }
    cp(out, (size_t)n, p);
}
static void DetectBrowsers(void) { /* установленные браузеры из реестра (StartMenuInternet) */
    static const HKEY roots[3] = { HKEY_LOCAL_MACHINE, HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER };
    static const wchar_t *const paths[3] = { L"SOFTWARE\\Clients\\StartMenuInternet", L"SOFTWARE\\WOW6432Node\\Clients\\StartMenuInternet", L"SOFTWARE\\Clients\\StartMenuInternet" };
    g_nbr = 0;
    for (int r = 0; r < 3; r++) {
        HKEY k;
        if (RegOpenKeyExW(roots[r], paths[r], 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
        wchar_t sub[256];
        for (DWORD i = 0; ; i++) {
            DWORD sl = 256;
            if (RegEnumKeyExW(k, i, sub, &sl, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
            HKEY ks;
            wchar_t name[160] = L"", cmd[1100] = L"", path[520] = L"", kp[400];
            if (RegOpenKeyExW(k, sub, 0, KEY_READ, &ks) == ERROR_SUCCESS) {
                DWORD sz = sizeof name;
                RegQueryValueExW(ks, NULL, NULL, NULL, (BYTE *)name, &sz);
                RegCloseKey(ks);
            }
            _snwprintf(kp, 400, L"%ls\\shell\\open\\command", sub);
            kp[399] = 0;
            if (RegOpenKeyExW(k, kp, 0, KEY_READ, &ks) == ERROR_SUCCESS) {
                DWORD sz = sizeof cmd;
                RegQueryValueExW(ks, NULL, NULL, NULL, (BYTE *)cmd, &sz);
                RegCloseKey(ks);
            }
            ExeFromCmd(cmd, path, 520);
            if (!path[0] || GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) continue;
            if (!name[0]) cp(name, WSZ(name), sub);
            int dup = 0;
            for (int j = 0; j < g_nbr; j++) if (!_wcsicmp(g_br[j].path, path)) dup = 1;
            if (dup || g_nbr >= 32) continue;
            cp(g_br[g_nbr].name, 80, name);
            cp(g_br[g_nbr].path, 520, path);
            g_br[g_nbr].args[0] = 0;
            g_nbr++;
        }
        RegCloseKey(k);
    }
    g_nbrInst = g_nbr;
}
static void RebuildBrowsers(int redetect) { /* найденные + свои */
    if (redetect || !g_nbrInst) DetectBrowsers();
    g_nbr = g_nbrInst;
    for (int i = 0; i < g_nbrMan && g_nbr < 48; i++) {
        if (!g_brMan[i].path[0]) continue;
        cp(g_br[g_nbr].name, 80, g_brMan[i].name[0] ? g_brMan[i].name : L"Браузер");
        cp(g_br[g_nbr].path, 520, g_brMan[i].path);
        cp(g_br[g_nbr].args, 260, g_brMan[i].args);
        g_nbr++;
    }
}
static void NormUrl(const wchar_t *in, wchar_t *out, int n) { /* без схемы — добавляем https:// */
    wchar_t t[1100];
    cp(t, 1100, in ? in : L"");
    Trim(t);
    if (t[0] && !wcsstr(t, L"://") && _wcsnicmp(t, L"mailto:", 7) && _wcsnicmp(t, L"file:", 5) && _wcsnicmp(t, L"about:", 6) && _wcsnicmp(t, L"javascript:", 11))
        _snwprintf(out, (size_t)n, L"https://%ls", t);
    else cp(out, (size_t)n, t);
    out[n - 1] = 0;
}
static void OpenUrlIn(const wchar_t *url, const wchar_t *browser, const wchar_t *extra) {
    wchar_t u[1100];
    NormUrl(url, u, 1100);
    if (!u[0]) return;
    if (!browser || !browser[0]) { ShellExecuteW(NULL, L"open", u, NULL, NULL, SW_SHOWNORMAL); return; }
    wchar_t br[1100], par[2800], ex[600], body[1600];
    ExpandEnvironmentStringsW(browser, br, 1100);
    ExpandEnvironmentStringsW(extra ? extra : L"", ex, 600);
    Trim(ex);
    const wchar_t *tpl = NULL;
    for (int i = 0; i < g_nbr; i++) if (!_wcsicmp(g_br[i].path, browser) && g_br[i].args[0]) tpl = g_br[i].args;
    if (tpl) { /* шаблон вызова: {url} заменяется адресом */
        int bl = 0;
        for (const wchar_t *c = tpl; *c && bl < 1590; ) {
            if (!_wcsnicmp(c, L"{url}", 5)) { int ul = (int)wcslen(u); if (bl + ul > 1590) break; memcpy(body + bl, u, (size_t)ul * sizeof(wchar_t)); bl += ul; c += 5; }
            else body[bl++] = *c++;
        }
        body[bl] = 0;
    } else _snwprintf(body, 1600, L"\"%ls\"", u);
    body[1599] = 0;
    if (ex[0]) _snwprintf(par, 2800, L"%ls %ls", ex, body); else cp(par, 2800, body);
    par[2799] = 0;
    HINSTANCE r = ShellExecuteW(NULL, L"open", br, par, NULL, SW_SHOWNORMAL);
    if ((INT_PTR)r <= 32) ShellExecuteW(NULL, L"open", u, NULL, NULL, SW_SHOWNORMAL); /* браузер не запустился: откроем обычным способом */
}
static void RunBookmark(const Entry *e) { OpenUrlIn(e->action, e->interp[0] ? e->interp : g_cfg.bookBrowser, e->args); }
static void FillBrowserCombo(HWND cb, const wchar_t *sel, int withDefault) { /* список браузеров; индекс 0 — «по умолчанию» */
    int cur = 0;
    if (withDefault) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"По умолчанию (выбирается на вкладке «Браузеры»)");
    for (int i = 0; i < g_nbr; i++) {
        SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)g_br[i].name);
        if (sel && sel[0] && !_wcsicmp(g_br[i].path, sel)) cur = i + (withDefault ? 1 : 0);
    }
    SendMessageW(cb, CB_SETCURSEL, cur, 0);
}
static void RunEntry(int sec, int idx, MonBtn *b) {
    Entry *e = &g_ent[sec][idx];
    if (sec == SEC_SCRIPT) RunScript(e);
    else if (sec == SEC_FOLDER) RunFolder(e);
    else if (sec == SEC_FILES) RunFileEntry(e);
    else if (sec == SEC_BOOK) RunBookmark(e);
    else RunSpec(e->action, e->args, b);
}

/* иконки пунктов меню: из файла/программы или указанные вручную; кэш битмапов с альфа-каналом */
#define ICACHE_MAX 1000
static struct { wchar_t key[900]; HBITMAP bmp; } g_ic[ICACHE_MAX];
static int g_nic;
static void FlushIconCache(void) {
    for (int i = 0; i < g_nic; i++) if (g_ic[i].bmp) DeleteObject(g_ic[i].bmp);
    g_nic = 0;
}
static HBITMAP BmpFromIcon(HICON ic) {
    int w = GetSystemMetrics(SM_CXSMICON), h = GetSystemMetrics(SM_CYSMICON);
    BITMAPINFO bi;
    void *bits = NULL;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    HDC dc = GetDC(NULL);
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (bm && bits) {
        HDC mem = CreateCompatibleDC(dc);
        HGDIOBJ old = SelectObject(mem, bm);
        memset(bits, 0, (size_t)w * h * 4);
        DrawIconEx(mem, 0, 0, ic, w, h, 0, NULL, DI_NORMAL);
        SelectObject(mem, old);
        DeleteDC(mem);
        BYTE *p = (BYTE *)bits;
        int hasAlpha = 0;
        for (int i = 0; i < w * h; i++) if (p[i * 4 + 3]) { hasAlpha = 1; break; }
        if (!hasAlpha) /* значок без альфа-канала: непустые пиксели делаем непрозрачными */
            for (int i = 0; i < w * h; i++) if (p[i * 4] | p[i * 4 + 1] | p[i * 4 + 2]) p[i * 4 + 3] = 255;
    }
    ReleaseDC(NULL, dc);
    return bm;
}
/* ---- GDI+ (подгружается динамически): картинки png/jpg/gif/ico -> HICON ---- */
typedef struct { UINT32 ver; void *cb; BOOL noThread, noCodecs; } GdipInitIn;
typedef int (WINAPI *PFN_GdiplusStartup)(ULONG_PTR *, const GdipInitIn *, void *);
typedef int (WINAPI *PFN_GdipCreateBitmapFromStream)(IStream *, void **);
typedef int (WINAPI *PFN_GdipGetImageThumbnail)(void *, UINT, UINT, void **, void *, void *);
typedef int (WINAPI *PFN_GdipCreateHICONFromBitmap)(void *, HICON *);
typedef int (WINAPI *PFN_GdipDisposeImage)(void *);
typedef IStream *(WINAPI *PFN_SHCreateMemStream)(const BYTE *, UINT);
static struct { int tried, ok; PFN_GdipCreateBitmapFromStream fromStream; PFN_GdipGetImageThumbnail thumb; PFN_GdipCreateHICONFromBitmap toIcon; PFN_GdipDisposeImage dispose; PFN_SHCreateMemStream memStream; } g_gp;
static int GpInit(void) {
    if (g_gp.tried) return g_gp.ok;
    g_gp.tried = 1;
    HMODULE gp = LoadLibraryW(L"gdiplus.dll"), sl = LoadLibraryW(L"shlwapi.dll");
    if (!gp || !sl) return 0;
    PFN_GdiplusStartup start = (PFN_GdiplusStartup)(void *)GetProcAddress(gp, "GdiplusStartup");
    g_gp.fromStream = (PFN_GdipCreateBitmapFromStream)(void *)GetProcAddress(gp, "GdipCreateBitmapFromStream");
    g_gp.thumb = (PFN_GdipGetImageThumbnail)(void *)GetProcAddress(gp, "GdipGetImageThumbnail");
    g_gp.toIcon = (PFN_GdipCreateHICONFromBitmap)(void *)GetProcAddress(gp, "GdipCreateHICONFromBitmap");
    g_gp.dispose = (PFN_GdipDisposeImage)(void *)GetProcAddress(gp, "GdipDisposeImage");
    g_gp.memStream = (PFN_SHCreateMemStream)(void *)GetProcAddress(sl, "SHCreateMemStream");
    if (!start || !g_gp.fromStream || !g_gp.thumb || !g_gp.toIcon || !g_gp.dispose || !g_gp.memStream) return 0;
    ULONG_PTR tok = 0;
    GdipInitIn in = { 1, NULL, FALSE, FALSE };
    if (start(&tok, &in, NULL) != 0) return 0;
    g_gp.ok = 1;
    return 1;
}
static HICON IconFromBytes(const BYTE *data, DWORD n) { /* значок размера «маленькой иконки» из данных картинки */
    if (!GpInit() || !n) return NULL;
    IStream *st = g_gp.memStream(data, n);
    if (!st) return NULL;
    HICON ic = NULL;
    void *img = NULL, *th = NULL;
    if (g_gp.fromStream(st, &img) == 0 && img) {
        if (g_gp.thumb(img, (UINT)GetSystemMetrics(SM_CXSMICON), (UINT)GetSystemMetrics(SM_CYSMICON), &th, NULL, NULL) == 0 && th) {
            g_gp.toIcon(th, &ic);
            g_gp.dispose(th);
        }
        g_gp.dispose(img);
    }
    st->lpVtbl->Release(st);
    return ic;
}
static HICON IconFromImageFile(const wchar_t *path) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    DWORD sz = GetFileSize(f, NULL), rd = 0;
    HICON ic = NULL;
    if (sz && sz < 4000000) {
        BYTE *buf = (BYTE *)malloc(sz);
        if (buf && ReadFile(f, buf, sz, &rd, NULL) && rd == sz) ic = IconFromBytes(buf, sz);
        free(buf);
    }
    CloseHandle(f);
    return ic;
}
static HICON ManualIcon(const wchar_t *spec) { /* "файл", "файл,номер" или "@app" */
    wchar_t raw[MAX_PATH * 2], p[MAX_PATH * 2 + 8];
    int idx = 0;
    HICON sm = NULL;
    cp(raw, WSZ(raw), spec);
    Trim(raw);
    if (!wcscmp(raw, L"@app"))
        return (HICON)LoadImageW(g_hinst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    wchar_t *c = wcsrchr(raw, L',');
    if (c) {
        wchar_t *end = NULL;
        long v = wcstol(c + 1, &end, 10);
        if (end && end != c + 1 && !*end) { idx = (int)v; *c = 0; }
    }
    ExpandEnvironmentStringsW(raw, p, MAX_PATH * 2);
    if (p[1] != L':' && p[0] != L'\\') {
        wchar_t q[MAX_PATH * 2 + 8];
        _snwprintf(q, MAX_PATH * 2 + 8, L"%ls%ls", g_dir, p);
        q[MAX_PATH * 2 + 7] = 0;
        if (GetFileAttributesW(q) != INVALID_FILE_ATTRIBUTES) cp(p, MAX_PATH * 2, q);
    }
    if (ExtractIconExW(p, idx, NULL, &sm, 1) >= 1) return sm;
    const wchar_t *dot = wcsrchr(p, L'.');
    if (dot && (!_wcsicmp(dot, L".png") || !_wcsicmp(dot, L".jpg") || !_wcsicmp(dot, L".jpeg") || !_wcsicmp(dot, L".gif") || !_wcsicmp(dot, L".bmp") || !_wcsicmp(dot, L".tif") || !_wcsicmp(dot, L".tiff")))
        return IconFromImageFile(p);
    return NULL;
}
static HICON ShellIcon(const wchar_t *path, int isDir) {
    SHFILEINFOW fi;
    DWORD fl = SHGFI_ICON | SHGFI_SMALLICON, attr = 0;
    wchar_t full[MAX_PATH * 2];
    int remote = (path[0] == L'\\' && path[1] == L'\\');
    memset(&fi, 0, sizeof fi);
    if (!remote && path[0] && path[1] == L':') {
        wchar_t root[4] = { path[0], L':', L'\\', 0 };
        if (GetDriveTypeW(root) == DRIVE_REMOTE) remote = 1;
    }
    cp(full, WSZ(full), path);
    if (!remote && !wcschr(path, L'\\') && !wcschr(path, L':')) { /* просто имя программы: ищем в PATH */
        wchar_t f2[MAX_PATH * 2];
        if (SearchPathW(NULL, path, NULL, MAX_PATH * 2, f2, NULL) || SearchPathW(NULL, path, L".exe", MAX_PATH * 2, f2, NULL)) cp(full, WSZ(full), f2);
        else { fl |= SHGFI_USEFILEATTRIBUTES; attr = FILE_ATTRIBUTE_NORMAL; }
    } else if (remote || GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) {
        fl |= SHGFI_USEFILEATTRIBUTES;
        attr = isDir ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    }
    if (!SHGetFileInfoW(full, attr, &fi, sizeof fi, fl)) return NULL;
    return fi.hIcon;
}
/* проверка и приведение картинки от проводника к виду, который понимает меню (32 бита, альфа предумножена) */
static int FixShellBmp(HBITMAP bm) {
    DIBSECTION ds;
    int w = GetSystemMetrics(SM_CXSMICON), h = GetSystemMetrics(SM_CYSMICON);
    if (GetObject(bm, sizeof ds, &ds) < (int)sizeof(BITMAP)) return 0;
    if (ds.dsBm.bmWidth != w || abs(ds.dsBm.bmHeight) != h || ds.dsBm.bmBitsPixel != 32 || !ds.dsBm.bmBits) return 0;
    BYTE *p = (BYTE *)ds.dsBm.bmBits;
    int any = 0, straight = 0;
    for (int i = 0; i < w * h; i++) {
        BYTE b = p[i * 4], g = p[i * 4 + 1], r = p[i * 4 + 2], a = p[i * 4 + 3];
        if (a | r | g | b) any = 1;
        if (r > a || g > a || b > a) straight = 1;
    }
    if (!any) return 0;
    if (straight)
        for (int i = 0; i < w * h; i++) {
            BYTE a = p[i * 4 + 3];
            p[i * 4] = (BYTE)(p[i * 4] * a / 255);
            p[i * 4 + 1] = (BYTE)(p[i * 4 + 1] * a / 255);
            p[i * 4 + 2] = (BYTE)(p[i * 4 + 2] * a / 255);
        }
    return 1;
}
HRESULT WINAPI SHCreateItemFromParsingName(PCWSTR pszPath, IBindCtx *pbc, REFIID riid, void **ppv);
/* иконка так, как её рисует сам проводник (с альфа-каналом нужного размера) */
static HBITMAP ShellItemBmp(const wchar_t *path) {
    IShellItemImageFactory *f = NULL;
    HBITMAP bm = NULL;
    if (SUCCEEDED(SHCreateItemFromParsingName(path, NULL, &IID_IShellItemImageFactory, (void **)&f)) && f) {
        SIZE sz = { GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON) };
        if (FAILED(f->lpVtbl->GetImage(f, sz, SIIGBF_ICONONLY, &bm))) bm = NULL;
        f->lpVtbl->Release(f);
        if (bm && !FixShellBmp(bm)) { DeleteObject(bm); bm = NULL; } /* пустая или неподходящая картинка: запасной путь */
    }
    return bm;
}
static HBITMAP BmpForPath(const wchar_t *path, int isDir) {
    wchar_t full[MAX_PATH * 2];
    int remote = (path[0] == L'\\' && path[1] == L'\\');
    if (!remote && path[0] && path[1] == L':') {
        wchar_t root[4] = { path[0], L':', L'\\', 0 };
        if (GetDriveTypeW(root) == DRIVE_REMOTE) remote = 1;
    }
    cp(full, WSZ(full), path);
    if (!remote && !wcschr(path, L'\\') && !wcschr(path, L':')) { /* просто имя программы: ищем в PATH */
        if (!SearchPathW(NULL, path, NULL, MAX_PATH * 2, full, NULL) && !SearchPathW(NULL, path, L".exe", MAX_PATH * 2, full, NULL)) full[0] = 0;
    }
    if (!remote && full[0] && GetFileAttributesW(full) != INVALID_FILE_ATTRIBUTES) {
        HBITMAP b = ShellItemBmp(full);
        if (b) return b;
    }
    HICON ic = ShellIcon(path, isDir);
    HBITMAP bm = ic ? BmpFromIcon(ic) : NULL;
    if (ic) DestroyIcon(ic);
    return bm;
}
static HICON StockIconFor(const wchar_t *action) { /* значки для встроенных действий */
    SHSTOCKICONID id;
    if (!wcscmp(action, L"@lock")) id = SIID_LOCK;
    else if (!wcscmp(action, L"@desktop") || !wcscmp(action, L"@mondesk") || !wcscmp(action, L"@minall")) id = SIID_DESKTOPPC;
    else return NULL;
    SHSTOCKICONINFO si;
    memset(&si, 0, sizeof si);
    si.cbSize = sizeof si;
    if (SUCCEEDED(SHGetStockIconInfo(id, SHGSI_ICON | SHGSI_SMALLICON, &si))) return si.hIcon;
    return NULL;
}
/* ---------- значки сайтов для закладок: загрузка в фоне, кэш на диске, поддержка прокси ---------- */
#define WM_FAVDONE (WM_APP + 41)
static void HostOfUrl(const wchar_t *url, wchar_t *out, int n) { /* имя сайта в нижнем регистре, без порта */
    wchar_t t[1100];
    out[0] = 0;
    cp(t, 1100, url ? url : L"");
    Trim(t);
    wchar_t *p = wcsstr(t, L"://");
    if (!p) { if (!t[0] || !_wcsnicmp(t, L"mailto:", 7) || !_wcsnicmp(t, L"javascript:", 11) || !_wcsnicmp(t, L"about:", 6)) return; p = t; } else p += 3;
    wchar_t *at = wcschr(p, L'@');
    wchar_t *sl = wcschr(p, L'/');
    if (at && (!sl || at < sl)) p = at + 1;
    int len = 0;
    while (p[len] && p[len] != L'/' && p[len] != L':' && p[len] != L'?' && p[len] != L'#' && len < n - 1) { out[len] = p[len]; len++; }
    out[len] = 0;
    _wcslwr(out);
}
static void FavDir(wchar_t *out, int n) {
    _snwprintf(out, (size_t)n, L"%ls%ls", g_dir, L"icons\\");
    out[n - 1] = 0;
    CreateDirectoryW(out, NULL);
}
static void FavName(const wchar_t *host, const wchar_t *ext, wchar_t *out, int n) { /* путь к файлу кэша */
    wchar_t d[MAX_PATH], hs[140];
    cp(hs, 140, host);
    for (wchar_t *c = hs; *c; c++) if (wcschr(L"\\/:*?\"<>|", *c)) *c = L'_';
    FavDir(d, MAX_PATH);
    _snwprintf(out, (size_t)n, L"%ls%ls.%ls", d, hs, ext);
    out[n - 1] = 0;
}
static int FavFind(const wchar_t *host, wchar_t *out, int n) {
    static const wchar_t *const ex[4] = { L"ico", L"png", L"gif", L"jpg" };
    for (int i = 0; i < 4; i++) {
        FavName(host, ex[i], out, n);
        if (GetFileAttributesW(out) != INVALID_FILE_ATTRIBUTES) return 1;
    }
    return 0;
}
static int FavNoneRecent(const wchar_t *host) { /* недавняя неудача: не пытаемся снова (7 суток) */
    wchar_t p[MAX_PATH * 2];
    WIN32_FILE_ATTRIBUTE_DATA fa;
    FavName(host, L"none", p, MAX_PATH * 2);
    if (!GetFileAttributesExW(p, GetFileExInfoStandard, &fa)) return 0;
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    ULONGLONG a = ((ULONGLONG)now.dwHighDateTime << 32) | now.dwLowDateTime, b = ((ULONGLONG)fa.ftLastWriteTime.dwHighDateTime << 32) | fa.ftLastWriteTime.dwLowDateTime;
    return a - b < (ULONGLONG)7 * 24 * 3600 * 10000000ULL;
}
/* --- WinHTTP, подгружается динамически --- */
typedef HINTERNET (WINAPI *PFN_WhOpen)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
typedef HINTERNET (WINAPI *PFN_WhConnect)(HINTERNET, LPCWSTR, INTERNET_PORT, DWORD);
typedef HINTERNET (WINAPI *PFN_WhOpenReq)(HINTERNET, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD);
typedef BOOL (WINAPI *PFN_WhSend)(HINTERNET, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
typedef BOOL (WINAPI *PFN_WhRecv)(HINTERNET, LPVOID);
typedef BOOL (WINAPI *PFN_WhQuery)(HINTERNET, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD);
typedef BOOL (WINAPI *PFN_WhRead)(HINTERNET, LPVOID, DWORD, LPDWORD);
typedef BOOL (WINAPI *PFN_WhClose)(HINTERNET);
typedef BOOL (WINAPI *PFN_WhTimeouts)(HINTERNET, int, int, int, int);
typedef BOOL (WINAPI *PFN_WhCrack)(LPCWSTR, DWORD, DWORD, LPURL_COMPONENTS);
typedef BOOL (WINAPI *PFN_WhIeProxy)(WINHTTP_CURRENT_USER_IE_PROXY_CONFIG *);
static struct { int tried, ok; PFN_WhOpen open; PFN_WhConnect conn; PFN_WhOpenReq req; PFN_WhSend send; PFN_WhRecv recv; PFN_WhQuery query; PFN_WhRead read; PFN_WhClose close; PFN_WhTimeouts tmo; PFN_WhCrack crack; PFN_WhIeProxy ie; } g_wh;
static int WhInit(void) {
    if (g_wh.tried) return g_wh.ok;
    g_wh.tried = 1;
    HMODULE m = LoadLibraryW(L"winhttp.dll");
    if (!m) return 0;
    g_wh.open = (PFN_WhOpen)(void *)GetProcAddress(m, "WinHttpOpen");
    g_wh.conn = (PFN_WhConnect)(void *)GetProcAddress(m, "WinHttpConnect");
    g_wh.req = (PFN_WhOpenReq)(void *)GetProcAddress(m, "WinHttpOpenRequest");
    g_wh.send = (PFN_WhSend)(void *)GetProcAddress(m, "WinHttpSendRequest");
    g_wh.recv = (PFN_WhRecv)(void *)GetProcAddress(m, "WinHttpReceiveResponse");
    g_wh.query = (PFN_WhQuery)(void *)GetProcAddress(m, "WinHttpQueryHeaders");
    g_wh.read = (PFN_WhRead)(void *)GetProcAddress(m, "WinHttpReadData");
    g_wh.close = (PFN_WhClose)(void *)GetProcAddress(m, "WinHttpCloseHandle");
    g_wh.tmo = (PFN_WhTimeouts)(void *)GetProcAddress(m, "WinHttpSetTimeouts");
    g_wh.crack = (PFN_WhCrack)(void *)GetProcAddress(m, "WinHttpCrackUrl");
    g_wh.ie = (PFN_WhIeProxy)(void *)GetProcAddress(m, "WinHttpGetIEProxyConfigForCurrentUser");
    g_wh.ok = g_wh.open && g_wh.conn && g_wh.req && g_wh.send && g_wh.recv && g_wh.query && g_wh.read && g_wh.close && g_wh.tmo && g_wh.crack;
    return g_wh.ok;
}
static void OwnProxyToWinHttp(const wchar_t *in, wchar_t *out, int n) { /* "socks5://h:p" -> "socks=h:p"; "http://h:p" -> "h:p" */
    wchar_t t[300];
    cp(t, 300, in);
    Trim(t);
    int socks = !_wcsnicmp(t, L"socks", 5);
    wchar_t *p = wcsstr(t, L"://");
    p = p ? p + 3 : t;
    if (socks) _snwprintf(out, (size_t)n, L"socks=%ls", p); else cp(out, (size_t)n, p);
    out[n - 1] = 0;
}
/* proxyKind: 0 напрямую, 1 системный прокси, 2 свой прокси из настроек */
static int HttpGet(const wchar_t *url, int proxyKind, DWORD maxBytes, BYTE **out, DWORD *outLen) {
    *out = NULL;
    *outLen = 0;
    if (!WhInit()) return 0;
    wchar_t host[256], path[1500], extra[800];
    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof uc);
    uc.dwStructSize = sizeof uc;
    uc.lpszHostName = host; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 1500;
    uc.lpszExtraInfo = extra; uc.dwExtraInfoLength = 800;
    if (!g_wh.crack(url, 0, 0, &uc)) return 0;
    wchar_t full[2400];
    _snwprintf(full, 2400, L"%ls%ls", path[0] ? path : L"/", extra);
    full[2399] = 0;
    DWORD access = WINHTTP_ACCESS_TYPE_NO_PROXY;
    wchar_t named[400] = L"";
    WINHTTP_CURRENT_USER_IE_PROXY_CONFIG ie;
    int haveIe = 0;
    if (proxyKind == 2 && g_fav.proxy[0]) { OwnProxyToWinHttp(g_fav.proxy, named, 400); access = WINHTTP_ACCESS_TYPE_NAMED_PROXY; }
    else if (proxyKind >= 1) {
        memset(&ie, 0, sizeof ie);
        if (g_wh.ie && g_wh.ie(&ie)) {
            haveIe = 1;
            if (ie.lpszProxy) { cp(named, 400, ie.lpszProxy); access = WINHTTP_ACCESS_TYPE_NAMED_PROXY; }
        }
        if (access != WINHTTP_ACCESS_TYPE_NAMED_PROXY) access = WINHTTP_ACCESS_TYPE_DEFAULT_PROXY;
    }
    if (haveIe) { if (ie.lpszProxy) GlobalFree(ie.lpszProxy); if (ie.lpszProxyBypass) GlobalFree(ie.lpszProxyBypass); if (ie.lpszAutoConfigUrl) GlobalFree(ie.lpszAutoConfigUrl); }
    int ok = 0;
    HINTERNET ses = g_wh.open(L"Mozilla/5.0 (Windows NT 10.0) CornerBtn", access, access == WINHTTP_ACCESS_TYPE_NAMED_PROXY ? named : WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) return 0;
    int to = g_fav.timeout > 1000 ? g_fav.timeout : 6000;
    g_wh.tmo(ses, to, to, to, to * 2);
    HINTERNET con = g_wh.conn(ses, host, uc.nPort, 0);
    HINTERNET rq = con ? g_wh.req(con, L"GET", full, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : NULL;
    if (rq && g_wh.send(rq, L"Accept-Encoding: identity\r\nAccept: image/*,text/html;q=0.9,*/*;q=0.5\r\n", (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && g_wh.recv(rq, NULL)) {
        DWORD st = 0, sz = sizeof st;
        if (g_wh.query(rq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &st, &sz, WINHTTP_NO_HEADER_INDEX) && st == 200) {
            BYTE *buf = (BYTE *)malloc((size_t)maxBytes + 1);
            DWORD tot = 0;
            while (buf) {
                DWORD got = 0;
                if (tot >= maxBytes) break;
                if (!g_wh.read(rq, buf + tot, maxBytes - tot, &got) || !got) break;
                tot += got;
            }
            if (buf && tot) { buf[tot] = 0; *out = buf; *outLen = tot; ok = 1; } else free(buf);
        }
    }
    if (rq) g_wh.close(rq);
    if (con) g_wh.close(con);
    g_wh.close(ses);
    return ok;
}
static int FavGet(const wchar_t *url, DWORD maxBytes, BYTE **out, DWORD *n) { /* с учётом выбранного режима прокси */
    int pk = g_fav.proxy[0] ? 2 : 1;
    if (g_fav.proxyMode == 1) return HttpGet(url, pk, maxBytes, out, n);
    if (HttpGet(url, 0, maxBytes, out, n)) return 1;
    if (g_fav.proxyMode == 2) return HttpGet(url, pk, maxBytes, out, n);
    return 0;
}
static const wchar_t *ImgExt(const BYTE *b, DWORD n) { /* по сигнатуре; NULL — не картинка */
    if (n >= 4 && b[0] == 0 && b[1] == 0 && b[2] == 1 && b[3] == 0) return L"ico";
    if (n >= 8 && b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G') return L"png";
    if (n >= 4 && b[0] == 'G' && b[1] == 'I' && b[2] == 'F') return L"gif";
    if (n >= 3 && b[0] == 0xFF && b[1] == 0xD8) return L"jpg";
    return NULL;
}
static void ResolveHref(const wchar_t *host, const wchar_t *scheme, const char *href, wchar_t *out, int n) {
    wchar_t h[700];
    MultiByteToWideChar(CP_UTF8, 0, href, -1, h, 700);
    h[699] = 0;
    if (!_wcsnicmp(h, L"http://", 7) || !_wcsnicmp(h, L"https://", 8)) cp(out, (size_t)n, h);
    else if (!wcsncmp(h, L"//", 2)) _snwprintf(out, (size_t)n, L"%ls:%ls", scheme, h);
    else if (h[0] == L'/') _snwprintf(out, (size_t)n, L"%ls://%ls%ls", scheme, host, h);
    else if (!_wcsnicmp(h, L"data:", 5)) out[0] = 0;
    else _snwprintf(out, (size_t)n, L"%ls://%ls/%ls", scheme, host, h);
    out[n - 1] = 0;
}
static int FavLinks(const char *html, const wchar_t *host, const wchar_t *scheme, wchar_t cands[6][700]) { /* <link rel="icon" href="..."> */
    int nc = 0, apple = 0;
    wchar_t appleUrl[700] = L"";
    const char *p = html;
    while (nc < 5 && (p = strstr(p, "<link")) != NULL) {
        const char *e = strchr(p, '>');
        if (!e) break;
        char tag[1200];
        size_t len = (size_t)(e - p);
        if (len > 1190) len = 1190;
        memcpy(tag, p, len);
        tag[len] = 0;
        p = e;
        char low[1200];
        for (size_t i = 0; i <= len; i++) low[i] = (char)((tag[i] >= 'A' && tag[i] <= 'Z') ? tag[i] + 32 : tag[i]);
        char *rel = strstr(low, "rel=");
        char *hr = strstr(low, "href=");
        if (!rel || !hr) continue;
        rel += 4;
        char q = (*rel == '"' || *rel == '\'') ? *rel++ : ' ';
        char relv[100];
        size_t rl = 0;
        while (rel[rl] && rel[rl] != q && rl < 99) { relv[rl] = rel[rl]; rl++; }
        relv[rl] = 0;
        if (!strstr(relv, "icon") || strstr(relv, "mask-icon")) continue;
        size_t off = (size_t)(hr - low) + 5;
        char hq = (tag[off] == '"' || tag[off] == '\'') ? tag[off++] : ' ';
        char hv[600];
        size_t hl = 0;
        while (tag[off + hl] && tag[off + hl] != hq && tag[off + hl] != '>' && hl < 599) { hv[hl] = tag[off + hl]; hl++; }
        hv[hl] = 0;
        char *amp;
        while ((amp = strstr(hv, "&amp;")) != NULL) memmove(amp + 1, amp + 5, strlen(amp + 5) + 1);
        size_t L2 = strlen(hv);
        if (L2 > 4 && !strcmp(hv + L2 - 4, ".svg")) continue; /* svg не поддерживаем */
        wchar_t u[700];
        ResolveHref(host, scheme, hv, u, 700);
        if (!u[0]) continue;
        if (strstr(relv, "apple")) { if (!apple) { cp(appleUrl, 700, u); apple = 1; } continue; }
        cp(cands[nc++], 700, u);
    }
    if (apple && nc < 5) cp(cands[nc++], 700, appleUrl);
    return nc;
}
static int FavFetchHost(const wchar_t *host) { /* 1 — значок сохранён в кэш */
    wchar_t cands[8][700];
    int nc = 0;
    BYTE *buf;
    DWORD n;
    wchar_t url[700];
    for (int sch = 0; sch < 2 && !nc; sch++) { /* страница сайта: ищем <link rel="icon"> */
        const wchar_t *sc = sch == 0 ? L"https" : L"http";
        _snwprintf(url, 700, L"%ls://%ls/", sc, host);
        url[699] = 0;
        if (FavGet(url, 250000, &buf, &n)) {
            wchar_t c6[6][700];
            nc = FavLinks((const char *)buf, host, sc, c6);
            for (int i = 0; i < nc; i++) cp(cands[i], 700, c6[i]);
            free(buf);
        }
    }
    _snwprintf(cands[nc++], 700, L"https://%ls/favicon.ico", host);
    _snwprintf(cands[nc++], 700, L"http://%ls/favicon.ico", host);
    if (g_fav.fallback) _snwprintf(cands[nc++], 700, L"https://icons.duckduckgo.com/ip3/%ls.ico", host);
    for (int i = 0; i < nc; i++) {
        cands[i][699] = 0;
        if (!FavGet(cands[i], 1500000, &buf, &n)) continue;
        const wchar_t *ext = ImgExt(buf, n);
        int ok = 0;
        if (ext) {
            HICON ic = IconFromBytes(buf, n); /* убеждаемся, что картинка читается */
            if (ic) {
                DestroyIcon(ic);
                wchar_t fp[MAX_PATH * 2];
                FavName(host, ext, fp, MAX_PATH * 2);
                HANDLE f = CreateFileW(fp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                if (f != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(f, buf, n, &w, NULL); CloseHandle(f); ok = w == n; }
            }
        }
        free(buf);
        if (ok) { Log(L"значок сайта %ls: сохранён (%ls)", host, cands[i]); return 1; }
    }
    wchar_t np[MAX_PATH * 2];
    FavName(host, L"none", np, MAX_PATH * 2); /* отметка о неудаче */
    HANDLE f = CreateFileW(np, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    Log(L"значок сайта %ls: получить не удалось", host);
    return 0;
}
static wchar_t g_favq[200][128];
static int g_favN, g_favRun, g_favCSOk;
static CRITICAL_SECTION g_favCS;
static DWORD WINAPI FavThread(LPVOID p) {
    (void)p;
    for (;;) {
        wchar_t host[128];
        EnterCriticalSection(&g_favCS);
        if (!g_favN) { g_favRun = 0; LeaveCriticalSection(&g_favCS); break; }
        cp(host, 128, g_favq[0]);
        for (int i = 1; i < g_favN; i++) cp(g_favq[i - 1], 128, g_favq[i]);
        g_favN--;
        LeaveCriticalSection(&g_favCS);
        int ok = FavFetchHost(host);
        PostMessageW(g_ctl, WM_FAVDONE, (WPARAM)ok, 0);
    }
    return 0;
}
static void FavQueue(const wchar_t *host, int force) {
    wchar_t fp[MAX_PATH * 2];
    if (!g_fav.on || !host || !host[0]) return;
    if (!force && (FavFind(host, fp, MAX_PATH * 2) || FavNoneRecent(host))) return;
    if (!g_favCSOk) { InitializeCriticalSection(&g_favCS); g_favCSOk = 1; }
    EnterCriticalSection(&g_favCS);
    int dup = 0;
    for (int i = 0; i < g_favN; i++) if (!wcscmp(g_favq[i], host)) dup = 1;
    if (!dup && g_favN < 200) { cp(g_favq[g_favN++], 128, host); }
    int start = !g_favRun && g_favN;
    if (start) g_favRun = 1;
    LeaveCriticalSection(&g_favCS);
    if (start) {
        HANDLE th = CreateThread(NULL, 0, FavThread, NULL, 0, NULL);
        if (th) CloseHandle(th); else { EnterCriticalSection(&g_favCS); g_favRun = 0; LeaveCriticalSection(&g_favCS); }
    }
}
static void FavClear(void) { /* удалить кэш значков (файлы и отметки неудач) */
    wchar_t d[MAX_PATH], pat[MAX_PATH + 4];
    FavDir(d, MAX_PATH);
    _snwprintf(pat, MAX_PATH + 4, L"%ls*", d);
    pat[MAX_PATH + 3] = 0;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        wchar_t fp[MAX_PATH * 2];
        _snwprintf(fp, MAX_PATH * 2, L"%ls%ls", d, fd.cFileName);
        fp[MAX_PATH * 2 - 1] = 0;
        DeleteFileW(fp);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
static HBITMAP EntryBmp(const Entry *e, int sec) {
    if (e->type == 2) return NULL;
    wchar_t hostKey[140] = L"";
    if (sec == SEC_BOOK && e->type == 0) HostOfUrl(e->action, hostKey, 140);
    wchar_t key[900];
    _snwprintf(key, 900, L"%d|%d|%ls|%ls", sec, e->type, e->icon, e->type == 1 ? L"" : (sec == SEC_BOOK ? hostKey : e->action));
    key[899] = 0;
    for (int i = 0; i < g_nic; i++) if (!wcscmp(g_ic[i].key, key)) return g_ic[i].bmp;
    if (g_nic >= ICACHE_MAX) return NULL;
    HBITMAP bm = NULL;
    HICON ic = NULL;
    if (e->icon[0]) ic = ManualIcon(e->icon);
    if (!ic) {
        if (e->type == 1) {
            SHSTOCKICONINFO si;
            memset(&si, 0, sizeof si);
            si.cbSize = sizeof si;
            if (SUCCEEDED(SHGetStockIconInfo(SIID_FOLDER, SHGSI_ICON | SHGSI_SMALLICON, &si))) ic = si.hIcon;
        } else if (sec == SEC_BOOK) { /* значок сайта из кэша, иначе стандартный значок ссылки (и ставим загрузку в очередь) */
            wchar_t fp[MAX_PATH * 2];
            if (hostKey[0] && g_fav.on && FavFind(hostKey, fp, MAX_PATH * 2)) ic = IconFromImageFile(fp);
            if (!ic) {
                SHFILEINFOW sfi;
                memset(&sfi, 0, sizeof sfi);
                if (SHGetFileInfoW(L"site.url", FILE_ATTRIBUTE_NORMAL, &sfi, sizeof sfi, SHGFI_ICON | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES)) ic = sfi.hIcon;
                if (hostKey[0]) FavQueue(hostKey, 0);
            }
        } else if (e->action[0]) {
            wchar_t p[1100];
            if (e->action[0] == L'@') {
                if (!wcscmp(e->action, L"@taskmgr")) {
                    ExpandEnvironmentStringsW(L"%SystemRoot%\\System32\\Taskmgr.exe", p, 1100);
                    bm = BmpForPath(p, 0);
                } else ic = StockIconFor(e->action);
            } else {
                ExpandEnvironmentStringsW(e->action, p, 1100);
                bm = BmpForPath(p, sec == SEC_FOLDER);
            }
        }
    }
    if (!bm && ic) bm = BmpFromIcon(ic);
    if (ic) DestroyIcon(ic);
    cp(g_ic[g_nic].key, 900, key);
    g_ic[g_nic].bmp = bm;
    g_nic++;
    return bm;
}
static void SetItemBmp(HMENU m, int pos, HBITMAP bm) {
    if (!bm) return;
    MENUITEMINFOW mi;
    memset(&mi, 0, sizeof mi);
    mi.cbSize = sizeof mi;
    mi.fMask = MIIM_BITMAP;
    mi.hbmpItem = bm;
    SetMenuItemInfoW(m, (UINT)pos, TRUE, &mi);
}

/* аннотации пунктов: всплывающая подсказка рядом с выделенным пунктом меню */
static HWND g_tip;
static wchar_t g_tipText[420];
static TOOLINFOW g_ti;
static void TipInit(void) {
    if (g_tip) return;
    g_tip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, 0, 0, 0, 0, g_ctl, NULL, g_hinst, NULL);
    if (!g_tip) return;
    memset(&g_ti, 0, sizeof g_ti);
    g_ti.cbSize = sizeof g_ti;
    g_ti.uFlags = TTF_TRACK | TTF_ABSOLUTE;
    g_ti.hwnd = g_ctl;
    g_ti.uId = 1;
    g_ti.lpszText = g_tipText;
    SendMessageW(g_tip, TTM_ADDTOOLW, 0, (LPARAM)&g_ti);
    SendMessageW(g_tip, TTM_SETMAXTIPWIDTH, 0, S(420));
}
static void TipHide(void) { if (g_tip) SendMessageW(g_tip, TTM_TRACKACTIVATE, FALSE, (LPARAM)&g_ti); }
static void TipShow(const wchar_t *text, int x, int y) {
    if (!g_tip) return;
    cp(g_tipText, WSZ(g_tipText), text);
    SendMessageW(g_tip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&g_ti);
    SendMessageW(g_tip, TTM_TRACKPOSITION, 0, MAKELPARAM(x, y));
    SendMessageW(g_tip, TTM_TRACKACTIVATE, TRUE, (LPARAM)&g_ti);
}
static HMENU g_selMenu; /* меню, в котором сейчас выделен пункт */
static int g_nested; /* 1 = поверх нашего меню открыто контекстное меню пункта */
static int EntryTarget(const Entry *e, wchar_t *out, int n, int *exists);
static void OnMenuSelect(WPARAM w, LPARAM l) {
    UINT id = LOWORD(w), fl = HIWORD(w);
    HMENU hm = (HMENU)l;
    if (g_nested) return;
    if (hm) g_selMenu = hm;
    if (!hm || fl == 0xFFFF || (fl & (MF_POPUP | MF_SEPARATOR)) || !id) { TipHide(); return; }
    if (id >= ID_ENT0 && id < ID_ENT0 + NSEC * MAXE) {
        int sec = (int)(id - ID_ENT0) / MAXE, idx = (int)(id - ID_ENT0) % MAXE;
        static wchar_t tipPath[1100];
        const wchar_t *tip = NULL;
        if (idx < g_cnt[sec]) {
            int ex = 0;
            if (g_ent[sec][idx].note[0]) tip = g_ent[sec][idx].note;
            else if (sec == SEC_BOOK && g_ent[sec][idx].type == 0) tip = g_ent[sec][idx].action; /* у закладки подсказка — адрес */
            else if (g_ent[sec][idx].type == 0 && EntryTarget(&g_ent[sec][idx], tipPath, 1100, &ex)) tip = tipPath; /* нет подсказки: полный путь */
        }
        if (tip) {
            int n = GetMenuItemCount(hm);
            for (int p = 0; p < n; p++) {
                if (GetMenuItemID(hm, p) == id) {
                    RECT rc;
                    if (GetMenuItemRect(NULL, hm, (UINT)p, &rc)) { TipShow(tip, rc.right + 2, rc.top); return; }
                }
            }
        }
    }
    TipHide();
}

/* ---------- мини-диалоги ---------- */
typedef struct Dlg {
    HWND h;
    int done, result;
    void (*oncmd)(struct Dlg *, int, int);
    LRESULT (*onnotify)(struct Dlg *, NMHDR *);
} Dlg;

static LRESULT CALLBACK DlgProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW *)l)->lpCreateParams);
    Dlg *d = (Dlg *)GetWindowLongPtrW(h, GWLP_USERDATA);
    switch (m) {
    case WM_COMMAND: if (d && d->oncmd) d->oncmd(d, LOWORD(w), HIWORD(w)); return 0;
    case WM_NOTIFY: if (d && d->onnotify) return d->onnotify(d, (NMHDR *)l); return 0;
    case WM_CLOSE: if (d) { d->result = 0; d->done = 1; } return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static HWND Mk(HWND p, const wchar_t *cls, const wchar_t *txt, DWORD st, DWORD ex, int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(ex, cls, txt, WS_CHILD | WS_VISIBLE | st, S(x), S(y), S(w), S(h), p, (HMENU)(INT_PTR)id, g_hinst, NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
    return c;
}
static HWND Lbl(HWND p, const wchar_t *t, int x, int y, int w, int h) { return Mk(p, L"STATIC", t, SS_LEFT, 0, x, y, w, h, -1); }
static HWND Edt(HWND p, int x, int y, int w, int h, int id) { return Mk(p, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, x, y, w, h, id); }
static HWND Btn(HWND p, const wchar_t *t, int x, int y, int w, int h, int id, int def) {
    return Mk(p, L"BUTTON", t, WS_TABSTOP | (def ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON), 0, x, y, w, h, id);
}
static void NewDlg(Dlg *d, const wchar_t *title, int cw, int ch) {
    memset(d, 0, sizeof *d);
    DWORD st = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    RECT r = { 0, 0, S(cw), S(ch) };
    AdjustWindowRectEx(&r, st, FALSE, WS_EX_DLGMODALFRAME);
    int w = r.right - r.left, h = r.bottom - r.top;
    POINT pt;
    GetCursorPos(&pt);
    MONITORINFO mi;
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi);
    int x = (mi.rcWork.left + mi.rcWork.right - w) / 2, y = (mi.rcWork.top + mi.rcWork.bottom - h) / 2;
    d->h = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"CBDlg", title, st, x, y, w, h, NULL, NULL, g_hinst, d);
}
static int RunModal(Dlg *d, HWND owner) {
    g_modal++;
    if (owner == g_ctl) EnableButtons(FALSE); else EnableWindow(owner, FALSE);
    ShowWindow(d->h, SW_SHOW);
    SetForegroundWindow(d->h);
    MSG msg;
    while (!d->done) {
        BOOL r = GetMessageW(&msg, NULL, 0, 0);
        if (r <= 0) { if (r == 0) PostQuitMessage((int)msg.wParam); break; }
        if (!IsDialogMessageW(d->h, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    if (owner == g_ctl) EnableButtons(TRUE);
    else { EnableWindow(owner, TRUE); SetForegroundWindow(owner); }
    DestroyWindow(d->h);
    g_modal--;
    return d->result;
}

/* --- диалог действия / пункта / папки --- */
enum { AM_ACTION = 0, AM_ITEM = 1, AM_FOLDER = 2 };
static int Chk(HWND h);
static int BrowseOpenAt(HWND owner, const wchar_t *filter, const wchar_t *cur, wchar_t *out, int n);
static int BrowseDirAt(HWND owner, const wchar_t *cur, wchar_t *out);
static HWND Chkbox(HWND p, const wchar_t *t, int x, int y, int w, int id, int on);
typedef struct { Dlg d; int mode; wchar_t name[128], action[520], args[260]; int hide; HWND eName, cb, ePath, eArgs, chHide; } ActDlg;

static void ActEnable(ActDlg *a) {
    BOOL open = (int)SendMessageW(a->cb, CB_GETCURSEL, 0, 0) == NBI;
    EnableWindow(a->ePath, open);
    EnableWindow(a->eArgs, open);
    if (a->chHide) EnableWindow(a->chHide, open);
    EnableWindow(GetDlgItem(a->d.h, 305), open);
    EnableWindow(GetDlgItem(a->d.h, 306), open);
}
static void ActCmd(Dlg *d, int id, int code) {
    ActDlg *a = (ActDlg *)d;
    switch (id) {
    case 302:
        if (code == CBN_SELCHANGE) ActEnable(a);
        break;
    case 305: {
        wchar_t f[MAX_PATH] = L"", cur[1100];
        GetWindowTextW(a->ePath, cur, 1100);
        if (BrowseOpenAt(d->h, L"Программы и скрипты\0*.exe;*.com;*.bat;*.cmd;*.vbs;*.vbe;*.js;*.jse;*.wsf;*.ps1;*.py;*.lnk\0Все файлы\0*.*\0", cur, f, MAX_PATH)) SetWindowTextW(a->ePath, f);
        break;
    }
    case 306: {
        wchar_t f[MAX_PATH], cur[1100];
        GetWindowTextW(a->ePath, cur, 1100);
        if (BrowseDirAt(d->h, cur, f)) SetWindowTextW(a->ePath, f);
        break;
    }
    case IDOK:
        if (a->mode != AM_ACTION) {
            GetWindowTextW(a->eName, a->name, 128);
            Trim(a->name);
            if (!a->name[0]) { MessageBoxW(d->h, L"Введите название.", APPNAME, MB_ICONINFORMATION); return; }
        }
        if (a->mode != AM_FOLDER) {
            int s = (int)SendMessageW(a->cb, CB_GETCURSEL, 0, 0);
            if (s >= 0 && s < NBI) { cp(a->action, WSZ(a->action), BI[s].id); a->args[0] = 0; }
            else {
                GetWindowTextW(a->ePath, a->action, 520);
                Trim(a->action);
                GetWindowTextW(a->eArgs, a->args, 260);
                a->hide = a->chHide ? Chk(a->chHide) : 0;
                if (!a->action[0]) { MessageBoxW(d->h, L"Введите путь, ссылку или программу.", APPNAME, MB_ICONINFORMATION); return; }
            }
        }
        d->result = 1;
        d->done = 1;
        break;
    case IDCANCEL: d->done = 1; break;
    }
}
/* возвращает 1 если OK; значения записываются в name/action/args только при OK */
static int EditActDlg(int mode, const wchar_t *title, wchar_t *name, wchar_t *action, wchar_t *args, int *hide, HWND owner) {
    ActDlg a;
    memset(&a, 0, sizeof a);
    a.mode = mode;
    NewDlg(&a.d, title, 480, mode == AM_FOLDER ? 108 : (mode == AM_ITEM ? 276 : 252));
    a.d.oncmd = ActCmd;
    HWND h = a.d.h;
    int y = 12;
    if (mode != AM_ACTION) {
        Lbl(h, L"Название:", 12, y, 456, 18);
        y += 20;
        a.eName = Edt(h, 12, y, 456, 24, 301);
        SetWindowTextW(a.eName, name);
        y += 36;
    }
    if (mode != AM_FOLDER) {
        Lbl(h, L"Действие:", 12, y, 456, 18);
        y += 20;
        a.cb = Mk(h, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 12, y, 456, 260, 302);
        for (int i = 0; i < NBI; i++) SendMessageW(a.cb, CB_ADDSTRING, 0, (LPARAM)BI[i].label);
        SendMessageW(a.cb, CB_ADDSTRING, 0, (LPARAM)L"Открыть файл / папку / ссылку / программу");
        y += 36;
        Lbl(h, L"Путь, ссылка или программа:", 12, y, 456, 18);
        y += 20;
        a.ePath = Edt(h, 12, y, 300, 24, 303);
        Btn(h, L"Файл…", 320, y, 70, 24, 305, 0);
        Btn(h, L"Папка…", 396, y, 72, 24, 306, 0);
        y += 36;
        Lbl(h, L"Аргументы (необязательно):", 12, y, 456, 18);
        y += 20;
        a.eArgs = Edt(h, 12, y, 456, 24, 304);
        y += 36;
        if (mode == AM_ACTION && hide) {
            a.chHide = Chkbox(h, L"Запускать без окна (скрыто; удобно для .bat/.vbs)", 12, y, 456, 307, *hide);
            y += 32;
        }
        int sel = NBI;
        for (int i = 0; i < NBI; i++) if (!wcscmp(action, BI[i].id)) sel = i;
        SendMessageW(a.cb, CB_SETCURSEL, sel, 0);
        if (sel == NBI) { SetWindowTextW(a.ePath, action); SetWindowTextW(a.eArgs, args); }
        ActEnable(&a);
    }
    Btn(h, L"OK", 288, y, 85, 28, IDOK, 1);
    Btn(h, L"Отмена", 383, y, 85, 28, IDCANCEL, 0);
    if (!RunModal(&a.d, owner)) return 0;
    if (mode != AM_ACTION) cp(name, 128, a.name);
    if (mode != AM_FOLDER) { cp(action, 520, a.action); cp(args, 260, a.args); if (hide) *hide = a.hide; }
    return 1;
}

/* ---------- трей и копирование данных активного окна ---------- */
#define WM_TRAY (WM_APP + 1)
static NOTIFYICONDATAW g_nid;
static int g_trayOn;
static UINT g_wmTaskbar;
static HICON g_trayIcon;

static void TrayTip(wchar_t *tip, int n) {
    _snwprintf(tip, (size_t)n, L"CornerBtn %ls — кнопка в углу: %ls", APPVER, g_cfg.show ? L"показана" : L"скрыта");
    tip[n - 1] = 0;
}
static HICON g_trayNumIcon;
static HICON MakeNumIcon(int num, const wchar_t *font, int bold, COLORREF fg, COLORREF bg) {
    int sz = GetSystemMetrics(SM_CXSMICON);
    if (sz < 16) sz = 16;
    HDC sdc = GetDC(NULL);
    HDC dc = CreateCompatibleDC(sdc);
    HBITMAP col = CreateCompatibleBitmap(sdc, sz, sz);
    HBITMAP old = (HBITMAP)SelectObject(dc, col);
    RECT r = { 0, 0, sz, sz };
    HBRUSH br = CreateSolidBrush(bg);
    FillRect(dc, &r, br);
    DeleteObject(br);
    wchar_t t[16];
    if (num > 0) _snwprintf(t, 16, L"%d", num); else cp(t, 16, L"?");
    t[15] = 0;
    int h = wcslen(t) > 1 ? sz * 3 / 4 : sz * 19 / 20;
    HFONT f = CreateFontW(-h, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, font);
    HFONT of = (HFONT)SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, fg);
    DrawTextW(dc, t, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, of);
    DeleteObject(f);
    SelectObject(dc, old);
    HBITMAP mask = CreateBitmap(sz, sz, 1, 1, NULL);
    HDC mdc = CreateCompatibleDC(sdc);
    HBITMAP mo = (HBITMAP)SelectObject(mdc, mask);
    PatBlt(mdc, 0, 0, sz, sz, BLACKNESS); /* маска «всё непрозрачно» */
    SelectObject(mdc, mo);
    DeleteDC(mdc);
    ICONINFO ii;
    memset(&ii, 0, sizeof ii);
    ii.fIcon = TRUE;
    ii.hbmMask = mask;
    ii.hbmColor = col;
    HICON ic = CreateIconIndirect(&ii);
    DeleteObject(mask);
    DeleteObject(col);
    DeleteDC(dc);
    ReleaseDC(NULL, sdc);
    return ic;
}
static HICON TrayCurIcon(void) {
    if (g_cfg.trayNum) {
        COLORREF fg = g_cfg.trayFg, bg = g_cfg.trayBg;
        if (g_cfg.trayByDesk && g_deskNum > 0) { fg = g_trayFgN[(g_deskNum - 1) % 8]; bg = g_trayBgN[(g_deskNum - 1) % 8]; }
        HICON ic = MakeNumIcon(g_deskNum, g_cfg.trayFont, g_cfg.trayBold, fg, bg);
        if (ic) {
            if (g_trayNumIcon) DestroyIcon(g_trayNumIcon);
            g_trayNumIcon = ic;
            return ic;
        }
    }
    if (!g_trayIcon) g_trayIcon = (HICON)LoadImageW(g_hinst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    return g_trayIcon;
}
static int TrayAdd(void) {
    HICON cur = TrayCurIcon();
    memset(&g_nid, 0, sizeof g_nid);
    g_nid.cbSize = sizeof g_nid;
    g_nid.hWnd = g_ctl;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY;
    g_nid.hIcon = cur;
    TrayTip(g_nid.szTip, 128);
    g_trayOn = Shell_NotifyIconW(NIM_ADD, &g_nid) ? 1 : 0;
    return g_trayOn;
}
static void TrayRemove(void) {
    if (g_trayOn) { Shell_NotifyIconW(NIM_DELETE, &g_nid); g_trayOn = 0; }
}
static void TrayUpdate(void) {
    if (!g_trayOn) return;
    TrayTip(g_nid.szTip, 128);
    g_nid.hIcon = TrayCurIcon();
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}
/* ---------- всплывающее окно у значка в трее: число окон по виртуальным столам ---------- */
typedef struct { wchar_t t[100]; int kind, desk; } TipLine; /* kind: 0 заголовок стола, 1 счётчик, 2 название окна, 3 разделитель */
typedef struct { int n, cur, cnt[64], tn[64]; wchar_t t[64][6][90]; BYTE ids[16 * 64]; } TipData;
static TipData g_td;
static HWND g_tipWnd;
static int g_tipShown;
static DWORD g_trayLastMove;
static int DeskIdsRaw(BYTE *ids) { /* список GUID виртуальных столов из реестра; возвращает их число */
    int n = 0;
    for (int pass = 0; pass < 2 && !n; pass++) {
        wchar_t path[260];
        DWORD sid = 0;
        ProcessIdToSessionId(GetCurrentProcessId(), &sid);
        if (pass == 0) cp(path, 260, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VirtualDesktops");
        else _snwprintf(path, 260, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\SessionInfo\\%lu\\VirtualDesktops", (unsigned long)sid);
        path[259] = 0;
        HKEY k;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_READ, &k) == ERROR_SUCCESS) {
            DWORD sz = 16 * 64;
            if (RegQueryValueExW(k, L"VirtualDesktopIDs", NULL, NULL, ids, &sz) == ERROR_SUCCESS && sz >= 16) n = (int)(sz / 16);
            RegCloseKey(k);
        }
    }
    return n;
}
static BOOL CALLBACK TipEnum(HWND h, LPARAM l) {
    (void)l;
    if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
    LONG ex = GetWindowLongW(h, GWL_EXSTYLE);
    if ((ex & WS_EX_TOOLWINDOW) && !(ex & WS_EX_APPWINDOW)) return TRUE;
    if (IsOurs(h)) return TRUE;
    wchar_t cls[80], title[200];
    GetClassNameW(h, cls, 80);
    if (!wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW") || !wcscmp(cls, L"Shell_TrayWnd") || !wcscmp(cls, L"Shell_SecondaryTrayWnd") || !wcscmp(cls, L"Windows.UI.Core.CoreWindow")) return TRUE;
    if (!GetWindowTextW(h, title, 200)) return TRUE;
    GUID id;
    if (!g_vdm || FAILED(g_vdm->v->GetWindowDesktopId(g_vdm, h, &id))) return TRUE;
    int di = -1;
    for (int i = 0; i < g_td.n; i++) if (!memcmp(g_td.ids + i * 16, &id, 16)) { di = i; break; }
    if (di < 0) return TRUE;
    DWORD ck = 0;
    DwmGetWindowAttribute(h, 14 /* DWMWA_CLOAKED */, &ck, sizeof ck);
    if (ck && (!(ck & 2) || di == g_td.cur)) return TRUE; /* скрытые окна приложений и «призраки» не считаем */
    if (g_td.tn[di] < 6) { cp(g_td.t[di][g_td.tn[di]], 90, title); g_td.tn[di]++; }
    g_td.cnt[di]++;
    return TRUE;
}
static void RuPlural(int n, wchar_t *out, int sz) {
    int a = n % 10, b2 = n % 100;
    if (a == 1 && b2 != 11) _snwprintf(out, (size_t)sz, L"%d открытое окно", n);
    else if (a >= 2 && a <= 4 && !(b2 >= 12 && b2 <= 14)) _snwprintf(out, (size_t)sz, L"%d открытых окна", n);
    else _snwprintf(out, (size_t)sz, L"%d открытых окон", n);
    out[sz - 1] = 0;
}
static int TrayIconRect(RECT *r) {
    NOTIFYICONIDENTIFIER ni;
    memset(&ni, 0, sizeof ni);
    ni.cbSize = sizeof ni;
    ni.hWnd = g_nid.hWnd;
    ni.uID = g_nid.uID;
    return SUCCEEDED(Shell_NotifyIconGetRect(&ni, r));
}
static int CursorOverTray(void) {
    RECT r;
    POINT p;
    GetCursorPos(&p);
    if (TrayIconRect(&r)) { InflateRect(&r, 2, 2); return PtInRect(&r, p); }
    return GetTickCount() - g_trayLastMove < 700;
}
static LRESULT CALLBACK TipProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    return DefWindowProcW(h, m, w, l);
}
static void HideTrayTip(void) {
    KillTimer(g_ctl, 12);
    KillTimer(g_ctl, 13);
    if (g_tipWnd && g_tipShown) ShowWindow(g_tipWnd, SW_HIDE);
    g_tipShown = 0;
}
static void ShowTrayTip(int atCursor) {
    memset(&g_td, 0, sizeof g_td);
    int idx = -1;
    g_td.n = DeskIdsRaw(g_td.ids);
    if (g_td.n < 1) return;
    { int dummy; DeskInfo(&dummy); idx = dummy; }
    g_td.cur = idx;
    EnumWindows(TipEnum, 0);
    int cap = g_td.n * 9 + 2, nl = 0;
    TipLine *ln = (TipLine *)calloc((size_t)cap, sizeof(TipLine));
    if (!ln) return;
    for (int d = 0; d < g_td.n; d++) {
        if (d > 0) { ln[nl].kind = 3; ln[nl++].desk = d; }
        {
            wchar_t nm[64];
            int hasN = g_trayInfo.nameMode && DeskName(d + 1, nm, 64);
            if (hasN && g_trayInfo.nameMode == 1) _snwprintf(ln[nl].t, 100, L"%ls:", nm);
            else if (hasN) _snwprintf(ln[nl].t, 100, L"%d \u2014 %ls:", d + 1, nm);
            else _snwprintf(ln[nl].t, 100, L"Рабочий стол %d:", d + 1);
            ln[nl].kind = 0; ln[nl++].desk = d;
        }
        RuPlural(g_td.cnt[d], ln[nl].t, 100); ln[nl].kind = 1; ln[nl++].desk = d;
        if (g_trayInfo.titles) {
            for (int j = 0; j < g_td.tn[d]; j++) { _snwprintf(ln[nl].t, 100, L"  • %ls", g_td.t[d][j]); ln[nl].kind = 2; ln[nl++].desk = d; }
            if (g_td.cnt[d] > g_td.tn[d]) { _snwprintf(ln[nl].t, 100, L"  … и ещё %d", g_td.cnt[d] - g_td.tn[d]); ln[nl].kind = 2; ln[nl++].desk = d; }
        }
    }
    HDC sdc = GetDC(NULL);
    HDC dc = CreateCompatibleDC(sdc);
    HFONT fm = CreateFontW(-S(g_trayInfo.size), 0, 0, 0, g_trayInfo.bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, g_trayInfo.font);
    HFONT fs = CreateFontW(-S(g_trayInfo.size * 85 / 100), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, g_trayInfo.font);
    int pad = S(12), maxW = S(520), W = S(150), H = pad, y0[600], hh[600];
    if (nl > 600) nl = 600;
    for (int i = 0; i < nl; i++) {
        HFONT of = (HFONT)SelectObject(dc, ln[i].kind == 2 ? fs : fm);
        TEXTMETRICW tm;
        SIZE sz = { 0, 0 };
        GetTextMetricsW(dc, &tm);
        if (ln[i].kind == 3) hh[i] = S(10);
        else { hh[i] = tm.tmHeight + S(2); GetTextExtentPoint32W(dc, ln[i].t, (int)wcslen(ln[i].t), &sz); }
        SelectObject(dc, of);
        if (sz.cx + 2 * pad > W) W = sz.cx + 2 * pad;
        y0[i] = H;
        H += hh[i];
    }
    H += pad;
    if (W > maxW) W = maxW;
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    BYTE *bits = NULL;
    HBITMAP dib = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    if (!dib || !bits) { free(ln); DeleteObject(fm); DeleteObject(fs); DeleteDC(dc); ReleaseDC(NULL, sdc); return; }
    HBITMAP ob = (HBITMAP)SelectObject(dc, dib);
    /* фон по строкам: подсветка текущего стола или обычный */
    COLORREF *rowBg = (COLORREF *)malloc(sizeof(COLORREF) * (size_t)H);
    COLORREF *rowFg = (COLORREF *)malloc(sizeof(COLORREF) * (size_t)H);
    for (int y = 0; y < H; y++) { rowBg[y] = g_trayInfo.bg; rowFg[y] = g_trayInfo.fg; }
    for (int i = 0; i < nl; i++)
        if (g_trayInfo.hl && ln[i].kind != 3 && ln[i].desk == g_td.cur)
            for (int y = y0[i]; y < y0[i] + hh[i] && y < H; y++) { rowBg[y] = g_trayInfo.hlc; rowFg[y] = g_trayInfo.hlFg; }
    for (int y = 0; y < H; y++) {
        COLORREF c = rowBg[y];
        DWORD px = (DWORD)(GetBValue(c) | (GetGValue(c) << 8) | (GetRValue(c) << 16));
        DWORD *row = (DWORD *)(bits + (size_t)y * W * 4);
        for (int x = 0; x < W; x++) row[x] = px;
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, g_trayInfo.fg);
    for (int i = 0; i < nl; i++) {
        if (ln[i].kind == 3) {
            COLORREF mix = RGB((GetRValue(g_trayInfo.fg) + GetRValue(g_trayInfo.bg)) / 2, (GetGValue(g_trayInfo.fg) + GetGValue(g_trayInfo.bg)) / 2, (GetBValue(g_trayInfo.fg) + GetBValue(g_trayInfo.bg)) / 2);
            HBRUSH mb = CreateSolidBrush(mix);
            RECT lr = { pad, y0[i] + hh[i] / 2, W - pad, y0[i] + hh[i] / 2 + 1 };
            FillRect(dc, &lr, mb);
            DeleteObject(mb);
            continue;
        }
        HFONT of = (HFONT)SelectObject(dc, ln[i].kind == 2 ? fs : fm);
        SetTextColor(dc, (g_trayInfo.hl && ln[i].desk == g_td.cur) ? g_trayInfo.hlFg : g_trayInfo.fg);
        RECT tr = { pad, y0[i], W - pad, y0[i] + hh[i] };
        DrawTextW(dc, ln[i].t, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, of);
    }
    GdiFlush();
    /* прозрачность только у фона: по отклонению пикселя от фона находим долю цвета текста */
    float a = g_trayInfo.bgA / 100.0f;
    for (int y = 0; y < H; y++) {
        COLORREF bc = rowBg[y], fc = rowFg[y];
        int fR = GetRValue(fc), fG = GetGValue(fc), fB = GetBValue(fc);
        int bR = GetRValue(bc), bG = GetGValue(bc), bB = GetBValue(bc);
        int dR = fR - bR, dG = fG - bG, dB = fB - bB;
        int aR = abs(dR), aG = abs(dG), aB = abs(dB);
        int ch = (aR >= aG && aR >= aB) ? 0 : (aG >= aB ? 1 : 2);
        int dd = ch == 0 ? dR : (ch == 1 ? dG : dB), bb = ch == 0 ? bR : (ch == 1 ? bG : bB);
        BYTE *row = bits + (size_t)y * W * 4;
        for (int x = 0; x < W; x++) {
            BYTE *p = row + x * 4;
            float c = 0;
            if (abs(dd) >= 6) {
                int v = ch == 0 ? p[2] : (ch == 1 ? p[1] : p[0]);
                c = (float)(v - bb) / (float)dd;
                if (c < 0) c = 0;
                if (c > 1) c = 1;
            }
            float oR = bR * (1 - c) * a + fR * c, oG = bG * (1 - c) * a + fG * c, oB = bB * (1 - c) * a + fB * c, oA = (a * (1 - c) + c) * 255.0f;
            p[0] = (BYTE)(oB + 0.5f); p[1] = (BYTE)(oG + 0.5f); p[2] = (BYTE)(oR + 0.5f); p[3] = (BYTE)(oA + 0.5f);
        }
    }
    /* положение: у значка в трее, иначе у курсора */
    RECT ir;
    POINT cp2;
    GetCursorPos(&cp2);
    int have = !atCursor && TrayIconRect(&ir);
    if (!have) { ir.left = cp2.x - 8; ir.right = cp2.x + 8; ir.top = cp2.y - 8; ir.bottom = cp2.y + 8; }
    MONITORINFO mi;
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromRect(&ir, MONITOR_DEFAULTTONEAREST), &mi);
    int x = (ir.left + ir.right) / 2 - W / 2;
    int y = (ir.top + ir.bottom) / 2 > (mi.rcMonitor.top + mi.rcMonitor.bottom) / 2 ? ir.top - H - S(8) : ir.bottom + S(8);
    if (x + W > mi.rcWork.right) x = mi.rcWork.right - W;
    if (x < mi.rcWork.left) x = mi.rcWork.left;
    if (y + H > mi.rcWork.bottom) y = mi.rcWork.bottom - H;
    if (y < mi.rcWork.top) y = mi.rcWork.top;
    if (!g_tipWnd) g_tipWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, L"CBTrayTip", L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, g_hinst, NULL);
    if (g_tipWnd) {
        POINT pd = { x, y }, ps = { 0, 0 };
        SIZE sz = { W, H };
        BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        SetWindowPos(g_tipWnd, HWND_TOPMOST, x, y, W, H, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        UpdateLayeredWindow(g_tipWnd, sdc, &pd, &sz, dc, &ps, 0, &bf, ULW_ALPHA);
        g_tipShown = 1;
    }
    SelectObject(dc, ob);
    DeleteObject(dib);
    DeleteObject(fm);
    DeleteObject(fs);
    DeleteDC(dc);
    ReleaseDC(NULL, sdc);
    free(rowBg);
    free(rowFg);
    free(ln);
}
static void TrayHover(void) { /* мышь над значком в трее */
    if (!g_trayInfo.on || g_modal || g_inMenu) return;
    g_trayLastMove = GetTickCount();
    if (g_tipShown) return;
    SetTimer(g_ctl, 12, (UINT)(g_trayInfo.delay < 10 ? 10 : g_trayInfo.delay), NULL);
}
static void DeskNumChanged(void) { /* обновить номер стола на кнопках и в трее */
    int idx, n = DeskInfo(&idx);
    int num = (n >= 1 && idx >= 0) ? idx + 1 : (n == 0 ? 1 : 0); /* в реестре нет списка столов — стол один */
    int changed = num != g_deskNum;
    g_deskNum = num;
    if (g_cfg.content == 2) for (int i = 0; i < g_nmb; i++) if (g_mb[i] && g_mb[i]->hwnd) InvalidateRect(g_mb[i]->hwnd, NULL, FALSE);
    if (changed && g_cfg.trayNum) TrayUpdate();
}
static void Balloon(const wchar_t *title, const wchar_t *msg) {
    if (!g_trayOn) return;
    NOTIFYICONDATAW n = g_nid;
    n.uFlags = NIF_INFO;
    n.dwInfoFlags = NIIF_NONE | NIIF_NOSOUND;
    cp(n.szInfoTitle, WSZ(n.szInfoTitle), title);
    cp(n.szInfo, WSZ(n.szInfo), msg);
    Shell_NotifyIconW(NIM_MODIFY, &n);
}
static void ToggleShow(void) {
    g_cfg.show = !g_cfg.show;
    PutI(L"Options", L"ShowButtons", g_cfg.show);
    for (int i = 0; i < g_nmb; i++) UpdateVis(g_mb[i]);
    TrayUpdate();
}
static const wchar_t *ShowLabel(void) {
    return g_cfg.show ? L"Кнопка в углу экрана: ПОКАЗАНА  (нажмите, чтобы скрыть)" : L"Кнопка в углу экрана: СКРЫТА  (нажмите, чтобы показать)";
}

typedef struct { DWORD pid; HWND found; } KidFind;
static BOOL CALLBACK EnumKid(HWND c, LPARAM l) {
    KidFind *k = (KidFind *)l;
    DWORD pid = 0;
    GetWindowThreadProcessId(c, &pid);
    if (pid && pid != k->pid) { k->found = c; return FALSE; }
    return TRUE;
}
/* для приложений из магазина окно принадлежит ApplicationFrameHost; ищем окно настоящей программы внутри */
static HWND RealWin(HWND w) {
    wchar_t cls[64];
    GetClassNameW(w, cls, 64);
    if (!wcscmp(cls, L"ApplicationFrameWindow")) {
        KidFind k = { 0, NULL };
        GetWindowThreadProcessId(w, &k.pid);
        EnumChildWindows(w, EnumKid, (LPARAM)&k);
        if (k.found) return k.found;
    }
    return w;
}
static int ExePath(HWND w, wchar_t *out, int n) {
    DWORD pid = 0;
    out[0] = 0;
    GetWindowThreadProcessId(w, &pid);
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return 0;
    DWORD sz = (DWORD)n;
    int ok = QueryFullProcessImageNameW(h, 0, out, &sz) ? 1 : 0;
    CloseHandle(h);
    return ok;
}
typedef struct { USHORT Length, MaximumLength; PWSTR Buffer; } USTR;
typedef LONG (NTAPI *NtQIPfn)(HANDLE, ULONG, PVOID, ULONG, PULONG);
static int ProcCmdLine(HWND w, wchar_t *out, int n) { /* командная строка процесса (Windows 8.1+) */
    DWORD pid = 0;
    int ok = 0;
    out[0] = 0;
    GetWindowThreadProcessId(w, &pid);
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return 0;
    static NtQIPfn f;
    if (!f) f = (NtQIPfn)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess");
    if (f) {
        ULONG cap = 8192, len = 0;
        BYTE *buf = (BYTE *)malloc(cap);
        LONG st = -1;
        for (int k = 0; buf && k < 2; k++) {
            st = f(h, 60 /* ProcessCommandLineInformation */, buf, cap, &len);
            if (st == (LONG)0xC0000004 || st == (LONG)0xC0000023) {
                cap = len + 16;
                BYTE *nb = (BYTE *)realloc(buf, cap);
                if (!nb) { free(buf); buf = NULL; break; }
                buf = nb;
                continue;
            }
            break;
        }
        if (buf && st >= 0) {
            USTR *u = (USTR *)buf;
            if (u->Buffer && u->Length) {
                int cnt = u->Length / 2;
                if (cnt > n - 1) cnt = n - 1;
                memcpy(out, u->Buffer, (size_t)cnt * sizeof(wchar_t));
                out[cnt] = 0;
                ok = 1;
            }
        }
        free(buf);
    }
    CloseHandle(h);
    return ok;
}
static int CopyText(const wchar_t *s) {
    size_t bytes = (wcslen(s) + 1) * sizeof(wchar_t);
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!g) return 0;
    memcpy(GlobalLock(g), s, bytes);
    GlobalUnlock(g);
    if (!OpenClipboard(g_ctl)) { GlobalFree(g); return 0; }
    EmptyClipboard();
    SetClipboardData(CF_UNICODETEXT, g);
    CloseClipboard();
    return 1;
}
static void CopyInfo(int which) {
    HWND t = g_prevFg;
    if (!t || !IsWindow(t) || IsOurs(t) || BadClass(t)) {
        MessageBoxW(NULL, L"Нет подходящего активного окна.", APPNAME, MB_ICONINFORMATION);
        return;
    }
    HWND root = GetAncestor(t, GA_ROOT);
    if (!root) root = t;
    HWND rw = RealWin(root);
    static wchar_t buf[3000];
    wchar_t path[MAX_PATH * 2];
    int noargs = 0;
    buf[0] = 0;
    path[0] = 0;
    if (which == 1) {
        GetWindowTextW(root, buf, 3000);
        if (!buf[0]) { MessageBoxW(NULL, L"У этого окна нет заголовка.", APPNAME, MB_ICONINFORMATION); return; }
    } else {
        if (!ExePath(rw, path, MAX_PATH * 2)) {
            MessageBoxW(NULL, L"Не удалось определить программу этого окна (возможно, у неё повышенные права).", APPNAME, MB_ICONINFORMATION);
            return;
        }
        if (which == 2) {
            wchar_t *s = wcsrchr(path, L'\\');
            cp(buf, 3000, s ? s + 1 : path);
        } else if (which == 4) {
            _snwprintf(buf, 3000, L"\"%ls\"", path);
        } else if (which == 3) {
            static wchar_t cmd[2600], args[2600];
            const wchar_t *p;
            args[0] = 0;
            if (ProcCmdLine(rw, cmd, 2600)) {
                p = cmd;
                while (*p && iswspace(*p)) p++;
                if (*p == L'"') { p++; while (*p && *p != L'"') p++; if (*p) p++; }
                else while (*p && !iswspace(*p)) p++;
                while (*p && iswspace(*p)) p++;
                cp(args, 2600, p);
                Trim(args);
            } else noargs = 1;
            if (args[0]) _snwprintf(buf, 3000, L"\"%ls\" %ls", path, args);
            else _snwprintf(buf, 3000, L"\"%ls\"", path);
        } else if (which == 5) {
            PIDLIST_ABSOLUTE pidl = NULL;
            if (SUCCEEDED(SHParseDisplayName(path, NULL, &pidl, 0, NULL)) && pidl) {
                SHOpenFolderAndSelectItems(pidl, 0, NULL, 0);
                CoTaskMemFree(pidl);
            } else {
                wchar_t a[MAX_PATH * 2 + 16];
                _snwprintf(a, MAX_PATH * 2 + 16, L"/select,\"%ls\"", path);
                a[MAX_PATH * 2 + 15] = 0;
                ShellExecuteW(NULL, L"open", L"explorer.exe", a, NULL, SW_SHOWNORMAL);
            }
            return;
        }
    }
    buf[2999] = 0;
    if (CopyText(buf)) Balloon(noargs ? L"Скопировано без аргументов (не удалось их прочитать)" : L"Скопировано", buf);
    else MessageBoxW(NULL, L"Не удалось скопировать в буфер обмена.", APPNAME, MB_ICONWARNING);
}

static void LogStartup(void) {
    wchar_t bld[120];
    WinBuild(bld, 120);
    Log(L"Права процесса: %ls", IsElevated() ? L"АДМИНИСТРАТОР (перетаскивание из проводника блокируется Windows)" : L"обычный пользователь");
    Log(L"=== CornerBtn: журнал включён. %ls. VirtualDesktopManager: %ls (hr=0x%08lX)", bld, g_vdm ? L"да" : L"НЕТ", (unsigned long)g_vdmHr);
    for (int i = 0; i < g_nmb; i++)
        Log(L"  монитор %d: %ls %ld,%ld..%ld,%ld основной=%d включён=%d угол=%d dx=%d dy=%d", i + 1, g_mb[i]->dev,
            g_mb[i]->rc.left, g_mb[i]->rc.top, g_mb[i]->rc.right, g_mb[i]->rc.bottom, g_mb[i]->primary, g_mb[i]->enabled, g_mb[i]->corner, g_mb[i]->dx, g_mb[i]->dy);
}
static void CopyLog(void) {
    HANDLE h = CreateFileW(g_log, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) { MessageBoxW(NULL, L"Журнал пуст. Включите его, повторите действие и скопируйте снова.", APPNAME, MB_ICONINFORMATION); return; }
    DWORD sz = GetFileSize(h, NULL), rd = 0, skip = 0;
    if (sz > 60000) { SetFilePointer(h, (LONG)(sz - 60000), NULL, FILE_END); sz = 60000; }
    BYTE *buf = (BYTE *)malloc(sz + 4);
    if (!buf) { CloseHandle(h); return; }
    ReadFile(h, buf, sz, &rd, NULL);
    CloseHandle(h);
    if (rd >= 2 && buf[0] == 0xFF && buf[1] == 0xFE) skip = 2;
    rd &= ~1u;
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, rd - skip + 2);
    if (g) {
        BYTE *p = (BYTE *)GlobalLock(g);
        memcpy(p, buf + skip, rd - skip);
        p[rd - skip] = 0; p[rd - skip + 1] = 0;
        GlobalUnlock(g);
        if (OpenClipboard(g_ctl)) { EmptyClipboard(); SetClipboardData(CF_UNICODETEXT, g); CloseClipboard(); }
        else GlobalFree(g);
    }
    free(buf);
    MessageBoxW(NULL, L"Журнал скопирован в буфер обмена. Вставьте его (Ctrl+V) в чат.", APPNAME, MB_ICONINFORMATION);
}
/* ---------- диалог записи (пункт / категория), перетаскивание файлов ---------- */
static void BaseName(const wchar_t *path, wchar_t *out, int n, int isDir) {
    wchar_t tmp[MAX_PATH * 2];
    cp(tmp, WSZ(tmp), path);
    size_t l = wcslen(tmp);
    while (l > 3 && (tmp[l - 1] == L'\\' || tmp[l - 1] == L'/')) tmp[--l] = 0;
    wchar_t *s = wcsrchr(tmp, L'\\');
    const wchar_t *b = s ? s + 1 : tmp;
    if (!*b) b = tmp;
    cp(out, (size_t)n, b);
    if (!isDir) {
        wchar_t *dot = wcsrchr(out, L'.');
        if (dot && dot != out) *dot = 0;
    }
}
static int IsDirPath(const wchar_t *p) {
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
static int Chk(HWND h) { return SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED; }
static HWND Chkbox(HWND p, const wchar_t *t, int x, int y, int w, int id, int on) {
    HWND c = Mk(p, L"BUTTON", t, WS_TABSTOP | BS_AUTOCHECKBOX, 0, x, y, w, 22, id);
    SendMessageW(c, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
    return c;
}
/* ---- современный диалог выбора файла/папки: SetFolder всегда открывает именно заданное место, а не последнее использованное ---- */
static const GUID CB_CLSID_FileOpenDialog = { 0xDC1C5A9C, 0xE88A, 0x4DDE, { 0xA5, 0xA1, 0x60, 0xF8, 0x2A, 0x20, 0xAE, 0xF7 } };
static const GUID CB_IID_IFileOpenDialog = { 0xD57C7288, 0xD4AD, 0x4768, { 0xBE, 0x02, 0x9D, 0x96, 0x95, 0x32, 0xD9, 0x60 } };
static const GUID CB_IID_IShellItem = { 0x43826D1E, 0xE718, 0x42EE, { 0xBC, 0x55, 0xA1, 0xE2, 0x61, 0xC3, 0x7B, 0xFE } };
typedef HRESULT (WINAPI *PFN_SHCreateItem)(PCWSTR, IBindCtx *, REFIID, void **);
/* folder=1 — выбор папки; filter — строка вида "Имя\0*.ext\0...\0" или NULL. Возвращает 1 выбрано, 0 отмена, -1 диалог недоступен */
static int PickPath(HWND owner, int folder, const wchar_t *filter, const wchar_t *startPath, wchar_t *out, int n) {
    IFileOpenDialog *dlg = NULL;
    if (FAILED(CoCreateInstance(&CB_CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &CB_IID_IFileOpenDialog, (void **)&dlg)) || !dlg) return -1;
    PFN_SHCreateItem mk = (PFN_SHCreateItem)(void *)GetProcAddress(GetModuleHandleW(L"shell32.dll"), "SHCreateItemFromParsingName");
    DWORD opt = 0;
    dlg->lpVtbl->GetOptions(dlg, &opt);
    opt |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NODEREFERENCELINKS;
    if (folder) opt |= FOS_PICKFOLDERS; else opt |= FOS_FILEMUSTEXIST;
    dlg->lpVtbl->SetOptions(dlg, opt);
    COMDLG_FILTERSPEC spec[16];
    int ns = 0;
    if (!folder && filter) {
        const wchar_t *p = filter;
        while (*p && ns < 16) {
            spec[ns].pszName = p;
            p += wcslen(p) + 1;
            if (!*p) break;
            spec[ns].pszSpec = p;
            p += wcslen(p) + 1;
            ns++;
        }
        if (ns) dlg->lpVtbl->SetFileTypes(dlg, (UINT)ns, spec);
    }
    /* стартовое место: папка пункта; для существующего файла — его папка и имя */
    wchar_t dir[1100] = L"", name[300] = L"";
    if (startPath && startPath[0]) {
        DWORD at = GetFileAttributesW(startPath);
        if (at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_DIRECTORY)) cp(dir, WSZ(dir), startPath);
        else {
            wchar_t par[1100];
            cp(par, WSZ(par), startPath);
            wchar_t *sl = wcsrchr(par, L'\\');
            if (sl) {
                *sl = 0;
                if (GetFileAttributesW(par) != INVALID_FILE_ATTRIBUTES) {
                    cp(dir, WSZ(dir), par);
                    if (at != INVALID_FILE_ATTRIBUTES && !folder) cp(name, WSZ(name), sl + 1 - par + startPath);
                }
            }
        }
    }
    if (dir[0] && mk) {
        IShellItem *si = NULL;
        if (SUCCEEDED(mk(dir, NULL, &CB_IID_IShellItem, (void **)&si)) && si) {
            dlg->lpVtbl->SetFolder(dlg, si); /* именно эта папка, без учёта «последней использованной» */
            si->lpVtbl->Release(si);
        }
    }
    if (name[0]) dlg->lpVtbl->SetFileName(dlg, name);
    int res = 0;
    HRESULT hr = dlg->lpVtbl->Show(dlg, owner);
    if (SUCCEEDED(hr)) {
        IShellItem *it = NULL;
        if (SUCCEEDED(dlg->lpVtbl->GetResult(dlg, &it)) && it) {
            PWSTR ps = NULL;
            if (SUCCEEDED(it->lpVtbl->GetDisplayName(it, SIGDN_FILESYSPATH, &ps)) && ps) { cp(out, (size_t)n, ps); CoTaskMemFree(ps); res = 1; }
            it->lpVtbl->Release(it);
        }
    }
    dlg->lpVtbl->Release(dlg);
    return res;
}
static void BrowseNorm(const wchar_t *in, wchar_t *out, int n) { /* путь из поля: переменные окружения, без кавычек */
    wchar_t t[1100];
    out[0] = 0;
    if (!in || !in[0]) return;
    ExpandEnvironmentStringsW(in, t, 1100);
    Trim(t);
    size_t l = wcslen(t);
    if (l > 1 && t[0] == L'"' && t[l - 1] == L'"') { t[l - 1] = 0; memmove(t, t + 1, l * sizeof(wchar_t)); }
    cp(out, (size_t)n, t);
}
static int BrowseOpenAt(HWND owner, const wchar_t *filter, const wchar_t *cur, wchar_t *out, int n) {
    OPENFILENAMEW o;
    wchar_t c[1100], dir[1100] = L"";
    out[0] = 0;
    BrowseNorm(cur, c, 1100);
    { int pr = PickPath(owner, 0, filter, c, out, n); if (pr >= 0) return pr; } /* новый диалог; если недоступен — старый ниже */
    out[0] = 0;
    if (c[0]) {
        DWORD at = GetFileAttributesW(c);
        if (at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_DIRECTORY)) cp(dir, WSZ(dir), c);
        else {
            if (at != INVALID_FILE_ATTRIBUTES) cp(out, (size_t)n, c); /* файл существует: он будет выбран в окне */
            wchar_t par[1100];
            cp(par, WSZ(par), c);
            wchar_t *sl = wcsrchr(par, L'\\');
            if (sl) { *sl = 0; if (GetFileAttributesW(par) != INVALID_FILE_ATTRIBUTES) cp(dir, WSZ(dir), par); }
        }
    }
    memset(&o, 0, sizeof o);
    o.lStructSize = sizeof o;
    o.hwndOwner = owner;
    o.lpstrFilter = filter;
    o.lpstrFile = out;
    o.nMaxFile = (DWORD)n;
    o.lpstrInitialDir = dir[0] ? dir : NULL;
    o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_NODEREFERENCELINKS;
    return GetOpenFileNameW(&o) ? 1 : 0;
}
static int BrowseOpen(HWND owner, const wchar_t *filter, wchar_t *out, int n) { return BrowseOpenAt(owner, filter, NULL, out, n); }
static int CALLBACK BrowseDirCb(HWND h, UINT m, LPARAM l, LPARAM data) {
    (void)l;
    if (m == BFFM_INITIALIZED && data) SendMessageW(h, BFFM_SETSELECTIONW, TRUE, data);
    return 0;
}
static int BrowseDirAt(HWND owner, const wchar_t *cur, wchar_t *out) {
    BROWSEINFOW bi;
    wchar_t c[1100];
    BrowseNorm(cur, c, 1100);
    { int pr = PickPath(owner, 1, NULL, c, out, MAX_PATH); if (pr >= 0) return pr; }
    if (c[0] && GetFileAttributesW(c) == INVALID_FILE_ATTRIBUTES) { /* нет такой папки: берём родительскую */
        wchar_t *sl = wcsrchr(c, L'\\');
        if (sl) *sl = 0; else c[0] = 0;
        if (c[0] && GetFileAttributesW(c) == INVALID_FILE_ATTRIBUTES) c[0] = 0;
    }
    memset(&bi, 0, sizeof bi);
    bi.hwndOwner = owner;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    bi.lpfn = BrowseDirCb;
    bi.lParam = c[0] ? (LPARAM)c : 0;
    LPITEMIDLIST p = SHBrowseForFolderW(&bi);
    if (!p) return 0;
    int ok = SHGetPathFromIDListW(p, out) ? 1 : 0;
    CoTaskMemFree(p);
    return ok;
}

enum { ED_NAME = 601, ED_ACT, ED_PATH, ED_ARGS, ED_INTERP, ED_ICON, ED_NOTE, ED_ADMIN, ED_HIDE, ED_BFILE, ED_BDIR, ED_BINTERP, ED_BICON, ED_BROWSER, ED_CAT, ED_NEWCAT };
typedef struct { Dlg d; int sec, type; Entry e; HWND eName, cb, ePath, eArgs, eInterp, eIcon, eNote, chAdmin, chHide, cbBr, cbCat, eNewCat; wchar_t lastAuto[128]; } EntDlg;
static int g_entAdd, g_catDefault, g_catPick; /* окно добавления нового пункта: выбор категории (-1 — корень раздела) */
static wchar_t g_newCat[128];
static int ParentCatOf(int i) { /* ближайшая категория выше по уровню */
    for (int j = i - 1; j >= 0; j--) if (g_e[j].type == 1 && g_e[j].depth < g_e[i].depth) return j;
    return -1;
}
static void FillCatCombo(HWND cb, int def) {
    int pos = (int)SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"(без категории — в корень раздела)");
    SendMessageW(cb, CB_SETITEMDATA, (WPARAM)pos, (LPARAM)-1);
    int sel = 0;
    for (int i = 0; i < g_n; i++) {
        if (g_e[i].type != 1) continue;
        wchar_t t[200] = L"";
        for (int k = 0; k < g_e[i].depth && k < 7; k++) wcsncat(t, L"      ", 199 - wcslen(t));
        wcsncat(t, g_e[i].name, 199 - wcslen(t));
        pos = (int)SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)t);
        SendMessageW(cb, CB_SETITEMDATA, (WPARAM)pos, (LPARAM)i);
        if (i == def) sel = pos;
    }
    SendMessageW(cb, CB_SETCURSEL, (WPARAM)sel, 0);
}

/* имя из пути подставляется, только если поле пустое или в нём наша прошлая подстановка;
   если пользователь ввёл имя сам, оно не трогается */
static void EntAutoName(EntDlg *a, const wchar_t *path) {
    wchar_t cur[128], nm[128], pp[MAX_PATH * 2];
    if (!a->eName || !path || !*path) return;
    GetWindowTextW(a->eName, cur, 128);
    Trim(cur);
    if (cur[0] && wcscmp(cur, a->lastAuto)) return;
    cp(pp, WSZ(pp), path);
    Trim(pp);
    size_t l = wcslen(pp);
    if (l > 1 && pp[0] == L'"') { if (pp[l - 1] == L'"') pp[l - 1] = 0; memmove(pp, pp + 1, (wcslen(pp)) * sizeof(wchar_t)); }
    BaseName(pp, nm, 128, IsDirPath(pp));
    if (!nm[0]) return;
    SetWindowTextW(a->eName, nm);
    cp(a->lastAuto, WSZ(a->lastAuto), nm);
}
/* OLE-приёмник файлов (IDropTarget): надёжный способ принимать перетаскивание из проводника */
enum { DT_TREE = 1, DT_EDIT = 2, DT_PAGETREE = 3 };
typedef struct { IDropTargetVtbl *lpVtbl; LONG ref; HWND hwnd; int kind; void *ctx; int ok; } DT;
static void TreeDropEx(HWND tree, HDROP hd, POINT pt);
static void EditDropApply(HWND h, EntDlg *a, HDROP hd) {
    wchar_t f[MAX_PATH * 2];
    if (!DragQueryFileW(hd, 0, f, MAX_PATH * 2)) return;
    if (a && a->sec == SEC_FOLDER && h == a->ePath && !IsDirPath(f)) { /* для папок: вместо файла берём его папку */
        wchar_t *sl = wcsrchr(f, L'\\');
        if (sl) { if (sl - f <= 2) sl[1] = 0; else *sl = 0; }
    }
    SetWindowTextW(h, f);
    if (a && h == a->ePath) EntAutoName(a, f);
}
static int DtHasFiles(IDataObject *o) {
    FORMATETC fe = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    return o && o->lpVtbl->QueryGetData(o, &fe) == S_OK;
}
static HRESULT WINAPI Dt_QI(IDropTarget *t, REFIID r, void **o) {
    if (IsEqualIID(r, &IID_IUnknown) || IsEqualIID(r, &IID_IDropTarget)) { *o = t; ((DT *)t)->ref++; return S_OK; }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI Dt_AddRef(IDropTarget *t) { return (ULONG)++((DT *)t)->ref; }
static ULONG WINAPI Dt_Release(IDropTarget *t) {
    DT *d = (DT *)t;
    LONG r = --d->ref;
    if (!r) free(d);
    return (ULONG)r;
}
static void DtHilite(DT *d, POINTL ptl, int on) {
    if (d->kind != DT_TREE) return;
    HTREEITEM hit = NULL;
    if (on) {
        TVHITTESTINFO ht;
        memset(&ht, 0, sizeof ht);
        ht.pt.x = ptl.x;
        ht.pt.y = ptl.y;
        ScreenToClient(d->hwnd, &ht.pt);
        hit = TreeView_HitTest(d->hwnd, &ht);
    }
    TreeView_SelectDropTarget(d->hwnd, hit);
}
static HRESULT WINAPI Dt_Enter(IDropTarget *t, IDataObject *o, DWORD ks, POINTL pt, DWORD *eff) {
    DT *d = (DT *)t;
    (void)ks;
    d->ok = DtHasFiles(o);
    *eff = d->ok ? DROPEFFECT_COPY : DROPEFFECT_NONE;
    DtHilite(d, pt, d->ok);
    return S_OK;
}
static HRESULT WINAPI Dt_Over(IDropTarget *t, DWORD ks, POINTL pt, DWORD *eff) {
    DT *d = (DT *)t;
    (void)ks;
    *eff = d->ok ? DROPEFFECT_COPY : DROPEFFECT_NONE;
    DtHilite(d, pt, d->ok);
    return S_OK;
}
static HRESULT WINAPI Dt_Leave(IDropTarget *t) {
    POINTL z = { 0, 0 };
    DtHilite((DT *)t, z, 0);
    return S_OK;
}
static HRESULT WINAPI Dt_Drop(IDropTarget *t, IDataObject *o, DWORD ks, POINTL ptl, DWORD *eff) {
    DT *d = (DT *)t;
    FORMATETC fe = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    STGMEDIUM stg;
    (void)ks;
    DtHilite(d, ptl, 0);
    *eff = DROPEFFECT_NONE;
    if (!d->ok || !o) return S_OK;
    memset(&stg, 0, sizeof stg);
    if (SUCCEEDED(o->lpVtbl->GetData(o, &fe, &stg)) && stg.tymed == TYMED_HGLOBAL) {
        HDROP hd = (HDROP)stg.hGlobal;
        POINT pt = { ptl.x, ptl.y };
        Log(L"drop: kind=%d файлов=%u", d->kind, DragQueryFileW(hd, 0xFFFFFFFF, NULL, 0));
        if (d->kind == DT_TREE) { ScreenToClient(d->hwnd, &pt); TreeDropEx(d->hwnd, hd, pt); }
        else if (d->kind == DT_PAGETREE) { POINT far_ = { -1, -1 }; TreeDropEx((HWND)d->ctx, hd, far_); }
        else EditDropApply(d->hwnd, (EntDlg *)d->ctx, hd);
        ReleaseStgMedium(&stg);
        *eff = DROPEFFECT_COPY;
    }
    return S_OK;
}
static IDropTargetVtbl g_dtv = { Dt_QI, Dt_AddRef, Dt_Release, Dt_Enter, Dt_Over, Dt_Leave, Dt_Drop };
static int RegDrop(HWND w, int kind, void *ctx) { /* 1 = OLE, 0 = запасной вариант WM_DROPFILES */
    ChangeWindowMessageFilterEx(w, WM_DROPFILES, MSGFLT_ALLOW, NULL);
    ChangeWindowMessageFilterEx(w, 0x0049 /* WM_COPYGLOBALDATA */, MSGFLT_ALLOW, NULL);
    DT *d = (DT *)calloc(1, sizeof(DT));
    if (!d) { DragAcceptFiles(w, TRUE); return 0; }
    d->lpVtbl = &g_dtv;
    d->ref = 1;
    d->hwnd = w;
    d->kind = kind;
    d->ctx = ctx;
    HRESULT hr = RegisterDragDrop(w, (IDropTarget *)d);
    Log(L"RegisterDragDrop hwnd=%p kind=%d hr=0x%08lX", (void *)w, kind, (unsigned long)hr);
    Dt_Release((IDropTarget *)d); /* своя ссылка не нужна: регистрация держит свою */
    if (FAILED(hr)) { DragAcceptFiles(w, TRUE); return 0; }
    return 1;
}
static LRESULT CALLBACK DropEditSub(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    if (m == WM_DROPFILES) { /* запасной путь, если OLE недоступен */
        EditDropApply(h, (EntDlg *)ref, (HDROP)w);
        DragFinish((HDROP)w);
        return 0;
    }
    if (m == WM_DESTROY) RevokeDragDrop(h);
    if (m == WM_NCDESTROY) RemoveWindowSubclass(h, DropEditSub, id);
    return DefSubclassProc(h, m, w, l);
}
static void EntEnable(EntDlg *a) {
    if (a->sec != SEC_PROG || a->type != 0) return;
    BOOL open = (int)SendMessageW(a->cb, CB_GETCURSEL, 0, 0) == NBI;
    EnableWindow(a->ePath, open);
    EnableWindow(a->eArgs, open);
    EnableWindow(GetDlgItem(a->d.h, ED_BFILE), open);
    EnableWindow(GetDlgItem(a->d.h, ED_BDIR), open);
}
static void EntCmd(Dlg *d, int id, int code) {
    EntDlg *a = (EntDlg *)d;
    wchar_t f[MAX_PATH];
    switch (id) {
    case ED_ACT:
        if (code == CBN_SELCHANGE) EntEnable(a);
        break;
    case ED_PATH:
        if (code == EN_KILLFOCUS && a->ePath) { /* ушли из поля пути: подставить имя, если оно ещё не введено */
            wchar_t pp[520];
            GetWindowTextW(a->ePath, pp, 520);
            Trim(pp);
            if (pp[0]) EntAutoName(a, pp);
        }
        break;
    case ED_BFILE: {
        const wchar_t *flt = a->sec == SEC_FILES ? L"Все файлы\0*.*\0" : a->sec == SEC_SCRIPT
            ? L"Скрипты\0*.bat;*.cmd;*.vbs;*.vbe;*.js;*.jse;*.wsf;*.wsh;*.ps1;*.py;*.pyw\0Все файлы\0*.*\0"
            : L"Программы и ярлыки\0*.exe;*.com;*.bat;*.cmd;*.lnk\0Все файлы\0*.*\0";
        wchar_t cur[1100];
        GetWindowTextW(a->ePath, cur, 1100);
        if (BrowseOpenAt(d->h, flt, cur, f, MAX_PATH)) { SetWindowTextW(a->ePath, f); EntAutoName(a, f); }
        break;
    }
    case ED_BDIR: {
        wchar_t cur[1100];
        GetWindowTextW(a->ePath, cur, 1100);
        if (BrowseDirAt(d->h, cur, f)) { SetWindowTextW(a->ePath, f); EntAutoName(a, f); }
        break;
    }
    case ED_BINTERP:
        if (BrowseOpen(d->h, L"Программы\0*.exe;*.com;*.bat;*.cmd\0Все файлы\0*.*\0", f, MAX_PATH)) {
            wchar_t q[MAX_PATH + 4];
            if (wcschr(f, L' ')) _snwprintf(q, MAX_PATH + 4, L"\"%ls\"", f); else cp(q, WSZ(q), f);
            q[MAX_PATH + 3] = 0;
            SetWindowTextW(a->eInterp, q);
        }
        break;
    case ED_BICON:
    {
        wchar_t cur[1100];
        GetWindowTextW(a->eIcon, cur, 1100);
        if (BrowseOpenAt(d->h, L"Иконки и картинки\0*.ico;*.exe;*.dll;*.png;*.jpg;*.jpeg;*.gif;*.bmp\0Все файлы\0*.*\0", cur, f, MAX_PATH)) SetWindowTextW(a->eIcon, f);
        break;
    }
    case IDOK: {
        Entry *e = &a->e;
        if (a->cbCat) { /* выбранная категория и название новой */
            int cs = (int)SendMessageW(a->cbCat, CB_GETCURSEL, 0, 0);
            g_catPick = cs >= 0 ? (int)SendMessageW(a->cbCat, CB_GETITEMDATA, (WPARAM)cs, 0) : -1;
            GetWindowTextW(a->eNewCat, g_newCat, 128);
            Trim(g_newCat);
        }
        GetWindowTextW(a->eName, e->name, 128);
        Trim(e->name);
        if (!e->name[0] && a->type == 0 && a->ePath) { /* имя не введено: берём из пути */
            wchar_t pp[520];
            GetWindowTextW(a->ePath, pp, 520);
            Trim(pp);
            if (pp[0]) { EntAutoName(a, pp); GetWindowTextW(a->eName, e->name, 128); Trim(e->name); }
        }
        if (!e->name[0]) { MessageBoxW(d->h, L"Введите название.", APPNAME, MB_ICONINFORMATION); return; }
        GetWindowTextW(a->eIcon, e->icon, 260);
        Trim(e->icon);
        if (a->type == 0) {
            GetWindowTextW(a->eNote, e->note, 300);
            Trim(e->note);
            if (a->sec == SEC_PROG) {
                int s = (int)SendMessageW(a->cb, CB_GETCURSEL, 0, 0);
                if (s >= 0 && s < NBI) { cp(e->action, WSZ(e->action), BI[s].id); e->args[0] = 0; }
                else {
                    GetWindowTextW(a->ePath, e->action, 520);
                    Trim(e->action);
                    GetWindowTextW(a->eArgs, e->args, 260);
                    if (!e->action[0]) { MessageBoxW(d->h, L"Введите путь, ссылку или программу.", APPNAME, MB_ICONINFORMATION); return; }
                }
            } else if (a->sec == SEC_BOOK) {
                wchar_t raw[520];
                GetWindowTextW(a->ePath, raw, 520);
                NormUrl(raw, e->action, 520);
                if (!e->action[0]) { MessageBoxW(d->h, L"Введите адрес закладки.", APPNAME, MB_ICONINFORMATION); return; }
                GetWindowTextW(a->eArgs, e->args, 260);
                Trim(e->args);
                int bs = (int)SendMessageW(a->cbBr, CB_GETCURSEL, 0, 0);
                if (bs > 0 && bs - 1 < g_nbr) cp(e->interp, WSZ(e->interp), g_br[bs - 1].path); else e->interp[0] = 0;
            } else {
                GetWindowTextW(a->ePath, e->action, 520);
                Trim(e->action);
                if (!e->action[0]) { MessageBoxW(d->h, a->sec == SEC_SCRIPT ? L"Укажите путь к скрипту." : (a->sec == SEC_FILES ? L"Укажите путь к файлу." : L"Укажите путь к папке."), APPNAME, MB_ICONINFORMATION); return; }
                if (a->sec == SEC_SCRIPT) {
                    GetWindowTextW(a->eArgs, e->args, 260);
                    GetWindowTextW(a->eInterp, e->interp, 260);
                    Trim(e->interp);
                    e->flags = (Chk(a->chAdmin) ? 1 : 0) | (Chk(a->chHide) ? 2 : 0);
                } else if (a->sec == SEC_FILES) {
                    GetWindowTextW(a->eInterp, e->interp, 260);
                    Trim(e->interp);
                }
            }
        }
        d->result = 1;
        d->done = 1;
        break;
    }
    case IDCANCEL: d->done = 1; break;
    }
}
/* 1 = OK (значения записаны в *e), 0 = отмена */
static int EditEntryDlg(int sec, int type, Entry *e, const wchar_t *title, HWND owner) {
    EntDlg a;
    memset(&a, 0, sizeof a);
    a.sec = sec;
    a.type = type;
    a.e = *e;
    int rows = (type == 1) ? 2 : (sec == SEC_FOLDER ? 4 : (sec == SEC_FILES ? 5 : 6));
    int ch = 12 + rows * 56 + ((sec == SEC_SCRIPT && type == 0) ? 54 : 0) + ((type == 0 && g_entAdd) ? 112 : 0) + 44;
    NewDlg(&a.d, title, 520, ch);
    a.d.oncmd = EntCmd;
    HWND h = a.d.h;
    int y = 12;
    Lbl(h, L"Название (как будет в меню):", 12, y, 496, 18);
    a.eName = Edt(h, 12, y + 20, 496, 24, ED_NAME);
    SetWindowTextW(a.eName, e->name);
    y += 56;
    if (type == 0 && g_entAdd) { /* куда добавить: существующая категория или новая */
        Lbl(h, L"Добавить в категорию:", 12, y, 496, 18);
        a.cbCat = Mk(h, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 12, y + 20, 496, 300, ED_CAT);
        FillCatCombo(a.cbCat, g_catDefault);
        y += 56;
        Lbl(h, L"Или создать новую категорию (внутри выбранной выше; необязательно):", 12, y, 496, 18);
        a.eNewCat = Edt(h, 12, y + 20, 496, 24, ED_NEWCAT);
        y += 56;
    }
    if (type == 0) {
        if (sec == SEC_PROG) {
            Lbl(h, L"Действие:", 12, y, 496, 18);
            a.cb = Mk(h, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 12, y + 20, 496, 260, ED_ACT);
            for (int i = 0; i < NBI; i++) SendMessageW(a.cb, CB_ADDSTRING, 0, (LPARAM)BI[i].label);
            SendMessageW(a.cb, CB_ADDSTRING, 0, (LPARAM)L"Открыть файл / папку / ссылку / программу");
            y += 56;
        }
        Lbl(h, sec == SEC_BOOK ? L"Адрес закладки (URL, например https://example.com):"
                : sec == SEC_PROG ? L"Путь, ссылка или программа (можно перетащить файл сюда):"
                : (sec == SEC_SCRIPT ? L"Путь к скрипту (.bat, .cmd, .vbs, .js, .wsf, .ps1, .py … можно перетащить сюда):"
                : (sec == SEC_FILES ? L"Путь к файлу (можно перетащить файл сюда):"
                                     : L"Путь к папке (можно перетащить папку сюда):")), 12, y, 496, 18);
        a.ePath = Edt(h, 12, y + 20, sec == SEC_BOOK ? 496 : 340, 24, ED_PATH);
        if (sec == SEC_BOOK) { }
        else if (sec == SEC_FOLDER) Btn(h, L"Выбрать папку…", 360, y + 20, 148, 24, ED_BDIR, 0);
        else if (sec == SEC_SCRIPT || sec == SEC_FILES) Btn(h, L"Выбрать файл…", 360, y + 20, 148, 24, ED_BFILE, 0);
        else { Btn(h, L"Файл…", 360, y + 20, 70, 24, ED_BFILE, 0); Btn(h, L"Папка…", 436, y + 20, 72, 24, ED_BDIR, 0); }
        y += 56;
        if (sec != SEC_FOLDER && sec != SEC_FILES) {
            Lbl(h, sec == SEC_BOOK ? L"Доп. аргументы браузера (необязательно, например --incognito):" : L"Аргументы (необязательно):", 12, y, 496, 18);
            a.eArgs = Edt(h, 12, y + 20, 496, 24, ED_ARGS);
            y += 56;
        }
        if (sec == SEC_SCRIPT || sec == SEC_FILES) {
            Lbl(h, sec == SEC_FILES ? L"Открыть программой (пусто — скрипты в текстовом редакторе, остальное как обычно):"
                                    : L"Интерпретатор (пусто — выбирается сам по расширению; можно «python.exe -u»):", 12, y, 496, 18);
            a.eInterp = Edt(h, 12, y + 20, 340, 24, ED_INTERP);
            Btn(h, L"Обзор…", 360, y + 20, 148, 24, ED_BINTERP, 0);
            y += 56;
        }
        if (sec == SEC_BOOK) {
            Lbl(h, L"Открывать в браузере:", 12, y, 496, 18);
            a.cbBr = Mk(h, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 12, y + 20, 496, 260, ED_BROWSER);
            FillBrowserCombo(a.cbBr, e->interp, 1);
            y += 56;
        }
    }
    Lbl(h, type == 1 ? L"Иконка (необязательно; пусто — обычная папка):" : sec == SEC_BOOK ? L"Иконка (необязательно; пусто — стандартный значок ссылки):" : L"Иконка (необязательно; пусто — берётся из самого файла/программы):", 12, y, 496, 18);
    a.eIcon = Edt(h, 12, y + 20, 340, 24, ED_ICON);
    Btn(h, L"Обзор…", 360, y + 20, 148, 24, ED_BICON, 0);
    y += 56;
    if (type == 0) {
        Lbl(h, L"Аннотация (подсказка при наведении в меню; необязательно):", 12, y, 496, 18);
        a.eNote = Edt(h, 12, y + 20, 496, 24, ED_NOTE);
        SetWindowTextW(a.eNote, e->note);
        y += 56;
    }
    if (sec == SEC_SCRIPT && type == 0) {
        a.chAdmin = Chkbox(h, L"Запускать от имени администратора", 12, y, 496, ED_ADMIN, e->flags & 1);
        a.chHide = Chkbox(h, L"Скрытое окно (для скриптов без интерфейса)", 12, y + 26, 496, ED_HIDE, e->flags & 2);
        y += 54;
    }
    SetWindowTextW(a.eIcon, e->icon);
    if (type == 0) {
        if (sec == SEC_PROG) {
            int sel = NBI;
            for (int i = 0; i < NBI; i++) if (!wcscmp(e->action, BI[i].id)) sel = i;
            SendMessageW(a.cb, CB_SETCURSEL, sel, 0);
            if (sel == NBI) { SetWindowTextW(a.ePath, e->action); SetWindowTextW(a.eArgs, e->args); }
            EntEnable(&a);
        } else {
            SetWindowTextW(a.ePath, e->action);
            if (a.eArgs) SetWindowTextW(a.eArgs, e->args);
            if (a.eInterp) SetWindowTextW(a.eInterp, e->interp);
        }
    }
    HWND dropTargets[3] = { a.ePath, a.eIcon, a.eInterp };
    for (int i = 0; i < 3; i++) if (dropTargets[i]) { SetWindowSubclass(dropTargets[i], DropEditSub, 1, (DWORD_PTR)&a); RegDrop(dropTargets[i], DT_EDIT, &a); }
    Btn(h, L"OK", 328, y, 85, 28, IDOK, 1);
    Btn(h, L"Отмена", 423, y, 85, 28, IDCANCEL, 0);
    if (!RunModal(&a.d, owner)) return 0;
    *e = a.e;
    return 1;
}

/* ---------- редактор дерева записей (вкладки Программы / Скрипты / Папки) ---------- */
static int EndOf(int i) {
    int d = g_e[i].depth, j = i + 1;
    while (j < g_n && g_e[j].depth > d) j++;
    return j;
}
static int PrevSib(int i) {
    int d = g_e[i].depth;
    for (int j = i - 1; j >= 0; j--) {
        if (g_e[j].depth < d) return -1;
        if (g_e[j].depth == d) return j;
    }
    return -1;
}
static int MoveBlock(int s, int e, int to, int dd) {
    int len = e - s;
    Entry *tmp = (Entry *)malloc((size_t)len * sizeof(Entry));
    if (!tmp) return s;
    memcpy(tmp, &g_e[s], (size_t)len * sizeof(Entry));
    memmove(&g_e[s], &g_e[e], (size_t)(g_n - e) * sizeof(Entry));
    int n2 = g_n - len;
    if (to > e) to -= len;
    memmove(&g_e[to + len], &g_e[to], (size_t)(n2 - to) * sizeof(Entry));
    for (int k = 0; k < len; k++) tmp[k].depth += dd;
    memcpy(&g_e[to], tmp, (size_t)len * sizeof(Entry));
    free(tmp);
    return to;
}
static void InsertAt(int pos, const Entry *e) {
    if (g_n >= MAXE) return;
    memmove(&g_e[pos + 1], &g_e[pos], (size_t)(g_n - pos) * sizeof(Entry));
    g_e[pos] = *e;
    g_n++;
}
static int SelIdx(void) {
    HTREEITEM h = TreeView_GetSelection(g_tree);
    if (!h) return -1;
    TVITEMW it;
    memset(&it, 0, sizeof it);
    it.mask = TVIF_PARAM;
    it.hItem = h;
    TreeView_GetItem(g_tree, &it);
    return (int)it.lParam;
}
static void Rebuild(int sel) {
    HTREEITEM stack[MAXD + 2];
    SendMessageW(g_tree, WM_SETREDRAW, FALSE, 0);
    TreeView_DeleteAllItems(g_tree);
    for (int i = 0; i < g_n; i++) {
        wchar_t txt[700];
        if (g_e[i].type == 2) cp(txt, WSZ(txt), L"──────────");
        else if (g_e[i].type == 1) cp(txt, WSZ(txt), g_e[i].name);
        else { _snwprintf(txt, 700, L"%ls    →  %ls", g_e[i].name, g_e[i].action); txt[699] = 0; }
        TVINSERTSTRUCTW t;
        memset(&t, 0, sizeof t);
        t.hParent = g_e[i].depth ? stack[g_e[i].depth - 1] : TVI_ROOT;
        t.hInsertAfter = TVI_LAST;
        t.item.mask = TVIF_TEXT | TVIF_PARAM;
        t.item.pszText = txt;
        t.item.lParam = i;
        g_hti[i] = TreeView_InsertItem(g_tree, &t);
        if (g_e[i].depth <= MAXD) stack[g_e[i].depth] = g_hti[i];
    }
    for (int i = 0; i < g_n; i++) if (g_e[i].type == 1) TreeView_Expand(g_tree, g_hti[i], TVE_EXPAND);
    if (sel >= 0 && sel < g_n) TreeView_SelectItem(g_tree, g_hti[sel]);
    else if (g_n > 0) TreeView_SelectItem(g_tree, g_hti[0]);
    SendMessageW(g_tree, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_tree, NULL, TRUE);
}
static struct { int sec, editIdx; Entry preset; } g_start = { -1, -1, { 0 } }; /* запрос на открытие настроек: раздел и пункт (из Проводника) */
static int g_havePreset;
static Entry g_preset;
static HWND g_setHwnd;
static wchar_t g_addq[16][1100]; /* очередь путей, присланных из Проводника */
static int g_naddq;
static int InsPos(int *depth) {
    int i = SelIdx();
    if (i < 0) { *depth = 0; return g_n; }
    if (g_e[i].type == 1) { *depth = g_e[i].depth + 1; return EndOf(i); }
    *depth = g_e[i].depth;
    return i + 1;
}
static void TreeCmd(HWND owner, int id) {
    static const wchar_t *const newTitle[NSEC] = { L"Новая программа", L"Новый скрипт или команда", L"Новая папка быстрого доступа", L"Новый файл", L"Новая закладка" };
    int i = SelIdx(), ns = -1, chg = 0;
    switch (id) {
    case 411: /* вверх */
        if (i >= 0) { int p = PrevSib(i); if (p >= 0) { MoveBlock(i, EndOf(i), p, 0); ns = p; chg = 1; } }
        break;
    case 412: /* вниз */
        if (i >= 0) {
            int e = EndOf(i);
            if (e < g_n && g_e[e].depth == g_e[i].depth) {
                int e2 = EndOf(e);
                MoveBlock(i, e, e2, 0);
                ns = i + (e2 - e);
                chg = 1;
            }
        }
        break;
    case 413: /* из папки (на уровень выше) */
        if (i >= 0 && g_e[i].depth > 0) {
            int par = i - 1;
            while (par >= 0 && g_e[par].depth >= g_e[i].depth) par--;
            if (par >= 0) {
                int e = EndOf(i), pe = EndOf(par);
                MoveBlock(i, e, pe, -1);
                ns = pe - (e - i);
                chg = 1;
            }
        }
        break;
    case 414: /* в категорию выше */
        if (i >= 0) {
            int p = PrevSib(i);
            if (p >= 0 && g_e[p].type == 1 && g_e[i].depth < MAXD) {
                int e = EndOf(i);
                for (int k = i; k < e; k++) g_e[k].depth++;
                ns = i;
                chg = 1;
            }
        }
        break;
    case 415: {
        Entry e;
        memset(&e, 0, sizeof e);
        if (g_havePreset) { e = g_preset; g_havePreset = 0; } /* путь из Проводника уже подставлен */
        int sel0 = SelIdx(), defCat = -1;
        if (sel0 >= 0) defCat = g_e[sel0].type == 1 ? sel0 : ParentCatOf(sel0);
        g_entAdd = 1; g_catDefault = defCat; g_catPick = defCat; g_newCat[0] = 0;
        int okAdd = EditEntryDlg(g_cur, 0, &e, newTitle[g_cur], owner);
        g_entAdd = 0;
        if (okAdd) {
            int dp, pos;
            if (g_catPick == defCat && !g_newCat[0]) pos = InsPos(&dp); /* как раньше: рядом с выделенным пунктом */
            else { /* в выбранную категорию (и, если задано, во вновь созданную внутри неё) */
                int parent = g_catPick >= 0 && g_catPick < g_n && g_e[g_catPick].type == 1 ? g_catPick : -1;
                dp = parent >= 0 ? g_e[parent].depth + 1 : 0;
                pos = parent >= 0 ? EndOf(parent) : g_n;
                if (g_newCat[0] && g_n + 2 <= MAXE && dp + 1 <= MAXD) {
                    Entry c;
                    memset(&c, 0, sizeof c);
                    cp(c.name, WSZ(c.name), g_newCat);
                    c.type = 1;
                    c.depth = dp;
                    InsertAt(pos, &c);
                    pos++;
                    dp++;
                }
            }
            e.type = 0; e.depth = dp;
            InsertAt(pos, &e);
            ns = pos; chg = 1;
        }
        break;
    }
    case 416: {
        Entry e;
        memset(&e, 0, sizeof e);
        cp(e.name, WSZ(e.name), L"Новая категория");
        e.type = 1;
        if (EditEntryDlg(g_cur, 1, &e, L"Новая категория", owner)) {
            int dp, pos = InsPos(&dp);
            e.type = 1; e.depth = dp;
            InsertAt(pos, &e);
            ns = pos; chg = 1;
        }
        break;
    }
    case 417: {
        Entry e;
        memset(&e, 0, sizeof e);
        int dp, pos = InsPos(&dp);
        e.type = 2; e.depth = dp;
        InsertAt(pos, &e);
        ns = pos; chg = 1;
        break;
    }
    case 418: /* изменить */
        if (i >= 0) {
            Entry *e = &g_e[i];
            if (e->type == 0) { if (EditEntryDlg(g_cur, 0, e, L"Изменить пункт", owner)) { ns = i; chg = 1; } }
            else if (e->type == 1) { if (EditEntryDlg(g_cur, 1, e, L"Изменить категорию", owner)) { ns = i; chg = 1; } }
        }
        break;
    case 419: /* удалить */
        if (i >= 0) {
            int e = EndOf(i);
            if (e - i > 1 && MessageBoxW(owner, L"Удалить категорию со всем содержимым?", APPNAME, MB_YESNO | MB_ICONQUESTION) != IDYES) break;
            memmove(&g_e[i], &g_e[e], (size_t)(g_n - e) * sizeof(Entry));
            g_n -= e - i;
            ns = i < g_n ? i : g_n - 1;
            chg = 1;
        }
        break;
    }
    if (chg) { Normalize(); Rebuild(ns); }
}

/* перетаскивание файлов/папок из проводника прямо в дерево */
static void TreeDropEx(HWND tree, HDROP hd, POINT pt) {
    int sec = -1;
    for (int s = 0; s < NSEC; s++) if (g_trees[s] == tree) sec = s;
    if (sec < 0) return;
    g_cur = sec;
    TVHITTESTINFO ht;
    memset(&ht, 0, sizeof ht);
    ht.pt = pt;
    HTREEITEM hit = TreeView_HitTest(tree, &ht);
    int pos = g_n, depth = 0, last = -1;
    if (hit) {
        TVITEMW it;
        memset(&it, 0, sizeof it);
        it.mask = TVIF_PARAM;
        it.hItem = hit;
        TreeView_GetItem(tree, &it);
        int idx = (int)it.lParam;
        if (idx >= 0 && idx < g_n) {
            if (g_e[idx].type == 1) { depth = g_e[idx].depth + 1; pos = EndOf(idx); }
            else { depth = g_e[idx].depth; pos = idx + 1; }
        }
    }
    UINT n = DragQueryFileW(hd, 0xFFFFFFFF, NULL, 0);
    for (UINT k = 0; k < n && g_n < MAXE; k++) {
        wchar_t f[MAX_PATH * 2];
        if (!DragQueryFileW(hd, k, f, MAX_PATH * 2)) continue;
        int isDir = IsDirPath(f);
        if (sec == SEC_FOLDER && !isDir) { /* файл: добавляем его папку */
            wchar_t *sl = wcsrchr(f, L'\\');
            if (sl) { if (sl - f <= 2) sl[1] = 0; else *sl = 0; }
            isDir = 1;
        }
        Entry e;
        memset(&e, 0, sizeof e);
        e.type = 0;
        e.depth = depth;
        BaseName(f, e.name, 128, isDir);
        cp(e.action, WSZ(e.action), f);
        InsertAt(pos, &e);
        last = pos;
        pos++;
    }
    Normalize();
    Rebuild(last);
}
static void TreeDrop(HWND tree, HDROP hd) { /* запасной путь WM_DROPFILES */
    POINT pt;
    DragQueryPoint(hd, &pt);
    TreeDropEx(tree, hd, pt);
    DragFinish(hd);
}
static LRESULT CALLBACK TreeSub(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    (void)ref;
    if (m == WM_DROPFILES) { TreeDrop(h, (HDROP)w); return 0; }
    if (m == WM_DESTROY) RevokeDragDrop(h);
    if (m == WM_NCDESTROY) RemoveWindowSubclass(h, TreeSub, id);
    return DefSubclassProc(h, m, w, l);
}

/* ---------- окно настроек со вкладками ---------- */
enum { TAB_PROG = 0, TAB_SCRIPT, TAB_FOLDER, TAB_FILES, TAB_BOOK, TAB_APP, TAB_ACT, TAB_MON, TAB_PIN, TAB_DESK, TAB_NUM, TAB_TIP, TAB_BR, TAB_FAV, TAB_EXCL, TAB_GEN, NTABS };
typedef struct {
    Dlg d;
    HWND tab, page[NTABS];
    int cur, nm, noRestore;
    HWND eSize, eOp, eHov, eCol, cbShape, eIcon;
    Act a[3];
    HWND stAct[3];
    HWND chShow, chMon[MAXMON], cbCorner[MAXMON];
    int mdx[MAXMON], mdy[MAXMON];
    HWND chPinTop, chPinAll, chRaise, chKeep, chLocal;
    HWND eExcl, eRemote;
    HWND chAuto, chDebug, eEditor, cbMid;
    Act ta[3];
    HWND stTAct[3], chTDup;
    HWND eNames, chOvName, eOvCapSize, cbOvCapPos, eTpHlFg, cbTpName;
    HWND chShell, cbBrDef, lbBrInst, lbBrMan, chFavOn, chFavFb, cbFavProxy, eFavProxy, eFavTmo;
    Browser tmpBr[16], comb[56];
    int tmpNBr, ncomb;
    wchar_t tmpDef[520];
    HWND chTip, eTpDelay, eTpFont, chTpBold, eTpSize, eTpFg, eTpBg, eTpA, chTpHl, eTpHl, chTpTitles;
    COLORREF tmpBg[8], tmpFg[8];
    int tsel;
    HWND chTByD, cbTDesk, eTDFg, eTDBg;
    HWND cbContent, eNFont, chNBold, eNScale, eNFg, eNFgH, eNBg, eNBgH, chTray, eTFont, chTBold, eTFg, eTBg;
    HWND chOv, chOvBold, eOvFont, eOvSize, eOvOp, eOvCol, eOvOut, eOvOutW, eOvDur, cbOvPos;
} SetDlg;
static Entry g_bak[NSEC][MAXE];
static int g_bakn[NSEC];

static void ActDesc(const Act *a, wchar_t *out, int n) {
    for (int i = 0; i < NBI; i++) if (!wcscmp(a->action, BI[i].id)) { cp(out, (size_t)n, BI[i].label); return; }
    if (!a->action[0]) { cp(out, (size_t)n, L"(нет действия)"); return; }
    if (a->args[0]) _snwprintf(out, (size_t)n, L"Открыть: %ls  %ls%ls", a->action, a->args, a->hide ? L"  (скрыто)" : L"");
    else _snwprintf(out, (size_t)n, L"Открыть: %ls%ls", a->action, a->hide ? L"  (скрыто)" : L"");
    out[n - 1] = 0;
}
static void LinesToEdit(HWND ed, wchar_t (*arr)[64], int n) {
    static wchar_t buf[MAXLIST * 66 + 80];
    buf[0] = 0;
    for (int i = 0; i < n; i++) { wcscat(buf, arr[i]); wcscat(buf, L"\r\n"); }
    SetWindowTextW(ed, buf);
}
static void EditToLines(HWND ed, wchar_t (*arr)[64], int *n) {
    static wchar_t buf[MAXLIST * 66 + 80];
    GetWindowTextW(ed, buf, (int)WSZ(buf));
    int k = 0;
    wchar_t *p = buf;
    while (*p && k < MAXLIST) {
        wchar_t *s = p;
        while (*p && *p != L'\r' && *p != L'\n') p++;
        wchar_t sv = *p;
        *p = 0;
        Trim(s);
        if (*s) cp(arr[k++], 64, s);
        if (sv) p++; else break;
    }
    *n = k;
}
static void AddExeToEdit(HWND owner, HWND ed) {
    wchar_t f[MAX_PATH];
    if (!BrowseOpen(owner, L"Программы (*.exe)\0*.exe\0Все файлы\0*.*\0", f, MAX_PATH)) return;
    wchar_t *s = wcsrchr(f, L'\\');
    static wchar_t buf[MAXLIST * 66 + 80];
    GetWindowTextW(ed, buf, (int)WSZ(buf) - 70);
    size_t n = wcslen(buf);
    if (n && buf[n - 1] != L'\n') wcscat(buf, L"\r\n");
    wcsncat(buf, s ? s + 1 : f, 63);
    wcscat(buf, L"\r\n");
    SetWindowTextW(ed, buf);
}

static LRESULT CALLBACK PageProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_COMMAND:
    case WM_NOTIFY:
        return SendMessageW(GetParent(h), m, w, l);
    case WM_CTLCOLORSTATIC:
        SetBkColor((HDC)w, GetSysColor(COLOR_WINDOW));
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    }
    return DefWindowProcW(h, m, w, l);
}

static const wchar_t *const g_tabName[NTABS] = { L"Программы", L"Скрипты и команды", L"Папки", L"Файлы", L"Закладки", L"Внешний вид", L"Действия кнопки", L"Мониторы", L"Закрепление окон", L"Рабочие столы", L"Номер стола", L"Окно у трея", L"Браузеры", L"Значки закладок", L"Исключения", L"Общее" };
static const wchar_t *const g_tActTitle[3] = { L"Левый клик по значку в трее", L"Двойной левый клик по значку в трее", L"Средняя кнопка по значку в трее" };
static const wchar_t *const g_actTitle[3] = { L"Левый клик", L"Двойной левый клик", L"Средняя кнопка (колёсико)" };
static const wchar_t *const g_cornerName[4] = { L"Левый верхний угол", L"Правый верхний угол", L"Левый нижний угол", L"Правый нижний угол" };

static void PgTree(SetDlg *s, int sec, HWND pg, int PW, int PH) {
    (void)s;
    static const wchar_t *const addText[NSEC] = { L"Добавить программу…", L"Добавить скрипт…", L"Добавить папку…", L"Добавить файл…", L"Добавить закладку…" };
    static const wchar_t *const hint[NSEC] = {
        L"Перетащите сюда программы, ярлыки и любые файлы из проводника: пункты создадутся сами. Иконка берётся из файла. Двойной щелчок — изменить.",
        L"Перетащите сюда скрипты (.bat, .cmd, .vbs, .js, .wsf, .ps1, .py): пункты создадутся сами. Интерпретатор выбирается по расширению или задаётся вручную.",
        L"Перетащите сюда папки из проводника. Категории (например «Фото») создаются кнопкой «Добавить категорию», папки кладутся внутрь категории.",
        L"Перетащите сюда любые файлы из проводника для быстрого открытия. Скрипты из этого раздела открываются в текстовом редакторе (задаётся на вкладке «Общее»), остальные файлы — как обычно.",
        L"Закладки (ссылки). Категории — кнопкой «Добавить категорию». Клик по закладке открывает её в выбранном браузере; правая кнопка — «Открыть в…» с выбором браузера. Браузеры настраиваются на вкладке «Браузеры»."
    };
    HWND tr = Mk(pg, L"SysTreeView32", L"", WS_TABSTOP | TVS_HASLINES | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS, WS_EX_CLIENTEDGE,
                 8, 8, PW - 196, PH - 62, 701 + sec);
    g_trees[sec] = tr;
    SetWindowSubclass(tr, TreeSub, 1, 0);
    RegDrop(tr, DT_TREE, NULL);
    RegDrop(pg, DT_PAGETREE, tr); /* бросить можно и на пустое место вкладки: пункт добавится в конец */
    int x = PW - 180, y = 8;
    Btn(pg, L"↑  Вверх", x, y, 172, 28, 411, 0); y += 32;
    Btn(pg, L"↓  Вниз", x, y, 172, 28, 412, 0); y += 32;
    Btn(pg, L"←  Из категории", x, y, 172, 28, 413, 0); y += 32;
    Btn(pg, L"→  В категорию выше", x, y, 172, 28, 414, 0); y += 40;
    Btn(pg, addText[sec], x, y, 172, 28, 415, 0); y += 32;
    Btn(pg, L"Добавить категорию…", x, y, 172, 28, 416, 0); y += 32;
    Btn(pg, L"Добавить разделитель", x, y, 172, 28, 417, 0); y += 40;
    Btn(pg, L"Изменить…", x, y, 172, 28, 418, 0); y += 32;
    Btn(pg, L"Удалить", x, y, 172, 28, 419, 0);
    Lbl(pg, IsElevated() ? L"ВНИМАНИЕ: CornerBtn запущен от имени администратора, поэтому Windows блокирует перетаскивание из обычного проводника. Перезапустите программу без повышения прав."
                         : hint[sec], 8, PH - 48, PW - 16, 44);
    g_cur = sec;
    Rebuild(-1);
}
static void PgApp(SetDlg *s, HWND pg) {
    wchar_t b[MAX_PATH];
    int y = 14;
    Lbl(pg, L"Размер, пиксели (2–200):", 12, y + 3, 250, 20);
    s->eSize = Edt(pg, 270, y, 80, 24, 201);
    _snwprintf(b, 32, L"%d", g_cfg.size); SetWindowTextW(s->eSize, b);
    y += 32;
    Lbl(pg, L"Непрозрачность, % (5–100):", 12, y + 3, 250, 20);
    s->eOp = Edt(pg, 270, y, 80, 24, 202);
    _snwprintf(b, 32, L"%d", g_cfg.opacity); SetWindowTextW(s->eOp, b);
    y += 32;
    Lbl(pg, L"Непрозрачность при наведении, %:", 12, y + 3, 250, 20);
    s->eHov = Edt(pg, 270, y, 80, 24, 203);
    _snwprintf(b, 32, L"%d", g_cfg.hover); SetWindowTextW(s->eHov, b);
    y += 32;
    Lbl(pg, L"Цвет (RRGGBB):", 12, y + 3, 250, 20);
    s->eCol = Edt(pg, 270, y, 80, 24, 204);
    _snwprintf(b, 32, L"%02X%02X%02X", GetRValue(g_cfg.color), GetGValue(g_cfg.color), GetBValue(g_cfg.color));
    SetWindowTextW(s->eCol, b);
    Btn(pg, L"Выбрать…", 360, y, 100, 24, 205, 0);
    y += 32;
    Lbl(pg, L"Форма:", 12, y + 3, 250, 20);
    s->cbShape = Mk(pg, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 270, y, 120, 120, 208);
    SendMessageW(s->cbShape, CB_ADDSTRING, 0, (LPARAM)L"Квадрат");
    SendMessageW(s->cbShape, CB_ADDSTRING, 0, (LPARAM)L"Круг");
    SendMessageW(s->cbShape, CB_SETCURSEL, g_cfg.shape, 0);
    y += 34;
    Lbl(pg, L"Содержимое кнопки:", 12, y + 3, 250, 20);
    s->cbContent = Mk(pg, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 270, y, 330, 160, 210);
    SendMessageW(s->cbContent, CB_ADDSTRING, 0, (LPARAM)L"Только цвет (квадрат или круг)");
    SendMessageW(s->cbContent, CB_ADDSTRING, 0, (LPARAM)L"Иконка (файл ниже)");
    SendMessageW(s->cbContent, CB_ADDSTRING, 0, (LPARAM)L"Номер рабочего стола (вкладка «Номер стола»)");
    SendMessageW(s->cbContent, CB_SETCURSEL, g_cfg.content, 0);
    y += 40;
    Lbl(pg, L"Иконка на кнопке: файл .ico/.exe/.dll или @app (значок программы). Пусто — без иконки. Рисуется при размере кнопки от 10.", 12, y, 640, 34);
    y += 38;
    s->eIcon = Edt(pg, 12, y, 340, 24, 206);
    SetWindowTextW(s->eIcon, g_cfg.icon);
    Btn(pg, L"Значок программы", 360, y, 130, 24, 209, 0);
    Btn(pg, L"Обзор…", 498, y, 90, 24, 207, 0);
}
static void ActText(SetDlg *s, int k) {
    wchar_t b[1200];
    ActDesc(&s->a[k], b, 1200);
    SetWindowTextW(s->stAct[k], b);
}
static void ActTextT(SetDlg *s, int k) {
    wchar_t b[1200];
    ActDesc(&s->ta[k], b, 1200);
    SetWindowTextW(s->stTAct[k], b);
}
static void TrayDupUi(SetDlg *s) {
    BOOL own = !Chk(s->chTDup);
    for (int k = 0; k < 3; k++) { EnableWindow(GetDlgItem(GetParent(s->chTDup), 380 + k), own); EnableWindow(s->stTAct[k], own); }
}
static void PgAct(SetDlg *s, HWND pg, int PW) {
    s->a[0] = g_click; s->a[1] = g_dbl; s->a[2] = g_mid;
    s->ta[0] = g_tclick; s->ta[1] = g_tdbl; s->ta[2] = g_tmid;
    for (int k = 0; k < 3; k++) {
        int y = 12 + k * 58;
        Lbl(pg, g_actTitle[k], 12, y, 400, 18);
        s->stAct[k] = Mk(pg, L"STATIC", L"", SS_LEFT, 0, 28, y + 20, PW - 190, 32, -1);
        Btn(pg, L"Изменить…", PW - 150, y + 18, 130, 28, 301 + k, 0);
        ActText(s, k);
    }
    int y0 = 12 + 3 * 58 + 4;
    Lbl(pg, L"Значок в трее (правая кнопка открывает меню трея):", 12, y0, 600, 18);
    s->chTDup = Chkbox(pg, L"Те же действия, что у кнопки в углу экрана (иначе — свои, ниже)", 12, y0 + 22, PW - 30, 385, g_cfg.trayDup);
    for (int k = 0; k < 3; k++) {
        int y = y0 + 52 + k * 58;
        Lbl(pg, g_tActTitle[k], 12, y, 400, 18);
        s->stTAct[k] = Mk(pg, L"STATIC", L"", SS_LEFT, 0, 28, y + 20, PW - 190, 32, -1);
        Btn(pg, L"Изменить…", PW - 150, y + 18, 130, 28, 380 + k, 0);
        ActTextT(s, k);
    }
    TrayDupUi(s);
}
static void PgMon(SetDlg *s, HWND pg) {
    s->chShow = Chkbox(pg, L"Показывать кнопки в углах экранов (то же, что переключатель в трее)", 12, 12, 700, 311, g_cfg.show);
    s->nm = g_nmb;
    for (int i = 0; i < g_nmb && i < MAXMON; i++) {
        MonBtn *q = g_mb[i];
        int y = 52 + i * 76;
        wchar_t t[240];
        _snwprintf(t, 240, L"Монитор %d%ls — %d×%d   (%ls)", i + 1, q->primary ? L", основной" : L"", (int)(q->rc.right - q->rc.left), (int)(q->rc.bottom - q->rc.top), q->dev);
        t[239] = 0;
        Lbl(pg, t, 12, y, 720, 18);
        s->chMon[i] = Chkbox(pg, L"Показывать кнопку на этом мониторе", 28, y + 26, 300, 320 + i, q->enabled);
        s->cbCorner[i] = Mk(pg, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 340, y + 24, 190, 200, 340 + i);
        for (int c = 0; c < 4; c++) SendMessageW(s->cbCorner[i], CB_ADDSTRING, 0, (LPARAM)g_cornerName[c]);
        SendMessageW(s->cbCorner[i], CB_SETCURSEL, q->corner, 0);
        Btn(pg, L"Сбросить отступ", 542, y + 24, 140, 24, 360 + i, 0);
        s->mdx[i] = q->dx;
        s->mdy[i] = q->dy;
    }
    Lbl(pg, L"Положение кнопки можно менять мышью: удерживайте Shift и перетащите кнопку внутри её монитора.", 12, 52 + (g_nmb < 1 ? 1 : g_nmb) * 76, 720, 36);
}
static void PgPin(SetDlg *s, HWND pg) {
    s->chPinTop = Chkbox(pg, L"Закреплять окно «поверх всех окон»", 12, 16, 740, 401, g_cfg.pinTop);
    s->chPinAll = Chkbox(pg, L"Закреплять окно «на всех рабочих столах»", 12, 50, 740, 402, g_cfg.pinAll);
    s->chRaise = Chkbox(pg, L"После смены рабочего стола поднимать закреплённые окна наверх", 12, 84, 740, 403, g_cfg.raisePinned);
    s->chKeep = Chkbox(pg, L"Не сворачивать кнопкой окна «поверх всех»", 12, 118, 740, 404, g_cfg.keepTop);
    s->chLocal = Chkbox(pg, L"Выполнять клавиатурные действия на этом компьютере, если активен RDP/VNC (список программ — на вкладке «Исключения»)", 12, 152, 740, 405, g_cfg.localKeys);
}
static void PgDesk(SetDlg *s, HWND pg) {
    wchar_t b[64];
    s->chOv = Chkbox(pg, L"Показывать номер рабочего стола при его смене (в том числе после Win+Ctrl+←/→)", 12, 16, 760, 920, g_ov.show);
    Lbl(pg, L"Шрифт:", 12, 58, 150, 24);
    s->eOvFont = Edt(pg, 170, 54, 240, 24, 921);
    SetWindowTextW(s->eOvFont, g_ov.font);
    s->chOvBold = Chkbox(pg, L"Жирный", 430, 56, 120, 922, g_ov.bold);
    Lbl(pg, L"Размер (px):", 12, 92, 150, 24);
    s->eOvSize = Edt(pg, 170, 88, 80, 24, 923);
    _snwprintf(b, 64, L"%d", g_ov.size); SetWindowTextW(s->eOvSize, b);
    Lbl(pg, L"Прозрачность, % (100 — непрозрачно):", 12, 126, 300, 24);
    s->eOvOp = Edt(pg, 320, 122, 80, 24, 924);
    _snwprintf(b, 64, L"%d", g_ov.opacity); SetWindowTextW(s->eOvOp, b);
    Lbl(pg, L"Цвет цифры (RRGGBB):", 12, 160, 200, 24);
    s->eOvCol = Edt(pg, 220, 156, 100, 24, 925);
    _snwprintf(b, 64, L"%02X%02X%02X", GetRValue(g_ov.col), GetGValue(g_ov.col), GetBValue(g_ov.col)); SetWindowTextW(s->eOvCol, b);
    Btn(pg, L"Выбрать…", 330, 156, 110, 24, 926, 0);
    Lbl(pg, L"Цвет обводки (RRGGBB):", 12, 194, 200, 24);
    s->eOvOut = Edt(pg, 220, 190, 100, 24, 927);
    _snwprintf(b, 64, L"%02X%02X%02X", GetRValue(g_ov.outc), GetGValue(g_ov.outc), GetBValue(g_ov.outc)); SetWindowTextW(s->eOvOut, b);
    Btn(pg, L"Выбрать…", 330, 190, 110, 24, 928, 0);
    Lbl(pg, L"Толщина обводки, px (0 — без обводки):", 12, 228, 320, 24);
    s->eOvOutW = Edt(pg, 340, 224, 80, 24, 929);
    _snwprintf(b, 64, L"%d", g_ov.outw); SetWindowTextW(s->eOvOutW, b);
    Lbl(pg, L"Время показа, мс:", 12, 262, 200, 24);
    s->eOvDur = Edt(pg, 220, 258, 80, 24, 930);
    _snwprintf(b, 64, L"%d", g_ov.dur); SetWindowTextW(s->eOvDur, b);
    Lbl(pg, L"Положение на экране (монитор с курсором):", 12, 296, 340, 24);
    s->cbOvPos = Mk(pg, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 360, 292, 240, 240, 931);
    {
        static const wchar_t *po[] = { L"Слева сверху", L"По центру сверху", L"Справа сверху", L"Слева по центру", L"По центру экрана", L"Справа по центру", L"Слева снизу", L"По центру снизу", L"Справа снизу" };
        for (int i = 0; i < 9; i++) SendMessageW(s->cbOvPos, CB_ADDSTRING, 0, (LPARAM)po[i]);
        SendMessageW(s->cbOvPos, CB_SETCURSEL, g_ov.pos, 0);
    }
    Btn(pg, L"Применить и показать пример", 12, 340, 520, 30, 932, 0);
    Lbl(pg, L"Свои названия столов, через «;» по порядку (например: Левый;Правый). Пусто — без названий:", 12, 384, 780, 20);
    s->eNames = Edt(pg, 12, 408, 600, 24, 933);
    SetWindowTextW(s->eNames, g_deskNames);
    s->chOvName = Chkbox(pg, L"Показывать название стола в оверлее (надпись со своим размером и положением)", 12, 440, 780, 934, g_ov.showName);
    Lbl(pg, L"Размер шрифта надписи, px:", 12, 474, 260, 24);
    s->eOvCapSize = Edt(pg, 280, 470, 90, 24, 935);
    _snwprintf(b, 64, L"%d", g_ov.capSize); SetWindowTextW(s->eOvCapSize, b);
    Lbl(pg, L"Положение надписи:", 12, 508, 260, 24);
    s->cbOvCapPos = Mk(pg, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 280, 504, 300, 280, 936);
    {
        static const wchar_t *cp2[] = { L"Под цифрой", L"Над цифрой", L"На экране: слева сверху", L"На экране: по центру сверху", L"На экране: справа сверху", L"На экране: слева по центру", L"На экране: по центру", L"На экране: справа по центру", L"На экране: слева снизу", L"На экране: по центру снизу", L"На экране: справа снизу" };
        for (int i = 0; i < 11; i++) SendMessageW(s->cbOvCapPos, CB_ADDSTRING, 0, (LPARAM)cp2[i]);
        SendMessageW(s->cbOvCapPos, CB_SETCURSEL, g_ov.capPos, 0);
    }
}
static void PickOvColor(SetDlg *s, HWND owner, HWND ed, COLORREF def) {
    wchar_t b[32];
    (void)s;
    GetWindowTextW(ed, b, 32);
    CHOOSECOLORW cc;
    memset(&cc, 0, sizeof cc);
    cc.lStructSize = sizeof cc;
    cc.hwndOwner = owner;
    cc.rgbResult = ParseColor(b, def);
    cc.lpCustColors = g_cust;
    cc.Flags = CC_RGBINIT | CC_FULLOPEN;
    if (ChooseColorW(&cc)) {
        _snwprintf(b, 32, L"%02X%02X%02X", GetRValue(cc.rgbResult), GetGValue(cc.rgbResult), GetBValue(cc.rgbResult));
        b[31] = 0;
        SetWindowTextW(ed, b);
    }
}
static int EdI(HWND e, int lo, int hi, int def) { wchar_t b[32]; GetWindowTextW(e, b, 32); wchar_t *p; long v = wcstol(b, &p, 10); return (p == b) ? def : Clamp((int)v, lo, hi); }
static void NumRow(HWND pg, SetDlg *s, HWND *ed, const wchar_t *lab, int y, int idEd, int idPick, COLORREF c) {
    wchar_t b[16];
    Lbl(pg, lab, 12, y + 3, 260, 20);
    *ed = Edt(pg, 280, y, 90, 24, idEd);
    _snwprintf(b, 16, L"%02X%02X%02X", GetRValue(c), GetGValue(c), GetBValue(c));
    SetWindowTextW(*ed, b);
    Btn(pg, L"Выбрать…", 380, y, 100, 24, idPick, 0);
    (void)s;
}
static void PgNum(SetDlg *s, HWND pg) {
    wchar_t b[16];
    int y = 12;
    Lbl(pg, L"Кнопка в углу в виде номера стола (включается на вкладке «Внешний вид» → «Содержимое кнопки»). Прозрачность — те же поля «Непрозрачность» и «…при наведении» на вкладке «Внешний вид».", 12, y, 740, 36);
    y += 44;
    Lbl(pg, L"Шрифт:", 12, y + 3, 260, 20);
    s->eNFont = Edt(pg, 280, y, 200, 24, 961);
    SetWindowTextW(s->eNFont, g_cfg.numFont);
    s->chNBold = Chkbox(pg, L"Жирный", 500, y, 120, 962, g_cfg.numBold);
    y += 30;
    Lbl(pg, L"Размер цифры, % от кнопки (20–100):", 12, y + 3, 260, 20);
    s->eNScale = Edt(pg, 280, y, 90, 24, 963);
    _snwprintf(b, 16, L"%d", g_cfg.numScale); SetWindowTextW(s->eNScale, b);
    y += 30;
    NumRow(pg, s, &s->eNFg,  L"Цвет цифры, обычный (RRGGBB):",    y, 964, 965, g_cfg.numFg);  y += 30;
    NumRow(pg, s, &s->eNFgH, L"Цвет цифры при наведении:",        y, 966, 967, g_cfg.numFgH); y += 30;
    NumRow(pg, s, &s->eNBg,  L"Фон, обычный:",                    y, 968, 969, g_cfg.numBg);  y += 30;
    NumRow(pg, s, &s->eNBgH, L"Фон при наведении:",               y, 970, 971, g_cfg.numBgH); y += 44;
    s->chTray = Chkbox(pg, L"Значок в трее — номер текущего рабочего стола", 12, y, 740, 972, g_cfg.trayNum);
    y += 30;
    Lbl(pg, L"Шрифт значка в трее:", 12, y + 3, 260, 20);
    s->eTFont = Edt(pg, 280, y, 200, 24, 973);
    SetWindowTextW(s->eTFont, g_cfg.trayFont);
    s->chTBold = Chkbox(pg, L"Жирный", 500, y, 120, 974, g_cfg.trayBold);
    y += 30;
    NumRow(pg, s, &s->eTFg, L"Цвет цифры в трее:", y, 975, 976, g_cfg.trayFg); y += 30;
    NumRow(pg, s, &s->eTBg, L"Фон значка в трее:", y, 977, 978, g_cfg.trayBg);
    y += 40;
    s->chTByD = Chkbox(pg, L"Менять цвета значка в трее в зависимости от номера стола (виден номер по цвету)", 12, y, 740, 979, g_cfg.trayByDesk);
    y += 30;
    for (int i = 0; i < 8; i++) { s->tmpBg[i] = g_trayBgN[i]; s->tmpFg[i] = g_trayFgN[i]; }
    s->tsel = 0;
    Lbl(pg, L"Цвета для стола № (после 8-го по кругу):", 12, y + 3, 260, 20);
    s->cbTDesk = Mk(pg, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 280, y, 90, 220, 980);
    for (int i = 1; i <= 8; i++) { wchar_t t[8]; _snwprintf(t, 8, L"%d", i); SendMessageW(s->cbTDesk, CB_ADDSTRING, 0, (LPARAM)t); }
    SendMessageW(s->cbTDesk, CB_SETCURSEL, 0, 0);
    y += 30;
    NumRow(pg, s, &s->eTDFg, L"Цвет цифры для этого стола:", y, 981, 982, s->tmpFg[0]); y += 30;
    NumRow(pg, s, &s->eTDBg, L"Фон значка для этого стола:", y, 983, 984, s->tmpBg[0]);
}
static void TDeskStore(SetDlg *s) { /* запомнить цвета, показанные в полях, для выбранного стола */
    wchar_t b[32];
    GetWindowTextW(s->eTDFg, b, 32); s->tmpFg[s->tsel] = ParseColor(b, s->tmpFg[s->tsel]);
    GetWindowTextW(s->eTDBg, b, 32); s->tmpBg[s->tsel] = ParseColor(b, s->tmpBg[s->tsel]);
}
static void TDeskShow(SetDlg *s) {
    wchar_t b[16];
    int i = (int)SendMessageW(s->cbTDesk, CB_GETCURSEL, 0, 0);
    if (i < 0 || i > 7) i = 0;
    s->tsel = i;
    _snwprintf(b, 16, L"%02X%02X%02X", GetRValue(s->tmpFg[i]), GetGValue(s->tmpFg[i]), GetBValue(s->tmpFg[i])); SetWindowTextW(s->eTDFg, b);
    _snwprintf(b, 16, L"%02X%02X%02X", GetRValue(s->tmpBg[i]), GetGValue(s->tmpBg[i]), GetBValue(s->tmpBg[i])); SetWindowTextW(s->eTDBg, b);
}
static void PgTip(SetDlg *s, HWND pg) {
    wchar_t b[16];
    int y = 12;
    s->chTip = Chkbox(pg, L"Показывать окно с числом открытых окон по рабочим столам при наведении на значок в трее", 12, y, 780, 990, g_trayInfo.on);
    y += 34;
    Lbl(pg, L"Задержка появления, мс:", 12, y + 3, 260, 20);
    s->eTpDelay = Edt(pg, 280, y, 90, 24, 991);
    _snwprintf(b, 16, L"%d", g_trayInfo.delay); SetWindowTextW(s->eTpDelay, b);
    y += 30;
    Lbl(pg, L"Шрифт:", 12, y + 3, 260, 20);
    s->eTpFont = Edt(pg, 280, y, 200, 24, 992);
    SetWindowTextW(s->eTpFont, g_trayInfo.font);
    s->chTpBold = Chkbox(pg, L"Жирный", 500, y, 120, 993, g_trayInfo.bold);
    y += 30;
    Lbl(pg, L"Размер шрифта, px:", 12, y + 3, 260, 20);
    s->eTpSize = Edt(pg, 280, y, 90, 24, 994);
    _snwprintf(b, 16, L"%d", g_trayInfo.size); SetWindowTextW(s->eTpSize, b);
    y += 30;
    NumRow(pg, s, &s->eTpFg, L"Цвет текста (RRGGBB):", y, 995, 996, g_trayInfo.fg); y += 30;
    NumRow(pg, s, &s->eTpBg, L"Цвет фона:", y, 997, 998, g_trayInfo.bg); y += 30;
    Lbl(pg, L"Непрозрачность фона, % (0–100):", 12, y + 3, 260, 20);
    s->eTpA = Edt(pg, 280, y, 90, 24, 999);
    _snwprintf(b, 16, L"%d", g_trayInfo.bgA); SetWindowTextW(s->eTpA, b);
    y += 34;
    s->chTpHl = Chkbox(pg, L"Подсвечивать текущий рабочий стол", 12, y, 500, 1000, g_trayInfo.hl);
    y += 30;
    NumRow(pg, s, &s->eTpHl, L"Цвет подсветки (фон):", y, 1001, 1002, g_trayInfo.hlc); y += 30;
    NumRow(pg, s, &s->eTpHlFg, L"Цвет шрифта подсвеченного стола:", y, 1005, 1006, g_trayInfo.hlFg); y += 34;
    Lbl(pg, L"Название стола:", 12, y + 3, 260, 20);
    s->cbTpName = Mk(pg, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 280, y, 300, 160, 1007);
    SendMessageW(s->cbTpName, CB_ADDSTRING, 0, (LPARAM)L"Всегда «Рабочий стол N»");
    SendMessageW(s->cbTpName, CB_ADDSTRING, 0, (LPARAM)L"Своё название (если задано)");
    SendMessageW(s->cbTpName, CB_ADDSTRING, 0, (LPARAM)L"N — своё название");
    SendMessageW(s->cbTpName, CB_SETCURSEL, g_trayInfo.nameMode, 0);
    y += 34;
    s->chTpTitles = Chkbox(pg, L"Показывать названия окон (до 6 на каждом столе)", 12, y, 560, 1003, g_trayInfo.titles);
    y += 40;
    Btn(pg, L"Применить и показать пример", 12, y, 300, 30, 1004, 0);
    Lbl(pg, L"Окно показывается над значком в трее, пока мышь остаётся на нём. Число окон не включает служебные и скрытые окна.", 12, y + 40, 780, 40);
}
typedef struct { Dlg d; Browser b; HWND eName, ePath, eArgs; } BrDlg;
static void BrDlgCmd(Dlg *d, int id, int code) {
    BrDlg *a = (BrDlg *)d;
    (void)code;
    switch (id) {
    case 803: {
        wchar_t f[MAX_PATH], cur[1100];
        GetWindowTextW(a->ePath, cur, 1100);
        if (BrowseOpenAt(d->h, L"Программы (*.exe)\0*.exe\0Все файлы\0*.*\0", cur, f, MAX_PATH)) {
            SetWindowTextW(a->ePath, f);
            wchar_t nm[128];
            GetWindowTextW(a->eName, nm, 128);
            Trim(nm);
            if (!nm[0]) { /* название по имени файла */
                const wchar_t *bn = wcsrchr(f, L'\\');
                cp(nm, 128, bn ? bn + 1 : f);
                wchar_t *dot = wcsrchr(nm, L'.');
                if (dot) *dot = 0;
                SetWindowTextW(a->eName, nm);
            }
        }
        break;
    }
    case IDOK: {
        GetWindowTextW(a->eName, a->b.name, 80);
        GetWindowTextW(a->ePath, a->b.path, 520);
        GetWindowTextW(a->eArgs, a->b.args, 260);
        Trim(a->b.name);
        Trim(a->b.path);
        Trim(a->b.args);
        if (!a->b.name[0] || !a->b.path[0]) { MessageBoxW(d->h, L"Укажите название и путь к программе браузера.", APPNAME, MB_ICONINFORMATION); return; }
        d->result = 1;
        d->done = 1;
        break;
    }
    case IDCANCEL: d->done = 1; break;
    }
}
static int EditBrowserDlg(Browser *b, HWND owner) { /* свой (портабельный) браузер: название, путь, шаблон вызова */
    BrDlg a;
    memset(&a, 0, sizeof a);
    a.b = *b;
    NewDlg(&a.d, L"Свой браузер", 520, 232);
    a.d.oncmd = BrDlgCmd;
    HWND h = a.d.h;
    Lbl(h, L"Название (показывается в меню «Открыть в: …»):", 12, 10, 496, 18);
    a.eName = Edt(h, 12, 30, 496, 24, 801);
    Lbl(h, L"Путь к программе браузера:", 12, 62, 496, 18);
    a.ePath = Edt(h, 12, 82, 380, 24, 802);
    Btn(h, L"Обзор…", 400, 82, 108, 24, 803, 0);
    Lbl(h, L"Шаблон параметров запуска (необязательно, для нестандартных браузеров). {url} заменяется адресом закладки. Пусто — просто адрес в кавычках. Примеры: -new-tab \"{url}\"   или   --app={url}", 12, 114, 496, 48);
    a.eArgs = Edt(h, 12, 164, 496, 24, 804);
    SetWindowTextW(a.eName, b->name);
    SetWindowTextW(a.ePath, b->path);
    SetWindowTextW(a.eArgs, b->args);
    Btn(h, L"OK", 318, 196, 90, 28, IDOK, 1);
    Btn(h, L"Отмена", 418, 196, 90, 28, IDCANCEL, 0);
    if (!RunModal(&a.d, owner)) return 0;
    *b = a.b;
    return 1;
}
static void BrKeepDef(SetDlg *s) { /* запомнить выбранный в списке браузер по умолчанию */
    int sel = (int)SendMessageW(s->cbBrDef, CB_GETCURSEL, 0, 0);
    if (sel > 0 && sel - 1 < s->ncomb) cp(s->tmpDef, 520, s->comb[sel - 1].path); else s->tmpDef[0] = 0;
}
static void BrFill(SetDlg *s) { /* перестроить списки на вкладке «Браузеры» */
    SendMessageW(s->lbBrInst, LB_RESETCONTENT, 0, 0);
    SendMessageW(s->lbBrMan, LB_RESETCONTENT, 0, 0);
    s->ncomb = 0;
    for (int i = 0; i < g_nbrInst && s->ncomb < 56; i++) {
        wchar_t t[700];
        _snwprintf(t, 700, L"%ls  —  %ls", g_br[i].name, g_br[i].path);
        t[699] = 0;
        SendMessageW(s->lbBrInst, LB_ADDSTRING, 0, (LPARAM)t);
        s->comb[s->ncomb++] = g_br[i];
    }
    for (int i = 0; i < s->tmpNBr && s->ncomb < 56; i++) {
        wchar_t t[700];
        _snwprintf(t, 700, L"%ls  —  %ls", s->tmpBr[i].name, s->tmpBr[i].path);
        t[699] = 0;
        SendMessageW(s->lbBrMan, LB_ADDSTRING, 0, (LPARAM)t);
        s->comb[s->ncomb++] = s->tmpBr[i];
    }
    SendMessageW(s->cbBrDef, CB_RESETCONTENT, 0, 0);
    SendMessageW(s->cbBrDef, CB_ADDSTRING, 0, (LPARAM)L"Системный браузер по умолчанию");
    int cur = 0;
    for (int i = 0; i < s->ncomb; i++) {
        SendMessageW(s->cbBrDef, CB_ADDSTRING, 0, (LPARAM)s->comb[i].name);
        if (s->tmpDef[0] && !_wcsicmp(s->comb[i].path, s->tmpDef)) cur = i + 1;
    }
    SendMessageW(s->cbBrDef, CB_SETCURSEL, cur, 0);
}
static void PgBr(SetDlg *s, HWND pg, int PW, int PH) {
    s->tmpNBr = g_nbrMan;
    memcpy(s->tmpBr, g_brMan, sizeof s->tmpBr);
    cp(s->tmpDef, 520, g_cfg.bookBrowser);
    Lbl(pg, L"Браузер по умолчанию для закладок (можно переопределить для каждой закладки и через правую кнопку):", 12, 12, PW - 24, 20);
    s->cbBrDef = Mk(pg, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 12, 36, 520, 260, 1010);
    Lbl(pg, L"Браузеры, найденные на этом компьютере:", 12, 76, 500, 20);
    s->lbBrInst = Mk(pg, L"LISTBOX", L"", WS_VSCROLL | WS_HSCROLL | LBS_NOSEL, WS_EX_CLIENTEDGE, 12, 98, PW - 190, 100, 1015);
    Btn(pg, L"Обновить список", PW - 164, 98, 150, 28, 1014, 0);
    Lbl(pg, L"Свои (портабельные) браузеры:", 12, 214, 500, 20);
    s->lbBrMan = Mk(pg, L"LISTBOX", L"", WS_TABSTOP | WS_VSCROLL | WS_HSCROLL | LBS_NOTIFY, WS_EX_CLIENTEDGE, 12, 236, PW - 190, PH > 460 ? 150 : 110, 1011);
    Btn(pg, L"Добавить…", PW - 164, 236, 150, 28, 1012, 0);
    Btn(pg, L"Изменить…", PW - 164, 272, 150, 28, 1016, 0);
    Btn(pg, L"Удалить", PW - 164, 308, 150, 28, 1013, 0);
    BrFill(s);
}
static void FavForget(const wchar_t *host) { /* удалить кэш значка сайта */
    static const wchar_t *const ex[5] = { L"ico", L"png", L"gif", L"jpg", L"none" };
    for (int i = 0; i < 5; i++) {
        wchar_t p[MAX_PATH * 2];
        FavName(host, ex[i], p, MAX_PATH * 2);
        DeleteFileW(p);
    }
}
static void FavForceAll(void) { /* скачать значки всех закладок заново */
    for (int i = 0; i < g_cnt[SEC_BOOK]; i++) {
        const Entry *e = &g_ent[SEC_BOOK][i];
        wchar_t host[128];
        if (e->type != 0 || e->icon[0]) continue;
        HostOfUrl(e->action, host, 128);
        if (!host[0]) continue;
        FavForget(host);
        FavQueue(host, 1);
    }
}
static void PgFav(SetDlg *s, HWND pg, int PW) {
    wchar_t b[16];
    s->chFavOn = Chkbox(pg, L"Загружать значки сайтов для закладок автоматически (в фоне; кэш — папка icons рядом с программой)", 12, 12, PW - 24, 1020, g_fav.on);
    s->chFavFb = Chkbox(pg, L"Если сайт значок не отдал — запросить у сервиса DuckDuckGo (сервис узнает адрес сайта)", 12, 44, PW - 24, 1021, g_fav.fallback);
    Lbl(pg, L"Прокси для загрузки значков:", 12, 84, 400, 20);
    s->cbFavProxy = Mk(pg, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 12, 106, 520, 200, 1022);
    SendMessageW(s->cbFavProxy, CB_ADDSTRING, 0, (LPARAM)L"Не использовать (только напрямую)");
    SendMessageW(s->cbFavProxy, CB_ADDSTRING, 0, (LPARAM)L"Только через прокси");
    SendMessageW(s->cbFavProxy, CB_ADDSTRING, 0, (LPARAM)L"Сначала напрямую, если не вышло — через прокси");
    SendMessageW(s->cbFavProxy, CB_SETCURSEL, g_fav.proxyMode, 0);
    Lbl(pg, L"Адрес прокси (пусто — системный прокси Windows). Примеры: http://127.0.0.1:8080   socks5://127.0.0.1:1080", 12, 144, PW - 24, 36);
    s->eFavProxy = Edt(pg, 12, 182, 520, 24, 1023);
    SetWindowTextW(s->eFavProxy, g_fav.proxy);
    Lbl(pg, L"Время ожидания одного запроса, мс:", 12, 222, 340, 20);
    s->eFavTmo = Edt(pg, 360, 218, 90, 24, 1024);
    _snwprintf(b, 16, L"%d", g_fav.timeout);
    SetWindowTextW(s->eFavTmo, b);
    Btn(pg, L"Обновить значки всех закладок", 12, 262, 320, 30, 1025, 0);
    Btn(pg, L"Очистить кэш значков", 344, 262, 240, 30, 1026, 0);
    Lbl(pg, L"Свой значок для отдельной закладки: «Изменить» у закладки → поле «Иконка» (подходят .ico, .png, .jpg, .gif, .bmp, а также exe/dll).", 12, 308, PW - 24, 40);
}
static void PgExcl(SetDlg *s, HWND pg, int PW, int PH) {
    int eh = (PH - 190) / 2;
    if (eh < 60) eh = 60;
    int y = 10;
    Lbl(pg, L"Исключения: имена программ (по одному в строке, например vlc.exe). Когда окно такой программы активно, кнопка на том мониторе, где это окно, скрывается.", 12, y, PW - 24, 36);
    s->eExcl = Mk(pg, L"EDIT", L"", WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, WS_EX_CLIENTEDGE, 12, y + 40, PW - 190, eh, 501);
    Btn(pg, L"Добавить .exe…", PW - 166, y + 40, 150, 28, 502, 0);
    LinesToEdit(s->eExcl, g_excl, g_nexcl);
    y += 40 + eh + 12;
    Lbl(pg, L"Программы удалённого доступа (RDP/VNC): когда одна из них активна, клавиатурные действия выполняются на этом компьютере.", 12, y, PW - 24, 36);
    s->eRemote = Mk(pg, L"EDIT", L"", WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, WS_EX_CLIENTEDGE, 12, y + 40, PW - 190, eh, 503);
    Btn(pg, L"Добавить .exe…", PW - 166, y + 40, 150, 28, 504, 0);
    LinesToEdit(s->eRemote, g_remote, g_nremote);
}
/* ---------- пункт «Добавить в CornerBtn» в контекстном меню Проводника (для текущего пользователя) ---------- */
static const wchar_t *const g_shellKeys[2] = { L"Software\\Classes\\*\\shell\\CornerBtn", L"Software\\Classes\\Directory\\shell\\CornerBtn" };
static void ShellVerbCmd(wchar_t *out, int n) {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    _snwprintf(out, (size_t)n, L"\"%ls\" /add \"%%1\"", exe);
    out[n - 1] = 0;
}
static int ShellVerbIsOn(void) { /* 0 нет, 1 есть и путь актуален, 2 есть, но путь к программе устарел */
    int state = 0;
    wchar_t want[MAX_PATH + 40], have[MAX_PATH + 40];
    ShellVerbCmd(want, MAX_PATH + 40);
    for (int i = 0; i < 2; i++) {
        wchar_t kp[300];
        _snwprintf(kp, 300, L"%ls\\command", g_shellKeys[i]);
        kp[299] = 0;
        HKEY k;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, kp, 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
        DWORD sz = sizeof have;
        have[0] = 0;
        RegQueryValueExW(k, NULL, NULL, NULL, (BYTE *)have, &sz);
        RegCloseKey(k);
        state = _wcsicmp(have, want) == 0 ? (state == 2 ? 2 : 1) : 2;
    }
    return state;
}
static void ShellVerbRegister(int on) {
    wchar_t exe[MAX_PATH], cmd[MAX_PATH + 40], icon[MAX_PATH + 8];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    ShellVerbCmd(cmd, MAX_PATH + 40);
    _snwprintf(icon, MAX_PATH + 8, L"\"%ls\",0", exe);
    icon[MAX_PATH + 7] = 0;
    for (int i = 0; i < 2; i++) {
        wchar_t kp[300];
        _snwprintf(kp, 300, L"%ls\\command", g_shellKeys[i]);
        kp[299] = 0;
        if (on) {
            HKEY k;
            const wchar_t *title = L"Добавить в CornerBtn";
            if (RegCreateKeyExW(HKEY_CURRENT_USER, g_shellKeys[i], 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
                RegSetValueExW(k, NULL, 0, REG_SZ, (const BYTE *)title, (DWORD)((wcslen(title) + 1) * sizeof(wchar_t)));
                RegSetValueExW(k, L"Icon", 0, REG_SZ, (const BYTE *)icon, (DWORD)((wcslen(icon) + 1) * sizeof(wchar_t)));
                RegCloseKey(k);
            }
            if (RegCreateKeyExW(HKEY_CURRENT_USER, kp, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
                RegSetValueExW(k, NULL, 0, REG_SZ, (const BYTE *)cmd, (DWORD)((wcslen(cmd) + 1) * sizeof(wchar_t)));
                RegCloseKey(k);
            }
        } else {
            RegDeleteKeyW(HKEY_CURRENT_USER, kp);
            RegDeleteKeyW(HKEY_CURRENT_USER, g_shellKeys[i]);
        }
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
}
static void PgGen(SetDlg *s, HWND pg) {
    s->chAuto = Chkbox(pg, L"Запускать вместе с Windows", 12, 16, 500, 901, AutoGet());
    s->chDebug = Chkbox(pg, L"Журнал диагностики (CornerBtn.log рядом с программой)", 12, 50, 600, 902, g_debug);
    Lbl(pg, L"Текстовый редактор для скриптов (пусто — Блокнот; можно с параметрами, например «notepad++.exe -multiInst»):", 12, 90, 740, 34);
    s->eEditor = Edt(pg, 12, 126, 540, 24, 906);
    SetWindowTextW(s->eEditor, g_cfg.editor);
    Btn(pg, L"Обзор…", 560, 126, 110, 24, 907, 0);
    Lbl(pg, L"Средняя кнопка мыши на пункте меню:", 12, 166, 330, 24);
    s->cbMid = Mk(pg, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, 350, 162, 320, 220, 908);
    {
        static const wchar_t *mi[] = { L"Ничего не делать", L"Показать в папке", L"Скопировать путь", L"Скопировать (файл в буфер)", L"Контекстное меню Explorer", L"Свойства", L"Открыть в текстовом редакторе (скрипты)" };
        for (int i = 0; i < 7; i++) SendMessageW(s->cbMid, CB_ADDSTRING, 0, (LPARAM)mi[i]);
        SendMessageW(s->cbMid, CB_SETCURSEL, g_cfg.midItem, 0);
    }
    Btn(pg, L"Открыть файл настроек (.ini)", 12, 216, 300, 30, 903, 0);
    Btn(pg, L"Перечитать настройки из .ini", 12, 254, 300, 30, 904, 0);
    Btn(pg, L"Скопировать журнал в буфер обмена", 12, 292, 300, 30, 905, 0);
    s->chShell = Chkbox(pg, L"Пункт «Добавить в CornerBtn» в контекстном меню Проводника (файлы и папки)", 12, 336, 700, 909, ShellVerbIsOn() != 0);
    Lbl(pg, L"CornerBtn версия " APPVER L"  ·  github.com/thzszaund/FastButton-win", 12, 376, 700, 20);
}

static int SetApply(SetDlg *s) {
    wchar_t b[MAX_PATH];
    int any = 0;
    for (int i = 0; i < s->nm && i < g_nmb; i++) if (Chk(s->chMon[i])) any = 1;
    if (s->nm > 0 && !any) {
        MessageBoxW(s->d.h, L"Кнопка должна быть включена хотя бы на одном мониторе.", APPNAME, MB_ICONINFORMATION);
        return 0;
    }
    GetWindowTextW(s->eSize, b, 32);  g_cfg.size = Clamp((int)wcstol(b, NULL, 10), 2, 200);
    GetWindowTextW(s->eOp, b, 32);    g_cfg.opacity = Clamp((int)wcstol(b, NULL, 10), 5, 100);
    GetWindowTextW(s->eHov, b, 32);   g_cfg.hover = Clamp((int)wcstol(b, NULL, 10), 5, 100);
    GetWindowTextW(s->eCol, b, 32);   g_cfg.color = ParseColor(b, g_cfg.color);
    GetWindowTextW(s->eIcon, g_cfg.icon, MAX_PATH);
    Trim(g_cfg.icon);
    g_cfg.shape = (int)SendMessageW(s->cbShape, CB_GETCURSEL, 0, 0) == 1 ? 1 : 0;
    g_click = s->a[0]; g_dbl = s->a[1]; g_mid = s->a[2];
    g_tclick = s->ta[0]; g_tdbl = s->ta[1]; g_tmid = s->ta[2];
    g_cfg.trayDup = Chk(s->chTDup);
    g_cfg.show = Chk(s->chShow);
    for (int i = 0; i < s->nm && i < g_nmb; i++) {
        MonBtn *q = g_mb[i];
        q->enabled = Chk(s->chMon[i]);
        int c = (int)SendMessageW(s->cbCorner[i], CB_GETCURSEL, 0, 0);
        q->corner = c < 0 ? 0 : c & 3;
        q->dx = s->mdx[i];
        q->dy = s->mdy[i];
        MonSave(q);
    }
    g_cfg.pinTop = Chk(s->chPinTop);
    g_cfg.pinAll = Chk(s->chPinAll);
    g_cfg.raisePinned = Chk(s->chRaise);
    g_cfg.keepTop = Chk(s->chKeep);
    g_cfg.localKeys = Chk(s->chLocal);
    EditToLines(s->eExcl, g_excl, &g_nexcl);
    EditToLines(s->eRemote, g_remote, &g_nremote);
    GetWindowTextW(s->eEditor, g_cfg.editor, MAX_PATH * 2);
    Trim(g_cfg.editor);
    {
        wchar_t b[64];
        g_ov.show = Chk(s->chOv);
        GetWindowTextW(s->eNames, g_deskNames, 512); Trim(g_deskNames);
        g_ov.showName = Chk(s->chOvName);
        g_ov.capSize = EdI(s->eOvCapSize, 10, 400, g_ov.capSize);
        { int cpz = (int)SendMessageW(s->cbOvCapPos, CB_GETCURSEL, 0, 0); if (cpz >= 0 && cpz <= 10) g_ov.capPos = cpz; }
        GetWindowTextW(s->eOvFont, g_ov.font, 64);
        Trim(g_ov.font);
        if (!g_ov.font[0]) cp(g_ov.font, 64, L"Segoe UI");
        g_ov.bold = Chk(s->chOvBold);
        g_ov.size = EdI(s->eOvSize, 20, 600, g_ov.size);
        g_ov.opacity = EdI(s->eOvOp, 5, 100, g_ov.opacity);
        g_ov.outw = EdI(s->eOvOutW, 0, 40, g_ov.outw);
        g_ov.dur = EdI(s->eOvDur, 200, 5000, g_ov.dur);
        GetWindowTextW(s->eOvCol, b, 32); g_ov.col = ParseColor(b, g_ov.col);
        GetWindowTextW(s->eOvOut, b, 32); g_ov.outc = ParseColor(b, g_ov.outc);
        int pp = (int)SendMessageW(s->cbOvPos, CB_GETCURSEL, 0, 0);
        if (pp >= 0 && pp <= 8) g_ov.pos = pp;
    }
    {
        wchar_t b[64];
        int ct = (int)SendMessageW(s->cbContent, CB_GETCURSEL, 0, 0);
        if (ct >= 0 && ct <= 2) g_cfg.content = ct;
        GetWindowTextW(s->eNFont, g_cfg.numFont, 64); Trim(g_cfg.numFont);
        if (!g_cfg.numFont[0]) cp(g_cfg.numFont, 64, L"Segoe UI");
        g_cfg.numBold = Chk(s->chNBold);
        g_cfg.numScale = EdI(s->eNScale, 20, 100, g_cfg.numScale);
        GetWindowTextW(s->eNFg, b, 32);  g_cfg.numFg = ParseColor(b, g_cfg.numFg);
        GetWindowTextW(s->eNFgH, b, 32); g_cfg.numFgH = ParseColor(b, g_cfg.numFgH);
        GetWindowTextW(s->eNBg, b, 32);  g_cfg.numBg = ParseColor(b, g_cfg.numBg);
        GetWindowTextW(s->eNBgH, b, 32); g_cfg.numBgH = ParseColor(b, g_cfg.numBgH);
        g_cfg.trayNum = Chk(s->chTray);
        TDeskStore(s);
        g_cfg.trayByDesk = Chk(s->chTByD);
        for (int i = 0; i < 8; i++) { g_trayBgN[i] = s->tmpBg[i]; g_trayFgN[i] = s->tmpFg[i]; }
        GetWindowTextW(s->eTFont, g_cfg.trayFont, 64); Trim(g_cfg.trayFont);
        if (!g_cfg.trayFont[0]) cp(g_cfg.trayFont, 64, L"Segoe UI");
        g_cfg.trayBold = Chk(s->chTBold);
        GetWindowTextW(s->eTFg, b, 32); g_cfg.trayFg = ParseColor(b, g_cfg.trayFg);
        GetWindowTextW(s->eTBg, b, 32); g_cfg.trayBg = ParseColor(b, g_cfg.trayBg);
    }
    {
        wchar_t b[64];
        g_trayInfo.on = Chk(s->chTip);
        g_trayInfo.delay = EdI(s->eTpDelay, 0, 5000, g_trayInfo.delay);
        GetWindowTextW(s->eTpFont, g_trayInfo.font, 64); Trim(g_trayInfo.font);
        if (!g_trayInfo.font[0]) cp(g_trayInfo.font, 64, L"Segoe UI");
        g_trayInfo.bold = Chk(s->chTpBold);
        g_trayInfo.size = EdI(s->eTpSize, 8, 60, g_trayInfo.size);
        GetWindowTextW(s->eTpFg, b, 32); g_trayInfo.fg = ParseColor(b, g_trayInfo.fg);
        GetWindowTextW(s->eTpBg, b, 32); g_trayInfo.bg = ParseColor(b, g_trayInfo.bg);
        g_trayInfo.bgA = EdI(s->eTpA, 0, 100, g_trayInfo.bgA);
        g_trayInfo.hl = Chk(s->chTpHl);
        GetWindowTextW(s->eTpHl, b, 32); g_trayInfo.hlc = ParseColor(b, g_trayInfo.hlc);
        g_trayInfo.titles = Chk(s->chTpTitles);
        GetWindowTextW(s->eTpHlFg, b, 32); g_trayInfo.hlFg = ParseColor(b, g_trayInfo.hlFg);
        { int nm2 = (int)SendMessageW(s->cbTpName, CB_GETCURSEL, 0, 0); if (nm2 >= 0 && nm2 <= 2) g_trayInfo.nameMode = nm2; }
    }
    { int want = Chk(s->chShell); if (want != (ShellVerbIsOn() != 0)) ShellVerbRegister(want); }
    {
        g_fav.on = Chk(s->chFavOn);
        g_fav.fallback = Chk(s->chFavFb);
        { int pm = (int)SendMessageW(s->cbFavProxy, CB_GETCURSEL, 0, 0); if (pm >= 0 && pm <= 2) g_fav.proxyMode = pm; }
        GetWindowTextW(s->eFavProxy, g_fav.proxy, 260);
        Trim(g_fav.proxy);
        g_fav.timeout = EdI(s->eFavTmo, 1000, 60000, g_fav.timeout);
        FlushIconCache();
    }
    {
        BrKeepDef(s);
        g_nbrMan = s->tmpNBr;
        memcpy(g_brMan, s->tmpBr, sizeof g_brMan);
        cp(g_cfg.bookBrowser, 520, s->tmpDef);
        RebuildBrowsers(0);
    }
    { int mi = (int)SendMessageW(s->cbMid, CB_GETCURSEL, 0, 0); if (mi >= 0 && mi <= 6) g_cfg.midItem = mi; }
    if (Chk(s->chAuto) != AutoGet()) AutoSet(Chk(s->chAuto));
    int dbg = Chk(s->chDebug);
    if (dbg != g_debug) { g_debug = dbg; if (dbg) { DeleteFileW(g_log); LogStartup(); } }
    SaveCfg();
    SaveActs();
    SaveList(L"Exclude", g_excl, g_nexcl);
    SaveList(L"Remote", g_remote, g_nremote);
    SaveSections();
    memcpy(g_bak, g_ent, sizeof g_ent);
    memcpy(g_bakn, g_cnt, sizeof g_cnt);
    FlushIconCache();
    ApplyAll();
    DeskNumChanged();
    TrayUpdate();
    g_lastFg = NULL;
    return 1;
}
static void SetCmd(Dlg *d, int id, int code) {
    SetDlg *s = (SetDlg *)d;
    wchar_t f[MAX_PATH];
    (void)code;
    if (id >= 411 && id <= 419) { if (s->cur < NSEC) { g_cur = s->cur; TreeCmd(d->h, id); } return; }
    if (id >= 360 && id < 360 + MAXMON) { s->mdx[id - 360] = 0; s->mdy[id - 360] = 0; return; }
    switch (id) {
    case 205: {
        wchar_t b[32];
        GetWindowTextW(s->eCol, b, 32);
        CHOOSECOLORW cc;
        memset(&cc, 0, sizeof cc);
        cc.lStructSize = sizeof cc;
        cc.hwndOwner = d->h;
        cc.rgbResult = ParseColor(b, g_cfg.color);
        cc.lpCustColors = g_cust;
        cc.Flags = CC_RGBINIT | CC_FULLOPEN;
        if (ChooseColorW(&cc)) {
            _snwprintf(b, 32, L"%02X%02X%02X", GetRValue(cc.rgbResult), GetGValue(cc.rgbResult), GetBValue(cc.rgbResult));
            b[31] = 0;
            SetWindowTextW(s->eCol, b);
        }
        break;
    }
    case 207:
        if (BrowseOpen(d->h, L"Иконки и картинки\0*.ico;*.exe;*.dll;*.png;*.jpg;*.jpeg;*.gif;*.bmp\0Все файлы\0*.*\0", f, MAX_PATH)) SetWindowTextW(s->eIcon, f);
        break;
    case 209: SetWindowTextW(s->eIcon, L"@app"); break;
    case 385: TrayDupUi(s); break;
    case 380: case 381: case 382: {
        int k = id - 380;
        wchar_t nm[1] = L"";
        if (EditActDlg(AM_ACTION, g_tActTitle[k], nm, s->ta[k].action, s->ta[k].args, &s->ta[k].hide, d->h)) ActTextT(s, k);
        break;
    }
    case 301: case 302: case 303: {
        int k = id - 301;
        wchar_t nm[1] = L"";
        if (EditActDlg(AM_ACTION, g_actTitle[k], nm, s->a[k].action, s->a[k].args, &s->a[k].hide, d->h)) ActText(s, k);
        break;
    }
    case 502: AddExeToEdit(d->h, s->eExcl); break;
    case 504: AddExeToEdit(d->h, s->eRemote); break;
    case 926: PickOvColor(s, d->h, s->eOvCol, g_ov.col); break;
    case 928: PickOvColor(s, d->h, s->eOvOut, g_ov.outc); break;
    case 965: PickOvColor(s, d->h, s->eNFg, g_cfg.numFg); break;
    case 967: PickOvColor(s, d->h, s->eNFgH, g_cfg.numFgH); break;
    case 969: PickOvColor(s, d->h, s->eNBg, g_cfg.numBg); break;
    case 971: PickOvColor(s, d->h, s->eNBgH, g_cfg.numBgH); break;
    case 1025: SetApply(s); FavForceAll(); Balloon(L"Значки закладок", L"Загрузка значков запущена в фоне."); break;
    case 1026: FavClear(); FlushIconCache(); Balloon(L"Значки закладок", L"Кэш значков очищен."); break;
    case 1012: { /* добавить свой браузер */
        wchar_t f[MAX_PATH];
        Browser nb;
        if (s->tmpNBr >= 16) { MessageBoxW(d->h, L"Достигнут предел: 16 своих браузеров.", APPNAME, MB_ICONINFORMATION); break; }
        if (!BrowseOpenAt(d->h, L"Программы (*.exe)\0*.exe\0Все файлы\0*.*\0", NULL, f, MAX_PATH)) break;
        memset(&nb, 0, sizeof nb);
        cp(nb.path, 520, f);
        const wchar_t *bn = wcsrchr(f, L'\\');
        cp(nb.name, 80, bn ? bn + 1 : f);
        wchar_t *dot = wcsrchr(nb.name, L'.');
        if (dot) *dot = 0;
        g_modal = 1;
        int okn = EditBrowserDlg(&nb, d->h);
        g_modal = 0;
        if (!okn) break;
        BrKeepDef(s);
        s->tmpBr[s->tmpNBr++] = nb;
        BrFill(s);
        break;
    }
    case 1016: { /* изменить свой браузер */
        int sel = (int)SendMessageW(s->lbBrMan, LB_GETCURSEL, 0, 0);
        if (sel < 0 || sel >= s->tmpNBr) { MessageBoxW(d->h, L"Выберите браузер в списке «Свои браузеры».", APPNAME, MB_ICONINFORMATION); break; }
        Browser nb = s->tmpBr[sel];
        g_modal = 1;
        int okn = EditBrowserDlg(&nb, d->h);
        g_modal = 0;
        if (!okn) break;
        BrKeepDef(s);
        s->tmpBr[sel] = nb;
        BrFill(s);
        break;
    }
    case 1013: { /* удалить свой браузер */
        int sel = (int)SendMessageW(s->lbBrMan, LB_GETCURSEL, 0, 0);
        if (sel < 0 || sel >= s->tmpNBr) break;
        BrKeepDef(s);
        for (int i = sel; i + 1 < s->tmpNBr; i++) s->tmpBr[i] = s->tmpBr[i + 1];
        s->tmpNBr--;
        BrFill(s);
        break;
    }
    case 1014: BrKeepDef(s); DetectBrowsers(); BrFill(s); break;
    case 1006: PickOvColor(s, d->h, s->eTpHlFg, g_trayInfo.hlFg); break;
    case 996: PickOvColor(s, d->h, s->eTpFg, g_trayInfo.fg); break;
    case 998: PickOvColor(s, d->h, s->eTpBg, g_trayInfo.bg); break;
    case 1002: PickOvColor(s, d->h, s->eTpHl, g_trayInfo.hlc); break;
    case 1004: SetApply(s); ShowTrayTip(1); SetTimer(g_ctl, 14, 4000, NULL); break;
    case 980: if (code == CBN_SELCHANGE) { TDeskStore(s); TDeskShow(s); } break;
    case 982: PickOvColor(s, d->h, s->eTDFg, s->tmpFg[s->tsel]); break;
    case 984: PickOvColor(s, d->h, s->eTDBg, s->tmpBg[s->tsel]); break;
    case 976: PickOvColor(s, d->h, s->eTFg, g_cfg.trayFg); break;
    case 978: PickOvColor(s, d->h, s->eTBg, g_cfg.trayBg); break;
    case 932: SetApply(s); ShowDeskOverlay(2); break;
    case 903: ShellExecuteW(NULL, L"open", L"notepad.exe", g_ini, NULL, SW_SHOWNORMAL); break;
    case 904:
        LoadAll();
        ReloadMonSettings();
        FlushIconCache();
        ApplyAll();
        TrayUpdate();
        s->noRestore = 1;
        MessageBoxW(d->h, L"Настройки перечитаны из файла. Окно настроек будет закрыто; откройте его снова.", APPNAME, MB_ICONINFORMATION);
        d->done = 1;
        break;
    case 905: CopyLog(); break;
    case 907:
        if (BrowseOpen(d->h, L"Программы\0*.exe;*.com;*.bat;*.cmd\0Все файлы\0*.*\0", f, MAX_PATH)) {
            wchar_t q[MAX_PATH + 4];
            if (wcschr(f, L' ')) _snwprintf(q, MAX_PATH + 4, L"\"%ls\"", f); else cp(q, WSZ(q), f);
            q[MAX_PATH + 3] = 0;
            SetWindowTextW(s->eEditor, q);
        }
        break;
    case IDOK:
        if (SetApply(s)) { d->result = 1; d->done = 1; }
        break;
    case 990: { /* запрос из Проводника: открыть раздел и добавить пункт либо изменить существующий */
        if (g_start.sec < 0) break;
        int sec = g_start.sec, ei = g_start.editIdx;
        g_start.sec = -1;
        TabCtrl_SetCurSel(s->tab, sec);
        ShowWindow(s->page[s->cur], SW_HIDE);
        s->cur = sec;
        ShowWindow(s->page[sec], SW_SHOW);
        g_cur = sec;
        if (ei >= 0 && ei < g_n) { TreeView_SelectItem(g_tree, g_hti[ei]); TreeCmd(d->h, 418); }
        else { g_havePreset = 1; g_preset = g_start.preset; TreeView_SelectItem(g_tree, NULL); TreeCmd(d->h, 415); }
        break;
    }
    case 951: SetApply(s); break;
    case IDCANCEL: d->done = 1; break;
    }
}
static LRESULT SetNotify(Dlg *d, NMHDR *nm) {
    SetDlg *s = (SetDlg *)d;
    if (nm->idFrom == 700 && nm->code == TCN_SELCHANGE) {
        int sel = TabCtrl_GetCurSel(s->tab);
        if (sel < 0 || sel >= NTABS) return 0;
        ShowWindow(s->page[s->cur], SW_HIDE);
        s->cur = sel;
        ShowWindow(s->page[sel], SW_SHOW);
        if (sel < NSEC) g_cur = sel;
    } else if (nm->code == NM_DBLCLK && nm->idFrom >= 701 && nm->idFrom < 701 + NSEC) {
        g_cur = (int)nm->idFrom - 701;
        TreeCmd(d->h, 418);
    }
    return 0;
}
static void ShowSettings(void) {
    static int busy = 0;
    static SetDlg s;
    if (busy || g_modal) {
        if (busy && !g_modal && g_setHwnd && g_start.sec >= 0) { SetForegroundWindow(g_setHwnd); PostMessageW(g_setHwnd, WM_COMMAND, 990, 0); }
        return;
    }
    busy = 1;
    memcpy(g_bak, g_ent, sizeof g_ent);
    memcpy(g_bakn, g_cnt, sizeof g_cnt);
    memset(&s, 0, sizeof s);
    POINT pt;
    GetCursorPos(&pt);
    MONITORINFO mi;
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi);
    int cw = 830, ch = 640;
    int maxw = (mi.rcWork.right - mi.rcWork.left) * 96 / g_dpi - 20, maxh = (mi.rcWork.bottom - mi.rcWork.top) * 96 / g_dpi - 70;
    if (cw > maxw) cw = maxw;
    if (ch > maxh) ch = maxh;
    if (ch < 440) ch = 440;
    NewDlg(&s.d, L"CornerBtn — настройки", cw, ch);
    s.d.oncmd = SetCmd;
    s.d.onnotify = SetNotify;
    HWND h = s.d.h;
    RECT cr;
    GetClientRect(h, &cr);
    s.tab = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS | TCS_MULTILINE,
                            S(8), S(8), cr.right - S(16), cr.bottom - S(58), h, (HMENU)700, g_hinst, NULL);
    SendMessageW(s.tab, WM_SETFONT, (WPARAM)g_font, TRUE);
    for (int i = 0; i < NTABS; i++) {
        TCITEMW ti;
        memset(&ti, 0, sizeof ti);
        ti.mask = TCIF_TEXT;
        ti.pszText = (LPWSTR)g_tabName[i];
        TabCtrl_InsertItem(s.tab, i, &ti);
    }
    RECT dr;
    GetClientRect(s.tab, &dr);
    TabCtrl_AdjustRect(s.tab, FALSE, &dr);
    MapWindowPoints(s.tab, h, (POINT *)&dr, 2);
    int pw = dr.right - dr.left, ph = dr.bottom - dr.top;
    int PW = pw * 96 / g_dpi, PH = ph * 96 / g_dpi;
    for (int i = 0; i < NTABS; i++)
        s.page[i] = CreateWindowExW(WS_EX_CONTROLPARENT, L"CBPage", L"", WS_CHILD | WS_CLIPCHILDREN | (i == 0 ? WS_VISIBLE : 0),
                                    dr.left, dr.top, pw, ph, h, NULL, g_hinst, NULL);
    for (int i = 0; i < NSEC; i++) PgTree(&s, i, s.page[i], PW, PH);
    PgApp(&s, s.page[TAB_APP]);
    PgAct(&s, s.page[TAB_ACT], PW);
    PgMon(&s, s.page[TAB_MON]);
    PgPin(&s, s.page[TAB_PIN]);
    PgDesk(&s, s.page[TAB_DESK]);
    PgNum(&s, s.page[TAB_NUM]);
    PgTip(&s, s.page[TAB_TIP]);
    PgBr(&s, s.page[TAB_BR], PW, PH);
    PgFav(&s, s.page[TAB_FAV], PW);
    PgExcl(&s, s.page[TAB_EXCL], PW, PH);
    PgGen(&s, s.page[TAB_GEN]);
    g_cur = 0;
    g_setHwnd = h;
    if (g_start.sec >= 0) PostMessageW(h, WM_COMMAND, 990, 0);
    Btn(h, L"OK", cw - 296, ch - 40, 88, 30, IDOK, 1);
    Btn(h, L"Отмена", cw - 200, ch - 40, 88, 30, IDCANCEL, 0);
    Btn(h, L"Применить", cw - 104, ch - 40, 92, 30, 951, 0);
    int ok = RunModal(&s.d, g_ctl);
    if (!ok && !s.noRestore) {
        memcpy(g_ent, g_bak, sizeof g_ent);
        memcpy(g_cnt, g_bakn, sizeof g_cnt);
    }
    FlushIconCache();
    g_cur = 0;
    g_setHwnd = NULL;
    g_start.sec = -1;
    busy = 0;
}
/* ---------- добавление файла/папки из контекстного меню Проводника ---------- */
static int PathEq(const wchar_t *a, const wchar_t *b) { /* сравнение путей без учёта регистра, кавычек и завершающего «\» */
    wchar_t x[1100], y[1100];
    const wchar_t *src[2] = { a, b };
    wchar_t *dst[2] = { x, y };
    for (int k = 0; k < 2; k++) {
        ExpandEnvironmentStringsW(src[k], dst[k], 1100);
        Trim(dst[k]);
        size_t l = wcslen(dst[k]);
        if (l > 1 && dst[k][0] == L'"' && dst[k][l - 1] == L'"') { dst[k][l - 1] = 0; memmove(dst[k], dst[k] + 1, l * sizeof(wchar_t)); }
        l = wcslen(dst[k]);
        while (l > 3 && dst[k][l - 1] == L'\\') dst[k][--l] = 0;
    }
    return !_wcsicmp(x, y);
}
static void ProcessAdd(const wchar_t *path0) {
    wchar_t path[1100];
    cp(path, 1100, path0);
    Trim(path);
    size_t l = wcslen(path);
    if (l > 1 && path[0] == L'"' && path[l - 1] == L'"') { path[l - 1] = 0; memmove(path, path + 1, l * sizeof(wchar_t)); }
    DWORD at = GetFileAttributesW(path);
    if (at == INVALID_FILE_ATTRIBUTES) { Balloon(L"Добавить в CornerBtn", L"Путь не найден."); return; }
    for (int s = 0; s < NSEC; s++) { /* уже есть — открываем существующий пункт на редактирование */
        if (s == SEC_BOOK) continue;
        for (int i = 0; i < g_cnt[s]; i++)
            if (g_ent[s][i].type == 0 && g_ent[s][i].action[0] && PathEq(g_ent[s][i].action, path)) {
                g_start.sec = s;
                g_start.editIdx = i;
                ShowSettings();
                return;
            }
    }
    int isDir = (at & FILE_ATTRIBUTE_DIRECTORY) != 0;
    const wchar_t *dot = wcsrchr(path, L'.');
    const wchar_t *bn = wcsrchr(path, L'\\');
    int sec = SEC_FILES;
    if (isDir) sec = SEC_FOLDER;
    else if (dot && (!_wcsicmp(dot, L".exe") || !_wcsicmp(dot, L".com") || !_wcsicmp(dot, L".lnk") || !_wcsicmp(dot, L".msi") || !_wcsicmp(dot, L".scr") || !_wcsicmp(dot, L".cpl") || !_wcsicmp(dot, L".msc"))) sec = SEC_PROG;
    else if (IsScriptExt(path)) sec = SEC_SCRIPT;
    Entry e;
    memset(&e, 0, sizeof e);
    cp(e.action, WSZ(e.action), path);
    cp(e.name, WSZ(e.name), bn && bn[1] ? bn + 1 : path); /* название — имя файла или папки */
    if (!isDir) { wchar_t *d2 = wcsrchr(e.name, L'.'); if (d2 && d2 != e.name) *d2 = 0; }
    g_start.sec = sec;
    g_start.editIdx = -1;
    g_start.preset = e;
    ShowSettings();
}

/* ---------- главное меню (кнопка и трей одинаковые) ---------- */
enum { ID_TOGGLE = 100, ID_PIN, ID_CP1, ID_CP2, ID_CP3, ID_CP4, ID_CP5, ID_SETTINGS, ID_EXIT, ID_SEARCH };
/* ---------- поиск по меню: окно с вводом, результаты по мере набора, разделение по разделам ---------- */
typedef struct { int sec, idx, score; wchar_t cat[200]; } SrRes;
static SrRes *g_sr;
static int g_srN, g_srRowH, g_srHdrH;
static HWND g_srWnd, g_srEdit, g_srList;
static WNDPROC g_srEditOld;
static HFONT g_srF, g_srFB, g_srFS;
typedef BOOL (WINAPI *PFN_AlphaBlend)(HDC, int, int, int, int, HDC, int, int, int, int, BLENDFUNCTION);
static PFN_AlphaBlend g_alphaBlend;
static void SrLower(const wchar_t *in, wchar_t *out, int n) {
    int i = 0;
    for (; in[i] && i < n - 1; i++) out[i] = (wchar_t)towlower(in[i]);
    out[i] = 0;
}
static void SrBuild(void) { /* пересчитать результаты под введённый запрос */
    wchar_t q[300], words[8][100];
    int nw = 0;
    GetWindowTextW(g_srEdit, q, 300);
    wchar_t ql[300];
    SrLower(q, ql, 300);
    for (wchar_t *p = ql; *p && nw < 8; ) {
        while (*p == L' ') p++;
        if (!*p) break;
        int k = 0;
        while (p[k] && p[k] != L' ' && k < 99) { words[nw][k] = p[k]; k++; }
        words[nw][k] = 0;
        p += k;
        while (*p && *p != L' ') p++;
        nw++;
    }
    int total = 0;
    for (int s = 0; s < NSEC; s++) total += g_cnt[s];
    free(g_sr);
    g_sr = (SrRes *)calloc((size_t)total + 1, sizeof(SrRes));
    g_srN = 0;
    if (!g_sr) return;
    for (int s = 0; s < NSEC; s++) {
        wchar_t catName[16][128];
        for (int pass = 0; pass < 3; pass++) {
            memset(catName, 0, sizeof catName); /* путь категорий считаем заново в каждом проходе */
            for (int i = 0; i < g_cnt[s]; i++) {
                const Entry *e = &g_ent[s][i];
                int d = e->depth < 0 ? 0 : (e->depth > 15 ? 15 : e->depth);
                if (e->type == 1) { cp(catName[d], 128, e->name); for (int k = d + 1; k < 16; k++) catName[k][0] = 0; continue; }
                if (e->type != 0) continue;
                wchar_t cat[200] = L"";
                for (int k = 0; k < d; k++) {
                    if (!catName[k][0]) continue;
                    if (cat[0]) wcsncat(cat, L" › ", 199 - wcslen(cat));
                    wcsncat(cat, catName[k], 199 - wcslen(cat));
                }
                wchar_t nl[160], hay[1300];
                SrLower(e->name, nl, 160);
                _snwprintf(hay, 1300, L"%ls %ls %ls %ls", e->name, e->note, e->action, cat);
                hay[1299] = 0;
                SrLower(hay, hay, 1300);
                int ok = 1, sc = 2;
                for (int w = 0; w < nw && ok; w++) if (!wcsstr(hay, words[w])) ok = 0;
                if (!ok) continue;
                if (nw) { if (!wcsncmp(nl, words[0], wcslen(words[0]))) sc = 0; else if (wcsstr(nl, words[0])) sc = 1; } else sc = 0;
                if (sc != pass) continue; /* сначала совпадения с начала названия, затем внутри названия, затем по остальным полям */
                g_sr[g_srN].sec = s;
                g_sr[g_srN].idx = i;
                g_sr[g_srN].score = sc;
                cp(g_sr[g_srN].cat, 200, cat);
                g_srN++;
            }
        }
    }
}
static void SrLayout(void) { /* высота окна по числу результатов */
    RECT wr;
    int h = 0;
    LRESULT n = SendMessageW(g_srList, LB_GETCOUNT, 0, 0);
    for (int i = 0; i < n; i++) h += (LONG_PTR)SendMessageW(g_srList, LB_GETITEMDATA, (WPARAM)i, 0) < 0 ? g_srHdrH : g_srRowH;
    POINT pt;
    GetCursorPos(&pt);
    MONITORINFO mi;
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi);
    int maxH = (mi.rcWork.bottom - mi.rcWork.top) * 70 / 100 - S(56);
    if (h > maxH) h = maxH;
    if (h < S(40)) h = S(40);
    GetWindowRect(g_srWnd, &wr);
    int W = wr.right - wr.left, editH = S(36);
    SetWindowPos(g_srEdit, NULL, S(8), S(8), W - S(18), editH - S(10), SWP_NOZORDER);
    SetWindowPos(g_srList, NULL, 0, editH, W - 2, h, SWP_NOZORDER);
    SetWindowPos(g_srWnd, NULL, wr.left, wr.top, W, editH + h + 2, SWP_NOZORDER | SWP_NOACTIVATE);
}
static void SrFill(void) {
    SrBuild();
    SendMessageW(g_srList, WM_SETREDRAW, FALSE, 0);
    SendMessageW(g_srList, LB_RESETCONTENT, 0, 0);
    for (int s = 0; s < NSEC; s++) {
        int has = 0;
        for (int i = 0; i < g_srN; i++) if (g_sr[i].sec == s) has++;
        if (!has) continue;
        SendMessageW(g_srList, LB_ADDSTRING, 0, (LPARAM)(-(s + 1)));
        for (int i = 0; i < g_srN; i++) if (g_sr[i].sec == s) SendMessageW(g_srList, LB_ADDSTRING, 0, (LPARAM)i);
    }
    LRESULT n = SendMessageW(g_srList, LB_GETCOUNT, 0, 0);
    for (int i = 0; i < n; i++) if ((LONG_PTR)SendMessageW(g_srList, LB_GETITEMDATA, (WPARAM)i, 0) >= 0) { SendMessageW(g_srList, LB_SETCURSEL, (WPARAM)i, 0); break; }
    SendMessageW(g_srList, WM_SETREDRAW, TRUE, 0);
    SrLayout();
    InvalidateRect(g_srList, NULL, TRUE);
}
static void SrMove(int d) { /* перейти к следующему результату (заголовки пропускаем) */
    int n = (int)SendMessageW(g_srList, LB_GETCOUNT, 0, 0), cur = (int)SendMessageW(g_srList, LB_GETCURSEL, 0, 0);
    int i = cur;
    for (int k = 0; k < n; k++) {
        i += d;
        if (i < 0 || i >= n) return;
        if ((LONG_PTR)SendMessageW(g_srList, LB_GETITEMDATA, (WPARAM)i, 0) >= 0) { SendMessageW(g_srList, LB_SETCURSEL, (WPARAM)i, 0); return; }
    }
}
static int SrCurRes(void) {
    int cur = (int)SendMessageW(g_srList, LB_GETCURSEL, 0, 0);
    if (cur < 0) return -1;
    LONG_PTR v = (LONG_PTR)SendMessageW(g_srList, LB_GETITEMDATA, (WPARAM)cur, 0);
    return v >= 0 && v < g_srN ? (int)v : -1;
}
static void SrRun(int r) {
    if (r < 0 || r >= g_srN) return;
    int sec = g_sr[r].sec, idx = g_sr[r].idx;
    DestroyWindow(g_srWnd);
    if (idx < g_cnt[sec]) RunEntry(sec, idx, NULL);
}
static LRESULT CALLBACK SrEditProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN) {
        if (w == VK_DOWN) { SrMove(1); return 0; }
        if (w == VK_UP) { SrMove(-1); return 0; }
        if (w == VK_NEXT) { for (int i = 0; i < 8; i++) SrMove(1); return 0; }
        if (w == VK_PRIOR) { for (int i = 0; i < 8; i++) SrMove(-1); return 0; }
        if (w == VK_RETURN) { SrRun(SrCurRes()); return 0; }
        if (w == VK_ESCAPE) { DestroyWindow(g_srWnd); return 0; }
    }
    if (m == WM_CHAR && (w == VK_RETURN || w == VK_ESCAPE)) return 0;
    return CallWindowProcW(g_srEditOld, h, m, w, l);
}
static void SrDrawItem(const DRAWITEMSTRUCT *di) {
    HDC dc = di->hDC;
    RECT rc = di->rcItem;
    LONG_PTR v = (LONG_PTR)di->itemData;
    static const wchar_t *const titles[NSEC] = { L"Программы", L"Скрипты и команды", L"Папки", L"Файлы", L"Закладки" };
    if (v < 0) { /* заголовок раздела */
        int s = (int)(-v - 1), cnt = 0;
        for (int i = 0; i < g_srN; i++) if (g_sr[i].sec == s) cnt++;
        FillRect(dc, &rc, GetSysColorBrush(COLOR_BTNFACE));
        wchar_t t[120];
        _snwprintf(t, 120, L"%ls  (%d)", titles[s], cnt);
        t[119] = 0;
        HFONT of = (HFONT)SelectObject(dc, g_srFB);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
        RECT tr = { rc.left + S(10), rc.top, rc.right - S(6), rc.bottom };
        DrawTextW(dc, t, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, of);
        return;
    }
    if (v >= g_srN) return;
    const SrRes *r = &g_sr[v];
    const Entry *e = &g_ent[r->sec][r->idx];
    int sel = (di->itemState & ODS_SELECTED) != 0;
    FillRect(dc, &rc, GetSysColorBrush(sel ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    HBITMAP bm = EntryBmp(e, r->sec);
    if (bm) {
        if (!g_alphaBlend) { HMODULE m = LoadLibraryW(L"msimg32.dll"); if (m) g_alphaBlend = (PFN_AlphaBlend)(void *)GetProcAddress(m, "AlphaBlend"); }
        BITMAP bmi;
        GetObject(bm, sizeof bmi, &bmi);
        HDC mdc = CreateCompatibleDC(dc);
        HBITMAP ob = (HBITMAP)SelectObject(mdc, bm);
        BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        int iy = rc.top + (rc.bottom - rc.top - bmi.bmHeight) / 2;
        if (g_alphaBlend && bmi.bmBitsPixel == 32) g_alphaBlend(dc, rc.left + S(14), iy, bmi.bmWidth, bmi.bmHeight, mdc, 0, 0, bmi.bmWidth, bmi.bmHeight, bf);
        else BitBlt(dc, rc.left + S(14), iy, bmi.bmWidth, bmi.bmHeight, mdc, 0, 0, SRCCOPY);
        SelectObject(mdc, ob);
        DeleteDC(mdc);
    }
    SetBkMode(dc, TRANSPARENT);
    int x = rc.left + S(40), half = (rc.bottom - rc.top) / 2;
    HFONT of = (HFONT)SelectObject(dc, g_srF);
    SetTextColor(dc, GetSysColor(sel ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    RECT t1 = { x, rc.top + S(3), rc.right - S(8), rc.top + half };
    DrawTextW(dc, e->name, -1, &t1, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(dc, g_srFS);
    SetTextColor(dc, sel ? GetSysColor(COLOR_HIGHLIGHTTEXT) : GetSysColor(COLOR_GRAYTEXT));
    wchar_t sub[700];
    if (r->cat[0]) _snwprintf(sub, 700, L"%ls   •   %ls", r->cat, e->action); else cp(sub, 700, e->action);
    sub[699] = 0;
    RECT t2 = { x, rc.top + half, rc.right - S(8), rc.bottom - S(3) };
    DrawTextW(dc, sub, -1, &t2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(dc, of);
}
static LRESULT CALLBACK SrProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE: {
        NONCLIENTMETRICSW ncm;
        memset(&ncm, 0, sizeof ncm);
        ncm.cbSize = sizeof ncm;
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
        LOGFONTW lf = ncm.lfMenuFont;
        lf.lfHeight = lf.lfHeight * 12 / 10;
        g_srF = CreateFontIndirectW(&lf);
        lf.lfWeight = FW_BOLD;
        g_srFB = CreateFontIndirectW(&lf);
        lf = ncm.lfMenuFont;
        lf.lfHeight = lf.lfHeight * 9 / 10;
        g_srFS = CreateFontIndirectW(&lf);
        HDC dc = GetDC(h);
        TEXTMETRICW t1, t2, t3;
        HFONT of = (HFONT)SelectObject(dc, g_srF); GetTextMetricsW(dc, &t1);
        SelectObject(dc, g_srFS); GetTextMetricsW(dc, &t2);
        SelectObject(dc, g_srFB); GetTextMetricsW(dc, &t3);
        SelectObject(dc, of);
        ReleaseDC(h, dc);
        g_srRowH = t1.tmHeight + t2.tmHeight + S(12);
        g_srHdrH = t3.tmHeight + S(8);
        g_srEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, h, (HMENU)(INT_PTR)901, g_hinst, NULL);
        g_srList = CreateWindowExW(0, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_OWNERDRAWVARIABLE | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 0, 0, 10, 10, h, (HMENU)(INT_PTR)902, g_hinst, NULL);
        SendMessageW(g_srEdit, WM_SETFONT, (WPARAM)g_srF, TRUE);
        SendMessageW(g_srEdit, EM_SETCUEBANNER, TRUE, (LPARAM)L"Поиск по меню: название, путь, адрес, категория…");
        g_srEditOld = (WNDPROC)SetWindowLongPtrW(g_srEdit, GWLP_WNDPROC, (LONG_PTR)SrEditProc);
        return 0;
    }
    case WM_MEASUREITEM: {
        MEASUREITEMSTRUCT *mi = (MEASUREITEMSTRUCT *)l;
        if (mi->CtlID == 902) { mi->itemHeight = (LONG_PTR)mi->itemData < 0 ? (UINT)g_srHdrH : (UINT)g_srRowH; return TRUE; }
        break;
    }
    case WM_DRAWITEM:
        if (((DRAWITEMSTRUCT *)l)->CtlID == 902) { SrDrawItem((DRAWITEMSTRUCT *)l); return TRUE; }
        break;
    case WM_COMMAND:
        if (LOWORD(w) == 901 && HIWORD(w) == EN_CHANGE) { SrFill(); return 0; }
        if (LOWORD(w) == 902 && HIWORD(w) == LBN_SELCHANGE) { SrRun(SrCurRes()); return 0; } /* клик по результату запускает его */
        break;
    case WM_ACTIVATE:
        if (LOWORD(w) == WA_INACTIVE) DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        DeleteObject(g_srF); DeleteObject(g_srFB); DeleteObject(g_srFS);
        g_srF = g_srFB = g_srFS = NULL;
        free(g_sr);
        g_sr = NULL;
        g_srN = 0;
        g_srWnd = g_srEdit = g_srList = NULL;
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void ShowSearch(void) {
    if (g_srWnd) { SetForegroundWindow(g_srWnd); SetFocus(g_srEdit); return; }
    POINT pt;
    GetCursorPos(&pt);
    MONITORINFO mi;
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi);
    int W = S(680), mw = mi.rcWork.right - mi.rcWork.left;
    if (W > mw - 20) W = mw - 20;
    int x = (mi.rcWork.left + mi.rcWork.right - W) / 2, y = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top) / 8;
    g_srWnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"CBSearch", L"Поиск по меню", WS_POPUP | WS_BORDER | WS_CLIPCHILDREN, x, y, W, S(200), NULL, NULL, g_hinst, NULL);
    if (!g_srWnd) return;
    SrFill();
    ShowWindow(g_srWnd, SW_SHOW);
    SetForegroundWindow(g_srWnd);
    SetFocus(g_srEdit);
}
static void ParseHotkey(const wchar_t *s, UINT *mods, UINT *vk) { /* "Ctrl+Alt+F", "Win+Space", "Ctrl+F2" */
    wchar_t t[80];
    *mods = 0;
    *vk = 0;
    cp(t, 80, s);
    _wcsupr(t);
    wchar_t *p = t;
    while (*p) {
        while (*p == L'+' || *p == L' ') p++;
        if (!*p) break;
        wchar_t *tok = p;
        while (*p && *p != L'+' && *p != L' ') p++;
        if (*p) *p++ = 0; /* разбор без wcstok: у разных версий MinGW у него разные параметры */
        if (!wcscmp(tok, L"CTRL") || !wcscmp(tok, L"CONTROL")) *mods |= MOD_CONTROL;
        else if (!wcscmp(tok, L"ALT")) *mods |= MOD_ALT;
        else if (!wcscmp(tok, L"SHIFT")) *mods |= MOD_SHIFT;
        else if (!wcscmp(tok, L"WIN")) *mods |= MOD_WIN;
        else if (!wcscmp(tok, L"SPACE")) *vk = VK_SPACE;
        else if (tok[0] == L'F' && tok[1] >= L'1' && tok[1] <= L'9') *vk = (UINT)(VK_F1 + _wtoi(tok + 1) - 1);
        else if (wcslen(tok) == 1) *vk = (UINT)tok[0];
    }
}

static HWND g_lastActive; /* последнее активное окно (не наше и не оболочка) */

static int BuildSub(HMENU m, int *i, int depth) {
    int count = 0, sec = g_cur;
    while (*i < g_n && g_e[*i].depth >= depth) {
        Entry *e = &g_e[*i];
        if (e->depth > depth) { (*i)++; continue; }
        if (e->type == 2) { AppendMenuW(m, MF_SEPARATOR, 0, NULL); (*i)++; count++; }
        else if (e->type == 1) {
            HMENU sub = CreatePopupMenu();
            (*i)++;
            int c = BuildSub(sub, i, depth + 1);
            if (!c) AppendMenuW(sub, MF_GRAYED | MF_STRING, 0, L"(пусто)");
            AppendMenuW(m, MF_POPUP | MF_STRING, (UINT_PTR)sub, e->name);
            SetItemBmp(m, GetMenuItemCount(m) - 1, EntryBmp(e, sec));
            count++;
        } else {
            AppendMenuW(m, MF_STRING, (UINT_PTR)(ID_ENT0 + sec * MAXE + *i), e->name);
            SetItemBmp(m, GetMenuItemCount(m) - 1, EntryBmp(e, sec));
            (*i)++;
            count++;
        }
    }
    return count;
}
static HMENU BuildSection(int s) {
    HMENU m = CreatePopupMenu();
    int keep = g_cur, i = 0;
    g_cur = s;
    int c = BuildSub(m, &i, 0);
    g_cur = keep;
    if (!c) AppendMenuW(m, MF_GRAYED | MF_STRING, 0, L"(пусто — добавьте в «Настройки»)");
    return m;
}
static HMENU BuildMainMenu(void) {
    if (g_favDirty) { FlushIconCache(); g_favDirty = 0; }
    static const wchar_t *const titles[NSEC] = { L"Программы", L"Скрипты и команды", L"Папки", L"Файлы", L"Закладки" };
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, ID_SEARCH, L"Поиск…");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    for (int s = 0; s < NSEC; s++) AppendMenuW(m, MF_POPUP | MF_STRING, (UINT_PTR)BuildSection(s), titles[s]);
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING | (g_cfg.show ? MF_CHECKED : 0), ID_TOGGLE, ShowLabel());
    int pinned = 0;
    if (g_prevFg && IsWindow(g_prevFg) && !BadClass(g_prevFg)) pinned = IsPinned(GetAncestor(g_prevFg, GA_ROOT));
    AppendMenuW(m, MF_STRING, ID_PIN, pinned ? L"Открепить активное окно" : L"Закрепить активное окно");
    {
        UINT gr = (g_prevFg && IsWindow(g_prevFg) && !BadClass(g_prevFg) && !IsOurs(g_prevFg)) ? 0 : MF_GRAYED;
        HMENU cm = CreatePopupMenu();
        AppendMenuW(cm, MF_STRING | gr, ID_CP1, L"Заголовок активного окна");
        AppendMenuW(cm, MF_STRING | gr, ID_CP2, L"Имя exe активного окна");
        AppendMenuW(cm, MF_STRING | gr, ID_CP3, L"Имя exe активного окна с аргументами");
        AppendMenuW(cm, MF_STRING | gr, ID_CP4, L"Полный путь к exe активного окна");
        AppendMenuW(cm, MF_SEPARATOR, 0, NULL);
        AppendMenuW(cm, MF_STRING | gr, ID_CP5, L"Открыть в проводнике расположение exe активного окна");
        AppendMenuW(m, MF_POPUP, (UINT_PTR)cm, L"Скопировать");
    }
    AppendMenuW(m, MF_STRING, ID_SETTINGS, L"Настройки…");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_GRAYED | MF_STRING, 0, L"CornerBtn версия " APPVER);
    AppendMenuW(m, MF_STRING, ID_EXIT, L"Выход");
    return m;
}
static void HandleCmd(int cmd, MonBtn *b) {
    if (cmd >= ID_ENT0 && cmd < ID_ENT0 + NSEC * MAXE) {
        int sec = (cmd - ID_ENT0) / MAXE, idx = (cmd - ID_ENT0) % MAXE;
        if (idx < g_cnt[sec]) RunEntry(sec, idx, b);
        return;
    }
    switch (cmd) {
    case ID_TOGGLE: ToggleShow(); break;
    case ID_PIN: PinToggle(g_prevFg); break;
    case ID_CP1: case ID_CP2: case ID_CP3: case ID_CP4: case ID_CP5: CopyInfo(cmd - ID_CP1 + 1); break;
    case ID_SEARCH: ShowSearch(); break;
    case ID_SETTINGS: ShowSettings(); break;
    case ID_EXIT: DestroyWindow(g_ctl); break;
    }
}
/* ---------- правая кнопка на пункте меню: свои действия ---------- */
enum { CX_SHELL = 3001, CX_REVEAL, CX_COPYPATH, CX_COPYFILE, CX_PROPS, CX_EDIT, CX_RENAME, CX_OPEN, CX_ADMIN, CX_COPYNAME, CX_COPYCMD, CX_BR0 = 3100 };
static IContextMenu2 *g_cm2;
static IContextMenu3 *g_cm3;
static HHOOK g_mhook;
static int g_ctxSec = -1, g_ctxIdx = -1;
static POINT g_ctxPt;

static int EntryTarget(const Entry *e, wchar_t *out, int n, int *exists) { /* путь к файлу/папке пункта (0 — это не файл) */
    wchar_t p[1100], full[1100];
    if (e->type != 0 || !e->action[0] || e->action[0] == L'@') return 0;
    ExpandEnvironmentStringsW(e->action, p, 1100);
    Trim(p);
    size_t l = wcslen(p);
    if (l > 1 && p[0] == L'"' && p[l - 1] == L'"') { p[l - 1] = 0; memmove(p, p + 1, l * sizeof(wchar_t)); }
    if (wcsstr(p, L"://") || !_wcsnicmp(p, L"mailto:", 7)) return 0;
    cp(full, WSZ(full), p);
    if (!wcschr(p, L'\\') && !wcschr(p, L':')) { /* просто имя программы: ищем в PATH */
        if (!SearchPathW(NULL, p, NULL, 1100, full, NULL) && !SearchPathW(NULL, p, L".exe", 1100, full, NULL)) { *exists = 0; cp(out, (size_t)n, p); return 1; }
    }
    cp(out, (size_t)n, full);
    *exists = GetFileAttributesW(full) != INVALID_FILE_ATTRIBUTES;
    return 1;
}
static void RevealPath(const wchar_t *path) { /* открыть папку в проводнике с выделением файла */
    PIDLIST_ABSOLUTE pidl = NULL;
    if (SUCCEEDED(SHParseDisplayName(path, NULL, &pidl, 0, NULL)) && pidl) {
        SHOpenFolderAndSelectItems(pidl, 0, NULL, 0);
        CoTaskMemFree(pidl);
    } else {
        wchar_t a[MAX_PATH * 2 + 16];
        _snwprintf(a, MAX_PATH * 2 + 16, L"/select,\"%ls\"", path);
        a[MAX_PATH * 2 + 15] = 0;
        ShellExecuteW(NULL, L"open", L"explorer.exe", a, NULL, SW_SHOWNORMAL);
    }
}
static int CopyFileToClipboard(const wchar_t *path) { /* как Ctrl+C на файле в проводнике */
    size_t n = wcslen(path) + 1, bytes = sizeof(DROPFILES) + (n + 1) * sizeof(wchar_t);
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes);
    HGLOBAL ge = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
    if (!g || !ge) { if (g) GlobalFree(g); if (ge) GlobalFree(ge); return 0; }
    DROPFILES *df = (DROPFILES *)GlobalLock(g);
    df->pFiles = sizeof(DROPFILES);
    df->fWide = TRUE;
    memcpy((BYTE *)df + sizeof(DROPFILES), path, n * sizeof(wchar_t));
    GlobalUnlock(g);
    *(DWORD *)GlobalLock(ge) = DROPEFFECT_COPY;
    GlobalUnlock(ge);
    if (!OpenClipboard(g_ctl)) { GlobalFree(g); GlobalFree(ge); return 0; }
    EmptyClipboard();
    SetClipboardData(CF_HDROP, g);
    SetClipboardData(RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT), ge);
    CloseClipboard();
    return 1;
}
static void ShowProps(const wchar_t *path) {
    SHELLEXECUTEINFOW sei;
    memset(&sei, 0, sizeof sei);
    sei.cbSize = sizeof sei;
    sei.fMask = SEE_MASK_INVOKEIDLIST;
    sei.hwnd = g_ctl;
    sei.lpVerb = L"properties";
    sei.lpFile = path;
    sei.nShow = SW_SHOW;
    ShellExecuteExW(&sei);
}
static void ShellContextMenu(const wchar_t *path, POINT pt) { /* обычное контекстное меню проводника */
    PIDLIST_ABSOLUTE pidl = NULL;
    IShellFolder *sf = NULL;
    PCUITEMID_CHILD child = NULL;
    if (FAILED(SHParseDisplayName(path, NULL, &pidl, 0, NULL)) || !pidl) return;
    if (SUCCEEDED(SHBindToParent(pidl, &IID_IShellFolder, (void **)&sf, &child)) && sf) {
        IContextMenu *cm = NULL;
        if (SUCCEEDED(sf->lpVtbl->GetUIObjectOf(sf, g_ctl, 1, &child, &IID_IContextMenu, NULL, (void **)&cm)) && cm) {
            HMENU hm = CreatePopupMenu();
            UINT fl = CMF_NORMAL | CMF_CANRENAME | ((GetKeyState(VK_SHIFT) < 0) ? CMF_EXTENDEDVERBS : 0);
            if (SUCCEEDED(cm->lpVtbl->QueryContextMenu(cm, hm, 0, 1, 0x7FFF, fl))) {
                cm->lpVtbl->QueryInterface(cm, &IID_IContextMenu3, (void **)&g_cm3);
                cm->lpVtbl->QueryInterface(cm, &IID_IContextMenu2, (void **)&g_cm2);
                g_inMenu = 1;
                SetForegroundWindow(g_ctl);
                int cmd = (int)TrackPopupMenu(hm, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, g_ctl, NULL);
                PostMessageW(g_ctl, WM_NULL, 0, 0);
                g_inMenu = 0;
                if (g_cm3) { g_cm3->lpVtbl->Release(g_cm3); g_cm3 = NULL; }
                if (g_cm2) { g_cm2->lpVtbl->Release(g_cm2); g_cm2 = NULL; }
                if (cmd > 0) {
                    CMINVOKECOMMANDINFOEX ci;
                    memset(&ci, 0, sizeof ci);
                    ci.cbSize = sizeof ci;
                    ci.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE;
                    ci.hwnd = g_ctl;
                    ci.lpVerb = MAKEINTRESOURCEA(cmd - 1);
                    ci.lpVerbW = MAKEINTRESOURCEW(cmd - 1);
                    ci.nShow = SW_SHOWNORMAL;
                    ci.ptInvoke = pt;
                    cm->lpVtbl->InvokeCommand(cm, (CMINVOKECOMMANDINFO *)&ci);
                }
            }
            DestroyMenu(hm);
            cm->lpVtbl->Release(cm);
        }
        sf->lpVtbl->Release(sf);
    }
    CoTaskMemFree(pidl);
}
static int g_pendCmd; /* команда контекстного меню, выбранная при открытом основном меню */
static int EntryIsCommand(int sec, int exists) { return sec == SEC_SCRIPT && !exists; } /* в «Скриптах и командах» это не файл, а команда */
#define CP_MAX 24
typedef struct { int id; wchar_t text[96]; UINT flags; } CtxItem; /* flags: 0, MF_GRAYED или MF_SEPARATOR */
static void CtxAdd(CtxItem *it, int *n, int id, const wchar_t *t, UINT fl) {
    if (*n >= CP_MAX) return;
    if ((fl & MF_SEPARATOR) && (*n == 0 || (it[*n - 1].flags & MF_SEPARATOR))) return; /* без пустых и двойных разделителей */
    it[*n].id = id;
    cp(it[*n].text, 96, t ? t : L"");
    it[*n].flags = fl;
    (*n)++;
}
static void RenameEntry(Entry *e) { /* переименовать пункт меню (сам файл не трогаем) */
    wchar_t nm[128];
    cp(nm, 128, e->name);
    g_modal = 1;
    int okr = EditActDlg(AM_FOLDER, L"Переименовать пункт меню", nm, NULL, NULL, NULL, NULL);
    g_modal = 0;
    if (okr && nm[0]) { cp(e->name, 128, nm); SaveAll(); }
}
static int EntryCtxList(int sec, int idx, CtxItem *it) { /* набор пунктов зависит от раздела; возвращает число пунктов */
    int exists = 0, n = 0;
    wchar_t path[1100];
    if (sec < 0 || sec >= NSEC || idx < 0 || idx >= g_cnt[sec]) return 0;
    if (sec == SEC_BOOK) { /* закладка: открыть в выбранном браузере, скопировать адрес */
        CtxAdd(it, &n, CX_OPEN, L"Открыть", 0);
        if (g_nbr) {
            CtxAdd(it, &n, 0, NULL, MF_SEPARATOR);
            for (int i = 0; i < g_nbr && i < 12; i++) {
                wchar_t t[120];
                _snwprintf(t, 120, L"Открыть в: %ls", g_br[i].name);
                t[119] = 0;
                CtxAdd(it, &n, CX_BR0 + i, t, 0);
            }
        }
        CtxAdd(it, &n, 0, NULL, MF_SEPARATOR);
        CtxAdd(it, &n, CX_COPYPATH, L"Скопировать адрес", 0);
        CtxAdd(it, &n, 0, NULL, MF_SEPARATOR);
        CtxAdd(it, &n, CX_RENAME, L"Переименовать пункт меню", 0);
        return n;
    }
    Entry *e = &g_ent[sec][idx];
    if (!EntryTarget(e, path, 1100, &exists)) return 0;
    int isDir = exists && IsDirPath(path);
    int cmdMode = EntryIsCommand(sec, exists);
    int editable = exists && !isDir && (sec == SEC_SCRIPT || sec == SEC_FILES || IsScriptExt(path));
    UINT gr = exists ? 0 : MF_GRAYED;
    CtxAdd(it, &n, CX_OPEN, sec == SEC_FOLDER ? L"Открыть папку" : (sec == SEC_FILES ? L"Открыть" : L"Запустить"), 0);
    if (sec == SEC_PROG || sec == SEC_SCRIPT) CtxAdd(it, &n, CX_ADMIN, L"Запустить от имени администратора", cmdMode ? 0 : gr);
    CtxAdd(it, &n, 0, NULL, MF_SEPARATOR);
    if (!cmdMode) {
        CtxAdd(it, &n, CX_SHELL, L"Контекстное меню Explorer", gr);
        CtxAdd(it, &n, CX_REVEAL, sec == SEC_FOLDER ? L"Показать папку в проводнике" : (sec == SEC_PROG ? L"Показать программу в папке" : (sec == SEC_SCRIPT ? L"Показать скрипт в папке" : L"Показать файл в папке")), gr);
        CtxAdd(it, &n, 0, NULL, MF_SEPARATOR);
        CtxAdd(it, &n, CX_COPYPATH, (sec == SEC_PROG || sec == SEC_SCRIPT) ? L"Скопировать полный путь (с аргументами)" : L"Скопировать полный путь", 0);
        CtxAdd(it, &n, CX_COPYNAME, sec == SEC_FOLDER ? L"Скопировать имя папки" : (sec == SEC_PROG ? L"Скопировать имя программы" : (sec == SEC_SCRIPT ? L"Скопировать имя скрипта" : L"Скопировать имя файла")), 0);
        CtxAdd(it, &n, CX_COPYFILE, sec == SEC_FOLDER ? L"Скопировать папку в буфер" : (sec == SEC_PROG ? L"Скопировать программу в буфер" : (sec == SEC_SCRIPT ? L"Скопировать скрипт в буфер" : L"Скопировать файл в буфер")), gr);
    } else CtxAdd(it, &n, CX_COPYCMD, L"Скопировать команду", 0);
    CtxAdd(it, &n, 0, NULL, MF_SEPARATOR);
    if (editable) CtxAdd(it, &n, CX_EDIT, g_cfg.editor[0] ? L"Открыть в текстовом редакторе" : L"Открыть в блокноте", 0);
    if (!cmdMode) CtxAdd(it, &n, CX_PROPS, L"Свойства", gr);
    CtxAdd(it, &n, 0, NULL, MF_SEPARATOR);
    CtxAdd(it, &n, CX_RENAME, L"Переименовать пункт меню", 0);
    return n;
}
static int EntryCtxChoose(int sec, int idx, POINT pt) { /* системное меню (когда основное меню уже закрыто) */
    CtxItem it[CP_MAX];
    int n = EntryCtxList(sec, idx, it);
    if (!n) return 0;
    HMENU m = CreatePopupMenu();
    for (int i = 0; i < n; i++) {
        if (it[i].flags & MF_SEPARATOR) AppendMenuW(m, MF_SEPARATOR, 0, NULL);
        else AppendMenuW(m, MF_STRING | it[i].flags, (UINT_PTR)it[i].id, it[i].text);
    }
    g_inMenu = 1;
    SetForegroundWindow(g_ctl);
    int cmd = (int)TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, g_ctl, NULL);
    PostMessageW(g_ctl, WM_NULL, 0, 0);
    g_inMenu = 0;
    DestroyMenu(m);
    return cmd;
}
/* ---- собственное контекстное меню поверх открытого системного меню ----
   Windows не разрешает второе системное меню в этом потоке (ошибка 1446), поэтому рисуем своё окно,
   а мышь и клавиши забираем из перехватчика меню (WH_MSGFILTER). Основное меню остаётся открытым. */
static struct { HWND h; int n, hot, open, eatUp, sec, idx; CtxItem it[CP_MAX]; int y[CP_MAX], hgt[CP_MAX]; int W, H; RECT rc; POINT pt; HFONT font; } g_cp;
static void CpRepaint(void) { if (g_cp.h) { InvalidateRect(g_cp.h, NULL, FALSE); UpdateWindow(g_cp.h); } }
static void CpClose(void) {
    if (g_cp.h && g_cp.open) ShowWindow(g_cp.h, SW_HIDE);
    g_cp.open = 0;
    if (g_cp.font) { DeleteObject(g_cp.font); g_cp.font = NULL; }
}
static LRESULT CALLBACK CpProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC pdc = BeginPaint(h, &ps);
        HDC dc = CreateCompatibleDC(pdc);
        HBITMAP bmp = CreateCompatibleBitmap(pdc, g_cp.W, g_cp.H);
        HBITMAP ob = (HBITMAP)SelectObject(dc, bmp);
        RECT rc = { 0, 0, g_cp.W, g_cp.H };
        FillRect(dc, &rc, GetSysColorBrush(COLOR_MENU));
        FrameRect(dc, &rc, GetSysColorBrush(COLOR_3DSHADOW));
        HFONT of = g_cp.font ? (HFONT)SelectObject(dc, g_cp.font) : NULL;
        SetBkMode(dc, TRANSPARENT);
        for (int i = 0; i < g_cp.n; i++) {
            RECT ir = { 2, g_cp.y[i], g_cp.W - 2, g_cp.y[i] + g_cp.hgt[i] };
            if (g_cp.it[i].flags & MF_SEPARATOR) {
                HPEN pen = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_3DSHADOW));
                HPEN op = (HPEN)SelectObject(dc, pen);
                MoveToEx(dc, S(8), (ir.top + ir.bottom) / 2, NULL);
                LineTo(dc, g_cp.W - S(8), (ir.top + ir.bottom) / 2);
                SelectObject(dc, op);
                DeleteObject(pen);
                continue;
            }
            int dis = (g_cp.it[i].flags & MF_GRAYED) != 0, hot = i == g_cp.hot && !dis;
            if (hot) FillRect(dc, &ir, GetSysColorBrush(COLOR_HIGHLIGHT));
            SetTextColor(dc, dis ? GetSysColor(COLOR_GRAYTEXT) : (hot ? GetSysColor(COLOR_HIGHLIGHTTEXT) : GetSysColor(COLOR_MENUTEXT)));
            RECT tr = { ir.left + S(18), ir.top, ir.right - S(10), ir.bottom };
            DrawTextW(dc, g_cp.it[i].text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        }
        if (of) SelectObject(dc, of);
        BitBlt(pdc, 0, 0, g_cp.W, g_cp.H, dc, 0, 0, SRCCOPY);
        SelectObject(dc, ob);
        DeleteObject(bmp);
        DeleteDC(dc);
        EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}
static void CpShow(int sec, int idx, POINT pt, const CtxItem *it, int n) {
    NONCLIENTMETRICSW ncm;
    memset(&ncm, 0, sizeof ncm);
    ncm.cbSize = sizeof ncm;
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
    if (g_cp.font) DeleteObject(g_cp.font);
    g_cp.font = CreateFontIndirectW(&ncm.lfMenuFont);
    g_cp.n = n;
    g_cp.sec = sec;
    g_cp.idx = idx;
    g_cp.pt = pt;
    g_cp.hot = -1;
    memcpy(g_cp.it, it, sizeof(CtxItem) * (size_t)n);
    HDC dc = GetDC(NULL);
    HFONT of = (HFONT)SelectObject(dc, g_cp.font);
    TEXTMETRICW tm;
    GetTextMetricsW(dc, &tm);
    int maxw = 0, y = 2;
    for (int i = 0; i < n; i++) {
        if (it[i].flags & MF_SEPARATOR) g_cp.hgt[i] = S(9);
        else {
            SIZE sz;
            GetTextExtentPoint32W(dc, it[i].text, (int)wcslen(it[i].text), &sz);
            if (sz.cx > maxw) maxw = sz.cx;
            g_cp.hgt[i] = tm.tmHeight + S(10);
        }
        g_cp.y[i] = y;
        y += g_cp.hgt[i];
    }
    SelectObject(dc, of);
    ReleaseDC(NULL, dc);
    g_cp.W = maxw + S(18) + S(10) + 4;
    g_cp.H = y + 2;
    MONITORINFO mi;
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi);
    int x = pt.x, yy = pt.y;
    if (x + g_cp.W > mi.rcWork.right) x = mi.rcWork.right - g_cp.W;
    if (yy + g_cp.H > mi.rcWork.bottom) yy = mi.rcWork.bottom - g_cp.H;
    if (x < mi.rcWork.left) x = mi.rcWork.left;
    if (yy < mi.rcWork.top) yy = mi.rcWork.top;
    g_cp.rc.left = x; g_cp.rc.top = yy; g_cp.rc.right = x + g_cp.W; g_cp.rc.bottom = yy + g_cp.H;
    if (!g_cp.h) g_cp.h = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"CBCtxPop", L"", WS_POPUP, 0, 0, 10, 10, NULL, NULL, g_hinst, NULL);
    if (!g_cp.h) return;
    SetWindowPos(g_cp.h, HWND_TOPMOST, x, yy, g_cp.W, g_cp.H, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    g_cp.open = 1;
    g_cp.eatUp = 0;
    CpRepaint();
}
static void CpHover(POINT p) {
    int hot = -1, ly = p.y - g_cp.rc.top;
    for (int i = 0; i < g_cp.n; i++)
        if (!(g_cp.it[i].flags & (MF_SEPARATOR | MF_GRAYED)) && ly >= g_cp.y[i] && ly < g_cp.y[i] + g_cp.hgt[i]) { hot = i; break; }
    if (hot != g_cp.hot) { g_cp.hot = hot; CpRepaint(); }
}
static void CpMove(int d) { /* клавиши вверх/вниз */
    int i = g_cp.hot;
    for (int k = 0; k < g_cp.n; k++) {
        i = (i + d + g_cp.n) % g_cp.n;
        if (i < 0) i = 0;
        if (!(g_cp.it[i].flags & (MF_SEPARATOR | MF_GRAYED))) { g_cp.hot = i; CpRepaint(); return; }
    }
}
static void CpExec(void) { /* выбранную команду выполним после закрытия основного меню */
    if (g_cp.hot < 0) return;
    int id = g_cp.it[g_cp.hot].id;
    g_ctxSec = g_cp.sec;
    g_ctxIdx = g_cp.idx;
    g_ctxPt = g_cp.pt;
    g_pendCmd = id;
    CpClose();
    EndMenu();
}
static int CpHook(const MSG *m) { /* 1 = сообщение забрано нашим меню */
    UINT t = m->message;
    if (!g_cp.open) {
        if (g_cp.eatUp && (t == WM_LBUTTONUP || t == WM_RBUTTONUP || t == WM_MBUTTONUP)) { g_cp.eatUp = 0; return 1; }
        return 0;
    }
    int inside = PtInRect(&g_cp.rc, m->pt);
    if (t >= WM_KEYFIRST && t <= WM_KEYLAST) {
        if (t == WM_KEYDOWN || t == WM_SYSKEYDOWN) {
            if (m->wParam == VK_ESCAPE) CpClose();
            else if (m->wParam == VK_DOWN) CpMove(1);
            else if (m->wParam == VK_UP) CpMove(-1);
            else if (m->wParam == VK_RETURN) CpExec();
        }
        return 1;
    }
    switch (t) {
    case WM_MOUSEMOVE:
        if (inside) { CpHover(m->pt); return 1; }
        if (g_cp.hot >= 0) { g_cp.hot = -1; CpRepaint(); }
        return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
        if (!inside) { CpClose(); g_cp.eatUp = 1; }
        return 1;
    case WM_LBUTTONUP:
        if (inside) { CpHover(m->pt); CpExec(); }
        return 1;
    case WM_RBUTTONUP: case WM_MBUTTONUP:
        return 1;
    }
    return 0;
}
static void EntryCtxRun(int sec, int idx, POINT pt, int cmd) { /* выполнить выбранную команду */
    int exists = 0;
    wchar_t path[1100];
    if (cmd <= 0 || sec < 0 || sec >= NSEC || idx < 0 || idx >= g_cnt[sec]) return;
    Entry *e = &g_ent[sec][idx];
    if (sec == SEC_BOOK) {
        if (cmd == CX_OPEN) RunBookmark(e);
        else if (cmd >= CX_BR0 && cmd < CX_BR0 + 48 && cmd - CX_BR0 < g_nbr) OpenUrlIn(e->action, g_br[cmd - CX_BR0].path, e->args);
        else if (cmd == CX_COPYPATH) { wchar_t u[1100]; NormUrl(e->action, u, 1100); if (CopyText(u)) Balloon(L"Адрес скопирован", u); }
        else if (cmd == CX_RENAME) RenameEntry(e);
        return;
    }
    if (!EntryTarget(e, path, 1100, &exists)) return;
    switch (cmd) {
    case CX_OPEN: RunEntry(sec, idx, NULL); break;
    case CX_ADMIN:
        if (sec == SEC_SCRIPT) { Entry tmp = *e; tmp.flags |= 1; RunScript(&tmp); }
        else {
            wchar_t args[1300], dir[MAX_PATH * 2];
            ExpandEnvironmentStringsW(e->args, args, 1300);
            cp(dir, WSZ(dir), path);
            wchar_t *sl = wcsrchr(dir, L'\\');
            if (sl) *sl = 0; else cp(dir, WSZ(dir), g_dir);
            HINSTANCE r = ShellExecuteW(NULL, L"runas", path, args[0] ? args : NULL, dir, SW_SHOWNORMAL);
            if ((INT_PTR)r <= 32 && (INT_PTR)r != 5) MessageBoxW(NULL, L"Не удалось запустить от имени администратора.", APPNAME, MB_ICONWARNING);
        }
        break;
    case CX_SHELL: ShellContextMenu(path, pt); break;
    case CX_REVEAL: RevealPath(path); break;
    case CX_COPYPATH: {
        static wchar_t buf[3000], args[1300];
        if (sec == SEC_PROG || sec == SEC_SCRIPT) { /* путь с аргументами запуска */
            ExpandEnvironmentStringsW(e->args, args, 1300);
            Trim(args);
            if (args[0]) _snwprintf(buf, 3000, L"\"%ls\" %ls", path, args); else _snwprintf(buf, 3000, L"\"%ls\"", path);
        } else cp(buf, WSZ(buf), path);
        buf[2999] = 0;
        if (CopyText(buf)) Balloon(L"Путь скопирован", buf);
        break;
    }
    case CX_COPYNAME: {
        const wchar_t *nm = wcsrchr(path, L'\\');
        wchar_t buf[600];
        cp(buf, WSZ(buf), nm ? nm + 1 : path);
        if (!buf[0]) cp(buf, WSZ(buf), path); /* корень диска */
        if (CopyText(buf)) Balloon(L"Имя скопировано", buf);
        break;
    }
    case CX_COPYCMD: {
        static wchar_t buf[2000];
        wchar_t args[1300];
        ExpandEnvironmentStringsW(e->args, args, 1300);
        Trim(args);
        if (args[0]) _snwprintf(buf, 2000, L"%ls %ls", e->action, args); else cp(buf, WSZ(buf), e->action);
        buf[1999] = 0;
        if (CopyText(buf)) Balloon(L"Команда скопирована", buf);
        break;
    }
    case CX_COPYFILE:
        if (CopyFileToClipboard(path)) Balloon(L"Скопировано в буфер обмена (можно вставить в проводнике)", path);
        break;
    case CX_PROPS: ShowProps(path); break;
    case CX_EDIT: OpenInEditor(path); break;
    case CX_RENAME: RenameEntry(e); break;
    }
}
static void ShowEntryContext(void) { /* после закрытия основного меню: выполнить отложенную команду (или показать меню) */
    int sec = g_ctxSec, idx = g_ctxIdx, cmd = g_pendCmd;
    POINT pt = g_ctxPt;
    g_ctxSec = -1;
    g_pendCmd = 0;
    if (!cmd) cmd = EntryCtxChoose(sec, idx, pt);
    EntryCtxRun(sec, idx, pt, cmd);
}
/* правый клик по пункту нашего меню: контекстное меню поверх открытого меню, которое остаётся на экране */
static int CtxFromItem(HMENU hm, int pos, POINT pt) { /* 1 = клик обработан (пункт — файл/папка/команда) */
    if (!hm || pos < 0) return 0;
    UINT id = GetMenuItemID(hm, pos);
    if (id < ID_ENT0 || id >= ID_ENT0 + NSEC * MAXE) return 0;
    int sec = (int)(id - ID_ENT0) / MAXE, idx = (int)(id - ID_ENT0) % MAXE;
    CtxItem it[CP_MAX];
    int n = EntryCtxList(sec, idx, it);
    if (!n) return 0;
    TipHide();
    CpShow(sec, idx, pt, it, n);
    Log(L"контекстное меню пункта: раздел %d, пункт %d, собственное окно (%d пунктов)", sec, idx, n);
    return 1;
}
static int MidFromItem(HMENU hm, int pos, POINT pt) { /* средняя кнопка на пункте: действие из настроек, выполняется после закрытия меню */
    static const int map[] = { 0, CX_REVEAL, CX_COPYPATH, CX_COPYFILE, CX_SHELL, CX_PROPS, CX_EDIT };
    if (!hm || pos < 0 || g_nested) return 0;
    UINT id = GetMenuItemID(hm, pos);
    if (id < ID_ENT0 || id >= ID_ENT0 + NSEC * MAXE) return 0;
    int sec = (int)(id - ID_ENT0) / MAXE, idx = (int)(id - ID_ENT0) % MAXE;
    wchar_t tp[1100];
    int ex = 0;
    if (sec == SEC_BOOK) { /* закладка: средняя кнопка копирует адрес */
        if (idx >= g_cnt[sec]) return 0;
        TipHide();
        g_ctxSec = sec;
        g_ctxIdx = idx;
        g_ctxPt = pt;
        g_pendCmd = CX_COPYPATH;
        EndMenu();
        return 1;
    }
    if (idx >= g_cnt[sec] || !EntryTarget(&g_ent[sec][idx], tp, 1100, &ex)) return 0;
    int cmd = map[g_cfg.midItem];
    if (!cmd) return 1;
    if (cmd == CX_EDIT && !(ex && !IsDirPath(tp) && (sec == SEC_SCRIPT || IsScriptExt(tp)))) cmd = CX_REVEAL; /* не скрипт: показать в папке */
    if (!ex && cmd != CX_COPYPATH) return 1;
    TipHide();
    g_ctxSec = sec;
    g_ctxIdx = idx;
    g_ctxPt = pt;
    g_pendCmd = cmd;
    EndMenu();
    return 1;
}
static void OnMenuRButtonUp(int pos, HMENU hm) { /* WM_MENURBUTTONUP: запасной путь, если перехватчик не сработал */
    POINT pt;
    if (g_ctxSec >= 0) return;
    GetCursorPos(&pt);
    CtxFromItem(hm, pos, pt);
}
/* перехват правой кнопки в нашем всплывающем меню (пока оно открыто) */
static LRESULT CALLBACK MenuHookProc(int code, WPARAM w, LPARAM l) {
    if (code == MSGF_MENU) {
        MSG *m = (MSG *)l;
        if (CpHook(m)) return 1;
        if (m->message == WM_MBUTTONUP && g_selMenu && !g_nested) {
            int pos = MenuItemFromPoint(NULL, g_selMenu, m->pt);
            if (pos >= 0 && MidFromItem(g_selMenu, pos, m->pt)) return 1;
        }
        if (m->message == WM_RBUTTONUP) Log(L"меню: правый клик, меню=%p, вложенное=%d", (void *)g_selMenu, g_nested);
        if (m->message == WM_RBUTTONUP && g_selMenu) {
            int pos = MenuItemFromPoint(NULL, g_selMenu, m->pt);
            if (pos < 0) { /* запасной способ: пункт под выделением */
                int cnt = GetMenuItemCount(g_selMenu);
                for (int i = 0; i < cnt; i++) if (GetMenuState(g_selMenu, (UINT)i, MF_BYPOSITION) & MF_HILITE) { pos = i; break; }
            }
            Log(L"меню: правый клик, позиция пункта=%d", pos);
            if (pos >= 0) {
                CtxFromItem(g_selMenu, pos, m->pt);
                return 1; /* правый клик не должен запускать пункт */
            }
        }
    }
    return CallNextHookEx(g_mhook, code, w, l);
}
static int TrackWithHook(HWND owner, HMENU m, POINT pt) {
    g_ctxSec = -1;
    g_pendCmd = 0;
    g_nested = 0;
    g_cp.open = 0;
    g_cp.eatUp = 0;
    g_selMenu = NULL;
    g_mhook = SetWindowsHookExW(WH_MSGFILTER, MenuHookProc, NULL, GetCurrentThreadId());
    int cmd = (int)TrackPopupMenu(m, TPM_RETURNCMD, pt.x, pt.y, 0, owner, NULL); /* без TPM_RIGHTBUTTON: правый клик пункт не запускает */
    if (g_mhook) { UnhookWindowsHookEx(g_mhook); g_mhook = NULL; }
    CpClose();
    PostMessageW(owner, WM_NULL, 0, 0);
    return cmd;
}
static void ShowMenu(MonBtn *b) {
    HWND f = GetForegroundWindow();
    if (f && !IsOurs(f) && !BadClass(f)) g_prevFg = f;
    else g_prevFg = (g_lastActive && IsWindow(g_lastActive)) ? g_lastActive : NULL;
    HMENU m = BuildMainMenu();
    POINT pt;
    GetCursorPos(&pt);
    g_inMenu = 1;
    SetForegroundWindow(b->hwnd);
    int cmd = TrackWithHook(b->hwnd, m, pt);
    g_inMenu = 0;
    TipHide();
    DestroyMenu(m);
    if (cmd) HandleCmd(cmd, b);
    else if (g_ctxSec >= 0) ShowEntryContext();
}

/* ---------- оконные процедуры ---------- */
static void BeginDrag(MonBtn *b) {
    b->drag = 1;
    SetCapture(b->hwnd);
    GetCursorPos(&b->dp);
    RECT r;
    GetWindowRect(b->hwnd, &r);
    b->wo.x = r.left;
    b->wo.y = r.top;
}
static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW *)l)->lpCreateParams);
    MonBtn *b = (MonBtn *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!b) return DefWindowProcW(h, m, w, l);
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT r;
        GetClientRect(h, &r);
        int numMode = g_cfg.content == 2;
        HBRUSH br = CreateSolidBrush(numMode ? (b->hover ? g_cfg.numBgH : g_cfg.numBg) : g_cfg.color);
        FillRect(dc, &r, br);
        DeleteObject(br);
        if (numMode) {
            wchar_t t[16];
            if (g_deskNum > 0) _snwprintf(t, 16, L"%d", g_deskNum); else cp(t, 16, L"?");
            t[15] = 0;
            int h2 = g_cfg.size * g_cfg.numScale / 100;
            if (wcslen(t) > 1) h2 = h2 * 7 / 10;
            HFONT f = CreateFontW(-h2, 0, 0, 0, g_cfg.numBold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, g_cfg.numFont);
            HFONT of = (HFONT)SelectObject(dc, f);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, b->hover ? g_cfg.numFgH : g_cfg.numFg);
            DrawTextW(dc, t, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            SelectObject(dc, of);
            DeleteObject(f);
        } else if (g_icon) DrawIconEx(dc, 0, 0, g_icon, g_cfg.size, g_cfg.size, 0, NULL, DI_NORMAL);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
        if (GetKeyState(VK_SHIFT) < 0) BeginDrag(b);
        return 0;
    case WM_MOUSEMOVE:
        if (!b->hover) {
            TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 };
            TrackMouseEvent(&t);
            b->hover = 1;
            ApplyAlpha(b);
            if (g_cfg.content == 2) InvalidateRect(h, NULL, FALSE);
        }
        if (b->drag) {
            POINT p;
            GetCursorPos(&p);
            int s = g_cfg.size;
            int x = Clamp(b->wo.x + p.x - b->dp.x, b->rc.left, b->rc.right - s);
            int y = Clamp(b->wo.y + p.y - b->dp.y, b->rc.top, b->rc.bottom - s);
            SetWindowPos(h, HWND_TOPMOST, x, y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
        }
        return 0;
    case WM_MOUSELEAVE:
        b->hover = 0;
        ApplyAlpha(b);
        if (g_cfg.content == 2) InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_LBUTTONUP:
        if (b->drag) { b->drag = 0; ReleaseCapture(); EndDrag(b); return 0; }
        if (b->skipUp) { b->skipUp = 0; return 0; }
        if (!g_dbl.action[0] || !wcscmp(g_dbl.action, L"@none")) RunAct(&g_click, b);
        else SetTimer(h, 1, GetDoubleClickTime(), NULL);
        return 0;
    case WM_LBUTTONDBLCLK:
        KillTimer(h, 1);
        if (GetKeyState(VK_SHIFT) < 0) { BeginDrag(b); return 0; }
        b->skipUp = 1;
        RunAct(&g_dbl, b);
        return 0;
    case WM_MENUSELECT:
        OnMenuSelect(w, l);
        return 0;
    case WM_MENURBUTTONUP:
        OnMenuRButtonUp((int)w, (HMENU)l);
        return 0;
    case WM_MBUTTONUP:
        RunAct(&g_mid, b);
        return 0;
    case WM_RBUTTONUP:
        KillTimer(h, 1);
        ShowMenu(b);
        return 0;
    case WM_TIMER:
        if (w == 1) { KillTimer(h, 1); RunAct(&g_click, b); }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void ShowTrayMenu(void) {
    g_prevFg = (g_lastActive && IsWindow(g_lastActive)) ? g_lastActive : NULL; /* активное окно до клика по значку в трее */
    HMENU m = BuildMainMenu();
    POINT pt;
    GetCursorPos(&pt);
    g_inMenu = 1;
    SetForegroundWindow(g_ctl);
    int cmd = TrackWithHook(g_ctl, m, pt);
    g_inMenu = 0;
    TipHide();
    DestroyMenu(m);
    if (cmd) HandleCmd(cmd, g_nmb ? g_mb[0] : NULL);
    else if (g_ctxSec >= 0) ShowEntryContext();
}
static void CALLBACK FgHook(HWINEVENTHOOK hk, DWORD ev, HWND w, LONG idObj, LONG idChild, DWORD th, DWORD ms) {
    (void)hk; (void)ev; (void)idChild; (void)th; (void)ms;
    if (idObj != OBJID_WINDOW || !w) return;
    HWND r = GetAncestor(w, GA_ROOT);
    if (r && !IsOurs(r) && !BadClass(r) && IsWindowVisible(r)) g_lastActive = r;
}
static int g_trayIgnoreUp;
static const Act *TrayAct(int k) { /* с галочкой — действия угловой кнопки */
    if (g_cfg.trayDup) return k == 0 ? &g_click : (k == 1 ? &g_dbl : &g_mid);
    return k == 0 ? &g_tclick : (k == 1 ? &g_tdbl : &g_tmid);
}
static MonBtn *TrayBtn(void) { /* монитор, на котором сейчас курсор */
    POINT p;
    GetCursorPos(&p);
    for (int i = 0; i < g_nmb; i++) if (g_mb[i] && PtInRect(&g_mb[i]->rc, p)) return g_mb[i];
    return g_nmb ? g_mb[0] : NULL;
}
static LRESULT CALLBACK CtlProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (g_wmTaskbar && m == g_wmTaskbar) { TrayAdd(); return 0; } /* проводник перезапущен */
    if ((g_cm2 || g_cm3) && (m == WM_INITMENUPOPUP || m == WM_DRAWITEM || m == WM_MEASUREITEM || m == WM_MENUCHAR)) {
        LRESULT r = 0;
        if (g_cm3) { if (SUCCEEDED(g_cm3->lpVtbl->HandleMenuMsg2(g_cm3, m, w, l, &r))) return r; }
        else if (SUCCEEDED(g_cm2->lpVtbl->HandleMenuMsg(g_cm2, m, w, l))) return (m == WM_INITMENUPOPUP) ? 0 : TRUE;
    }
    switch (m) {
    case WM_TRAY:
        if (g_modal) return 0;
        if (l == WM_MOUSEMOVE) { TrayHover(); return 0; }
        HideTrayTip();
        if (l == WM_LBUTTONUP) {
            if (g_trayIgnoreUp) { g_trayIgnoreUp = 0; return 0; }
            const Act *dbl = TrayAct(1);
            if (!dbl->action[0] || !wcscmp(dbl->action, L"@none")) RunAct(TrayAct(0), TrayBtn());
            else SetTimer(h, 11, GetDoubleClickTime(), NULL);
        } else if (l == WM_LBUTTONDBLCLK) {
            KillTimer(h, 11);
            g_trayIgnoreUp = 1;
            RunAct(TrayAct(1), TrayBtn());
        } else if (l == WM_MBUTTONUP) RunAct(TrayAct(2), TrayBtn());
        else if (l == WM_RBUTTONUP || l == WM_CONTEXTMENU) ShowTrayMenu();
        return 0;
    case WM_MENUSELECT: OnMenuSelect(w, l); return 0;
    case WM_MENURBUTTONUP: OnMenuRButtonUp((int)w, (HMENU)l); return 0;
    case WM_HOTKEY: if (w == 77) ShowSearch(); return 0;
    case WM_COPYDATA: { /* путь из пункта «Добавить в CornerBtn» контекстного меню Проводника */
        const COPYDATASTRUCT *cd = (const COPYDATASTRUCT *)l;
        if (cd && cd->dwData == 0xCB01 && cd->lpData && cd->cbData >= 2 && g_naddq < 16) {
            size_t n = cd->cbData / sizeof(wchar_t);
            if (n > 1099) n = 1099;
            memcpy(g_addq[g_naddq], cd->lpData, n * sizeof(wchar_t));
            g_addq[g_naddq][n] = 0;
            g_naddq++;
            PostMessageW(h, WM_APP + 42, 0, 0);
        }
        return TRUE;
    }
    case WM_APP + 42:
        while (g_naddq > 0) {
            wchar_t pth[1100];
            cp(pth, 1100, g_addq[0]);
            for (int i = 1; i < g_naddq; i++) cp(g_addq[i - 1], 1100, g_addq[i]);
            g_naddq--;
            ProcessAdd(pth);
        }
        return 0;
    case WM_FAVDONE: if (g_inMenu) g_favDirty = 1; else FlushIconCache(); return 0; /* значок сайта скачан: обновим значки пунктов */
    case WM_APP + 5: ShowSettings(); return 0;
    case WM_DISPLAYCHANGE: SetTimer(h, 9, 700, NULL); return 0;
    case WM_TIMER:
        if (w == 9) { KillTimer(h, 9); SyncMonitors(); }
        else if (w == 12) { KillTimer(h, 12); if (!g_tipShown && CursorOverTray() && !g_modal && !g_inMenu) { ShowTrayTip(0); SetTimer(h, 13, 150, NULL); } }
        else if (w == 13) { if (!CursorOverTray() || g_inMenu) HideTrayTip(); }
        else if (w == 14) HideTrayTip();
        else if (w == 11) { KillTimer(h, 11); RunAct(TrayAct(0), TrayBtn()); }
        else if (w == 2) Reassert();
        else if (w == 3) { UpdateExclusion(); CheckDesktopSwitch(); }
        return 0;
    case WM_DESTROY: TrayRemove(); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

/* ---------- OSD-текст из командной строки и справка ---------- */
typedef struct { wchar_t text[2000], font[64]; int size, bold, bgA, opacity, outW, pos, margin, monitor, time, maxW, pad; COLORREF fg, bg, out; } OsdOpts;
static void OsdDefaults(OsdOpts *o) {
    memset(o, 0, sizeof *o);
    cp(o->font, 64, L"Segoe UI");
    o->size = 48; o->bold = 1; o->bgA = 80; o->opacity = 100; o->outW = 0; o->pos = 4; o->margin = 40;
    o->monitor = -1; o->time = 3000; o->maxW = 60; o->pad = 24;
    o->fg = RGB(255, 255, 255); o->bg = RGB(0x20, 0x20, 0x20); o->out = RGB(0, 0, 0);
}
static const wchar_t *const g_helpText =
    L"CornerBtn: кнопка в углу экрана и быстрые меню (Windows 10)\r\n"
    L"\r\n"
    L"ЗАПУСК\r\n"
    L"  CornerBtn.exe                          обычный запуск (кнопка, значок в трее, меню)\r\n"
    L"  CornerBtn.exe /osd \"Текст\" [параметры]  показать экранный текст (OSD) и завершиться;\r\n"
    L"                                         кнопка и значок в трее при этом не создаются\r\n"
    L"  CornerBtn.exe /add \"путь\"              добавить файл или папку в меню: откроется окно настроек в нужном\r\n"
    L"                                         разделе (если такой пункт уже есть — на его редактировании)\r\n"
    L"  CornerBtn.exe /regshell                добавить в контекстное меню Проводника пункт «Добавить в CornerBtn»\r\n"
    L"                                         (для текущего пользователя); /unregshell — убрать этот пункт\r\n"
    L"  CornerBtn.exe /help                    эта справка\r\n"
    L"\r\n"
    L"ФОРМАТ АРГУМЕНТОВ\r\n"
    L"  Аргументы начинаются с \"/\" или с \"--\" (равнозначно): /size 48 и --size 48.\r\n"
    L"  Допустима запись /size=48. Значения с пробелами берите в кавычки.\r\n"
    L"  Текст можно задать так: /osd \"Текст\"  или  /text \"Текст\"  или просто аргументом без \"/\".\r\n"
    L"  В тексте последовательность \\n означает перенос строки; длинные строки переносятся автоматически.\r\n"
    L"  Не указанные параметры берутся по умолчанию (значения ниже).\r\n"
    L"\r\n"
    L"ПАРАМЕТРЫ OSD\r\n"
    L"  /osd [текст]        включить режим OSD (можно сразу с текстом)\r\n"
    L"  /text <текст>       текст (если не задан в /osd)\r\n"
    L"  /font <имя>         шрифт                                   [Segoe UI]\r\n"
    L"  /size <px>          размер шрифта в пикселях, 8..400        [48]\r\n"
    L"  /bold [0|1]         жирный; /bold без значения = 1          [1]\r\n"
    L"  /color <RRGGBB>     цвет текста                             [FFFFFF]\r\n"
    L"  /bg <RRGGBB>        цвет фона под текстом                   [202020]\r\n"
    L"  /bgopacity <0-100>  непрозрачность фона, %; 0 — без фона    [80]\r\n"
    L"  /opacity <0-100>    общая непрозрачность, %                 [100]\r\n"
    L"  /outline <RRGGBB>   цвет обводки текста (включает обводку)  [000000]\r\n"
    L"  /outlinew <px>      толщина обводки, 0..20                  [0; с /outline — 2]\r\n"
    L"  /pos <место>        положение: center, top, bottom, left, right, topleft,\r\n"
    L"                      topright, bottomleft, bottomright       [center]\r\n"
    L"  /margin <px>        отступ от края экрана                   [40]\r\n"
    L"  /padding <px>       поля между текстом и краем окна         [24]\r\n"
    L"  /maxwidth <10-100>  максимальная ширина окна, % экрана      [60]\r\n"
    L"  /monitor <N>        номер монитора (1, 2, ...); 0 — где курсор; по умолчанию основной\r\n"
    L"  /time <мс>          сколько показывать, 200..600000         [3000]\r\n"
    L"  /help, /h, /?, --help   справка\r\n"
    L"\r\n"
    L"ПРИМЕРЫ\r\n"
    L"  CornerBtn.exe /osd \"Готово\"\r\n"
    L"  CornerBtn.exe --osd \"Левый стол\" --size 72 --color FFD400 --pos topright --time 1500\r\n"
    L"  CornerBtn.exe /osd \"Первая строка\\nВторая строка\" /bg 000000 /bgopacity 60 /outline 000000\r\n"
    L"\r\n"
    L"СПРАВКА В ФАЙЛ\r\n"
    L"  CornerBtn.exe --help >> HELP.txt\r\n"
    L"  (программа с графическим интерфейсом: в окне cmd вывод в консоль может появиться\r\n"
    L"   после возврата приглашения; для ожидания используйте: start /wait CornerBtn.exe /help)\r\n";
static void CliPrint(const wchar_t *text) { /* в консоль родителя или в перенаправленный вывод (>> файл) */
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (!h || h == INVALID_HANDLE_VALUE) {
        AttachConsole(ATTACH_PARENT_PROCESS);
        h = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) return;
    }
    if (GetConsoleMode(h, &mode)) { DWORD w; WriteConsoleW(h, text, (DWORD)wcslen(text), &w, NULL); }
    else { /* файл или канал: пишем в UTF-8 */
        int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
        char *buf = (char *)malloc((size_t)n + 1);
        if (buf) { WideCharToMultiByte(CP_UTF8, 0, text, -1, buf, n, NULL, NULL); DWORD w; WriteFile(h, buf, (DWORD)(n > 0 ? n - 1 : 0), &w, NULL); free(buf); }
    }
}
static int CliOpt(const wchar_t *a, wchar_t *name, int n, const wchar_t **val) { /* 1 — аргумент-параметр (/имя, --имя, имя=значение) */
    const wchar_t *p;
    *val = NULL;
    if (a[0] == L'/' && a[1]) p = a + 1;
    else if (a[0] == L'-' && a[1] == L'-' && a[2]) p = a + 2;
    else if (a[0] == L'-' && a[1] && !iswdigit(a[1])) p = a + 1;
    else return 0;
    int i = 0;
    while (p[i] && p[i] != L'=' && i < n - 1) { name[i] = (wchar_t)towlower(p[i]); i++; }
    name[i] = 0;
    if (p[i] == L'=') *val = p + i + 1;
    return 1;
}
static int CliPos(const wchar_t *v) {
    wchar_t t[40];
    int k = 0;
    for (int i = 0; v[i] && k < 39; i++) if (v[i] != L'-' && v[i] != L'_' && v[i] != L' ') t[k++] = (wchar_t)towlower(v[i]);
    t[k] = 0;
    static const wchar_t *const nm[9] = { L"topleft", L"top", L"topright", L"left", L"center", L"right", L"bottomleft", L"bottom", L"bottomright" };
    for (int i = 0; i < 9; i++) if (!wcscmp(t, nm[i])) return i;
    if (!wcscmp(t, L"centre") || !wcscmp(t, L"middle")) return 4;
    return -1;
}
typedef struct { HMONITOR m[16]; int n; } OsdMons;
static BOOL CALLBACK OsdMonEnum(HMONITOR h, HDC dc, LPRECT r, LPARAM l) {
    (void)dc; (void)r;
    OsdMons *ms = (OsdMons *)l;
    if (ms->n < 16) ms->m[ms->n++] = h;
    return TRUE;
}
static const float g_ovC[16] = { 1.00f, 0.92f, 0.71f, 0.38f, 0.00f, -0.38f, -0.71f, -0.92f, -1.00f, -0.92f, -0.71f, -0.38f, 0.00f, 0.38f, 0.71f, 0.92f };
static const float g_ovS[16] = { 0.00f, 0.38f, 0.71f, 0.92f, 1.00f, 0.92f, 0.71f, 0.38f, 0.00f, -0.38f, -0.71f, -0.92f, -1.00f, -0.92f, -0.71f, -0.38f };
static void OsdScene(HDC dc, const OsdOpts *o, HFONT f, RECT tr) { /* текст с обводкой на уже залитом фоне */
    HFONT of = (HFONT)SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    UINT fl = DT_CENTER | DT_WORDBREAK | DT_NOPREFIX | DT_NOCLIP;
    if (o->outW > 0) {
        SetTextColor(dc, o->out);
        for (int r = 1; r <= o->outW; r++)
            for (int k = 0; k < 16; k++) {
                RECT q = tr;
                OffsetRect(&q, (int)(g_ovC[k] * (float)r + (g_ovC[k] >= 0 ? 0.5f : -0.5f)), (int)(g_ovS[k] * (float)r + (g_ovS[k] >= 0 ? 0.5f : -0.5f)));
                DrawTextW(dc, o->text, -1, &q, fl);
            }
    }
    SetTextColor(dc, o->fg);
    DrawTextW(dc, o->text, -1, &tr, fl);
    SelectObject(dc, of);
}
static LRESULT CALLBACK OsdProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER) { PostQuitMessage(0); return 0; }
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}
static int OsdShow(const OsdOpts *o) {
    HDC sdc = GetDC(NULL);
    HFONT f = CreateFontW(-o->size, 0, 0, 0, o->bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, o->font);
    /* монитор */
    OsdMons ms;
    ms.n = 0;
    EnumDisplayMonitors(NULL, NULL, OsdMonEnum, (LPARAM)&ms);
    HMONITOR mon;
    if (o->monitor >= 1 && o->monitor <= ms.n) mon = ms.m[o->monitor - 1];
    else if (o->monitor == 0) { POINT p; GetCursorPos(&p); mon = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST); }
    else { POINT z = { 0, 0 }; mon = MonitorFromPoint(z, MONITOR_DEFAULTTOPRIMARY); }
    MONITORINFO mi;
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(mon, &mi);
    RECT mr = mi.rcMonitor;
    /* размер: перенос строк по максимальной ширине */
    int off = o->pad + o->outW;
    int maxW = (mr.right - mr.left) * o->maxW / 100 - 2 * off;
    if (maxW < 60) maxW = 60;
    HDC mdc = CreateCompatibleDC(sdc);
    HFONT of0 = (HFONT)SelectObject(mdc, f);
    RECT rc = { 0, 0, maxW, 0 };
    DrawTextW(mdc, o->text, -1, &rc, DT_CALCRECT | DT_WORDBREAK | DT_CENTER | DT_NOPREFIX);
    SelectObject(mdc, of0);
    DeleteDC(mdc);
    int tw = rc.right - rc.left, th = rc.bottom - rc.top;
    if (tw < 1) tw = 1;
    if (th < 1) th = 1;
    int W = tw + 2 * off, H = th + 2 * off;
    /* два рисунка текста: на чёрном и на белом фоне — по ним находим прозрачность текста (с любой обводкой и сглаживанием) */
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    BYTE *bk = NULL, *bw = NULL;
    HBITMAP dk = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, (void **)&bk, NULL, 0);
    HBITMAP dw = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, (void **)&bw, NULL, 0);
    if (!dk || !dw || !bk || !bw) { ReleaseDC(NULL, sdc); return 1; }
    HDC dck = CreateCompatibleDC(sdc), dcw = CreateCompatibleDC(sdc);
    HBITMAP ok = (HBITMAP)SelectObject(dck, dk), ow = (HBITMAP)SelectObject(dcw, dw);
    memset(bk, 0, (size_t)W * H * 4);
    memset(bw, 255, (size_t)W * H * 4);
    RECT tr = { off, off, off + tw, off + th };
    OsdScene(dck, o, f, tr);
    OsdScene(dcw, o, f, tr);
    GdiFlush();
    float A = o->bgA / 100.0f, O = o->opacity / 100.0f;
    float bR = (float)GetRValue(o->bg), bG = (float)GetGValue(o->bg), bB = (float)GetBValue(o->bg);
    for (int i = 0; i < W * H; i++) {
        BYTE *k = bk + i * 4, *wp = bw + i * 4;
        float d = ((float)(wp[0] - k[0]) + (float)(wp[1] - k[1]) + (float)(wp[2] - k[2])) / (3.0f * 255.0f);
        float at = 1.0f - d;
        if (at < 0) at = 0;
        if (at > 1) at = 1;
        float pr = (float)k[2] + bR * A * (1 - at), pg = (float)k[1] + bG * A * (1 - at), pb = (float)k[0] + bB * A * (1 - at);
        float al = (at + A * (1 - at)) * 255.0f;
        pr *= O; pg *= O; pb *= O; al *= O;
        if (pr > 255) pr = 255;
        if (pg > 255) pg = 255;
        if (pb > 255) pb = 255;
        if (al > 255) al = 255;
        k[0] = (BYTE)(pb + 0.5f); k[1] = (BYTE)(pg + 0.5f); k[2] = (BYTE)(pr + 0.5f); k[3] = (BYTE)(al + 0.5f);
    }
    /* окно */
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = OsdProc;
    wc.hInstance = g_hinst;
    wc.lpszClassName = L"CBOsd";
    RegisterClassExW(&wc);
    int col = o->pos % 3, row = o->pos / 3;
    int x = col == 0 ? mr.left + o->margin : (col == 1 ? (mr.left + mr.right - W) / 2 : mr.right - W - o->margin);
    int y = row == 0 ? mr.top + o->margin : (row == 1 ? (mr.top + mr.bottom - H) / 2 : mr.bottom - H - o->margin);
    HWND hw = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, L"CBOsd", L"", WS_POPUP, x, y, W, H, NULL, NULL, g_hinst, NULL);
    if (!hw) return 1;
    POINT pd = { x, y }, ps = { 0, 0 };
    SIZE sz = { W, H };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    SetWindowPos(hw, HWND_TOPMOST, x, y, W, H, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    UpdateLayeredWindow(hw, sdc, &pd, &sz, dck, &ps, 0, &bf, ULW_ALPHA);
    SetTimer(hw, 1, (UINT)o->time, NULL);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    DestroyWindow(hw);
    SelectObject(dck, ok);
    SelectObject(dcw, ow);
    DeleteObject(dk);
    DeleteObject(dw);
    DeleteDC(dck);
    DeleteDC(dcw);
    DeleteObject(f);
    ReleaseDC(NULL, sdc);
    return 0;
}
static int CliMain(void) { /* -1 — обычный запуск; иначе код завершения (справка / OSD) */
    int argc = 0;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv || argc < 2) return -1;
    { /* обычный запуск (в том числе с чужими аргументами) не трогаем: режим включается только /osd или /help */
        int any = 0;
        for (int i = 1; i < argc; i++) {
            wchar_t n0[40];
            const wchar_t *v0;
            if (CliOpt(argv[i], n0, 40, &v0) && (!wcscmp(n0, L"osd") || !wcscmp(n0, L"help") || !wcscmp(n0, L"h") || !wcscmp(n0, L"?") || !wcscmp(n0, L"add") || !wcscmp(n0, L"regshell") || !wcscmp(n0, L"unregshell"))) any = 1;
        }
        if (!any) { LocalFree(argv); return -1; }
    }
    OsdOpts o;
    OsdDefaults(&o);
    int osd = 0, help = 0, outSet = 0, outWSet = 0, regsh = 0;
    wchar_t addPath[1100] = L"";
    wchar_t err[300] = L"";
    for (int i = 1; i < argc && !err[0]; i++) {
        wchar_t nm[40];
        const wchar_t *val = NULL;
        if (!CliOpt(argv[i], nm, 40, &val)) { /* текст без имени параметра */
            if (o.text[0]) wcsncat(o.text, L" ", 1999 - wcslen(o.text));
            wcsncat(o.text, argv[i], 1999 - wcslen(o.text));
            continue;
        }
        if (!wcscmp(nm, L"help") || !wcscmp(nm, L"h") || !wcscmp(nm, L"?")) { help = 1; continue; }
        if (!wcscmp(nm, L"regshell")) { regsh = 1; continue; }
        if (!wcscmp(nm, L"unregshell")) { regsh = -1; continue; }
        if (!wcscmp(nm, L"osd")) {
            osd = 1;
            CliOpt(argv[i], nm, 40, &val);
            if (!val && i + 1 < argc) { wchar_t n2[40]; const wchar_t *v2; if (!CliOpt(argv[i + 1], n2, 40, &v2)) val = argv[++i]; }
            if (val && val[0]) { if (o.text[0]) wcsncat(o.text, L" ", 1999 - wcslen(o.text)); wcsncat(o.text, val, 1999 - wcslen(o.text)); }
            continue;
        }
        if (!wcscmp(nm, L"bold")) { /* необязательное значение */
            o.bold = 1;
            if (val) o.bold = !(val[0] == L'0' || !_wcsicmp(val, L"false") || !_wcsicmp(val, L"no"));
            else if (i + 1 < argc && (!wcscmp(argv[i + 1], L"0") || !wcscmp(argv[i + 1], L"1"))) o.bold = argv[++i][0] == L'1';
            continue;
        }
        static const wchar_t *const withVal[] = { L"add", L"text", L"font", L"size", L"color", L"bg", L"bgopacity", L"opacity", L"outline", L"outlinew", L"pos", L"margin", L"padding", L"maxwidth", L"monitor", L"time" };
        int known = 0;
        for (int k = 0; k < 16; k++) if (!wcscmp(nm, withVal[k])) known = 1;
        if (!known) { _snwprintf(err, 300, L"Неизвестный параметр: %ls", argv[i]); break; }
        if (!val) { if (i + 1 < argc) val = argv[++i]; else { _snwprintf(err, 300, L"Для параметра %ls не указано значение.", argv[i]); break; } }
        if (!wcscmp(nm, L"add")) cp(addPath, 1100, val);
        else if (!wcscmp(nm, L"text")) { if (o.text[0]) wcsncat(o.text, L" ", 1999 - wcslen(o.text)); wcsncat(o.text, val, 1999 - wcslen(o.text)); }
        else if (!wcscmp(nm, L"font")) cp(o.font, 64, val);
        else if (!wcscmp(nm, L"size")) o.size = Clamp(_wtoi(val), 8, 400);
        else if (!wcscmp(nm, L"color")) o.fg = ParseColor(val, o.fg);
        else if (!wcscmp(nm, L"bg")) o.bg = ParseColor(val, o.bg);
        else if (!wcscmp(nm, L"bgopacity")) o.bgA = Clamp(_wtoi(val), 0, 100);
        else if (!wcscmp(nm, L"opacity")) o.opacity = Clamp(_wtoi(val), 0, 100);
        else if (!wcscmp(nm, L"outline")) { o.out = ParseColor(val, o.out); outSet = 1; }
        else if (!wcscmp(nm, L"outlinew")) { o.outW = Clamp(_wtoi(val), 0, 20); outWSet = 1; }
        else if (!wcscmp(nm, L"pos")) { int p = CliPos(val); if (p < 0) _snwprintf(err, 300, L"Неизвестное положение: %ls", val); else o.pos = p; }
        else if (!wcscmp(nm, L"margin")) o.margin = Clamp(_wtoi(val), 0, 2000);
        else if (!wcscmp(nm, L"padding")) o.pad = Clamp(_wtoi(val), 0, 500);
        else if (!wcscmp(nm, L"maxwidth")) o.maxW = Clamp(_wtoi(val), 10, 100);
        else if (!wcscmp(nm, L"monitor")) o.monitor = Clamp(_wtoi(val), 0, 16);
        else if (!wcscmp(nm, L"time")) o.time = Clamp(_wtoi(val), 200, 600000);
    }
    if (outSet && !outWSet) o.outW = 2;
    if (help) { CliPrint(g_helpText); LocalFree(argv); return 0; }
    if (err[0]) { wchar_t m[400]; _snwprintf(m, 400, L"%ls\r\nСправка: CornerBtn.exe --help\r\n", err); m[399] = 0; CliPrint(m); LocalFree(argv); return 2; }
    LocalFree(argv);
    if (regsh) {
        ShellVerbRegister(regsh > 0);
        CliPrint(regsh > 0 ? L"Пункт «Добавить в CornerBtn» добавлен в контекстное меню Проводника.\r\n" : L"Пункт «Добавить в CornerBtn» убран из контекстного меню Проводника.\r\n");
        return 0;
    }
    if (addPath[0]) { /* файл или папка из Проводника: передаём уже запущенной программе, иначе запускаемся и обрабатываем сами */
        HWND other = FindWindowW(L"CBCtl", NULL);
        if (other) {
            COPYDATASTRUCT cd;
            DWORD_PTR res = 0;
            cd.dwData = 0xCB01;
            cd.cbData = (DWORD)((wcslen(addPath) + 1) * sizeof(wchar_t));
            cd.lpData = addPath;
            SendMessageTimeoutW(other, WM_COPYDATA, 0, (LPARAM)&cd, SMTO_ABORTIFHUNG, 5000, &res);
            return 0;
        }
        cp(g_addq[0], 1100, addPath);
        g_naddq = 1;
        return -1;
    }
    if (!osd) return -1;
    if (!o.text[0]) { CliPrint(L"Не задан текст для OSD. Пример: CornerBtn.exe /osd \"Привет\"\r\nСправка: CornerBtn.exe --help\r\n"); return 2; }
    for (wchar_t *p = o.text; *p; p++) { /* \n в тексте — перенос строки */
        if (p[0] == L'\\' && p[1] == L'n') { p[0] = L'\r'; p[1] = L'\n'; p++; }
    }
    return OsdShow(&o);
}
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE hp, PWSTR cl, int ns) {
    (void)hp; (void)cl; (void)ns;
    g_hinst = hi;
    { int rc = CliMain(); if (rc >= 0) return rc; } /* /osd и /help: отдельный режим без кнопки и трея */
    HANDLE mtx = CreateMutexW(NULL, FALSE, L"Local\\CornerBtn_SingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    (void)mtx;
    OleInitialize(NULL); /* OLE нужен для перетаскивания файлов (IDropTarget) */
    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_TREEVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_BAR_CLASSES | ICC_TAB_CLASSES };
    InitCommonControlsEx(&icc);

    HDC dc = GetDC(NULL);
    g_dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(NULL, dc);
    NONCLIENTMETRICSW ncm;
    memset(&ncm, 0, sizeof ncm);
    ncm.cbSize = sizeof ncm;
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
    g_font = CreateFontIndirectW(&ncm.lfMessageFont);

    GetModuleFileNameW(NULL, g_ini, MAX_PATH);
    cp(g_dir, MAX_PATH, g_ini);
    wchar_t *sl = wcsrchr(g_dir, L'\\');
    if (sl) sl[1] = 0;
    _snwprintf(g_log, MAX_PATH, L"%lsCornerBtn.log", g_dir);
    g_log[MAX_PATH - 1] = 0;
    wchar_t *dot = wcsrchr(g_ini, L'.');
    if (dot) *dot = 0;
    wcscat(g_ini, L".ini");

    g_vdmHr = CoCreateInstance(&G_ClsidVDM, NULL, CLSCTX_ALL, &G_IidVDM, (void **)&g_vdm);
    int fresh = EnsureIni();
    LoadAll();

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"CBBtn";
    RegisterClassExW(&wc);
    memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = OvProc;
    wc.hInstance = hi;
    wc.lpszClassName = L"CBOverlay";
    RegisterClassExW(&wc);
    wc.lpfnWndProc = TipProc;
    wc.lpszClassName = L"CBTrayTip";
    RegisterClassExW(&wc);
    wc.lpfnWndProc = SrProc;
    wc.lpszClassName = L"CBSearch";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassExW(&wc);
    wc.hbrBackground = NULL;
    wc.lpfnWndProc = CpProc;
    wc.lpszClassName = L"CBCtxPop";
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    RegisterClassExW(&wc);
    memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = DlgProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APP));
    wc.hIconSm = wc.hIcon;
    wc.lpszClassName = L"CBDlg";
    RegisterClassExW(&wc);
    memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = PageProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"CBPage";
    RegisterClassExW(&wc);
    memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = CtlProc;
    wc.hInstance = hi;
    wc.lpszClassName = L"CBCtl";
    RegisterClassExW(&wc);

    g_wmTaskbar = RegisterWindowMessageW(L"TaskbarCreated");
    g_ctl = CreateWindowExW(WS_EX_TOOLWINDOW, L"CBCtl", APPNAME, WS_POPUP, 0, 0, 0, 0, NULL, NULL, hi, NULL);
    if (!g_ctl) return 1;
    TipInit();
    SyncMonitors();
    if (g_nmb == 0) return 1;
    if (g_debug) { DeleteFileW(g_log); LogStartup(); }
    if (fresh) SaveAll();
    RebuildBrowsers(1);
    if (g_hotkey[0]) { UINT hm, hv; ParseHotkey(g_hotkey, &hm, &hv); if (hv && !RegisterHotKey(g_ctl, 77, hm | MOD_NOREPEAT, hv)) Log(L"поиск: не удалось зарегистрировать горячую клавишу %ls", g_hotkey); }
    { /* сообщения от второй копии программы (Проводник) допускаем и при разных уровнях прав */
        typedef BOOL (WINAPI *PFN_CWMFE)(HWND, UINT, DWORD, void *);
        PFN_CWMFE cwm = (PFN_CWMFE)(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "ChangeWindowMessageFilterEx");
        if (cwm) cwm(g_ctl, WM_COPYDATA, 1 /* MSGFLT_ALLOW */, NULL);
    }
    if (ShellVerbIsOn() == 2) ShellVerbRegister(1); /* программу переместили: обновляем путь в пункте Проводника */
    if (g_naddq) PostMessageW(g_ctl, WM_APP + 42, 0, 0);
    DeskNumChanged();
    if (!TrayAdd() && !g_cfg.show) { /* без значка в трее скрытые кнопки не вернуть */
        g_cfg.show = 1;
        for (int i = 0; i < g_nmb; i++) UpdateVis(g_mb[i]);
    }
    g_lastActive = GetAncestor(GetForegroundWindow(), GA_ROOT);
    SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL, FgHook, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    SetTimer(g_ctl, 2, 1000, NULL); /* держать кнопки поверх всех */
    SetTimer(g_ctl, 3, 300, NULL);  /* проверка исключений и смены стола */
    if (wcsstr(GetCommandLineW(), L"--settings")) PostMessageW(g_ctl, WM_APP + 5, 0, 0);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    OleUninitialize();
    return 0;
}
