#include "winapi.h"
#include "codes.h"
#include "hooks.h"
#include "log.h"
#include "strings.h"
#include <windows.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* ---- 글자 변환. 돌려준 것은 부른 쪽이 푼다 ---- */

static wchar_t *from_game(const char *text, int len) {                /* 게임 글자 → 유니코드 */
    if (!text) return NULL;
    if (len < 0) len = lstrlenA(text);
    wchar_t *w = calloc(len + 1, sizeof *w);
    if (w) codes_to_wide(text, len, w, len + 1);
    return w;
}
static wchar_t *from_dxlib(const wchar_t *text) {                     /* DxLib이 일본어 코드로 푼 글에서 한글 자리를 한글로 */
    wchar_t *w = text ? _wcsdup(text) : NULL;
    for (wchar_t *p = w; p && *p; p++) { wchar_t ch = codes_hangul_from_wide(*p); if (ch) *p = ch; }
    return w;
}
/* 유니코드 → 게임 글자. 쓸 수 없는 글자는 ?로, 칸이 모자라면 글자를 쪼개지 않고 자른다. 바이트 수 */
static int to_game(const wchar_t *text, char *out, int cap) {
    int n = 0;
    if (cap < 1) return 0;
    for (; *text; text++) {
        wchar_t one[2] = {*text, 0}; char b[3];
        int k = codes_from_wide(one, b, sizeof b);
        if (k < 1) { b[0] = '?'; k = 1; }
        if (n + k >= cap) break;
        memcpy(out + n, b, k); n += k;
    }
    out[n] = 0;
    return n;
}

/* ---- 통신 창과 대화상자 (가져오기 표) ---- */

/* 게임이 …A로 등록한 창은 제목이 이 PC의 문자 코드를 거쳐 가서, 한국어 Windows가 아니면 한글이 ?가 된다. 거치지 않게 한 번 더 적는다 */
static void keep_title(HWND h, const wchar_t *w) {
    if (h && !IsWindowUnicode(h)) DefWindowProcW(h, WM_SETTEXT, 0, (LPARAM)w);
}
static BOOL WINAPI set_window_text(HWND h, LPCSTR text) {
    wchar_t *w = from_game(text, -1); BOOL ok = SetWindowTextW(h, w); keep_title(h, w); free(w); return ok;
}
static int WINAPI get_window_text(HWND h, LPSTR out, int cap) {
    wchar_t *w = cap > 0 ? calloc(cap, sizeof *w) : NULL;
    if (!w) return 0;
    GetWindowTextW(h, w, cap); int n = to_game(w, out, cap); free(w); return n;
}
static int WINAPI message_box(HWND h, LPCSTR text, LPCSTR caption, UINT type) {
    wchar_t *t = from_game(text, -1), *c = from_game(caption, -1); int r = MessageBoxW(h, t, c, type); free(t); free(c); return r;
}
static HWND WINAPI create_window(DWORD ex, LPCSTR class, LPCSTR text, DWORD style, int x, int y, int cx, int cy, HWND parent, HMENU menu, HINSTANCE module, LPVOID param) {
    wchar_t name[257], *w = from_game(text, -1); const wchar_t *c = (const wchar_t *)class;     /* 이름 대신 번호일 수 있다 */
    if (HIWORD(class)) { MultiByteToWideChar(GetACP(), 0, class, -1, name, 257); c = name; }      /* 등록할 때 Windows가 이렇게 읽었다 */
    HWND h = CreateWindowExW(ex, c, w, style, x, y, cx, cy, parent, menu, module, param);
    keep_title(h, w); free(w); return h;
}
static BOOL WINAPI text_out(HDC dc, int x, int y, LPCSTR text, int bytes) {
    wchar_t *w = from_game(text, strnlen(text, bytes));     /* 길이는 일본어 문장의 것이라 번역문보다 길 수 있다 */
    BOOL ok = w && TextOutW(dc, x, y, w, wcslen(w)); free(w); return ok;
}

/* ---- 게임이 F6을 누르거나 죽었을 때 장비를 적는 disc.txt. 일본어가 아니면 메모장이 읽는 UTF-8로 적는다 ---- */

static HANDLE (WINAPI *real_create_file)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static BOOL (WINAPI *real_write_file)(HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED);
static BOOL (WINAPI *real_close_handle)(HANDLE);
static int language;
static HANDLE disc_file;                    /* 열려 있는 disc.txt */
static char half;                           /* 두 번에 나뉘어 온 글자의 앞 바이트 */

static HANDLE WINAPI create_file(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD how, DWORD flags, HANDLE like) {
    HANDLE h = real_create_file(path, access, share, security, how, flags, like); DWORD n;
    if (language && h != INVALID_HANDLE_VALUE && access & GENERIC_WRITE && !_wcsicmp(path, L"disc.txt")) {
        disc_file = h; half = 0;
        real_write_file(h, "\xEF\xBB\xBF", 3, &n, NULL);
    }
    return h;
}
static BOOL WINAPI write_file(HANDLE h, LPCVOID from, DWORD n, LPDWORD written, LPOVERLAPPED at) {
    if (!disc_file || h != disc_file) return real_write_file(h, from, n, written, at);
    char *text = malloc(n + 2), *utf8 = malloc(3 * (n + 1)); wchar_t *w = NULL; int len = 0; BOOL ok = FALSE; DWORD done;
    if (text && utf8) {
        if (half) text[len++] = half;
        memcpy(text + len, from, n); len += n; text[len] = 0;
        half = len - codes_fit(text, len) == 1 ? text[--len] : 0;
        w = from_game(text, len);
    }
    if (w) ok = real_write_file(h, utf8, WideCharToMultiByte(CP_UTF8, 0, w, wcslen(w), utf8, 3 * (n + 1), NULL, NULL), &done, NULL);
    if (ok && written) *written = n;        /* 게임은 자기가 넘긴 바이트 수만큼 적혔는지 본다 */
    free(text); free(utf8); free(w); return ok;
}
static BOOL WINAPI close_handle(HANDLE h) {
    if (h == disc_file) disc_file = NULL;
    return real_close_handle(h);
}

/* ---- 게임 창의 제목 (DxLib이 찾아 쓰는 함수) ---- */

static const wchar_t HINT[] = L"  [F9: 언어 / Language]";
static HWND game_window;
HWND winapi_game_window(void) { return game_window; }
static int title_key = -1;                  /* 번역표에 있는 제목이면 그 열쇠 */

static wchar_t *with_hint(const wchar_t *title) {
    wchar_t *w = calloc(wcslen(title) + sizeof HINT / sizeof *HINT, sizeof *w);
    if (w) { wcscpy(w, title); wcscat(w, HINT); }
    return w;
}
/* 게임이 정한 제목. 언어를 바꿀 때 다시 쓰도록 어느 문장인지 찾아 둔다 */
static wchar_t *game_title(const wchar_t *from) {
    wchar_t *w = from_dxlib(from); char bytes[512];
    if (!w) return NULL;
    title_key = -1;
    if (codes_from_wide(w, bytes, sizeof bytes) > 0)
        for (int lang = 0; lang < strings_languages() && title_key < 0; lang++)
            for (int key = 0; key < strings_count() && title_key < 0; key++)
                if (!strcmp(strings_text(lang, key), bytes)) title_key = key;
    wchar_t *titled = with_hint(w);
    free(w); return titled;
}
void winapi_switch(int lang) {
    language = lang;
    if (!game_window || title_key < 0) return;
    wchar_t *w = from_game(strings_text(lang, title_key), -1), *titled = w ? with_hint(w) : NULL;
    if (titled) SetWindowTextW(game_window, titled);
    free(w); free(titled);
}
static HWND WINAPI dx_create_window(DWORD ex, LPCWSTR class, LPCWSTR text, DWORD style, int x, int y, int cx, int cy, HWND parent, HMENU menu, HINSTANCE module, LPVOID param) {
    int game = !parent && (style & WS_CAPTION) == WS_CAPTION;
    wchar_t *w = game ? game_title(text) : from_dxlib(text);
    HWND h = CreateWindowExW(ex, class, w, style, x, y, cx, cy, parent, menu, module, param);
    if (game && h) game_window = h;
    free(w); return h;
}
static BOOL WINAPI dx_set_window_text(HWND h, LPCWSTR text) {
    wchar_t *w = h == game_window ? game_title(text) : from_dxlib(text); BOOL ok = SetWindowTextW(h, w); free(w); return ok;
}
static int WINAPI dx_message_box(HWND h, LPCWSTR text, LPCWSTR caption, UINT type) {
    wchar_t *t = from_dxlib(text), *c = from_dxlib(caption); int r = MessageBoxW(h, t, c, type); free(t); free(c); return r;
}

/* ---- 파일 이름 ---- */

static BOOL (WINAPI *real_is_directory)(LPCSTR);
static HANDLE (WINAPI *real_find_first)(LPCSTR, LPWIN32_FIND_DATAA);
static BOOL (WINAPI *real_find_next)(HANDLE, LPWIN32_FIND_DATAA);
static BOOL (WINAPI *real_delete)(LPCSTR);
static int (WINAPI *real_to_wide)(UINT, DWORD, LPCCH, int, LPWSTR, int);
static HANDLE our_search;                   /* 게임이 지은 경로로 시작한 찾기 */

int winapi_is_game_path(const char *path) {
    if (!path || *path == '\\' || *path == '/' || (*path && path[1] == ':')) return 0;
    for (; *path; path++) if (*path & 0x80) return 1;
    return 0;
}
static BOOL WINAPI is_directory(LPCSTR path) {
    if (!winapi_is_game_path(path)) return real_is_directory(path);
    wchar_t *w = from_game(path, -1); DWORD a = GetFileAttributesW(w); free(w);
    return a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY;
}
/* 게임이 열 수 있는 이름이면 옮겨 적고 1. 목록에서 고른 파일을 열지 못하면 게임이 꺼지므로, 그런 파일은 없는 것으로 한다 */
static int give_found(const WIN32_FIND_DATAW *from, WIN32_FIND_DATAA *to) {
    enum { ROOM = MAX_PATH - 8 };           /* 게임은 폴더 이름까지 붙인 경로를 260칸에 넣는다 */
    memcpy(to, from, offsetof(WIN32_FIND_DATAA, cFileName));
    *to->cAlternateFileName = 0;
    if (codes_from_wide(from->cFileName, to->cFileName, ROOM) > 0 || codes_from_wide(from->cAlternateFileName, to->cFileName, ROOM) > 0) return 1;
    log_line("skipped a file whose name the game cannot use: %ls", from->cFileName);
    return 0;
}
static BOOL WINAPI find_next(HANDLE h, LPWIN32_FIND_DATAA out) {
    WIN32_FIND_DATAW found;
    if (!h || h != our_search) return real_find_next(h, out);
    do if (!FindNextFileW(h, &found)) return FALSE; while (!give_found(&found, out));
    return TRUE;
}
static HANDLE WINAPI find_first(LPCSTR pattern, LPWIN32_FIND_DATAA out) {
    WIN32_FIND_DATAW found;
    if (!winapi_is_game_path(pattern)) {
        HANDLE h = real_find_first(pattern, out);
        if (h == our_search) our_search = NULL;         /* 닫힌 찾기의 번호가 다시 쓰였다 */
        return h;
    }
    wchar_t *w = from_game(pattern, -1); HANDLE h = FindFirstFileW(w, &found); free(w);
    if (h == INVALID_HANDLE_VALUE) return h;
    our_search = h;
    if (give_found(&found, out) || find_next(h, out)) return h;
    FindClose(h); our_search = NULL; SetLastError(ERROR_FILE_NOT_FOUND);
    return INVALID_HANDLE_VALUE;
}
static BOOL WINAPI delete_file(LPCSTR path) {
    if (!winapi_is_game_path(path)) return real_delete(path);
    wchar_t *w = from_game(path, -1); BOOL ok = DeleteFileW(w); DWORD error = GetLastError(); free(w); SetLastError(error);
    return ok;
}
/* 게임의 fopen과 mkdir이 경로를 유니코드로 바꿀 때 부른다 */
static int WINAPI to_wide(UINT codepage, DWORD flags, LPCCH from, int len, LPWSTR out, int cap) {
    if ((codepage != CP_ACP && codepage != CP_OEMCP) || len != -1 || !winapi_is_game_path(from))
        return real_to_wide(codepage, flags, from, len, out, cap);
    wchar_t *w = from_game(from, -1); int n = w ? wcslen(w) + 1 : 0;
    if (cap && n > cap) { SetLastError(ERROR_INSUFFICIENT_BUFFER); n = 0; }
    if (cap && n) memcpy(out, w, n * sizeof *w);
    free(w); return n;
}

int winapi_install(const Image *im) {
    const struct { const char *dll, *name; void *ours, **original; } table[] = {
        {"USER32.dll", "SetWindowTextA", (void *)set_window_text, NULL}, {"USER32.dll", "GetWindowTextA", (void *)get_window_text, NULL},
        {"USER32.dll", "MessageBoxA", (void *)message_box, NULL}, {"USER32.dll", "CreateWindowExA", (void *)create_window, NULL},
        {"GDI32.dll", "TextOutA", (void *)text_out, NULL},
        {"SHLWAPI.dll", "PathIsDirectoryA", (void *)is_directory, (void **)&real_is_directory},
        {"KERNEL32.dll", "FindFirstFileA", (void *)find_first, (void **)&real_find_first},
        {"KERNEL32.dll", "FindNextFileA", (void *)find_next, (void **)&real_find_next},
        {"KERNEL32.dll", "DeleteFileA", (void *)delete_file, (void **)&real_delete},
        {"KERNEL32.dll", "MultiByteToWideChar", (void *)to_wide, (void **)&real_to_wide},
        {"KERNEL32.dll", "WriteFile", (void *)write_file, (void **)&real_write_file},
        {"KERNEL32.dll", "CreateFileW", (void *)create_file, (void **)&real_create_file},
        {"KERNEL32.dll", "CloseHandle", (void *)close_handle, (void **)&real_close_handle},
    };
    int n = 0;
    for (unsigned i = 0; i < sizeof table / sizeof *table; i++) {
        void **slot = image_import(im, table[i].dll, table[i].name);
        if (!slot) continue;
        if (table[i].original) *table[i].original = *slot;
        n += image_poke(slot, &table[i].ours, sizeof(void *));
    }
    hooks_override("CreateWindowExW", (void *)dx_create_window, NULL);
    hooks_override("SetWindowTextW", (void *)dx_set_window_text, NULL);
    hooks_override("MessageBoxW", (void *)dx_message_box, NULL);
    return n;
}
