/* 버전 표와 versions 폴더 목록. 해시는 크기와 고친 시각이 같으면 diavo_lang\versions.ini에 적어 둔 것을 쓴다 */
#include "shelf.h"
#include "crypt.h"
#include "file.h"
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
/* 캐시 파일. 없으면 유니코드 머리표(FF FE)만 있는 파일을 만든다. 쓸 수 없으면 0 */
static int ini_ready(const wchar_t *ini) {
    const unsigned char bom[2] = {0xFF, 0xFE};
    DWORD got = 0;
    if (GetFileAttributesW(ini) != INVALID_FILE_ATTRIBUTES) return 1;
    HANDLE f = CreateFileW(ini, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    WriteFile(f, bom, 2, &got, NULL);
    CloseHandle(f);
    if (got != 2) DeleteFileW(ini);                                               /* 머리표가 없는 파일은 남기지 않는다 */
    return got == 2;
}
static int stored(const wchar_t *ini, const wchar_t *section, const wchar_t *key, wchar_t *text) {
    GetPrivateProfileStringW(section, key, L"", text, 64, ini);
    return text[0] != 0;
}
/* 저장된 해시. 크기와 고친 시각이 모두 같을 때만 맞는 것으로 본다 */
static int cached(const wchar_t *ini, const wchar_t *section, long long size, unsigned long long stamp, unsigned char md5[16]) {
    wchar_t text[64], want[32]; char hex[33];
    swprintf(want, 32, L"%lld", size);
    if (!stored(ini, section, L"size", text) || wcscmp(text, want)) return 0;
    swprintf(want, 32, L"%016llX", stamp);
    if (!stored(ini, section, L"time", text) || _wcsicmp(text, want)) return 0;
    if (!stored(ini, section, L"md5", text) || wcslen(text) != 32) return 0;
    for (int i = 0; i < 32; i++) hex[i] = (char)text[i];
    hex[32] = 0;
    return hex_read(hex, md5, 16);
}
static void store(const wchar_t *ini, const wchar_t *section, long long size, unsigned long long stamp, const unsigned char md5[16]) {
    static const wchar_t digits[] = L"0123456789abcdef";
    wchar_t text[64];
    swprintf(text, 64, L"%lld", size); WritePrivateProfileStringW(section, L"size", text, ini);
    swprintf(text, 64, L"%016llX", stamp); WritePrivateProfileStringW(section, L"time", text, ini);
    for (int i = 0; i < 16; i++) { text[2 * i] = digits[md5[i] >> 4]; text[2 * i + 1] = digits[md5[i] & 15]; }
    text[32] = 0; WritePrivateProfileStringW(section, L"md5", text, ini);
}

/* 실행 파일이 알려진 버전이면 그 항목. 모르면 NULL. 해시는 저장된 것을 쓰고, 없거나 다르면 다시 재서 적어 둔다 */
static const Build *recognise(const wchar_t *ini, const wchar_t *section, const wchar_t *exe) {
    WIN32_FILE_ATTRIBUTE_DATA d; unsigned char md5[16]; size_t n = 0;
    void *data;
    if (!GetFileAttributesExW(exe, GetFileExInfoStandard, &d)) return NULL;
    long long size = (long long)d.nFileSizeHigh << 32 | d.nFileSizeLow;
    unsigned long long stamp = (unsigned long long)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime;
    int use_ini = plain(section) && ini_ready(ini);
    if (!use_ini || !cached(ini, section, size, stamp, md5)) {
        data = file_read(exe, &n);
        int ok = data && crypt_md5(data, n, md5);
        free(data);
        if (!ok) return NULL;
        if (use_ini) store(ini, section, size, stamp, md5);                     /* 못 쓰면 그냥 넘어간다. 답은 같다 */
    }
    return build_known(md5);
}

/* versions\폴더\diavo*.exe를 all[n]부터 모은다. 모은 뒤의 수를 돌려준다. 폴더 안만 본다 */
static int add_exes(const wchar_t *versions, const wchar_t *folder, const wchar_t *ini, ShelfEntry *all, int n) {
    WIN32_FIND_DATAW d; wchar_t dir[MAX_PATH], pattern[MAX_PATH], section[MAX_PATH];
    if (!fits(swprintf(dir, MAX_PATH, L"%ls\\%ls\\", versions, folder)) || !fits(swprintf(pattern, MAX_PATH, L"%ls*", dir))) return n;
    HANDLE h = FindFirstFileW(pattern, &d);
    if (h == INVALID_HANDLE_VALUE) return n;
    do {
        if (n >= SHELF_MAX || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !is_shelf_exe(d.cFileName)) continue;
        ShelfEntry *e = &all[n];
        if (!fits(swprintf(e->path, MAX_PATH, L"%ls%ls", dir, d.cFileName))) continue;
        if (!fits(swprintf(section, MAX_PATH, L"%ls\\%ls", folder, d.cFileName))) continue;
        wcsncpy(e->name, folder, 63); e->name[63] = 0;
        e->build = recognise(ini, section, e->path);
        n++;
    } while (FindNextFileW(h, &d));
    FindClose(h);
    return n;
}

/* 폴더 이름(탐색기 순서), 그다음 실행 파일 이름 */
static int by_name(const void *x, const void *y) {
    const ShelfEntry *a = x, *b = y;
    int c = StrCmpLogicalW(a->name, b->name);
    return c ? c : StrCmpLogicalW(wcsrchr(a->path, L'\\') + 1, wcsrchr(b->path, L'\\') + 1);
}
/* 한 폴더에 실행 파일이 여럿이면 이름 뒤에 실행 파일 이름(.exe 뺀 것)을 붙여 구별한다 */
static void name_with_exe(ShelfEntry *e) {
    wchar_t exe[MAX_PATH], folder[64];
    wcscpy(exe, wcsrchr(e->path, L'\\') + 1); exe[wcslen(exe) - 4] = 0;
    wcscpy(folder, e->name);
    swprintf(e->name, 64, L"%ls (%ls)", folder, exe);
}

int shelf_list(const wchar_t *home, ShelfEntry *out, int cap) {
    wchar_t versions[MAX_PATH], ini[MAX_PATH], pattern[MAX_PATH];
    WIN32_FIND_DATAW d; HANDLE h; int n = 0, count;
    ShelfEntry *all;
    if (cap <= 0) return 0;
    if (!fits(swprintf(versions, MAX_PATH, L"%lsversions", home)) || !fits(swprintf(ini, MAX_PATH, L"%lsdiavo_lang\\versions.ini", home))) return 0;
    if (!fits(swprintf(pattern, MAX_PATH, L"%ls\\*", versions))) return 0;
    all = calloc(SHELF_MAX, sizeof *all);
    if (!all) return 0;
    h = FindFirstFileW(pattern, &d);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !wcscmp(d.cFileName, L".") || !wcscmp(d.cFileName, L"..")) continue;
            n = add_exes(versions, d.cFileName, ini, all, n);
        } while (FindNextFileW(h, &d));
        FindClose(h);
    }
    qsort(all, n, sizeof *all, by_name);
    for (int i = 0; i < n;) {                                                        /* 같은 폴더는 정렬하면 붙어 있다 */
        int j = i;
        while (j < n && !wcscmp(all[j].name, all[i].name)) j++;
        if (j - i > 1) for (int k = i; k < j; k++) name_with_exe(&all[k]);
        i = j;
    }
    count = n < cap ? n : cap;
    for (int i = 0; i < count; i++) out[i] = all[i];
    free(all);
    return count;
}
