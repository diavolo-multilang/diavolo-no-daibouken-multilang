/* 버전 표와 versions 폴더 목록. 해시는 크기와 고친 시각이 같으면 diavo_lang\versions.ini에 적어 둔 것을 쓴다 */
#include "shelf.h"
#include "crypt.h"
#include "dialog.h"
#include "file.h"
#include "folder.h"
#include "install.h"
#include "lang.h"
#include "log.h"
#include "relaunch.h"
#include "settings.h"
#include <shlwapi.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "builds.inc"

enum { SHELF_MAX = 256 };       /* 한 번에 모으는 실행 파일 수. 버전 폴더가 이보다 많은 일은 없다 */

const Build *build_known(const unsigned char md5[16]) {
    for (int i = 0; i < BUILD_COUNT; i++) if (!memcmp(BUILDS[i].md5, md5, 16)) return &BUILDS[i];
    return NULL;
}

static int fits(int written) { return written > 0 && written < MAX_PATH; }     /* swprintf가 잘렸는지 알려 준다 */
static int is_shelf_exe(const wchar_t *name) {                                   /* diavo*.exe. 대소문자는 가리지 않는다 */
    size_t n = wcslen(name);
    return n >= 9 && !_wcsnicmp(name, L"diavo", 5) && !_wcsicmp(name + n - 4, L".exe");
}

/* 섹션 이름의 [나 ]는 INI 파일에서 제대로 읽히지 않으니 그런 이름은 저장하지 않는다 */
static int plain(const wchar_t *section) { return !wcspbrk(section, L"[]"); }
/* 캐시 파일을 쓸 수 있게 한다. 유니코드 머리표(FF FE)로 시작하는 파일이면 그대로 쓴다. 없거나 다른 글자 파일이면
   머리표만 든 새 파일을 임시 이름으로 만들어 옮긴다. 옮기지 못하면 0 */
static int ini_ready(const wchar_t *ini) {
    static const unsigned char bom[2] = {0xFF, 0xFE};
    unsigned char head[2] = {0, 0}; DWORD got = 0; wchar_t tmp[MAX_PATH]; int ok, read_ok;
    HANDLE f = CreateFileW(ini, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        if (GetLastError() != ERROR_FILE_NOT_FOUND) return 0;                          /* 있는데 못 연다. 남이 쓰는 중일 수 있으니 건드리지 않고 이번에는 캐시를 쓰지 않는다 */
    } else {
        read_ok = ReadFile(f, head, 2, &got, NULL);
        CloseHandle(f);
        if (!read_ok) return 0;                                                        /* 있는데 못 읽는다. 건드리지 않는다 */
        if (got == 2 && head[0] == bom[0] && head[1] == bom[1]) return 1;
    }
    if (!fits(swprintf(tmp, MAX_PATH, L"%ls.tmp", ini))) return 0;
    SetFileAttributesW(tmp, FILE_ATTRIBUTE_NORMAL); DeleteFileW(tmp);                  /* 지난번에 남은 임시 파일은 지운다 */
    f = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    ok = WriteFile(f, bom, 2, &got, NULL) && got == 2 && FlushFileBuffers(f);
    ok = CloseHandle(f) && ok;
    if (ok) ok = MoveFileExW(tmp, ini, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) DeleteFileW(tmp);
    return ok;
}
static int stored(const wchar_t *ini, const wchar_t *section, const wchar_t *key, wchar_t *text) {
    GetPrivateProfileStringW(section, key, L"", text, 64, ini);
    return text[0] != 0;
}
/* 저장된 해시. 크기와 고친 시각이 모두 같을 때만 맞는 것으로 본다. 글자가 ASCII 16진수가 아니면 믿지 않는다 */
static int cached(const wchar_t *ini, const wchar_t *section, long long size, unsigned long long stamp, unsigned char md5[16]) {
    wchar_t text[64], want[32]; char hex[33];
    swprintf(want, 32, L"%lld", size);
    if (!stored(ini, section, L"size", text) || wcscmp(text, want)) return 0;
    swprintf(want, 32, L"%016llX", stamp);
    if (!stored(ini, section, L"time", text) || _wcsicmp(text, want)) return 0;
    if (!stored(ini, section, L"md5", text) || wcslen(text) != 32) return 0;
    for (int i = 0; i < 32; i++) {
        if (text[i] > 127) return 0;
        hex[i] = (char)text[i];
    }
    hex[32] = 0;
    return hex_read(hex, md5, 16);
}
/* 해시를 적는다. 옛 해시를 먼저 지우고, 크기와 시각을 쓴 뒤, 해시는 앞이 모두 성공했을 때만 마지막에 쓴다.
   중간에 끊기면 해시가 없어서 다음에 다시 잰다 */
static void store(const wchar_t *ini, const wchar_t *section, long long size, unsigned long long stamp, const unsigned char md5[16]) {
    static const wchar_t digits[] = L"0123456789abcdef";
    wchar_t text[64];
    if (!WritePrivateProfileStringW(section, L"md5", NULL, ini)) return;
    swprintf(text, 64, L"%lld", size);
    if (!WritePrivateProfileStringW(section, L"size", text, ini)) return;
    swprintf(text, 64, L"%016llX", stamp);
    if (!WritePrivateProfileStringW(section, L"time", text, ini)) return;
    for (int i = 0; i < 16; i++) { text[2 * i] = digits[md5[i] >> 4]; text[2 * i + 1] = digits[md5[i] & 15]; }
    text[32] = 0;
    WritePrivateProfileStringW(section, L"md5", text, ini);
}

/* 실행 파일이 알려진 버전이면 그 항목. 모르면 NULL. ini가 NULL이면 캐시 없이 잰다.
   해시는 저장된 것을 쓰고, 없거나 다르면 다시 재서 적어 둔다 */
static const Build *recognise(const wchar_t *ini, const wchar_t *section, const wchar_t *exe) {
    WIN32_FILE_ATTRIBUTE_DATA d; unsigned char md5[16]; size_t n = 0;
    void *data;
    if (!GetFileAttributesExW(exe, GetFileExInfoStandard, &d)) return NULL;
    long long size = (long long)d.nFileSizeHigh << 32 | d.nFileSizeLow;
    unsigned long long stamp = (unsigned long long)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime;
    int use_ini = ini && plain(section) && ini_ready(ini);
    if (!use_ini || !cached(ini, section, size, stamp, md5)) {
        data = file_read(exe, &n);
        int ok = data && crypt_md5(data, n, md5);
        free(data);
        if (!ok) return NULL;
        if (use_ini) store(ini, section, size, stamp, md5);                     /* 못 쓰면 그냥 넘어간다. 답은 같다 */
    }
    return build_known(md5);
}

/* versions\폴더\diavo*.exe를 all[n]부터 모은다. 모은 뒤의 수를 돌려준다. 폴더 안만 본다.
   섹션 이름은 v\를 앞에 붙여 앞 공백이 지워지지 않게 한다 */
static int add_exes(const wchar_t *versions, const wchar_t *folder, const wchar_t *ini, ShelfEntry *all, int n) {
    WIN32_FIND_DATAW d; wchar_t dir[MAX_PATH], pattern[MAX_PATH], section[MAX_PATH];
    if (!fits(swprintf(dir, MAX_PATH, L"%ls\\%ls\\", versions, folder)) || !fits(swprintf(pattern, MAX_PATH, L"%ls*", dir))) return n;
    HANDLE h = FindFirstFileW(pattern, &d);
    if (h == INVALID_HANDLE_VALUE) return n;
    do {
        if (n >= SHELF_MAX || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !is_shelf_exe(d.cFileName)) continue;
        ShelfEntry *e = &all[n];
        if (!fits(swprintf(e->path, MAX_PATH, L"%ls%ls", dir, d.cFileName))) continue;
        if (!fits(swprintf(section, MAX_PATH, L"v\\%ls\\%ls", folder, d.cFileName))) continue;
        wcsncpy(e->name, folder, 63); e->name[63] = 0;
        e->build = recognise(ini, section, e->path);
        n++;
    } while (FindNextFileW(h, &d));
    FindClose(h);
    return n;
}

/* 경로에서 실행 파일이 든 폴더 부분의 길이(끝의 \ 앞까지). 같은 폴더면 길이와 글자가 같다 */
static size_t dir_len(const ShelfEntry *e) { return (size_t)(wcsrchr(e->path, L'\\') - e->path); }
/* 폴더 이름(탐색기 순서), 그다음 폴더 경로, 그다음 실행 파일 이름. 같은 이름이라도 다른 폴더는 섞이지 않는다 */
static int by_name(const void *x, const void *y) {
    const ShelfEntry *a = x, *b = y;
    int c = StrCmpLogicalW(a->name, b->name);
    if (c) return c;
    size_t na = dir_len(a), nb = dir_len(b), m = na < nb ? na : nb;
    c = wcsncmp(a->path, b->path, m);
    if (c) return c;
    if (na != nb) return na < nb ? -1 : 1;
    return StrCmpLogicalW(wcsrchr(a->path, L'\\') + 1, wcsrchr(b->path, L'\\') + 1);
}
static int same_dir(const ShelfEntry *a, const ShelfEntry *b) {
    size_t n = dir_len(a);
    return n == dir_len(b) && !wcsncmp(a->path, b->path, n);
}
/* 한 폴더에 실행 파일이 여럿이면 이름 끝에 " (실행 파일 이름)"을 붙여 구별한다. 폴더 이름은 그 자리만큼 줄인다 */
static void name_with_exe(ShelfEntry *e) {
    wchar_t folder[MAX_PATH], exe[MAX_PATH], suffix[64];
    const wchar_t *dir_end = e->path + dir_len(e), *dir_name = dir_end;
    while (dir_name > e->path && dir_name[-1] != L'\\') dir_name--;
    size_t n = (size_t)(dir_end - dir_name), room;
    wcsncpy(folder, dir_name, n); folder[n] = 0;
    wcscpy(exe, wcsrchr(e->path, L'\\') + 1); exe[wcslen(exe) - 4] = 0;                 /* .exe는 is_shelf_exe가 확인했다 */
    swprintf(suffix, 64, L" (%.30ls)", exe);
    room = 63 - wcslen(suffix);
    if (wcslen(folder) > room) folder[room] = 0;
    swprintf(e->name, 64, L"%ls%ls", folder, suffix);
}

int shelf_list(const wchar_t *home, ShelfEntry *out, int cap) {
    wchar_t versions[MAX_PATH], ini[MAX_PATH], pattern[MAX_PATH];
    WIN32_FIND_DATAW d; HANDLE h; int n = 0, count;
    const wchar_t *cache = ini;
    ShelfEntry *all;
    if (cap <= 0) return 0;
    if (!fits(swprintf(versions, MAX_PATH, L"%lsversions", home))) return 0;
    if (!fits(swprintf(pattern, MAX_PATH, L"%ls\\*", versions))) return 0;
    if (!fits(swprintf(ini, MAX_PATH, L"%lsdiavo_lang\\versions.ini", home))) cache = NULL;   /* 캐시 경로가 너무 길면 캐시 없이 잰다 */
    all = calloc(SHELF_MAX, sizeof *all);
    if (!all) return 0;
    h = FindFirstFileW(pattern, &d);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !wcscmp(d.cFileName, L".") || !wcscmp(d.cFileName, L"..")) continue;
            n = add_exes(versions, d.cFileName, cache, all, n);
        } while (FindNextFileW(h, &d));
        FindClose(h);
    }
    qsort(all, n, sizeof *all, by_name);
    for (int i = 0; i < n;) {                                                        /* 같은 폴더는 정렬하면 붙어 있다 */
        int j = i;
        while (j < n && same_dir(&all[j], &all[i])) j++;
        if (j - i > 1) for (int k = i; k < j; k++) name_with_exe(&all[k]);
        i = j;
    }
    count = n < cap ? n : cap;
    for (int i = 0; i < count; i++) out[i] = all[i];
    free(all);
    return count;
}

static void format_side(wchar_t out[64], const Build *b, int tongue) {
    if (b && b->translated) { wcsncpy(out, lang_name(tongue), 63); out[63] = 0; }
    else if (b && b->date[0]) swprintf(out, 64, L"%hs  日本語", b->date);
    else wcscpy(out, L"日本語");
}
/* home\versions\ 아래의 상대 경로. [versions] last에 적는다 */
static const wchar_t *relative_path(const wchar_t *home, const wchar_t *path) {
    size_t n = wcslen(home) + 9;                                                     /* "<home>versions\" */
    if (wcslen(path) > n) return path + n;
    const wchar_t *slash = wcsrchr(path, L'\\');
    return slash ? slash + 1 : path;
}
/* 주 폴더의 실행 파일도 같은 versions.ini로 알아본다. 알려진 버전이면 그 번호, 모르면 실행 파일 이름 */
static const Build *main_info(const wchar_t *home, wchar_t name[64]) {
    wchar_t exe[1024], ini[MAX_PATH], section[MAX_PATH];
    DWORD len = GetModuleFileNameW(NULL, exe, 1024);
    const wchar_t *base = L"diavo.exe", *slash;
    if (len && len < 1024) { slash = wcsrchr(exe, L'\\'); base = slash ? slash + 1 : exe; }
    const wchar_t *cache = fits(swprintf(ini, MAX_PATH, L"%lsdiavo_lang\\versions.ini", home))
        && fits(swprintf(section, MAX_PATH, L"m\\%ls", base)) ? ini : NULL;
    const Build *b = len && len < 1024 ? recognise(cache, section, exe) : NULL;
    if (b) swprintf(name, 64, L"%hs", b->version);
    else { wcsncpy(name, base, 63); name[63] = 0; }
    return b;
}
/* 고른 다른 버전을 켠다. 번역하지 않는 판에도 우리 winmm.dll을 넣는다: 한국어 윈도우에서 일본어가 깨지지 않게 하는 일은 버전을 가리지 않는다(hooks.c).
   넣지 못해도 실행은 막지 않는다 */
static int start_entry(const wchar_t *home, const ShelfEntry *e) {
    const wchar_t *rel = relative_path(home, e->path);
    wchar_t dir[MAX_PATH]; size_t n = dir_len(e) + 1;
    wmemcpy(dir, e->path, n); dir[n] = 0;
    if (!install_dll(folder_here(L"winmm.dll"), dir)) log_line("shelf: winmm.dll not copied for %ls", rel);
    if (!relaunch(e->path)) { log_line("shelf: could not start %ls", rel); return 0; }
    settings_write(L"versions", L"last", rel);
    return 1;
}

int shelf_run(void) {
    if (folder_shelved() || lang_count() < 2) return 0;
    wchar_t home[1024]; wcsncpy(home, folder_home(L""), 1023); home[1023] = 0;
    ShelfEntry *list = calloc(SHELF_MAX, sizeof *list);
    if (!list) return 0;
    int n = shelf_list(home, list, SHELF_MAX);
    if (n <= 0) { free(list); return 0; }

    DialogRow *rows = calloc((size_t)n + 1, sizeof *rows);
    wchar_t (*sides)[64] = calloc((size_t)n + 1, sizeof *sides);
    if (!rows || !sides) { free(sides); free(rows); free(list); return 0; }

    int tongue = lang_first(GetUserDefaultUILanguage()), selected = 0;
    wchar_t main_name[64], last[64];
    const Build *main_build = main_info(home, main_name);
    format_side(sides[0], main_build, tongue);
    rows[0] = (DialogRow){main_name, sides[0]};
    settings_read(L"versions", L"last", last);
    for (int i = 0; i < n; i++) {
        format_side(sides[i + 1], list[i].build, tongue);
        rows[i + 1] = (DialogRow){list[i].name, sides[i + 1]};
        if (last[0] && !_wcsnicmp(relative_path(home, list[i].path), last, 63)) selected = i + 1;      /* last에는 63자까지만 들어온다 */
    }

    Dialog d = {.title = lang_label(tongue, LABEL_SHELF_TITLE), .foot = lang_label(tongue, LABEL_SHELF_NOTE), .rows = rows, .count = n + 1, .selected = selected};
    int leave = 1;
    for (;;) {
        int picked = dialog_run(NULL, &d);
        if (picked < 0) break;
        if (picked == 0) { settings_write(L"versions", L"last", L""); leave = 0; break; }
        if (start_entry(home, &list[picked - 1])) break;
        d.selected = picked;
    }
    free(sides); free(rows); free(list);
    return leave;
}
