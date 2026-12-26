/* 자동 설치 도우미(Diavolo-Starter) 단위 시험.
   원본 게임 없이도(DIAVO_GAMES가 비어 있어도) 생성한 압축 파일·폴더로 모든 규칙을 검증한다.
   실제 C:\Games, 바탕 화면, Downloads에는 절대 쓰지 않는다. */
#include "test.h"
#include "crypt.h"
#include "file.h"
#include "folder.h"
#include "install.h"
#include "lang.h"
#include "news.h"
#include "settings.h"
#include "shelf.h"
#include "zip.h"
#include "MinHook.h"
#include "text.h"
#include "archive.h"
#include "plan.h"
#include "apply.h"
#include "window.h"
#include <objbase.h>
#include <shobjidl.h>
#include <shlguid.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static wchar_t root_tmp[MAX_PATH], self_exe[1024];
static HDESK hidden_desk;
static int test_seq;

/* ---- 파일/폴더/PNG 도우미 ---- */
static void wipe(const wchar_t *dir) {
    wchar_t longdir[STARTER_PATH_MAX], pat[STARTER_PATH_MAX], p[STARTER_PATH_MAX];
    WIN32_FIND_DATAW f;
    if (!starter_long_path(dir, longdir)) return;
    size_t n = wcslen(longdir);
    if (n && longdir[n - 1] != L'\\') wcscat(longdir, L"\\");
    swprintf(pat, STARTER_PATH_MAX, L"%ls*", longdir);
    HANDLE h = FindFirstFileW(pat, &f);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..")) continue;
            swprintf(p, STARTER_PATH_MAX, L"%ls%ls", longdir, f.cFileName);
            if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (!(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) wipe(p);
                RemoveDirectoryW(p);
            } else {
                SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(p);
            }
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    longdir[wcslen(longdir) - 1] = 0;
    RemoveDirectoryW(longdir);
}

static void next_dir(wchar_t out[STARTER_PATH_MAX]) {
    swprintf(out, STARTER_PATH_MAX, L"%ls\\case-%d", root_tmp, ++test_seq);
    CreateDirectoryW(out, NULL);
}

static int write_all(const wchar_t *path, const void *data, size_t size) {
    wchar_t lp[STARTER_PATH_MAX];
    if (!starter_long_path(path, lp)) return 0;
    HANDLE f = CreateFileW(lp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    DWORD done = 0;
    int ok = !size || (WriteFile(f, data, (DWORD)size, &done, NULL) && done == size);
    CloseHandle(f);
    return ok;
}

static unsigned char *read_all(const wchar_t *path, size_t *size) {
    wchar_t lp[STARTER_PATH_MAX];
    if (!starter_long_path(path, lp)) return NULL;
    HANDLE f = CreateFileW(lp, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(f, &sz) || sz.QuadPart > (64LL << 20)) { CloseHandle(f); return NULL; }
    unsigned char *buf = malloc((size_t)sz.QuadPart + 1);
    DWORD got = 0;
    int ok = buf && (!sz.QuadPart || (ReadFile(f, buf, (DWORD)sz.QuadPart, &got, NULL) && got == (DWORD)sz.QuadPart));
    CloseHandle(f);
    if (!ok) { free(buf); return NULL; }
    buf[got] = 0;
    if (size) *size = got;
    return buf;
}

static int path_exists(const wchar_t *path) {
    wchar_t lp[STARTER_PATH_MAX];
    return starter_long_path(path, lp) && GetFileAttributesW(lp) != INVALID_FILE_ATTRIBUTES;
}

static int file_eq(const wchar_t *path, const void *want, size_t want_size) {
    size_t n = 0; unsigned char *d = read_all(path, &n);
    int ok = d && n == want_size && (!n || !memcmp(d, want, n));
    free(d);
    return ok;
}

static int sha256_file(const wchar_t *path, unsigned char out[32]) {
    size_t n = 0; unsigned char *d = read_all(path, &n);
    int ok = d && crypt_sha256(d, n, out);
    free(d);
    return ok;
}

/* ---- 생성용 ZIP 빌더 (stored, flags/method/size 자유 지정) ---- */
typedef struct {
    const char *name;
    size_t name_len;
    const void *data;
    size_t size;
    unsigned short flags, method;
    unsigned force_unpacked;  /* 0이 아니면 central directory의 uncompressed size를 강제로 덮음 */
    unsigned force_local_unpacked;
} RawZipEntry;

static unsigned test_crc32(const void *data, size_t n) {
    const unsigned char *p = data; unsigned c = ~0u;
    while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1))); }
    return ~c;
}

typedef struct { unsigned char *buf; size_t len, cap; } Buf;
static void buf_put(Buf *b, const void *data, size_t n) {
    if (b->len + n > b->cap) { b->cap = (b->cap ? b->cap * 2 : 4096) + n; b->buf = realloc(b->buf, b->cap); }
    if (n) memcpy(b->buf + b->len, data, n);
    b->len += n;
}
static void buf_u16(Buf *b, unsigned v) { unsigned char d[2] = {(unsigned char)v, (unsigned char)(v >> 8)}; buf_put(b, d, 2); }
static void buf_u32(Buf *b, unsigned v) { unsigned char d[4] = {(unsigned char)v, (unsigned char)(v >> 8), (unsigned char)(v >> 16), (unsigned char)(v >> 24)}; buf_put(b, d, 4); }

static unsigned char *build_zip(const RawZipEntry *entries, int count, size_t *out_size) {
    Buf b = {0};
    unsigned *offs = calloc((size_t)(count + 1), sizeof *offs);
    for (int i = 0; i < count; i++) {
        size_t nlen = entries[i].name_len ? entries[i].name_len : strlen(entries[i].name);
        unsigned crc = test_crc32(entries[i].data, entries[i].size);
        unsigned lu = entries[i].force_local_unpacked ? entries[i].force_local_unpacked : (unsigned)entries[i].size;
        offs[i] = (unsigned)b.len;
        buf_u32(&b, 0x04034b50); buf_u16(&b, 20); buf_u16(&b, entries[i].flags); buf_u16(&b, entries[i].method);
        buf_u32(&b, 0); buf_u32(&b, crc); buf_u32(&b, (unsigned)entries[i].size); buf_u32(&b, lu);
        buf_u16(&b, (unsigned)nlen); buf_u16(&b, 0);
        buf_put(&b, entries[i].name, nlen);
        buf_put(&b, entries[i].data, entries[i].size);
    }
    unsigned cd = (unsigned)b.len;
    for (int i = 0; i < count; i++) {
        size_t nlen = entries[i].name_len ? entries[i].name_len : strlen(entries[i].name);
        unsigned crc = test_crc32(entries[i].data, entries[i].size);
        unsigned cu = entries[i].force_unpacked ? entries[i].force_unpacked : (unsigned)entries[i].size;
        buf_u32(&b, 0x02014b50); buf_u16(&b, 20); buf_u16(&b, 20); buf_u16(&b, entries[i].flags); buf_u16(&b, entries[i].method);
        buf_u32(&b, 0); buf_u32(&b, crc); buf_u32(&b, (unsigned)entries[i].size); buf_u32(&b, cu);
        buf_u16(&b, (unsigned)nlen); buf_u16(&b, 0); buf_u16(&b, 0); buf_u16(&b, 0); buf_u16(&b, 0); buf_u32(&b, 0);
        buf_u32(&b, offs[i]);
        buf_put(&b, entries[i].name, nlen);
    }
    unsigned clen = (unsigned)b.len - cd;
    buf_u32(&b, 0x06054b50); buf_u32(&b, 0); buf_u16(&b, (unsigned)count); buf_u16(&b, (unsigned)count);
    buf_u32(&b, clen); buf_u32(&b, cd); buf_u16(&b, 0);
    free(offs);
    *out_size = b.len;
    return b.buf;
}

/* 우리 로더 표시가 든 가짜 번역 묶음 zip을 만든다 */
static unsigned char *make_pkg_zip(const char *ver, const char *ko_body, size_t *out_size) {
    static const wchar_t mark[] = L"Diavolo multi-language loader";
    unsigned char dll[160] = {0};
    snprintf((char *)dll, 32, "MZ our loader %s", ver);
    memcpy(dll + 32, mark, sizeof mark - sizeof *mark);
    size_t dll_len = 32 + sizeof mark - sizeof *mark;

    unsigned char h_dll[32], h_ko[32];
    CHECK(crypt_sha256(dll, dll_len, h_dll));
    CHECK(crypt_sha256(ko_body, strlen(ko_body), h_ko));
    char vtxt[512]; int pos = snprintf(vtxt, sizeof vtxt, "version: %s\n", ver);
    for (int i = 0; i < 32; i++) pos += snprintf(vtxt + pos, sizeof vtxt - (size_t)pos, "%02x", h_ko[i]);
    pos += snprintf(vtxt + pos, sizeof vtxt - (size_t)pos, "  diavo_lang/ko.txt\n");
    for (int i = 0; i < 32; i++) pos += snprintf(vtxt + pos, sizeof vtxt - (size_t)pos, "%02x", h_dll[i]);
    pos += snprintf(vtxt + pos, sizeof vtxt - (size_t)pos, "  winmm.dll\n");

    RawZipEntry items[3] = {
        {"winmm.dll", 0, dll, dll_len, 0, 0, 0, 0},
        {"diavo_lang/ko.txt", 0, ko_body, strlen(ko_body), 0, 0, 0, 0},
        {"diavo_lang/version.txt", 0, vtxt, (size_t)pos, 0, 0, 0, 0},
    };
    return build_zip(items, 3, out_size);
}

/* 테스트용 가짜 빌드 표 (실제 게임 파일 없이 동작) */
static const char FAKE_EXE_10[] = "FAKE_DIAVO_EXE_0_16_10_ORIGINAL_BYTES";
static const char FAKE_EXE_03[] = "FAKE_DIAVO_EXE_0_16_03_ORIGINAL_BYTES";
static const char FAKE_EXE_12[] = "FAKE_DIAVO_EXE_0_16_12_THE_RUN_BYTES";
static const char FAKE_EXE_15[] = "FAKE_DIAVO_EXE_0_15_JAPANESE_ONLY";
static Build fake_builds[4];

static void setup_fake_builds(void) {
    CHECK(crypt_md5(FAKE_EXE_10, strlen(FAKE_EXE_10), fake_builds[0].md5));
    fake_builds[0].version = "0.16-10"; fake_builds[0].date = ""; fake_builds[0].translated = 1;
    CHECK(crypt_md5(FAKE_EXE_03, strlen(FAKE_EXE_03), fake_builds[1].md5));
    fake_builds[1].version = "0.16-03"; fake_builds[1].date = ""; fake_builds[1].translated = 1;
    CHECK(crypt_md5(FAKE_EXE_12, strlen(FAKE_EXE_12), fake_builds[2].md5));
    fake_builds[2].version = "0.16-12 The Run"; fake_builds[2].date = ""; fake_builds[2].translated = 1;
    CHECK(crypt_md5(FAKE_EXE_15, strlen(FAKE_EXE_15), fake_builds[3].md5));
    fake_builds[3].version = "0.15"; fake_builds[3].date = "2015-11-21"; fake_builds[3].translated = 0;
    starter_set_extra_builds(fake_builds, 4);
}

/* 최소 유효 32비트 PE 파일을 메모리에 만든다 (번역 패치 감지 시험용) */
static unsigned char *make_fake_pe(int with_kr_section, int with_locale_dll, size_t *out_size) {
    size_t sz = 0x2000;
    unsigned char *b = calloc(1, sz);
    IMAGE_DOS_HEADER *dos = (void *)b;
    dos->e_magic = IMAGE_DOS_SIGNATURE;
    dos->e_lfanew = 0x80;
    IMAGE_NT_HEADERS32 *nt = (void *)(b + 0x80);
    nt->Signature = IMAGE_NT_SIGNATURE;
    nt->FileHeader.Machine = IMAGE_FILE_MACHINE_I386;
    nt->FileHeader.NumberOfSections = with_kr_section ? 2 : 1;
    nt->FileHeader.SizeOfOptionalHeader = sizeof(IMAGE_OPTIONAL_HEADER32);
    nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR32_MAGIC;
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    memcpy(s[0].Name, ".rdata", 6);
    s[0].VirtualAddress = 0x1000; s[0].Misc.VirtualSize = 0x400; s[0].PointerToRawData = 0x400; s[0].SizeOfRawData = 0x400;
    /* CP932 "ディアボロの大冒険" */
    static const unsigned char title_sjis[] = {0x83,0x66,0x83,0x42,0x83,0x41,0x83,0x7B,0x83,0x8D,0x82,0xCC,0x91,0xE5,0x96,0x60,0x8C,0xAF,0};
    memcpy(b + 0x400, title_sjis, sizeof title_sjis);
    if (with_locale_dll) memcpy(b + 0x440, "diavo_locale.dll", 17);
    if (with_kr_section) {
        memcpy(s[1].Name, ".kr", 3);
        s[1].VirtualAddress = 0x2000; s[1].Misc.VirtualSize = 0x400; s[1].PointerToRawData = 0x800; s[1].SizeOfRawData = 0x400;
    }
    *out_size = sz;
    return b;
}

/* ---- 1. 언어와 문구 ---- */
static void lang_selection_and_texts(void) {
    CHECK_INT(starter_lang_from_win(MAKELANGID(LANG_KOREAN, SUBLANG_DEFAULT)), STARTER_KO);
    CHECK_INT(starter_lang_from_win(MAKELANGID(LANG_JAPANESE, SUBLANG_DEFAULT)), STARTER_JA);
    CHECK_INT(starter_lang_from_win(MAKELANGID(LANG_ENGLISH, SUBLANG_DEFAULT)), STARTER_EN);
    CHECK_INT(starter_lang_from_win(MAKELANGID(LANG_FRENCH, SUBLANG_DEFAULT)), STARTER_EN);
    CHECK_INT(starter_lang_from_code(L"ko", 0x0409), STARTER_KO);
    CHECK_INT(starter_lang_from_code(L"ja", 0x0409), STARTER_JA);
    CHECK_INT(starter_lang_from_code(L"en", 0x0412), STARTER_EN);
    for (int l = 0; l < STARTER_LANG_COUNT; l++) {
        for (int id = 0; id < STR_COUNT; id++) {
            const wchar_t *t = starter_text((StarterLang)l, (StarterStr)id);
            CHECK(t != NULL && t[0] != 0);
            if (t) CHECK(wcsstr(t, L"\\Users\\") == NULL && wcsstr(t, L"/Users/") == NULL);
        }
    }
}

/* ---- 2. 경로 검증 ---- */
static void path_security_validation(void) {
    wchar_t out[260]; int is_dir = 0;
    static const wchar_t *const good[] = {
        L"diavo.exe", L"data/0.mid", L"data/", L"ディアボロの大冒険/data/0.mid",
        L"한글 폴더/sub\\file.dat", L"console/file.txt", L"a/com10.dat"
    };
    static const wchar_t *const bad[] = {
        L"", L"/", L"\\", L"/etc/passwd", L"\\windows\\a", L"C:\\a", L"C:a", L"a:stream", L"diavo.exe:$DATA",
        L"..", L"../a", L"a/../b", L"a/..", L".", L"./a", L"a/./b", L"a//b", L"a\\\\b",
        L"CON", L"con.txt", L"PRN.dat", L"AUX", L"NUL.mid", L"COM1", L"com9.txt", L"COM0", L"LPT1.dat", L"lpt9",
        L"a/CON.txt", L"a/foo ", L"a/foo.", L"a/bar./c", L"a/bar /c", L"a/b<c", L"a/b>c", L"a/b*c", L"a/b?c",
        L"a/b|c", L"a/b\"c", L"a/\001b", L"a/\nb"
    };
    for (int i = 0; i < (int)(sizeof good / sizeof *good); i++)
        CHECK(starter_clean_relpath(good[i], out, &is_dir));
    CHECK(starter_clean_relpath(L"data/", out, &is_dir) && is_dir == 1 && !wcscmp(out, L"data"));
    CHECK(starter_clean_relpath(L"a/b/c.mid", out, &is_dir) && is_dir == 0 && !wcscmp(out, L"a\\b\\c.mid"));
    for (int i = 0; i < (int)(sizeof bad / sizeof *bad); i++)
        if (starter_clean_relpath(bad[i], out, &is_dir)) { printf("  accepted bad path: %ls\n", bad[i]); CHECK(0); }
}

/* ---- 3. CP932(0x5C 포함) · UTF-8 · 중첩 깊이 · 150개 이상 항목 · 입력 불변 ---- */
static void archive_cp932_utf8_nesting_and_many_entries(void) {
    setup_fake_builds();
    wchar_t dir[STARTER_PATH_MAX], zp[STARTER_PATH_MAX];
    next_dir(dir);

    /* CP932 이름 (UTF-8 플래그 없음), 둘째 바이트가 0x5C인 'ソ'(83 5C)와 '表'(95 5C) 포함 */
    const char *cp932_dir = "\x83\x66\x83\x42\x83\x41\x83\x7B\x83\x8D\x83\x5C\x95\x5C";
    char n_exe[200], n_dat[200], n_mids[150][200];
    snprintf(n_exe, sizeof n_exe, "%s/diavo.exe", cp932_dir);
    snprintf(n_dat, sizeof n_dat, "%s/data.dat", cp932_dir);
    RawZipEntry entries[152];
    entries[0] = (RawZipEntry){n_exe, 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0};
    entries[1] = (RawZipEntry){n_dat, 0, "DATA_CONTENT", 12, 0, 0, 0, 0};
    for (int i = 0; i < 150; i++) {
        snprintf(n_mids[i], sizeof n_mids[i], "%s/data/track_%03d_long_name_aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.mid", cp932_dir, i);
        entries[2 + i] = (RawZipEntry){n_mids[i], 0, "MThd", 4, 0, 0, 0, 0};
    }
    size_t zsz = 0; unsigned char *zb = build_zip(entries, 152, &zsz);
    swprintf(zp, STARTER_PATH_MAX, L"%ls\\cp932_한글.zip", dir);
    CHECK(write_all(zp, zb, zsz)); free(zb);
    unsigned char before_sha[32], after_sha[32];
    CHECK(sha256_file(zp, before_sha));

    StarterSource src = {0};
    CHECK_INT(starter_inspect(zp, &src, NULL), INPUT_OK);
    CHECK(src.build != NULL && !strcmp(src.build->version, "0.16-10") && src.build->translated == 1);
    CHECK_INT(src.file_count, 152);
    starter_source_close(&src);
    CHECK(sha256_file(zp, after_sha) && !memcmp(before_sha, after_sha, 32));

    /* UTF-8 플래그(0x800) + 깊이 2 (outer/inner/diavo.exe) */
    RawZipEntry nest2[2] = {
        {"outer/\xeb\x94\x94\xec\x95\x84\xeb\xb3\xbc\xeb\xa1\x9c/diavo.exe", 0, FAKE_EXE_12, strlen(FAKE_EXE_12), 0x800, 0, 0, 0},
        {"outer/\xeb\x94\x94\xec\x95\x84\xeb\xb3\xbc\xeb\xa1\x9c/data.dat", 0, "D", 1, 0x800, 0, 0, 0},
    };
    zb = build_zip(nest2, 2, &zsz);
    swprintf(zp, STARTER_PATH_MAX, L"%ls\\utf8_depth2.zip", dir);
    CHECK(write_all(zp, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(zp, &src, NULL), INPUT_OK);
    CHECK(src.build != NULL && !strcmp(src.build->version, "0.16-12 The Run") && src.build->translated == 1);
    starter_source_close(&src);

    /* 깊이 3 (a/b/c/diavo.exe)은 거절 */
    RawZipEntry nest3[2] = {
        {"a/b/c/diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0},
        {"a/b/c/data.dat", 0, "D", 1, 0, 0, 0, 0},
    };
    zb = build_zip(nest3, 2, &zsz);
    swprintf(zp, STARTER_PATH_MAX, L"%ls\\depth3.zip", dir);
    CHECK(write_all(zp, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(zp, &src, NULL), INPUT_NO_EXE);
    starter_source_close(&src);

    wipe(dir);
}

/* ---- 4. 암호 zip · 7z · rar · lzh · 악성/깨진 zip ---- */
static void archive_rejects_unsupported_and_hostile(void) {
    setup_fake_builds();
    wchar_t dir[STARTER_PATH_MAX], p[STARTER_PATH_MAX];
    StarterSource src = {0};
    next_dir(dir);

    /* 7z, rar4, rar5, lzh */
    static const unsigned char sig_7z[] = {0x37,0x7A,0xBC,0xAF,0x27,0x1C,0,0,0,0};
    static const unsigned char sig_rar4[] = {0x52,0x61,0x72,0x21,0x1A,0x07,0x00,0,0,0};
    static const unsigned char sig_rar5[] = {0x52,0x61,0x72,0x21,0x1A,0x07,0x01,0x00,0,0};
    static const unsigned char sig_lzh[] = {0x20,0x10,'-','l','h','5','-',0,0,0};
    const struct { const wchar_t *name; const unsigned char *sig; size_t len; } nonzips[] = {
        {L"a.7z", sig_7z, sizeof sig_7z}, {L"a.rar", sig_rar4, sizeof sig_rar4},
        {L"b.rar", sig_rar5, sizeof sig_rar5}, {L"a.lzh", sig_lzh, sizeof sig_lzh},
        {L"fake_ext.bin", sig_7z, sizeof sig_7z}, {L"fake_rar.zip", sig_rar5, sizeof sig_rar5}
    };
    for (int i = 0; i < (int)(sizeof nonzips / sizeof *nonzips); i++) {
        swprintf(p, STARTER_PATH_MAX, L"%ls\\%ls", dir, nonzips[i].name);
        CHECK(write_all(p, nonzips[i].sig, nonzips[i].len));
        CHECK_INT(starter_inspect(p, &src, NULL), INPUT_NEED_UNPACK);
        starter_source_close(&src);
    }

    /* 암호 zip (bit 0) & 미지원 압축 방식 (method 12) */
    size_t zsz = 0; unsigned char *zb;
    RawZipEntry enc[2] = {
        {"data/", 0, "", 0, 0, 0, 0, 0},
        {"diavo.exe", 0, FAKE_EXE_03, strlen(FAKE_EXE_03), 0x09, 0, 0, 0},
    };
    zb = build_zip(enc, 2, &zsz);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\enc.zip", dir); CHECK(write_all(p, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(p, &src, NULL), INPUT_NEED_UNPACK); starter_source_close(&src);

    RawZipEntry unsup = {"diavo.exe", 0, FAKE_EXE_03, strlen(FAKE_EXE_03), 0, 12, 0, 0};
    zb = build_zip(&unsup, 1, &zsz);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\unsup.zip", dir); CHECK(write_all(p, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(p, &src, NULL), INPUT_NEED_UNPACK); starter_source_close(&src);

    /* 악성 경로들 */
    static const char *const evil_names[] = {
        "../evil.txt", "game/../../evil.txt", "/abs.txt", "C:/evil.txt", "game/CON.txt", "game/NUL",
        "game/foo ", "game/foo.", "game/diavo.exe:stream"
    };
    for (int i = 0; i < (int)(sizeof evil_names / sizeof *evil_names); i++) {
        RawZipEntry e[3] = {
            {"game/diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0},
            {"game/data.dat", 0, "D", 1, 0, 0, 0, 0},
            {evil_names[i], 0, "X", 1, 0, 0, 0, 0},
        };
        zb = build_zip(e, 3, &zsz);
        swprintf(p, STARTER_PATH_MAX, L"%ls\\evil_%d.zip", dir, i); CHECK(write_all(p, zb, zsz)); free(zb);
        CHECK_INT(starter_inspect(p, &src, NULL), INPUT_HOSTILE);
        starter_source_close(&src);
    }

    /* 대소문자만 다른 중복 이름 */
    RawZipEntry dup[3] = {
        {"game/diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0},
        {"game/data.dat", 0, "D", 1, 0, 0, 0, 0},
        {"game/DATA.DAT", 0, "E", 1, 0, 0, 0, 0},
    };
    zb = build_zip(dup, 3, &zsz);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\dup.zip", dir); CHECK(write_all(p, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(p, &src, NULL), INPUT_HOSTILE); starter_source_close(&src);

    /* 파일과 폴더 이름 충돌 */
    RawZipEntry col[3] = {
        {"game/diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0},
        {"game/data", 0, "X", 1, 0, 0, 0, 0},
        {"game/data/0.mid", 0, "Y", 1, 0, 0, 0, 0},
    };
    zb = build_zip(col, 3, &zsz);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\col.zip", dir); CHECK(write_all(p, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(p, &src, NULL), INPUT_HOSTILE); starter_source_close(&src);

    /* 거짓 크기 & 집 폭탄(선언 크기 > 256MB) */
    RawZipEntry lie = {"diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, (unsigned)strlen(FAKE_EXE_10), (unsigned)strlen(FAKE_EXE_10) + 1};
    zb = build_zip(&lie, 1, &zsz);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\lie.zip", dir); CHECK(write_all(p, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(p, &src, NULL), INPUT_BAD_ARCHIVE); starter_source_close(&src);

    RawZipEntry bomb = {"diavo.exe", 0, "x", 1, 0, 8, 300u << 20, 300u << 20};
    zb = build_zip(&bomb, 1, &zsz);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\bomb.zip", dir); CHECK(write_all(p, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(p, &src, NULL), INPUT_TOO_BIG); starter_source_close(&src);

    /* 여러 폴더에 diavo.exe */
    RawZipEntry multi[4] = {
        {"a/diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0},
        {"a/data.dat", 0, "D", 1, 0, 0, 0, 0},
        {"b/diavo.exe", 0, FAKE_EXE_03, strlen(FAKE_EXE_03), 0, 0, 0, 0},
        {"b/data.dat", 0, "D", 1, 0, 0, 0, 0},
    };
    zb = build_zip(multi, 4, &zsz);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\multi.zip", dir); CHECK(write_all(p, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(p, &src, NULL), INPUT_MULTIPLE_EXES); starter_source_close(&src);

    /* 0.16에 data.dat 누락 */
    RawZipEntry nodat = {"diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0};
    zb = build_zip(&nodat, 1, &zsz);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\nodat.zip", dir); CHECK(write_all(p, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(p, &src, NULL), INPUT_MISSING_DATA); starter_source_close(&src);

    wipe(dir);
}

/* ---- 5. 파일 걸러내기 & 로그 ---- */
static void archive_filters_foreign_and_dangerous_files(void) {
    setup_fake_builds();
    wchar_t dir[STARTER_PATH_MAX], zp[STARTER_PATH_MAX], dst[STARTER_PATH_MAX], p[STARTER_PATH_MAX];
    next_dir(dir);

    RawZipEntry items[] = {
        {"game/diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0},
        {"game/data.dat", 0, "DATA", 4, 0, 0, 0, 0},
        {"game/data/0.mid", 0, "MIDI", 4, 0, 0, 0, 0},
        {"game/evil.exe", 0, "MZ", 2, 0, 0, 0, 0},
        {"game/winmm.dll", 0, "FOREIGN_WINMM", 13, 0, 0, 0, 0},
        {"game/diavo_locale.dll", 0, "LOCALE", 6, 0, 0, 0, 0},
        {"game/run.cmd", 0, "echo hi", 7, 0, 0, 0, 0},
        {"game/bad.scr", 0, "SCR", 3, 0, 0, 0, 0},
        {"game/diavo_lang/ko.txt", 0, "OLD", 3, 0, 0, 0, 0},
        {"outside.txt", 0, "OUT", 3, 0, 0, 0, 0},
    };
    size_t zsz = 0; unsigned char *zb = build_zip(items, 10, &zsz);
    swprintf(zp, STARTER_PATH_MAX, L"%ls\\mixed.zip", dir); CHECK(write_all(zp, zb, zsz)); free(zb);

    StarterSource src = {0};
    CHECK_INT(starter_inspect(zp, &src, NULL), INPUT_OK);
    CHECK_INT(src.file_count, 3);
    CHECK_INT(src.skipped_count, 7);

    size_t pkgsz = 0; unsigned char *pkg = make_pkg_zip("2026.12.5", "ko v5", &pkgsz);
    StarterEnv env = {0}; starter_env_default(&env);
    swprintf(dst, STARTER_PATH_MAX, L"%ls\\target", dir);
    StarterPlan plan = {0};
    starter_plan(&env, &src, dst, pkg, pkgsz, &plan);
    CHECK_INT(plan.status, PLAN_NEW_MAIN);
    StarterProgress prog = {0}; ApplyResult res = {0};
    CHECK_INT(starter_apply(&env, &src, &plan, pkg, pkgsz, &prog, &res), APPLY_OK);
    CHECK_INT(res.skipped_count, 7);

    swprintf(p, STARTER_PATH_MAX, L"%ls\\evil.exe", dst); CHECK(!path_exists(p));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_locale.dll", dst); CHECK(!path_exists(p));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\run.cmd", dst); CHECK(!path_exists(p));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\bad.scr", dst); CHECK(!path_exists(p));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\outside.txt", dst); CHECK(!path_exists(p));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\winmm.dll", dst); CHECK(starter_is_our_dll(p) == 1);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_lang\\ko.txt", dst); CHECK(file_eq(p, "ko v5", 5));
    /* starter.log에 건너뛴 파일이 적혀 있고 PC 경로나 사용자 이름은 없다 */
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_lang\\starter.log", dst);
    size_t lsz = 0; unsigned char *log = read_all(p, &lsz); CHECK(log != NULL);
    if (log) {
        CHECK(strstr((char *)log, "evil.exe") != NULL);
        CHECK(strstr((char *)log, "winmm.dll") != NULL);
        CHECK(strstr((char *)log, "diavo_locale.dll") != NULL);
        CHECK(strstr((char *)log, "run.cmd") != NULL);
        CHECK(strstr((char *)log, "bad.scr") != NULL);
        CHECK(strstr((char *)log, ":\\") == NULL);
        free(log);
    }
    free(pkg); starter_source_close(&src); wipe(dir);
}

/* ---- 6. 버전 표 조회 & 다른 번역으로 고쳐진 exe 구분 ---- */
static void identifies_versions_and_patched_exe(void) {
    /* 실제 docs/versions.tsv 표 검증 (가짜 표 없이) */
    starter_set_extra_builds(NULL, 0);
    starter_set_extra_unwraps(NULL, 0);
    CHECK(starter_build_count() >= 130);
    unsigned char md5[16];
    CHECK(hex_read("cdabc2a2644077cfb11c8f7a36435999", md5, 16));
    const Build *b = starter_find_build(md5);
    CHECK(b != NULL && !strcmp(b->version, "0.16-10") && b->translated == 1);
    CHECK(hex_read("efe26dc065d4fa7ffe3edbc2142fecb7", md5, 16));
    b = starter_find_build(md5);
    CHECK(b != NULL && !strcmp(b->version, "0.16-03") && b->translated == 1);
    CHECK(hex_read("6562942706e4bacb95407a1148ac3f09", md5, 16));
    b = starter_find_build(md5);
    CHECK(b != NULL && !strncmp(b->version, "0.16-12", 7));
    CHECK(hex_read("7141db715d00e7ca445ae9967a95e6d6", md5, 16));
    b = starter_find_build(md5);
    CHECK(b != NULL && !strcmp(b->version, "0.08") && b->translated == 0);
    /* 모음집 unwrap 표에 0.16-10과 0.16-12가 등록되어 있고 SBR MD5를 알아본다 */
    CHECK(hex_read("f7b8a75dda19c1d21d507cc53d742d0b", md5, 16));
    const ExeUnwrap *u10 = starter_find_unwrap(md5, 7621120);
    CHECK(u10 != NULL && u10->orig_size == 7620608 && u10->patch_count == 22);
    CHECK(hex_read("5542df6f6577ff4c2254f32e54f1380d", md5, 16));
    const ExeUnwrap *u12 = starter_find_unwrap(md5, 7643648);
    CHECK(u12 != NULL && u12->orig_size == 7643136 && u12->patch_count == 21);
    CHECK(hex_read("f457e1b6fad50edfacbfb494b34188ba", md5, 16));
    CHECK(starter_is_sbr_md5(md5) == 1);
    /* 안내 문구 확인: 기존 한글판(세이브 이어하기), SBR(지원 안 함 + 폴더 안내), 여러 게임 폴더 */
    for (int l = 0; l < STARTER_LANG_COUNT; l++) {
        CHECK(starter_text((StarterLang)l, STR_ERR_SBR_UNSUPPORTED)[0] != 0);
        CHECK(wcsstr(starter_text((StarterLang)l, STR_ERR_SBR_UNSUPPORTED), L"diavo-0.16-10") != NULL);
        CHECK(wcsstr(starter_text((StarterLang)l, STR_ERR_SBR_UNSUPPORTED), L"diavo-the-run") != NULL);
    }
    CHECK(wcsstr(starter_text(STARTER_KO, STR_ERR_PATCHED_EXE), L"세이브") != NULL);
    CHECK(wcsstr(starter_text(STARTER_EN, STR_ERR_PATCHED_EXE), L"save") != NULL);
    CHECK(wcsstr(starter_text(STARTER_JA, STR_ERR_PATCHED_EXE), L"セーブ") != NULL);

    wchar_t dir[STARTER_PATH_MAX], zp[STARTER_PATH_MAX];
    StarterSource src = {0};
    next_dir(dir);

    /* .kr 섹션이 있는 가짜 한글 패치 PE → INPUT_PATCHED_EXE */
    size_t pesz = 0, zsz = 0;
    unsigned char *pe_kr = make_fake_pe(1, 0, &pesz);
    RawZipEntry e1[2] = {{"diavo.exe", 0, pe_kr, pesz, 0, 0, 0, 0}, {"data.dat", 0, "D", 1, 0, 0, 0, 0}};
    unsigned char *zb = build_zip(e1, 2, &zsz);
    swprintf(zp, STARTER_PATH_MAX, L"%ls\\kr_patch.zip", dir); CHECK(write_all(zp, zb, zsz)); free(zb); free(pe_kr);
    CHECK_INT(starter_inspect(zp, &src, NULL), INPUT_PATCHED_EXE); starter_source_close(&src);

    /* diavo_locale.dll을 가리키는 PE → INPUT_PATCHED_EXE */
    unsigned char *pe_loc = make_fake_pe(0, 1, &pesz);
    RawZipEntry e2[2] = {{"diavo.exe", 0, pe_loc, pesz, 0, 0, 0, 0}, {"data.dat", 0, "D", 1, 0, 0, 0, 0}};
    zb = build_zip(e2, 2, &zsz);
    swprintf(zp, STARTER_PATH_MAX, L"%ls\\loc_patch.zip", dir); CHECK(write_all(zp, zb, zsz)); free(zb); free(pe_loc);
    CHECK_INT(starter_inspect(zp, &src, NULL), INPUT_PATCHED_EXE); starter_source_close(&src);

    /* 전혀 모르는 실행 파일 → INPUT_UNKNOWN_EXE */
    RawZipEntry e3[2] = {{"diavo.exe", 0, "NOT_A_KNOWN_EXE_AT_ALL", 22, 0, 0, 0, 0}, {"data.dat", 0, "D", 1, 0, 0, 0, 0}};
    zb = build_zip(e3, 2, &zsz);
    swprintf(zp, STARTER_PATH_MAX, L"%ls\\unknown.zip", dir); CHECK(write_all(zp, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(zp, &src, NULL), INPUT_UNKNOWN_EXE); starter_source_close(&src);

    /* PC에 기존 한글판(DIAVO_EXE_KR)이 있으면 실제로도 INPUT_PATCHED_EXE로 가려내는지 본다 */
    const wchar_t *kr_exe = _wgetenv(L"DIAVO_EXE_KR");
    if (kr_exe && path_exists(kr_exe)) {
        wchar_t kr_dir[STARTER_PATH_MAX]; wcscpy(kr_dir, kr_exe);
        wchar_t *sl = wcsrchr(kr_dir, L'\\'); if (sl) *sl = 0;
        CHECK_INT(starter_inspect(kr_dir, &src, NULL), INPUT_PATCHED_EXE);
        starter_source_close(&src);
    }
    wipe(dir);
}

/* ---- 6b. 모음집 래퍼 복원, diavo_locale 및 lc 폴더 제외, 드롭 폴더 세이브 복사 ---- */
static void collection_unwrap_and_dropped_saves(void) {
    setup_fake_builds();
    wchar_t dir[STARTER_PATH_MAX], coldir[STARTER_PATH_MAX], p[STARTER_PATH_MAX], dst[STARTER_PATH_MAX];
    next_dir(dir);

    unsigned char wrapped[1024];
    size_t orig_len = strlen(FAKE_EXE_10);
    memcpy(wrapped, FAKE_EXE_10, orig_len);
    wrapped[5] = 'X'; wrapped[12] = 'Y'; /* 헤더 바이트 변조 + 뒤에 512바이트 추가 */
    memset(wrapped + orig_len, 0xCC, 512);
    size_t wrap_len = orig_len + 512;
    BytePatch fake_patches[2] = {{5, (unsigned char)FAKE_EXE_10[5]}, {12, (unsigned char)FAKE_EXE_10[12]}};
    ExeUnwrap fake_unwrap = {0};
    CHECK(crypt_md5(wrapped, wrap_len, fake_unwrap.wrapped_md5));
    fake_unwrap.wrapped_size = wrap_len;
    memcpy(fake_unwrap.orig_md5, fake_builds[0].md5, 16);
    fake_unwrap.orig_size = orig_len;
    fake_unwrap.patches = fake_patches;
    fake_unwrap.patch_count = 2;
    starter_set_extra_unwraps(&fake_unwrap, 1);

    swprintf(coldir, STARTER_PATH_MAX, L"%ls\\col_10", dir); CreateDirectoryW(coldir, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\data", coldir); CreateDirectoryW(p, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\lc", coldir); CreateDirectoryW(p, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo.exe", coldir); CHECK(write_all(p, wrapped, wrap_len));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\data.dat", coldir); CHECK(write_all(p, "COLDATA", 7));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\data\\0.mid", coldir); CHECK(write_all(p, "CM", 2));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_locale.dll", coldir); CHECK(write_all(p, "DLL", 3));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_locale.ini", coldir); CHECK(write_all(p, "INI", 3));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_locale.tsv", coldir); CHECK(write_all(p, "TSV", 3));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\lc\\ko.txt", coldir); CHECK(write_all(p, "LC", 2));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\lc\\extra.dat", coldir); CHECK(write_all(p, "LD", 2));
    /* 드롭 폴더의 세이브 파일들 (00.dat, 01*.dat, 02*.dat, 03*.dat) */
    swprintf(p, STARTER_PATH_MAX, L"%ls\\00.dat", coldir); CHECK(write_all(p, "S00", 3));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\01.dat", coldir); CHECK(write_all(p, "S01", 3));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\01n.dat", coldir); CHECK(write_all(p, "S01N", 4));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\02e.dat", coldir); CHECK(write_all(p, "S02E", 4));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\03.dat", coldir); CHECK(write_all(p, "S03", 3));

    unsigned char in_exe_before[32], in_exe_after[32];
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo.exe", coldir); CHECK(sha256_file(p, in_exe_before));

    StarterSource src = {0};
    CHECK_INT(starter_inspect(coldir, &src, NULL), INPUT_OK);
    CHECK(src.unwrap != NULL && src.build != NULL && !strcmp(src.build->version, "0.16-10"));
    CHECK(!memcmp(src.md5, fake_builds[0].md5, 16));

    size_t pkgsz = 0; unsigned char *pkg = make_pkg_zip("2026.12.5", "ko v5", &pkgsz);
    StarterEnv env = {0}; starter_env_default(&env);
    swprintf(dst, STARTER_PATH_MAX, L"%ls\\col_dst", dir);
    StarterPlan plan = {0}; starter_plan(&env, &src, dst, pkg, pkgsz, &plan);
    CHECK_INT(plan.status, PLAN_NEW_MAIN);
    StarterProgress prog = {0}; ApplyResult res = {0};
    CHECK_INT(starter_apply(&env, &src, &plan, pkg, pkgsz, &prog, &res), APPLY_OK);
    /* 복사본의 diavo.exe는 원본 크기·원본 내용으로 복원되고, 입력 폴더의 diavo.exe는 바이트 그대로다 */
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo.exe", dst); CHECK(file_eq(p, FAKE_EXE_10, orig_len));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo.exe", coldir); CHECK(sha256_file(p, in_exe_after) && !memcmp(in_exe_before, in_exe_after, 32));
    /* diavo_locale.*와 lc\는 복사되지 않는다 */
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_locale.dll", dst); CHECK(!path_exists(p));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_locale.ini", dst); CHECK(!path_exists(p));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_locale.tsv", dst); CHECK(!path_exists(p));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\lc", dst); CHECK(!path_exists(p));
    /* 새 대상 폴더에는 드롭 폴더의 세이브(00, 01*, 02*, 03*)가 그대로 복사된다 */
    swprintf(p, STARTER_PATH_MAX, L"%ls\\00.dat", dst); CHECK(file_eq(p, "S00", 3));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\01.dat", dst); CHECK(file_eq(p, "S01", 3));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\01n.dat", dst); CHECK(file_eq(p, "S01N", 4));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\02e.dat", dst); CHECK(file_eq(p, "S02E", 4));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\03.dat", dst); CHECK(file_eq(p, "S03", 3));

    /* 기존 게임의 세이브를 바꾼 뒤 다른 세이브가 든 폴더를 다시 놓아도 기존 세이브는 절대 건드리지 않는다 */
    swprintf(p, STARTER_PATH_MAX, L"%ls\\01.dat", dst); CHECK(write_all(p, "EXISTING_SAVE", 13));
    starter_plan(&env, &src, dst, pkg, pkgsz, &plan);
    CHECK_INT(plan.status, PLAN_UPDATE_TRANS);
    CHECK_INT(starter_apply(&env, &src, &plan, pkg, pkgsz, &prog, &res), APPLY_OK);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\01.dat", dst); CHECK(file_eq(p, "EXISTING_SAVE", 13));

    /* 복원 뒤 MD5가 원본과 맞지 않으면 거절한다 */
    fake_unwrap.orig_md5[0] ^= 1;
    starter_source_close(&src);
    CHECK_INT(starter_inspect(coldir, &src, NULL), INPUT_UNKNOWN_EXE);
    starter_source_close(&src);
    starter_set_extra_unwraps(NULL, 0);
    free(pkg);
    wipe(dir);
}

/* ---- 6c. Fix Round 1: versions\ 무시, 기존 대상 세이브 안내, 언어별 글꼴, 공백 버전명과 버전 고르기 ---- */
static void versions_folder_ignored_when_top_exe_exists(void) {
    setup_fake_builds();
    wchar_t dir[STARTER_PATH_MAX], p[STARTER_PATH_MAX];
    StarterSource src = {0};
    next_dir(dir);

    /* 1. 폴더: 주 게임 + versions\0.16-03\diavo.exe + diavo_lang → 주 게임(0.16-10)으로 받아들인다 */
    wchar_t gdir[STARTER_PATH_MAX];
    swprintf(gdir, STARTER_PATH_MAX, L"%ls\\with_versions", dir); CreateDirectoryW(gdir, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\data", gdir); CreateDirectoryW(p, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_lang", gdir); CreateDirectoryW(p, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\versions", gdir); CreateDirectoryW(p, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\versions\\0.16-03", gdir); CreateDirectoryW(p, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo.exe", gdir); CHECK(write_all(p, FAKE_EXE_10, strlen(FAKE_EXE_10)));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\data.dat", gdir); CHECK(write_all(p, "D10", 3));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_lang\\settings.ini", gdir); CHECK(write_all(p, "[loader]\r\nlanguage=ko\r\n", 23));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\versions\\0.16-03\\diavo.exe", gdir); CHECK(write_all(p, FAKE_EXE_03, strlen(FAKE_EXE_03)));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\versions\\0.16-03\\data.dat", gdir); CHECK(write_all(p, "D03", 3));

    CHECK_INT(starter_inspect(gdir, &src, NULL), INPUT_OK);
    CHECK(src.build != NULL && !strcmp(src.build->version, "0.16-10"));
    CHECK_INT(src.has_saves, 0);
    starter_source_close(&src);

    /* 2. 폴더: versions\ 없는 평범한 폴더도 정상 */
    wchar_t plain[STARTER_PATH_MAX];
    swprintf(plain, STARTER_PATH_MAX, L"%ls\\plain", dir); CreateDirectoryW(plain, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo.exe", plain); CHECK(write_all(p, FAKE_EXE_10, strlen(FAKE_EXE_10)));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\data.dat", plain); CHECK(write_all(p, "D10", 3));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\01.dat", plain); CHECK(write_all(p, "SAVE", 4));
    CHECK_INT(starter_inspect(plain, &src, NULL), INPUT_OK);
    CHECK(src.build != NULL && !strcmp(src.build->version, "0.16-10"));
    CHECK_INT(src.has_saves, 1);
    starter_source_close(&src);

    /* 3. zip: 루트에 diavo.exe + versions/0.16-03/diavo.exe (순서가 versions 먼저여도 통과) */
    size_t zsz = 0; unsigned char *zb;
    RawZipEntry z_root_v[4] = {
        {"versions/0.16-03/diavo.exe", 0, FAKE_EXE_03, strlen(FAKE_EXE_03), 0, 0, 0, 0},
        {"versions/0.16-03/data.dat", 0, "D03", 3, 0, 0, 0, 0},
        {"diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0},
        {"data.dat", 0, "D10", 3, 0, 0, 0, 0},
    };
    zb = build_zip(z_root_v, 4, &zsz);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\root_vers.zip", dir); CHECK(write_all(p, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(p, &src, NULL), INPUT_OK);
    CHECK(src.build != NULL && !strcmp(src.build->version, "0.16-10"));
    starter_source_close(&src);

    /* 4. zip: 최상위 폴더 하나 + versions/0.16-03/diavo.exe */
    RawZipEntry z_top_v[5] = {
        {"Diavolo/versions/0.16-03/diavo.exe", 0, FAKE_EXE_03, strlen(FAKE_EXE_03), 0, 0, 0, 0},
        {"Diavolo/versions/0.16-03/data.dat", 0, "D03", 3, 0, 0, 0, 0},
        {"Diavolo/diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0},
        {"Diavolo/data.dat", 0, "D10", 3, 0, 0, 0, 0},
        {"Diavolo/00.dat", 0, "S0", 2, 0, 0, 0, 0},
    };
    zb = build_zip(z_top_v, 5, &zsz);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\top_vers.zip", dir); CHECK(write_all(p, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(p, &src, NULL), INPUT_OK);
    CHECK(src.build != NULL && !strcmp(src.build->version, "0.16-10"));
    CHECK_INT(src.has_saves, 1);
    starter_source_close(&src);

    /* 5. zip: versions 없는 최상위 폴더 하나 */
    RawZipEntry z_top_no_v[2] = {
        {"Diavolo/diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0},
        {"Diavolo/data.dat", 0, "D10", 3, 0, 0, 0, 0},
    };
    zb = build_zip(z_top_no_v, 2, &zsz);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\top_plain.zip", dir); CHECK(write_all(p, zb, zsz)); free(zb);
    CHECK_INT(starter_inspect(p, &src, NULL), INPUT_OK);
    CHECK_INT(src.has_saves, 0);
    starter_source_close(&src);

    /* 6. 공통 주 게임 없이 나란히 있는 두 게임(폴더 & zip)은 여전히 INPUT_MULTIPLE_EXES */
    wchar_t side[STARTER_PATH_MAX];
    swprintf(side, STARTER_PATH_MAX, L"%ls\\side_by_side", dir); CreateDirectoryW(side, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\g1", side); CreateDirectoryW(p, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\g2", side); CreateDirectoryW(p, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\g1\\diavo.exe", side); CHECK(write_all(p, FAKE_EXE_10, strlen(FAKE_EXE_10)));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\g2\\diavo.exe", side); CHECK(write_all(p, FAKE_EXE_03, strlen(FAKE_EXE_03)));
    CHECK_INT(starter_inspect(side, &src, NULL), INPUT_MULTIPLE_EXES);
    starter_source_close(&src);

    /* versions가 아닌 하위 폴더에 다른 게임이 있어도 여전히 거절 */
    wchar_t nonver[STARTER_PATH_MAX];
    swprintf(nonver, STARTER_PATH_MAX, L"%ls\\nonver", dir); CreateDirectoryW(nonver, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\other", nonver); CreateDirectoryW(p, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo.exe", nonver); CHECK(write_all(p, FAKE_EXE_10, strlen(FAKE_EXE_10)));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\other\\diavo.exe", nonver); CHECK(write_all(p, FAKE_EXE_03, strlen(FAKE_EXE_03)));
    CHECK_INT(starter_inspect(nonver, &src, NULL), INPUT_MULTIPLE_EXES);
    starter_source_close(&src);

    wipe(dir);
}

static DWORD WINAPI chooser_driver_thread(void *arg) {
    (void)arg; SetThreadDesktop(hidden_desk);
    HWND w = NULL;
    for (DWORD t0 = GetTickCount(); GetTickCount() - t0 < 10000; Sleep(20)) {
        w = FindWindowW(L"DiavoDialogWindow", NULL);
        if (w && IsWindowVisible(w)) break;
        w = NULL;
    }
    if (w) {
        Sleep(20);
        PostMessageW(w, WM_KEYDOWN, VK_DOWN, 0); Sleep(30);
        PostMessageW(w, WM_KEYDOWN, VK_RETURN, 0);
    }
    return 0;
}

static void confirm_saves_note_fonts_and_spaced_version_chooser(void) {
    /* 1. 확인 창 세이브 안내: PLAN_UPDATE_TRANS / PLAN_NEWER_INSTALLED + has_saves일 때만 표시 */
    for (int l = 0; l < STARTER_LANG_COUNT; l++) {
        const wchar_t *note = starter_text((StarterLang)l, STR_CONFIRM_SAVES_KEPT);
        CHECK(note && note[0] != 0);
        wchar_t buf[1024];
        PlanStatus states[4] = {PLAN_NEW_MAIN, PLAN_ADD_VERSION, PLAN_UPDATE_TRANS, PLAN_NEWER_INSTALLED};
        for (int s = 0; s < 4; s++) {
            for (int hs = 0; hs < 2; hs++) {
                starter_format_confirm_body((StarterLang)l, states[s], 1, hs, L"C:\\Games\\Diavolo", L"0.16-12 The Run", L"2026.12.9", buf, 1024);
                int expect = hs && (states[s] == PLAN_UPDATE_TRANS || states[s] == PLAN_NEWER_INSTALLED);
                CHECK_INT(wcsstr(buf, note) != NULL, expect);
            }
        }
    }

    /* 2. 언어별 UI 글꼴 선택 */
    const wchar_t *f_ko = starter_ui_font_face(STARTER_KO);
    const wchar_t *f_en = starter_ui_font_face(STARTER_EN);
    const wchar_t *f_ja = starter_ui_font_face(STARTER_JA);
    CHECK(f_ko && (!_wcsicmp(f_ko, L"맑은 고딕") || !_wcsicmp(f_ko, L"Malgun Gothic")));
    CHECK(f_en && (!_wcsicmp(f_en, L"Segoe UI") || !_wcsicmp(f_en, L"맑은 고딕")));
    CHECK(f_ja && (!_wcsicmp(f_ja, L"Yu Gothic UI") || !_wcsicmp(f_ja, L"Meiryo UI") || !_wcsicmp(f_ja, L"맑은 고딕")));

    /* 3. 공백이 든 버전명("0.16-12 The Run") → 폴더 이름 + 버전 고르기(shelf_list)가 공백을 그대로 다룬다 */
    setup_fake_builds();
    wchar_t dir[STARTER_PATH_MAX], z10[STARTER_PATH_MAX], z12[STARTER_PATH_MAX], dst[STARTER_PATH_MAX], home_slash[STARTER_PATH_MAX], p[STARTER_PATH_MAX];
    next_dir(dir);
    size_t zsz = 0, pkgsz = 0;
    unsigned char *pkg = make_pkg_zip("2026.12.5", "ko v5", &pkgsz);
    RawZipEntry e10[2] = {{"g/diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0}, {"g/data.dat", 0, "D10", 3, 0, 0, 0, 0}};
    RawZipEntry e12[2] = {{"g/diavo.exe", 0, FAKE_EXE_12, strlen(FAKE_EXE_12), 0, 0, 0, 0}, {"g/data.dat", 0, "D12", 3, 0, 0, 0, 0}};
    unsigned char *zb;
    zb = build_zip(e10, 2, &zsz); swprintf(z10, STARTER_PATH_MAX, L"%ls\\10.zip", dir); CHECK(write_all(z10, zb, zsz)); free(zb);
    zb = build_zip(e12, 2, &zsz); swprintf(z12, STARTER_PATH_MAX, L"%ls\\12.zip", dir); CHECK(write_all(z12, zb, zsz)); free(zb);

    StarterSource s10 = {0}, s12 = {0};
    CHECK_INT(starter_inspect(z10, &s10, NULL), INPUT_OK);
    CHECK_INT(starter_inspect(z12, &s12, NULL), INPUT_OK);
    CHECK(s12.build && !strcmp(s12.build->version, "0.16-12 The Run") && s12.build->translated == 1);

    StarterEnv env = {0}; starter_env_default(&env);
    swprintf(dst, STARTER_PATH_MAX, L"%ls\\Diavolo", dir);
    StarterPlan plan = {0}; StarterProgress prog = {0}; ApplyResult res = {0};
    starter_plan(&env, &s10, dst, pkg, pkgsz, &plan);
    CHECK_INT(starter_apply(&env, &s10, &plan, pkg, pkgsz, &prog, &res), APPLY_OK);

    starter_plan(&env, &s12, dst, pkg, pkgsz, &plan);
    CHECK_INT(plan.status, PLAN_ADD_VERSION);
    CHECK(!wcscmp(plan.version_folder, L"0.16-12 The Run"));
    wchar_t confirm_buf[1024];
    starter_format_confirm_body(STARTER_KO, plan.status, 1, 0, dst, plan.version_folder, L"", confirm_buf, 1024);
    CHECK(wcsstr(confirm_buf, L"0.16-12 The Run") != NULL);
    CHECK_INT(starter_apply(&env, &s12, &plan, pkg, pkgsz, &prog, &res), APPLY_OK);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\versions\\0.16-12 The Run\\diavo.exe", dst);
    CHECK(file_eq(p, FAKE_EXE_12, strlen(FAKE_EXE_12)));

    /* 로더의 버전 고르기 목록(shelf_list)과 실제 창(shelf_run)이 공백이 든 "0.16-12 The Run" 폴더를 그대로 다룬다 */
    swprintf(home_slash, STARTER_PATH_MAX, L"%ls\\", dst);
    ShelfEntry shelf[8];
    int sn = shelf_list(home_slash, shelf, 8);
    CHECK_INT(sn, 1);
    if (sn == 1) {
        CHECK(!wcscmp(shelf[0].name, L"0.16-12 The Run"));
        CHECK(!_wcsicmp(shelf[0].path, p));
    }

    /* shelf_run까지 실제 선택·실행·last 저장 확인 (실행 가능한 self_exe를 versions\0.16-12 The Run\diavo.exe로 교체) */
    wchar_t lang_dir[STARTER_PATH_MAX], ko_dst[STARTER_PATH_MAX], ini_p[STARTER_PATH_MAX], dll_p[STARTER_PATH_MAX], child_out[STARTER_PATH_MAX];
    swprintf(lang_dir, STARTER_PATH_MAX, L"%ls\\diavo_lang\\", dst);
    swprintf(ko_dst, STARTER_PATH_MAX, L"%lsko.txt", lang_dir);
    CHECK(CopyFileW(L"translations\\ko.header.txt", ko_dst, FALSE));
    { FILE *kf = _wfopen(ko_dst, L"ab"); CHECK(kf && fputs("\nはい\tOK\n", kf) >= 0 && !fclose(kf)); }
    swprintf(dll_p, STARTER_PATH_MAX, L"%ls\\winmm.dll", dst);
    swprintf(ini_p, STARTER_PATH_MAX, L"%ls\\diavo_lang\\settings.ini", dst);
    folder_at(dll_p); settings_open(ini_p); settings_write(L"loader", L"language", L"ko");
    CHECK(lang_load_all(lang_dir) >= 2);
    CHECK(CopyFileW(self_exe, p, FALSE));
    swprintf(child_out, STARTER_PATH_MAX, L"%ls\\chooser_child.txt", dir);
    SetEnvironmentVariableW(L"DIAVO_STARTER_CHOOSER_OUT", child_out);
    HANDLE ct = CreateThread(NULL, 0, chooser_driver_thread, NULL, 0, NULL); CHECK(ct != NULL);
    CHECK_INT(shelf_run(), 1);
    if (ct) { WaitForSingleObject(ct, 10000); CloseHandle(ct); }
    SetEnvironmentVariableW(L"DIAVO_STARTER_CHOOSER_OUT", NULL);
    wchar_t saved_last[64] = L"";
    settings_read(L"versions", L"last", saved_last);
    CHECK(!wcscmp(saved_last, L"0.16-12 The Run\\diavo.exe"));
    int saw_child = 0;
    for (int i = 0; i < 60 && !saw_child; i++) {
        size_t csz = 0; unsigned char *cd = read_all(child_out, &csz);
        if (cd) { saw_child = strstr((char *)cd, "0.16-12 The Run") != NULL; free(cd); }
        if (!saw_child) Sleep(30);
    }
    CHECK(saw_child);

    free(pkg); starter_source_close(&s10); starter_source_close(&s12);
    wipe(dir);
}

/* ---- 7. 기본 자리, 여유 공간, 실행 중 감지, 버전 추가·재설치·새 번역 보호 ---- */
static int deny_dir(const wchar_t *p) { (void)p; return 0; }
static int allow_dir(const wchar_t *p) { (void)p; return 1; }
static int tiny_space(const wchar_t *p, unsigned long long *out) { (void)p; *out = 1024; return 1; }

static void target_rules_versions_saves_and_running(void) {
    setup_fake_builds();
    wchar_t dir[STARTER_PATH_MAX], dst[STARTER_PATH_MAX], z10[STARTER_PATH_MAX], z03[STARTER_PATH_MAX], z15[STARTER_PATH_MAX], p[STARTER_PATH_MAX];
    next_dir(dir);

    /* 기본 자리 선택 (주입) */
    StarterEnv env = {0}; starter_env_default(&env);
    wcscpy(env.primary_default, L"X:\\Prim\\Diavolo");
    wcscpy(env.fallback_default, L"X:\\Fall\\Diavolo");
    wchar_t picked[STARTER_PATH_MAX];
    env.can_use_dir = allow_dir; starter_default_target(&env, picked); CHECK(!wcscmp(picked, L"X:\\Prim\\Diavolo"));
    env.can_use_dir = deny_dir; starter_default_target(&env, picked); CHECK(!wcscmp(picked, L"X:\\Fall\\Diavolo"));
    env.can_use_dir = NULL;

    /* 0.16-10, 0.16-03, 0.15(일본어 전용) 압축 파일 생성 */
    size_t zsz = 0, pkg5_sz = 0, pkg6_sz = 0;
    unsigned char *pkg5 = make_pkg_zip("2026.12.5", "ko v5", &pkg5_sz);
    unsigned char *pkg6 = make_pkg_zip("2026.12.6", "ko v6", &pkg6_sz);
    RawZipEntry e10[3] = {{"g/diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0}, {"g/data.dat", 0, "D10", 3, 0, 0, 0, 0}, {"g/data/0.mid", 0, "M10", 3, 0, 0, 0, 0}};
    RawZipEntry e03[3] = {{"g/diavo.exe", 0, FAKE_EXE_03, strlen(FAKE_EXE_03), 0, 0, 0, 0}, {"g/data.dat", 0, "D03", 3, 0, 0, 0, 0}, {"g/data/0.mid", 0, "M03", 3, 0, 0, 0, 0}};
    RawZipEntry e15[2] = {{"g/diavo.exe", 0, FAKE_EXE_15, strlen(FAKE_EXE_15), 0, 0, 0, 0}, {"g/data.dat", 0, "D15", 3, 0, 0, 0, 0}};
    unsigned char *zb;
    zb = build_zip(e10, 3, &zsz); swprintf(z10, STARTER_PATH_MAX, L"%ls\\10.zip", dir); CHECK(write_all(z10, zb, zsz)); free(zb);
    zb = build_zip(e03, 3, &zsz); swprintf(z03, STARTER_PATH_MAX, L"%ls\\03.zip", dir); CHECK(write_all(z03, zb, zsz)); free(zb);
    zb = build_zip(e15, 2, &zsz); swprintf(z15, STARTER_PATH_MAX, L"%ls\\15.zip", dir); CHECK(write_all(z15, zb, zsz)); free(zb);

    StarterSource s10 = {0}, s03 = {0}, s15 = {0};
    CHECK_INT(starter_inspect(z10, &s10, NULL), INPUT_OK);
    CHECK_INT(starter_inspect(z03, &s03, NULL), INPUT_OK);
    CHECK_INT(starter_inspect(z15, &s15, NULL), INPUT_OK);
    CHECK(s15.build && s15.build->translated == 0);

    /* 여유 공간 부족 → PLAN_NO_SPACE, 폴더를 만들지 않는다 */
    swprintf(dst, STARTER_PATH_MAX, L"%ls\\Diavolo", dir);
    env.free_space = tiny_space;
    StarterPlan plan = {0};
    starter_plan(&env, &s10, dst, pkg5, pkg5_sz, &plan);
    CHECK_INT(plan.status, PLAN_NO_SPACE); CHECK(!path_exists(dst));
    env.free_space = NULL;

    /* 다른 파일이 든 비어 있지 않은 폴더 → PLAN_DIR_NOT_EMPTY */
    swprintf(p, STARTER_PATH_MAX, L"%ls\\other_dir", dir); CreateDirectoryW(p, NULL);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\other_dir\\memo.txt", dir); CHECK(write_all(p, "hi", 2));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\other_dir", dir);
    starter_plan(&env, &s10, p, pkg5, pkg5_sz, &plan);
    CHECK_INT(plan.status, PLAN_DIR_NOT_EMPTY);

    /* 1. 첫 설치 (0.16-10 + v5) */
    starter_plan(&env, &s10, dst, pkg5, pkg5_sz, &plan);
    CHECK_INT(plan.status, PLAN_NEW_MAIN);
    StarterProgress prog = {0}; ApplyResult res = {0};
    CHECK_INT(starter_apply(&env, &s10, &plan, pkg5, pkg5_sz, &prog, &res), APPLY_OK);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo.exe", dst); CHECK(file_eq(p, FAKE_EXE_10, strlen(FAKE_EXE_10)));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_lang\\ko.txt", dst); CHECK(file_eq(p, "ko v5", 5));

    /* 플레이어의 세이브와 settings.ini를 둔다 */
    swprintf(p, STARTER_PATH_MAX, L"%ls\\01.dat", dst); CHECK(write_all(p, "SAVE_BYTES_01", 13));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_lang\\settings.ini", dst); CHECK(write_all(p, "[loader]\r\nlanguage=ko\r\n", 23));

    /* 2. 같은 버전에 더 새 번역(v6) → 게임·세이브·settings.ini 바이트 그대로, 번역만 v6로 */
    starter_plan(&env, &s10, dst, pkg6, pkg6_sz, &plan);
    CHECK_INT(plan.status, PLAN_UPDATE_TRANS);
    CHECK_INT(starter_apply(&env, &s10, &plan, pkg6, pkg6_sz, &prog, &res), APPLY_OK);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_lang\\ko.txt", dst); CHECK(file_eq(p, "ko v6", 5));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\01.dat", dst); CHECK(file_eq(p, "SAVE_BYTES_01", 13));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_lang\\settings.ini", dst); CHECK(file_eq(p, "[loader]\r\nlanguage=ko\r\n", 23));

    /* 3. 같은 버전에 더 옛 번역(v5) → 더 새 번역(v6)을 덮어쓰지 않는다! */
    starter_plan(&env, &s10, dst, pkg5, pkg5_sz, &plan);
    CHECK_INT(plan.status, PLAN_NEWER_INSTALLED);
    CHECK_INT(starter_apply(&env, &s10, &plan, pkg5, pkg5_sz, &prog, &res), APPLY_NEWER_KEPT);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_lang\\ko.txt", dst); CHECK(file_eq(p, "ko v6", 5));

    /* 4. 다른 버전(0.16-03) → versions\0.16-03에 추가, 더 새 번역(v6)은 그대로 유지 */
    starter_plan(&env, &s03, dst, pkg5, pkg5_sz, &plan);
    CHECK_INT(plan.status, PLAN_ADD_VERSION);
    CHECK(!wcscmp(plan.version_folder, L"0.16-03"));
    CHECK_INT(starter_apply(&env, &s03, &plan, pkg5, pkg5_sz, &prog, &res), APPLY_OK);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\versions\\0.16-03\\diavo.exe", dst); CHECK(file_eq(p, FAKE_EXE_03, strlen(FAKE_EXE_03)));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\versions\\0.16-03\\winmm.dll", dst); CHECK(starter_is_our_dll(p) == 1);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_lang\\ko.txt", dst); CHECK(file_eq(p, "ko v6", 5));  /* v5로 낮추지 않음 */
    swprintf(p, STARTER_PATH_MAX, L"%ls\\versions\\0.16-03\\01.dat", dst); CHECK(write_all(p, "SAVE_03", 7));

    /* 5. 이미 versions\0.16-03에 있는 같은 버전(0.16-03)을 다시 놓으면 세이브 그대로 */
    starter_plan(&env, &s03, dst, pkg6, pkg6_sz, &plan);
    CHECK_INT(plan.status, PLAN_UPDATE_TRANS);
    CHECK_INT(starter_apply(&env, &s03, &plan, pkg6, pkg6_sz, &prog, &res), APPLY_OK);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\versions\\0.16-03\\01.dat", dst); CHECK(file_eq(p, "SAVE_03", 7));

    /* 6. 일본어 전용 알려진 버전(0.15) → versions\0.15에 추가 */
    starter_plan(&env, &s15, dst, pkg6, pkg6_sz, &plan);
    CHECK_INT(plan.status, PLAN_ADD_VERSION);
    CHECK_INT(starter_apply(&env, &s15, &plan, pkg6, pkg6_sz, &prog, &res), APPLY_OK);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\versions\\0.15\\diavo.exe", dst); CHECK(file_eq(p, FAKE_EXE_15, strlen(FAKE_EXE_15)));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\versions\\0.15\\winmm.dll", dst); CHECK(starter_is_our_dll(p) == 1);

    /* 7. target에서 실행 중인 게임 감지 (자식 프로세스로 실제 sleep 실행, 옆 폴더 Diavolo2는 무시) */
    wchar_t run_exe[STARTER_PATH_MAX], sibling[STARTER_PATH_MAX], sib_exe[STARTER_PATH_MAX], cmd[STARTER_PATH_MAX];
    swprintf(sibling, STARTER_PATH_MAX, L"%ls\\Diavolo2", dir); CreateDirectoryW(sibling, NULL);
    swprintf(sib_exe, STARTER_PATH_MAX, L"%ls\\diavo.exe", sibling); CHECK(CopyFileW(self_exe, sib_exe, FALSE));
    STARTUPINFOW si = {.cb = sizeof si}; PROCESS_INFORMATION pi = {0};
    SetEnvironmentVariableW(L"DIAVO_STARTER_SLEEP_CHILD", L"1");
    swprintf(cmd, STARTER_PATH_MAX, L"\"%ls\"", sib_exe);
    CHECK(CreateProcessW(sib_exe, cmd, NULL, NULL, FALSE, 0, NULL, sibling, &si, &pi));
    CHECK_INT(starter_running_in(dst), 0);                                /* 옆 폴더 Diavolo2는 대상이 아니다 */
    TerminateProcess(pi.hProcess, 0); WaitForSingleObject(pi.hProcess, 5000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);

    swprintf(run_exe, STARTER_PATH_MAX, L"%ls\\versions\\0.16-03\\diavo_run.exe", dst);
    CHECK(CopyFileW(self_exe, run_exe, FALSE));
    swprintf(cmd, STARTER_PATH_MAX, L"\"%ls\"", run_exe);
    CHECK(CreateProcessW(run_exe, cmd, NULL, NULL, FALSE, 0, NULL, dst, &si, &pi));
    CHECK_INT(starter_running_in(dst), 1);
    starter_plan(&env, &s10, dst, pkg6, pkg6_sz, &plan);
    CHECK_INT(plan.status, PLAN_RUNNING);
    TerminateProcess(pi.hProcess, 0); WaitForSingleObject(pi.hProcess, 5000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    SetEnvironmentVariableW(L"DIAVO_STARTER_SLEEP_CHILD", NULL);

    free(pkg5); free(pkg6);
    starter_source_close(&s10); starter_source_close(&s03); starter_source_close(&s15);
    wipe(dir);
}

/* ---- 8. 긴 비ASCII 폴더 입력 & 취소 & 잠긴 파일 롤백 & 중간 실패 정리 ---- */
static BOOL (WINAPI *real_MoveFileExW)(LPCWSTR, LPCWSTR, DWORD);
static int fail_next_dir_move;
static BOOL WINAPI hooked_MoveFileExW(LPCWSTR a, LPCWSTR b, DWORD f) {
    if (fail_next_dir_move && wcsstr(a, L".diavolo-tmp-")) {
        fail_next_dir_move = 0; SetLastError(ERROR_DISK_FULL); return FALSE;
    }
    return real_MoveFileExW(a, b, f);
}

static void long_unicode_folder_cancel_and_rollback(void) {
    setup_fake_builds();
    wchar_t dir[STARTER_PATH_MAX], deep[STARTER_PATH_MAX], dst[STARTER_PATH_MAX], p[STARTER_PATH_MAX];
    next_dir(dir);

    /* 260자를 넘는 한글+일본어 입력 폴더 */
    wcscpy(deep, dir);
    for (int i = 0; i < 7; i++) {
        wcscat(deep, L"\\긴한글폴더_日本語フォルダ_0123456789_abcdef");
        wchar_t lp[STARTER_PATH_MAX]; CHECK(starter_long_path(deep, lp));
        CHECK(CreateDirectoryW(lp, NULL) || GetLastError() == ERROR_ALREADY_EXISTS);
    }
    CHECK(wcslen(deep) > 260);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\data", deep);
    { wchar_t lp[STARTER_PATH_MAX]; starter_long_path(p, lp); CHECK(CreateDirectoryW(lp, NULL)); }
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo.exe", deep); CHECK(write_all(p, FAKE_EXE_10, strlen(FAKE_EXE_10)));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\data.dat", deep); CHECK(write_all(p, "LONGDATA", 8));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\data\\0.mid", deep); CHECK(write_all(p, "M0", 2));

    StarterSource src = {0};
    CHECK_INT(starter_inspect(deep, &src, NULL), INPUT_OK);
    CHECK(src.build && !strcmp(src.build->version, "0.16-10"));

    size_t pkgsz = 0; unsigned char *pkg = make_pkg_zip("2026.12.5", "ko v5", &pkgsz);
    StarterEnv env = {0}; starter_env_default(&env);

    /* 1. 취소하면 아무것도 남기지 않는다 */
    swprintf(dst, STARTER_PATH_MAX, L"%ls\\cancelled", dir);
    StarterPlan plan = {0}; starter_plan(&env, &src, dst, pkg, pkgsz, &plan);
    StarterProgress prog = {.cancel = 1}; ApplyResult res = {0};
    CHECK_INT(starter_apply(&env, &src, &plan, pkg, pkgsz, &prog, &res), APPLY_CANCELLED);
    CHECK(!path_exists(dst));

    /* 2. 최종 이름 바꾸기 실패(디스크 오류 가정) → 임시 폴더도 target도 남지 않는다 */
    swprintf(dst, STARTER_PATH_MAX, L"%ls\\movefail", dir);
    starter_plan(&env, &src, dst, pkg, pkgsz, &plan);
    memset(&prog, 0, sizeof prog);
    fail_next_dir_move = 1;
    CHECK_INT(starter_apply(&env, &src, &plan, pkg, pkgsz, &prog, &res), APPLY_FAILED);
    CHECK(!path_exists(dst));
    /* dir 안에 .diavolo-tmp-* 가 남지 않았는지 확인 */
    WIN32_FIND_DATAW fd; swprintf(p, STARTER_PATH_MAX, L"%ls\\.diavolo-tmp-*", dir);
    HANDLE fh = FindFirstFileW(p, &fd); CHECK(fh == INVALID_HANDLE_VALUE);
    if (fh != INVALID_HANDLE_VALUE) FindClose(fh);

    /* 3. 정상 설치 + 잠긴 파일 롤백 */
    swprintf(dst, STARTER_PATH_MAX, L"%ls\\ok_from_long", dir);
    starter_plan(&env, &src, dst, pkg, pkgsz, &plan);
    CHECK_INT(starter_apply(&env, &src, &plan, pkg, pkgsz, &prog, &res), APPLY_OK);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\data.dat", dst); CHECK(file_eq(p, "LONGDATA", 8));

    size_t pkg6_sz = 0; unsigned char *pkg6 = make_pkg_zip("2026.12.6", "ko v6", &pkg6_sz);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_lang\\ko.txt", dst);
    HANDLE lock = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    CHECK(lock != INVALID_HANDLE_VALUE);
    starter_plan(&env, &src, dst, pkg6, pkg6_sz, &plan);
    CHECK_INT(starter_apply(&env, &src, &plan, pkg6, pkg6_sz, &prog, &res), APPLY_FAILED);
    CloseHandle(lock);
    CHECK(file_eq(p, "ko v5", 5));

    /* target이 입력 폴더 안이면 거절 */
    swprintf(p, STARTER_PATH_MAX, L"%ls\\sub", deep);
    starter_plan(&env, &src, p, pkg, pkgsz, &plan);
    CHECK_INT(plan.status, PLAN_TARGET_INSIDE);

    /* 드라이브 루트는 거절 */
    starter_plan(&env, &src, L"C:\\", pkg, pkgsz, &plan);
    CHECK_INT(plan.status, PLAN_DIR_NOT_EMPTY);

    /* 남의 winmm.dll이 target에 있으면 PLAN_FOREIGN_DLL */
    swprintf(p, STARTER_PATH_MAX, L"%ls\\winmm.dll", dst);
    CHECK(write_all(p, "FOREIGN_DLL", 11));
    starter_plan(&env, &src, dst, pkg, pkgsz, &plan);
    CHECK_INT(plan.status, PLAN_FOREIGN_DLL);

    /* zip 안의 data.dat CRC가 망가져 있으면 풀다가 롤백하고 임시 폴더·target을 남기지 않는다 */
    RawZipEntry bad_crc[2] = {
        {"g/diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0},
        {"g/data.dat", 0, "GOODDATA", 8, 0, 0, 0, 0},
    };
    size_t bsz = 0; unsigned char *bzip = build_zip(bad_crc, 2, &bsz);
    for (size_t i = 0; i + 8 <= bsz; i++) if (!memcmp(bzip + i, "GOODDATA", 8)) { bzip[i] ^= 0xFF; break; }
    swprintf(p, STARTER_PATH_MAX, L"%ls\\badcrc.zip", dir); CHECK(write_all(p, bzip, bsz)); free(bzip);
    StarterSource bsrc = {0};
    CHECK_INT(starter_inspect(p, &bsrc, NULL), INPUT_OK);
    swprintf(dst, STARTER_PATH_MAX, L"%ls\\badcrc_dst", dir);
    starter_plan(&env, &bsrc, dst, pkg, pkgsz, &plan);
    memset(&prog, 0, sizeof prog);
    CHECK_INT(starter_apply(&env, &bsrc, &plan, pkg, pkgsz, &prog, &res), APPLY_FAILED);
    CHECK(!path_exists(dst));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\.diavolo-tmp-*", dir);
    fh = FindFirstFileW(p, &fd); CHECK(fh == INVALID_HANDLE_VALUE);
    if (fh != INVALID_HANDLE_VALUE) FindClose(fh);
    starter_source_close(&bsrc);

    free(pkg); free(pkg6); starter_source_close(&src); wipe(dir);
}

/* ---- 9. 바탕 화면 바로 가기 (IShellLink, 작업 폴더 설정, 남의 바로 가기 보호) ---- */
static void shortcut_creation_and_foreign_protection(void) {
    wchar_t dir[STARTER_PATH_MAX], gdir[STARTER_PATH_MAX], exe[STARTER_PATH_MAX], desk[STARTER_PATH_MAX], lnk[STARTER_PATH_MAX];
    next_dir(dir);
    swprintf(gdir, STARTER_PATH_MAX, L"%ls\\game", dir); CreateDirectoryW(gdir, NULL);
    swprintf(exe, STARTER_PATH_MAX, L"%ls\\diavo.exe", gdir); CHECK(write_all(exe, FAKE_EXE_10, strlen(FAKE_EXE_10)));
    swprintf(desk, STARTER_PATH_MAX, L"%ls\\desk", dir); CreateDirectoryW(desk, NULL);

    CHECK_INT(starter_make_shortcut(exe, desk, STARTER_KO), SHORTCUT_OK);
    swprintf(lnk, STARTER_PATH_MAX, L"%ls\\%ls.lnk", desk, starter_text(STARTER_KO, STR_SHORTCUT_NAME));
    CHECK(path_exists(lnk));

    /* IShellLinkW로 대상과 작업 폴더를 직접 읽어 확인 */
    IShellLinkW *sl = NULL; IPersistFile *pf = NULL;
    CHECK(SUCCEEDED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&sl)));
    if (sl) {
        CHECK(SUCCEEDED(sl->lpVtbl->QueryInterface(sl, &IID_IPersistFile, (void **)&pf)));
        if (pf) {
            CHECK(SUCCEEDED(pf->lpVtbl->Load(pf, lnk, STGM_READ)));
            wchar_t got_exe[MAX_PATH] = {0}, got_dir[MAX_PATH] = {0};
            CHECK(SUCCEEDED(sl->lpVtbl->GetPath(sl, got_exe, MAX_PATH, NULL, 0)));
            CHECK(SUCCEEDED(sl->lpVtbl->GetWorkingDirectory(sl, got_dir, MAX_PATH)));
            /* TEMP가 짧은 이름이면 (GitHub의 PC도 그렇다) 셸은 긴 이름으로 돌려준다 */
            wchar_t want_exe[MAX_PATH] = {0}, want_dir[MAX_PATH] = {0}, long_dir[MAX_PATH] = {0};
            CHECK(GetLongPathNameW(exe, want_exe, MAX_PATH) && GetLongPathNameW(gdir, want_dir, MAX_PATH));
            CHECK(GetLongPathNameW(got_dir, long_dir, MAX_PATH) != 0);
            CHECK(!_wcsicmp(got_exe, want_exe));
            CHECK(!_wcsicmp(long_dir, want_dir));
            pf->lpVtbl->Release(pf);
        }
        sl->lpVtbl->Release(sl);
    }

    /* 같은 대상을 가리키는 우리 바로 가기는 다시 만들어도 OK */
    CHECK_INT(starter_make_shortcut(exe, desk, STARTER_KO), SHORTCUT_OK);

    /* 다른 파일(남의 바로 가기)이 그 자리에 있으면 절대 덮어쓰지 않는다 */
    CHECK(write_all(lnk, "FOREIGN_SHORTCUT_BYTES", 22));
    CHECK_INT(starter_make_shortcut(exe, desk, STARTER_KO), SHORTCUT_FOREIGN_EXISTS);
    CHECK(file_eq(lnk, "FOREIGN_SHORTCUT_BYTES", 22));

    wipe(dir);
}

/* ---- 10. 세 언어 모든 창 스크린샷 + 대화형 흐름 ---- */
static void put_be32(FILE *f, unsigned v) { unsigned char b[4] = {(unsigned char)(v >> 24), (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v}; fwrite(b, 1, 4, f); }
static void png_chunk(FILE *f, const char tag[4], const unsigned char *data, size_t len) {
    put_be32(f, (unsigned)len); unsigned char *t = malloc(4 + len);
    memcpy(t, tag, 4); if (len) memcpy(t + 4, data, len);
    fwrite(t, 1, 4 + len, f); put_be32(f, test_crc32(t, 4 + len)); free(t);
}
static void write_png(const wchar_t *path, int w, int h, const unsigned char *bgra) {
    size_t row = 1 + (size_t)w * 3, zcap = 2 + (size_t)h * (5 + row) + 4, zp = 0;
    unsigned char *z = malloc(zcap); unsigned s1 = 1, s2 = 0;
    z[zp++] = 0x78; z[zp++] = 0x01;
    for (int y = 0; y < h; y++) {
        z[zp++] = (unsigned char)(y == h - 1);
        z[zp++] = (unsigned char)(row & 0xFF); z[zp++] = (unsigned char)(row >> 8);
        z[zp++] = (unsigned char)((~row) & 0xFF); z[zp++] = (unsigned char)((~row) >> 8);
        z[zp++] = 0; s1 %= 65521; s2 = (s2 + s1) % 65521;
        const unsigned char *s = bgra + (size_t)y * (size_t)w * 4;
        for (int x = 0; x < w; x++) {
            unsigned char rgb[3] = {s[x * 4 + 2], s[x * 4 + 1], s[x * 4 + 0]};
            for (int c = 0; c < 3; c++) { z[zp++] = rgb[c]; s1 = (s1 + rgb[c]) % 65521; s2 = (s2 + s1) % 65521; }
        }
    }
    unsigned adler = s2 << 16 | s1;
    z[zp++] = (unsigned char)(adler >> 24); z[zp++] = (unsigned char)(adler >> 16); z[zp++] = (unsigned char)(adler >> 8); z[zp++] = (unsigned char)adler;
    FILE *f = _wfopen(path, L"wb"); CHECK(f != NULL);
    if (f) {
        static const unsigned char sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
        unsigned char ihdr[13] = {(unsigned char)(w >> 24), (unsigned char)(w >> 16), (unsigned char)(w >> 8), (unsigned char)w,
                                  (unsigned char)(h >> 24), (unsigned char)(h >> 16), (unsigned char)(h >> 8), (unsigned char)h, 8, 2, 0, 0, 0};
        fwrite(sig, 1, 8, f); png_chunk(f, "IHDR", ihdr, 13); png_chunk(f, "IDAT", z, zp); png_chunk(f, "IEND", NULL, 0); fclose(f);
    }
    free(z);
}
static void shot_cb(HWND w, void *ctx) {
    RECT r = {0}; GetClientRect(w, &r);
    CHECK(r.right >= 340 && r.right <= 640 && r.bottom >= 110 && r.bottom <= 520);
    if (r.right <= 0 || r.bottom <= 0) return;
    BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), r.right, -r.bottom, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0}}};
    void *bits = NULL; HDC dc = CreateCompatibleDC(NULL); HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ old = SelectObject(dc, bm);
    PrintWindow(w, dc, PW_CLIENTONLY); GdiFlush();
    if (ctx) write_png(ctx, r.right, r.bottom, bits);
    SelectObject(dc, old); DeleteObject(bm); DeleteDC(dc);
}

static void ui_previews_in_three_languages(void) {
    CreateDirectoryW(L"build", NULL); CreateDirectoryW(L"build\\shots", NULL);
    static const wchar_t *const lcode[3] = {L"ko", L"ja", L"en"};
    for (int l = 0; l < 3; l++) {
        UiPreview cases[] = {
            {.state = UI_DROP, .lang = (StarterLang)l},
            {.state = UI_SCANNING, .lang = (StarterLang)l},
            {.state = UI_CONFIRM, .lang = (StarterLang)l, .version = L"0.16-10", .translated = 1, .plan_status = PLAN_NEW_MAIN, .target = L"C:\\Games\\Diavolo", .embedded_ver = L"2026.12.6"},
            {.state = UI_CONFIRM, .lang = (StarterLang)l, .version = L"0.16-12 The Run", .translated = 1, .plan_status = PLAN_ADD_VERSION, .target = L"C:\\Games\\Diavolo", .version_folder = L"0.16-12 The Run", .embedded_ver = L"2026.12.6"},
            {.state = UI_CONFIRM, .lang = (StarterLang)l, .version = L"0.16-10", .translated = 1, .plan_status = PLAN_UPDATE_TRANS, .target = L"C:\\Games\\Diavolo", .embedded_ver = L"2026.12.6", .has_saves = 1},
            {.state = UI_CONFIRM, .lang = (StarterLang)l, .version = L"0.16-10", .translated = 1, .plan_status = PLAN_NEWER_INSTALLED, .target = L"C:\\Games\\Diavolo", .installed_ver = L"2026.12.9", .embedded_ver = L"2026.12.6", .has_saves = 1},
            {.state = UI_WORKING, .lang = (StarterLang)l, .version = L"0.16-10", .progress_pct = 62, .phase = PHASE_UNPACK},
            {.state = UI_DONE, .lang = (StarterLang)l, .version = L"0.16-10", .translated = 1, .plan_status = PLAN_NEW_MAIN, .target = L"C:\\Games\\Diavolo", .skipped_count = 2, .has_shortcut_note = 1, .shortcut_note = SHORTCUT_OK},
            {.state = UI_WORKING, .lang = (StarterLang)l, .version = L"0.16-10", .progress_pct = 8, .phase = PHASE_UNPACK},
            {.state = UI_WORKING, .lang = (StarterLang)l, .version = L"0.16-10", .progress_pct = 35, .phase = PHASE_UNPACK},
            {.state = UI_WORKING, .lang = (StarterLang)l, .version = L"0.16-10", .progress_pct = 88, .phase = PHASE_VERIFY},
            {.state = UI_WORKING, .lang = (StarterLang)l, .version = L"0.16-10", .progress_pct = 100, .phase = PHASE_TRANSLATE},
            {.state = UI_DONE, .lang = (StarterLang)l, .version = L"0.16-10", .translated = 1, .plan_status = PLAN_NEW_MAIN, .target = L"C:\\Games\\Diavolo"},
            {.state = UI_ERROR, .lang = (StarterLang)l, .error_str = STR_ERR_NEED_UNPACK},
            {.state = UI_ERROR, .lang = (StarterLang)l, .error_str = STR_ERR_PATCHED_EXE},
            {.state = UI_ERROR, .lang = (StarterLang)l, .error_str = STR_ERR_SBR_UNSUPPORTED},
            {.state = UI_ERROR, .lang = (StarterLang)l, .error_str = STR_ERR_MULTIPLE_EXES},
        };
        static const wchar_t *const cname[] = {L"drop", L"scan", L"confirm", L"versions_run", L"update_saves", L"newer", L"progress", L"done", L"gif_8", L"gif_35", L"gif_88", L"gif_100", L"gif_done", L"err_unpack", L"err_patched", L"err_sbr", L"err_multi"};
        for (int i = 0; i < (int)(sizeof cases / sizeof *cases); i++) {
            wchar_t path[MAX_PATH];
            swprintf(path, MAX_PATH, L"build\\shots\\starter_%ls_%ls.png", cname[i], lcode[l]);
            CHECK(starter_ui_preview(&cases[i], shot_cb, path));
        }
    }
}

typedef struct { volatile LONG done; int saw_confirm, saw_done; } UiFlow;
static DWORD WINAPI ui_flow_driver(void *arg) {
    UiFlow *f = arg; SetThreadDesktop(hidden_desk);
    HWND w = NULL;
    for (DWORD t0 = GetTickCount(); !InterlockedCompareExchange(&f->done, 0, 0) && GetTickCount() - t0 < 15000; Sleep(20)) {
        w = FindWindowW(L"DiavoStarterWindow", NULL);
        if (w && IsWindowVisible(w)) break;
        w = NULL;
    }
    if (!w) return 0;
    /* Confirm 상태가 될 때까지 기다린 뒤 Enter(여기에 넣기) */
    for (DWORD t0 = GetTickCount(); GetTickCount() - t0 < 10000; Sleep(30)) {
        if (SendMessageW(w, WM_APP + 1, 0, 0) == UI_CONFIRM) { f->saw_confirm = 1; break; }
    }
    if (f->saw_confirm) { PostMessageW(w, WM_KEYDOWN, VK_RETURN, 0); }
    for (DWORD t0 = GetTickCount(); GetTickCount() - t0 < 15000; Sleep(30)) {
        if (SendMessageW(w, WM_APP + 1, 0, 0) == UI_DONE) { f->saw_done = 1; break; }
    }
    PostMessageW(w, WM_CLOSE, 0, 0);
    return 0;
}

static void ui_interactive_flow_installs_zip(void) {
    setup_fake_builds();
    wchar_t dir[STARTER_PATH_MAX], zp[STARTER_PATH_MAX], dst[STARTER_PATH_MAX], p[STARTER_PATH_MAX];
    next_dir(dir);
    RawZipEntry e[3] = {{"g/diavo.exe", 0, FAKE_EXE_10, strlen(FAKE_EXE_10), 0, 0, 0, 0}, {"g/data.dat", 0, "D10", 3, 0, 0, 0, 0}, {"g/data/0.mid", 0, "M10", 3, 0, 0, 0, 0}};
    size_t zsz = 0, pkgsz = 0;
    unsigned char *zb = build_zip(e, 3, &zsz);
    swprintf(zp, STARTER_PATH_MAX, L"%ls\\in.zip", dir); CHECK(write_all(zp, zb, zsz)); free(zb);
    unsigned char *pkg = make_pkg_zip("2026.12.5", "ko ui", &pkgsz);

    StarterEnv env = {0}; starter_env_default(&env);
    swprintf(dst, STARTER_PATH_MAX, L"%ls\\installed", dir);
    wcscpy(env.primary_default, dst); wcscpy(env.fallback_default, dst);
    swprintf(env.desktop_dir, STARTER_PATH_MAX, L"%ls\\desk", dir);
    env.lang = STARTER_KO;

    UiFlow flow = {0};
    HANDLE t = CreateThread(NULL, 0, ui_flow_driver, &flow, 0, NULL); CHECK(t != NULL);
    CHECK_INT(starter_ui_run(&env, pkg, pkgsz, zp), 0);
    InterlockedExchange(&flow.done, 1);
    if (t) { WaitForSingleObject(t, 10000); CloseHandle(t); }
    CHECK(flow.saw_confirm && flow.saw_done);
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo.exe", dst); CHECK(file_eq(p, FAKE_EXE_10, strlen(FAKE_EXE_10)));
    swprintf(p, STARTER_PATH_MAX, L"%ls\\diavo_lang\\ko.txt", dst); CHECK(file_eq(p, "ko ui", 5));

    free(pkg); wipe(dir);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    wchar_t child[8], chooser_out[STARTER_PATH_MAX];
    if (GetEnvironmentVariableW(L"DIAVO_STARTER_SLEEP_CHILD", child, 8)) { Sleep(30000); return 0; }
    if (GetEnvironmentVariableW(L"DIAVO_STARTER_CHOOSER_OUT", chooser_out, STARTER_PATH_MAX)) {
        wchar_t cwd[MAX_PATH]; GetCurrentDirectoryW(MAX_PATH, cwd);
        FILE *f = _wfopen(chooser_out, L"wb");
        if (f) {
            char u[512]; WideCharToMultiByte(CP_UTF8, 0, cwd, -1, u, sizeof u, NULL, NULL);
            fprintf(f, "%s\n", u); fclose(f);
        }
        return 0;
    }

    GetModuleFileNameW(NULL, self_exe, 1024);
    GetTempPathW(MAX_PATH, root_tmp);
    wchar_t sub[64]; swprintf(sub, 64, L"diavo-starter-unit-%lu", GetCurrentProcessId());
    wcscat(root_tmp, sub); CreateDirectoryW(root_tmp, NULL);

    wchar_t dname[64]; swprintf(dname, 64, L"diavo-starter-%lu", GetCurrentProcessId());
    hidden_desk = CreateDesktopW(dname, NULL, NULL, 0, GENERIC_ALL, NULL);
    if (!hidden_desk || !SetThreadDesktop(hidden_desk)) { printf("FAIL no hidden desktop\n"); return 1; }
    CHECK(SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)));

    CHECK(MH_Initialize() == MH_OK && MH_CreateHookApi(L"kernel32", "MoveFileExW", (void *)hooked_MoveFileExW, (void **)&real_MoveFileExW) == MH_OK && MH_EnableHook(MH_ALL_HOOKS) == MH_OK);

    RUN(lang_selection_and_texts)
    RUN(path_security_validation)
    RUN(archive_cp932_utf8_nesting_and_many_entries)
    RUN(archive_rejects_unsupported_and_hostile)
    RUN(archive_filters_foreign_and_dangerous_files)
    RUN(identifies_versions_and_patched_exe)
    RUN(collection_unwrap_and_dropped_saves)
    RUN(versions_folder_ignored_when_top_exe_exists)
    RUN(confirm_saves_note_fonts_and_spaced_version_chooser)
    RUN(target_rules_versions_saves_and_running)
    RUN(long_unicode_folder_cancel_and_rollback)
    RUN(shortcut_creation_and_foreign_protection)
    RUN(ui_previews_in_three_languages)
    RUN(ui_interactive_flow_installs_zip)

    MH_Uninitialize();
    wipe(root_tmp);
    CloseDesktop(hidden_desk);
    CoUninitialize();
    printf("%d checks, %d failures\n", test_checks, test_failures);
    return test_failures != 0;
}
