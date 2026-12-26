/* versions 폴더 목록, MD5 기억, 버전 고르기 창(shelf_run) 시험. 파일은 임시 폴더 아래에 만들고 시험마다 비운다 */
#include "test.h"
#include "crypt.h"
#include "file.h"
#include "folder.h"
#include "lang.h"
#include "log.h"
#include "settings.h"
#include "shelf.h"
#include <stdlib.h>

static wchar_t base[MAX_PATH], home[MAX_PATH], vers[MAX_PATH], ini[MAX_PATH], settings_path[MAX_PATH], log_path[MAX_PATH], self_exe[1024];
static HDESK hidden_desk;
static const wchar_t MD5_08[] = L"7141db715d00e7ca445ae9967a95e6d6";     /* 0.08의 MD5. docs/versions.tsv의 첫 줄 */
static const char MD5_08_TEXT[] = "7141db715d00e7ca445ae9967a95e6d6";
static const wchar_t MD5_13[] = L"d4635ddf23e3b99bb487e83565e31f67";     /* 0.13 (2008-08-31) */
static const wchar_t MD5_15[] = L"1077a3824d3b314c4f669af1a41e235d";     /* 0.15 (2015-11-21) */
static const wchar_t MD5_03[] = L"efe26dc065d4fa7ffe3edbc2142fecb7";     /* 0.16-03 (번역 가능) */
static const wchar_t MD5_10[] = L"cdabc2a2644077cfb11c8f7a36435999";     /* 0.16-10 (번역 가능) */
static const wchar_t MD5_12[] = L"6562942706e4bacb95407a1148ac3f09";     /* 0.16-12 (날짜 없음, 지원 안 함) */

/* 폴더 안을 모두 지운다. 읽기 전용 파일도 지운다 */
static void wipe(const wchar_t *dir) {
    WIN32_FIND_DATAW d; wchar_t pattern[MAX_PATH], path[MAX_PATH];
    swprintf(pattern, MAX_PATH, L"%ls*", dir);
    HANDLE h = FindFirstFileW(pattern, &d);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(d.cFileName, L".") || !wcscmp(d.cFileName, L"..")) continue;
        swprintf(path, MAX_PATH, L"%ls%ls", dir, d.cFileName);
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { wcscat(path, L"\\"); wipe(path); path[wcslen(path) - 1] = 0; RemoveDirectoryW(path); }
        else { SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL); DeleteFileW(path); }
    } while (FindNextFileW(h, &d));
    FindClose(h);
}
static void mkdir_in(const wchar_t *dir, const wchar_t *name) { wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls%ls", dir, name); CreateDirectoryW(p, NULL); }
/* 시험마다 home\versions\, home\diavo_lang\를 빈 채로 만든다 */
static void reset(void) {
    GetTempPathW(MAX_PATH, base); wcscat(base, L"diavo-shelf-시험\\"); CreateDirectoryW(base, NULL); wipe(base);
    mkdir_in(base, L"home"); swprintf(home, MAX_PATH, L"%lshome\\", base);
    mkdir_in(home, L"versions"); mkdir_in(home, L"diavo_lang");
    swprintf(vers, MAX_PATH, L"%lsversions\\", home); swprintf(ini, MAX_PATH, L"%lsdiavo_lang\\versions.ini", home);
}
static void put(const wchar_t *dir, const wchar_t *name, const char *text) {
    wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls%ls", dir, name);
    FILE *f = _wfopen(p, L"wb"); CHECK(f != NULL);
    if (f) { fwrite(text, 1, strlen(text), f); fclose(f); }
}
/* versions\폴더\이름 에 파일을 만든다 */
static void game(const wchar_t *folder, const wchar_t *exe, const char *text) {
    wchar_t dir[MAX_PATH]; mkdir_in(vers, folder); swprintf(dir, MAX_PATH, L"%ls%ls\\", vers, folder); put(dir, exe, text);
}
static void set_time(const wchar_t *path, FILETIME t) {
    HANDLE h = CreateFileW(path, FILE_WRITE_ATTRIBUTES, 0, NULL, OPEN_EXISTING, 0, NULL); CHECK(h != INVALID_HANDLE_VALUE);
    if (h != INVALID_HANDLE_VALUE) { SetFileTime(h, NULL, NULL, &t); CloseHandle(h); }
}
static int index_of(const ShelfEntry *e, int n, const wchar_t *name) {
    for (int i = 0; i < n; i++) if (!wcscmp(e[i].name, name)) return i;
    return -1;
}

static void knows_the_table(void) {
    unsigned char md5[16]; const Build *b;
    CHECK(hex_read(MD5_08_TEXT, md5, 16));
    b = build_known(md5); CHECK(b != NULL);
    if (b) { CHECK_STR(b->version, "0.08"); CHECK_STR(b->date, "2007-04-01"); CHECK_INT(b->translated, 0); }
    CHECK(hex_read("efe26dc065d4fa7ffe3edbc2142fecb7", md5, 16));
    b = build_known(md5); CHECK(b != NULL);
    if (b) { CHECK_STR(b->version, "0.16-03"); CHECK_STR(b->date, ""); CHECK_INT(b->translated, 1); }
    memset(md5, 0, sizeof md5); CHECK(build_known(md5) == NULL);
}

static void lists_the_versions_folder(void) {
    ShelfEntry out[16]; int n, k; wchar_t want[MAX_PATH], deep[MAX_PATH], inner[MAX_PATH];
    reset();
    game(L"10 x", L"diavo.exe", "x"); game(L"9 x", L"diavo.exe", "x");                          /* 글자 수가 아니라 숫자 크기로 정렬한다 */
    game(L"日本語 フォルダ", L"diavo.exe", "x"); game(L"한글 폴더", L"diavo.exe", "x"); game(L"space name", L"diavo.exe", "x");
    game(L"two", L"diavo.exe", "x"); game(L"two", L"diavoH.exe", "y");                           /* 한 폴더에 두 개면 이름에 실행 파일 이름을 붙인다 */
    game(L"noexe", L"readme.txt", "x");
    game(L"tool", L"tool.exe", "x");                                                            /* diavo로 시작하지 않는 실행 파일은 뺀다 */
    game(L"deep", L"readme.txt", "x");
    swprintf(deep, MAX_PATH, L"%ls%ls\\", vers, L"deep"); mkdir_in(deep, L"inner"); swprintf(inner, MAX_PATH, L"%ls%ls\\", deep, L"inner"); put(inner, L"diavo.exe", "x");
    put(vers, L"loose.exe", "x");                                                               /* 폴더가 아니라 파일이다 */
    n = shelf_list(home, out, 16);
    CHECK_INT(n, 7);
    CHECK(index_of(out, n, L"9 x") >= 0 && index_of(out, n, L"9 x") < index_of(out, n, L"10 x"));
    CHECK(index_of(out, n, L"two (diavo)") >= 0 && index_of(out, n, L"two (diavo)") + 1 == index_of(out, n, L"two (diavoH)"));
    CHECK(index_of(out, n, L"日本語 フォルダ") >= 0); CHECK(index_of(out, n, L"한글 폴더") >= 0); CHECK(index_of(out, n, L"space name") >= 0);
    CHECK(index_of(out, n, L"noexe") < 0); CHECK(index_of(out, n, L"tool") < 0); CHECK(index_of(out, n, L"deep") < 0); CHECK(index_of(out, n, L"inner") < 0); CHECK(index_of(out, n, L"loose") < 0);
    k = index_of(out, n, L"한글 폴더");
    swprintf(want, MAX_PATH, L"%ls한글 폴더\\diavo.exe", vers);
    if (k >= 0) CHECK(!wcscmp(out[k].path, want));
    for (int i = 0; i < n; i++) CHECK(out[i].build == NULL);                                    /* 내용이 모르는 파일이다 */
    CHECK_INT(shelf_list(home, out, 2), 2);
}

static void recognises_and_caches_by_hash(void) {
    ShelfEntry out[4]; wchar_t dir[MAX_PATH], exe[MAX_PATH], buf[64]; unsigned char *data; size_t size = 0;
    const wchar_t section[] = L"v\\캐시 폴더\\diavo.exe";                                         /* 섹션 이름에 한글이 들어간다 */
    FILETIME other = {0x1234u, 0x01D00000u};
    reset();
    game(L"캐시 폴더", L"diavo.exe", "diavolo");
    swprintf(dir, MAX_PATH, L"%ls캐시 폴더\\", vers); swprintf(exe, MAX_PATH, L"%ls" L"diavo.exe", dir);
    CHECK_INT(shelf_list(home, out, 4), 1); CHECK(out[0].build == NULL);
    data = file_read(ini, &size); CHECK(data != NULL && size >= 2 && data[0] == 0xFF && data[1] == 0xFE); free(data);       /* 유니코드 머리표 */
    GetPrivateProfileStringW(section, L"md5", L"", buf, 64, ini); CHECK_INT(wcslen(buf), 32);
    WritePrivateProfileStringW(section, L"md5", MD5_08, ini);                                    /* 크기와 시각이 같으면 저장된 것을 쓴다 */
    CHECK_INT(shelf_list(home, out, 4), 1); CHECK(out[0].build != NULL); if (out[0].build) CHECK_STR(out[0].build->version, "0.08");
    put(dir, L"diavo.exe", "diavolo!");                                                         /* 크기가 바뀌면 다시 잰다 */
    CHECK_INT(shelf_list(home, out, 4), 1); CHECK(out[0].build == NULL);
    GetPrivateProfileStringW(section, L"md5", L"", buf, 64, ini); CHECK(wcscmp(buf, MD5_08) != 0);
    WritePrivateProfileStringW(section, L"md5", MD5_08, ini);
    CHECK_INT(shelf_list(home, out, 4), 1); CHECK(out[0].build != NULL);
    set_time(exe, other);                                                                       /* 크기는 같고 시각만 바뀌었다 */
    CHECK_INT(shelf_list(home, out, 4), 1); CHECK(out[0].build == NULL);
}

static void read_only_ini_still_answers(void) {
    ShelfEntry out[4]; wchar_t dir[MAX_PATH], buf[64];
    const wchar_t section[] = L"v\\잠금\\diavo.exe";
    reset();
    game(L"잠금", L"diavo.exe", "diavolo");
    swprintf(dir, MAX_PATH, L"%ls잠금\\", vers);
    CHECK_INT(shelf_list(home, out, 4), 1);
    WritePrivateProfileStringW(section, L"md5", MD5_08, ini);
    SetFileAttributesW(ini, FILE_ATTRIBUTE_READONLY);
    put(dir, L"diavo.exe", "diavolo!");
    CHECK_INT(shelf_list(home, out, 4), 1); CHECK(out[0].build == NULL);                        /* 저장된 옛 해시를 믿지 않고 다시 잰다 */
    GetPrivateProfileStringW(section, L"md5", L"", buf, 64, ini); CHECK(!wcscmp(buf, MD5_08));   /* 읽기 전용이라 바뀌지 않았다 */
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL);
}

static int ends_with(const wchar_t *s, const wchar_t *tail) { size_t n = wcslen(s), m = wcslen(tail); return n >= m && !wcscmp(s + n - m, tail); }
static void write_raw(const wchar_t *path, const char *bytes, size_t n) {
    FILE *f = _wfopen(path, L"wb"); CHECK(f != NULL);
    if (f) { if (n) fwrite(bytes, 1, n, f); fclose(f); }
}
/* ini 안에 word가 글자 그대로 있는지 */
static int ini_mentions(const wchar_t *word) {
    size_t size = 0, even; unsigned char *data = file_read(ini, &size); wchar_t *text; int found = 0;
    even = size & ~(size_t)1;
    if (data && even >= 2 && (text = malloc(even + 2)) != NULL) {
        memcpy(text, data, even); text[even / 2] = 0;
        found = wcsstr(text, word) != NULL;
        free(text);
    }
    free(data); return found;
}
/* ini에 섹션이 하나뿐이라고 보고 그 이름을 돌려준다 */
static int first_section(wchar_t *out) {
    wchar_t all[512]; DWORD n = GetPrivateProfileSectionNamesW(all, 512, ini);
    if (n == 0) return 0;
    wcscpy(out, all); return 1;
}
static int md5_text(const wchar_t *section, wchar_t *buf) { GetPrivateProfileStringW(section, L"md5", L"", buf, 64, ini); return (int)wcslen(buf); }
static int ini_has_bom(void) {
    size_t size = 0; unsigned char *data = file_read(ini, &size); int ok = data != NULL && size >= 2 && data[0] == 0xFF && data[1] == 0xFE;
    free(data); return ok;
}

/* 0바이트나 ANSI 글자만 있는 ini는 머리표가 없으니 다시 만든다. 그래야 한글과 일본어 섹션 이름이 제대로 읽힌다 */
static void a_zero_byte_or_ansi_ini_is_replaced(void) {
    ShelfEntry out[4]; wchar_t buf[64]; const wchar_t section[] = L"v\\한글 폴더\\diavo.exe";
    reset(); game(L"日本語 フォルダ", L"diavo.exe", "diavolo"); game(L"한글 폴더", L"diavo.exe", "diavolo!");
    write_raw(ini, "", 0);
    CHECK_INT(shelf_list(home, out, 4), 2);
    CHECK(ini_has_bom()); CHECK_INT(md5_text(section, buf), 32);
    write_raw(ini, "abc", 3);
    CHECK_INT(shelf_list(home, out, 4), 2);
    CHECK(ini_has_bom()); CHECK_INT(md5_text(section, buf), 32);
}

/* 섹션 이름의 앞 공백은 INI에서 지워지므로, 공백으로 시작하는 폴더와 그냥 같은 이름의 폴더가 한 칸을 같이 쓰면 안 된다 */
static void sections_keep_their_leading_spaces(void) {
    ShelfEntry out[4]; wchar_t spaced[64], plain[64];
    reset(); game(L" lead", L"diavo.exe", "diavolo"); game(L"lead", L"diavo.exe", "diavolc");     /* 크기가 같고 내용이 다르다 */
    CHECK_INT(shelf_list(home, out, 4), 2);
    CHECK_INT(md5_text(L"v\\ lead\\diavo.exe", spaced), 32); CHECK_INT(md5_text(L"v\\lead\\diavo.exe", plain), 32);
    CHECK(wcscmp(spaced, plain) != 0);
}

/* 폴더 이름이 길어도 " (exe)" 구분이 이름 끝에 남고 이름은 63칸을 넘지 않는다. 같은 이름의 다른 폴더는 경로로 구별한다
   (표시 이름은 폴더 앞부분이 같으면 겹칠 수 있다) */
static void long_folder_names_keep_the_exe_suffix(void) {
    ShelfEntry out[8]; wchar_t longa[80], longb[80]; int n, suffixed = 0, distinct = 1;
    reset();
    for (int i = 0; i < 70; i++) longa[i] = L'a';
    longa[70] = 0; wcscpy(longb, longa); longb[69] = L'b';
    game(longa, L"diavo.exe", "x"); game(longa, L"diavoH.exe", "y"); game(longb, L"diavo.exe", "x"); game(longb, L"diavoH.exe", "y");
    n = shelf_list(home, out, 8);
    CHECK_INT(n, 4);
    for (int i = 0; i < n; i++) {
        if (ends_with(out[i].name, L" (diavo)") || ends_with(out[i].name, L" (diavoH)")) suffixed++;
        if (wcslen(out[i].name) >= 64) distinct = 0;
        for (int j = 0; j < i; j++) if (!wcscmp(out[i].path, out[j].path)) distinct = 0;
    }
    CHECK_INT(suffixed, 4); CHECK(distinct);
}

/* home\ 의 길이를 237칸으로 맞춘다. 그러면 diavo_lang\versions.ini는 260칸이라 MAX_PATH를 넘고,
   versions\a는 CreateDirectoryW가 만들 수 있는 길이(247칸) 안이고, versions\a\diavo.exe는 257칸이다 */
static void a_cache_path_too_long_still_lists(void) {
    ShelfEntry out[4]; wchar_t name[MAX_PATH], tmp[MAX_PATH]; int k;
    reset();
    k = 236 - (int)wcslen(base);
    for (int i = 0; i < k; i++) name[i] = L'h';
    name[k] = 0;
    swprintf(tmp, MAX_PATH, L"%ls%ls", base, name); CreateDirectoryW(tmp, NULL);
    swprintf(home, MAX_PATH, L"%ls%ls\\", base, name);
    swprintf(vers, MAX_PATH, L"%lsversions\\", home);
    mkdir_in(home, L"versions");
    game(L"a", L"diavo.exe", "diavolo");
    CHECK_INT(shelf_list(home, out, 4), 1);
    CHECK(out[0].build == NULL); CHECK(!wcscmp(out[0].name, L"a"));
}

/* 저장된 해시가 한글 자리에서 같은 바이트로 줄어들 때(U+0137 → '7') 그것을 믿지 않는다 */
static void cached_refuses_non_ascii_digits(void) {
    ShelfEntry out[4]; wchar_t sect[MAX_PATH], poison[40];
    reset(); game(L"hex", L"diavo.exe", "diavolo");
    CHECK_INT(shelf_list(home, out, 4), 1); CHECK(out[0].build == NULL);
    if (first_section(sect)) {
        poison[0] = 0x0137; wcscpy(poison + 1, MD5_08 + 1);
        WritePrivateProfileStringW(sect, L"md5", poison, ini);
    }
    CHECK_INT(shelf_list(home, out, 4), 1); CHECK(out[0].build == NULL);
}

/* 대문자 DIAVO.EXE도 실행 파일이다. 디렉터리 이름 diavo.exe는 실행 파일이 아니다 */
static void shelf_names_are_case_blind_and_files_only(void) {
    ShelfEntry out[8]; wchar_t dir[MAX_PATH];
    reset(); game(L"upper", L"DIAVO.EXE", "x"); game(L"upper2", L"DiavoH.EXE", "y");
    mkdir_in(vers, L"subdir"); swprintf(dir, MAX_PATH, L"%lssubdir\\", vers); mkdir_in(dir, L"diavo.exe");
    CHECK_INT(shelf_list(home, out, 8), 2);
    CHECK(index_of(out, 2, L"upper") >= 0); CHECK(index_of(out, 2, L"upper2") >= 0); CHECK(index_of(out, 2, L"subdir") < 0);
}

/* [나 ]가 든 폴더는 캐시에 적지 않는다. 적으면 INI 파일이 깨진다 */
static void brackets_in_a_folder_name_are_never_cached(void) {
    ShelfEntry out[4];
    reset(); game(L"a[b]c", L"diavo.exe", "diavolo"); game(L"ok", L"diavo.exe", "diavolo!");
    CHECK_INT(shelf_list(home, out, 4), 2);
    CHECK(!ini_mentions(L"a[b]c")); CHECK(ini_mentions(L"ok"));
}

/* 새 방식으로 저장하다 끊긴 상태들. 어느 순간에 끊겨도 답은 맞고 캐시는 다시 채워진다 */
static void an_interrupted_store_is_recovered(void) {
    ShelfEntry out[4]; wchar_t sect[MAX_PATH], buf[64];
    reset(); game(L"cut", L"diavo.exe", "diavolo");
    CHECK_INT(shelf_list(home, out, 4), 1);
    if (!first_section(sect)) return;
    WritePrivateProfileStringW(sect, L"md5", NULL, ini);                                       /* 1: md5만 지운 상태 */
    CHECK_INT(shelf_list(home, out, 4), 1); CHECK(out[0].build == NULL); CHECK_INT(md5_text(sect, buf), 32);
    WritePrivateProfileStringW(sect, L"md5", NULL, ini); WritePrivateProfileStringW(sect, L"size", L"1", ini);   /* 2: 크기만 새 것 */
    CHECK_INT(shelf_list(home, out, 4), 1); CHECK(out[0].build == NULL); CHECK_INT(md5_text(sect, buf), 32);
    WritePrivateProfileStringW(sect, L"time", L"0000000000000000", ini); WritePrivateProfileStringW(sect, L"md5", MD5_08, ini);   /* 3: 시각도 어긋나고 md5는 옛것 */
    CHECK_INT(shelf_list(home, out, 4), 1); CHECK(out[0].build == NULL);
    CHECK_INT(md5_text(sect, buf), 32); CHECK(wcscmp(buf, MD5_08) != 0);
}

/* 있지만 열 수 없는 캐시 파일은 건드리지 않는다. 이번에는 캐시를 쓰지 않고 다시 잰다 */
static void a_cache_that_cannot_be_opened_is_left_alone(void) {
    ShelfEntry out[4]; size_t size = 0, again = 0; unsigned char *before, *after; HANDLE h;
    reset(); game(L"open", L"diavo.exe", "diavolo");
    CHECK_INT(shelf_list(home, out, 4), 1);
    before = file_read(ini, &size); CHECK(before != NULL);
    h = CreateFileW(ini, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL); CHECK(h != INVALID_HANDLE_VALUE);   /* 독점으로 연다 */
    CHECK_INT(shelf_list(home, out, 4), 1); CHECK(out[0].build == NULL);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    after = file_read(ini, &again);
    CHECK(before && after && size == again && !memcmp(before, after, size));
    free(before); free(after);
}

/* 삭제 공유만 허락하며 열고 있는 캐시 파일도 건드리지 않는다. 읽을 수 없으니 옮기는 것도 안 된다 */
static void a_cache_held_with_delete_sharing_only_is_left_alone(void) {
    ShelfEntry out[4]; size_t size = 0, again = 0; unsigned char *before, *after; HANDLE h;
    reset(); game(L"open2", L"diavo.exe", "diavolo");
    CHECK_INT(shelf_list(home, out, 4), 1);
    before = file_read(ini, &size); CHECK(before != NULL);
    h = CreateFileW(ini, GENERIC_READ, FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); CHECK(h != INVALID_HANDLE_VALUE);
    CHECK_INT(shelf_list(home, out, 4), 1); CHECK(out[0].build == NULL);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    after = file_read(ini, &again);
    CHECK(before && after && size == again && !memcmp(before, after, size));
    free(before); free(after);
}

/* ---- shelf_run 시험 도구 ---- */
static void put_be32(FILE *f, unsigned v) {
    unsigned char b[4] = {(unsigned char)(v >> 24), (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v};
    fwrite(b, 1, 4, f);
}
static unsigned png_crc(const unsigned char *p, size_t n) {
    unsigned c = ~0u;
    while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1))); }
    return ~c;
}
static void png_chunk(FILE *f, const char tag[4], const unsigned char *data, size_t len) {
    put_be32(f, (unsigned)len);
    unsigned char *tmp = malloc(4 + len);
    memcpy(tmp, tag, 4); if (len) memcpy(tmp + 4, data, len);
    fwrite(tmp, 1, 4 + len, f); put_be32(f, png_crc(tmp, 4 + len)); free(tmp);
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
        const unsigned char *src = bgra + (size_t)y * (size_t)w * 4;
        for (int x = 0; x < w; x++) {
            unsigned char rgb[3] = {src[x * 4 + 2], src[x * 4 + 1], src[x * 4 + 0]};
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
static void capture_window(HWND w, const wchar_t *save_path) {
    RECT r = {0}; GetClientRect(w, &r);
    if (r.right <= 0 || r.bottom <= 0) return;
    BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), r.right, -r.bottom, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0}}};
    void *bits = NULL; HDC dc = CreateCompatibleDC(NULL); HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ old = SelectObject(dc, bm);
    PrintWindow(w, dc, 0); GdiFlush();
    if (save_path) write_png(save_path, r.right, r.bottom, bits);
    SelectObject(dc, old); DeleteObject(bm); DeleteDC(dc);
}

typedef struct {
    void (*act)(HWND w, void *ctx);
    void *ctx;
    volatile LONG done;
    int seen;
    wchar_t title[128];
    RECT rect;
} Driver;

static HWND wait_dialog(Driver *dr) {
    for (DWORD t0 = GetTickCount(); !InterlockedCompareExchange(&dr->done, 0, 0) && GetTickCount() - t0 < 10000; Sleep(10)) {
        HWND w = FindWindowW(L"DiavoDialogWindow", NULL);
        if (w && IsWindowVisible(w)) return w;
    }
    return NULL;
}
static void key(HWND w, WPARAM vk) { PostMessageW(w, WM_KEYDOWN, vk, 0); Sleep(20); }
static DWORD WINAPI driver_thread(void *arg) {
    Driver *dr = arg; SetThreadDesktop(hidden_desk);
    HWND w = wait_dialog(dr);
    if (!w) return 0;
    dr->seen = 1; GetWindowTextW(w, dr->title, 128); GetClientRect(w, &dr->rect);
    Sleep(20);
    if (dr->act) dr->act(w, dr->ctx);
    return 0;
}
static int run_shelf(void (*act)(HWND, void *), void *ctx, Driver *out) {
    Driver dr = {.act = act, .ctx = ctx};
    HANDLE t = CreateThread(NULL, 0, driver_thread, &dr, 0, NULL); CHECK(t != NULL);
    int res = shelf_run();
    InterlockedExchange(&dr.done, 1);
    if (t) { WaitForSingleObject(t, 12000); CloseHandle(t); }
    if (out) *out = dr;
    return res;
}

/* 우리 로더 표시가 든 가짜 winmm.dll을 만든다 */
static void make_our_dll(const wchar_t *path, const char *tag) {
    static const wchar_t mark[] = L"Diavolo multi-language loader";
    unsigned char buf[128] = {0};
    snprintf((char *)buf, 16, "MZ %s", tag);
    memcpy(buf + 16, mark, sizeof mark - sizeof *mark);
    write_raw(path, (const char *)buf, 16 + sizeof mark - sizeof *mark);
}
static int same_file(const wchar_t *a, const wchar_t *b) {
    size_t na = 0, nb = 0; unsigned char *da = file_read(a, &na), *db = file_read(b, &nb);
    int eq = da && db && na == nb && !memcmp(da, db, na);
    free(da); free(db); return eq;
}
static int file_exists(const wchar_t *p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static void copy_self_as(const wchar_t *folder, const wchar_t *exe) {
    wchar_t dir[MAX_PATH], dst[MAX_PATH];
    mkdir_in(vers, folder); swprintf(dir, MAX_PATH, L"%ls%ls\\", vers, folder);
    swprintf(dst, MAX_PATH, L"%ls%ls", dir, exe);
    CHECK(CopyFileW(self_exe, dst, FALSE));
}
/* 캐시(versions.ini)에 exe의 실제 크기·시각과 원하는 MD5를 적어 둔다 */
static void seed_cache(const wchar_t *section, const wchar_t *exe, const wchar_t *md5) {
    WIN32_FILE_ATTRIBUTE_DATA d; wchar_t text[64];
    CHECK(GetFileAttributesExW(exe, GetFileExInfoStandard, &d));
    if (!file_exists(ini)) write_raw(ini, "\xFF\xFE", 2);
    long long size = (long long)d.nFileSizeHigh << 32 | d.nFileSizeLow;
    unsigned long long stamp = (unsigned long long)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime;
    swprintf(text, 64, L"%lld", size); WritePrivateProfileStringW(section, L"size", text, ini);
    swprintf(text, 64, L"%016llX", stamp); WritePrivateProfileStringW(section, L"time", text, ini);
    WritePrivateProfileStringW(section, L"md5", md5, ini);
}
static void setup_home(const wchar_t *lang) {
    wchar_t dll[MAX_PATH];
    reset();
    swprintf(dll, MAX_PATH, L"%lswinmm.dll", home); make_our_dll(dll, "main");
    swprintf(settings_path, MAX_PATH, L"%lsdiavo_lang\\settings.ini", home);
    swprintf(log_path, MAX_PATH, L"%lsdiavo_lang\\log.txt", home);
    folder_at(dll); settings_open(settings_path); log_open(log_path);
    if (lang) settings_write(L"loader", L"language", lang);
}
static char *read_log(void) {
    static char buf[8192]; FILE *f = _wfopen(log_path, L"rb");
    if (!f) { buf[0] = 0; return buf; }
    size_t n = fread(buf, 1, sizeof buf - 1, f); buf[n] = 0; fclose(f); return buf;
}
static int wait_child_out(const wchar_t *out, char buf[512]) {
    buf[0] = 0;
    for (int i = 0; i < 100; i++) {
        FILE *f = _wfopen(out, L"rb");
        if (f) { size_t n = fread(buf, 1, 511, f); buf[n] = 0; fclose(f); if (strchr(buf, '\n')) return 1; }
        Sleep(30);
    }
    return 0;
}

static void act_esc(HWND w, void *ctx) { (void)ctx; key(w, VK_ESCAPE); }
static void act_x(HWND w, void *ctx) { (void)ctx; key(w, 'X'); }
static void act_close(HWND w, void *ctx) { (void)ctx; PostMessageW(w, WM_CLOSE, 0, 0); }
static void act_enter(HWND w, void *ctx) { (void)ctx; key(w, VK_RETURN); }
static void act_up_enter(HWND w, void *ctx) { (void)ctx; key(w, VK_UP); key(w, VK_RETURN); }
static void act_down_n_enter(HWND w, void *ctx) {
    int n = *(int *)ctx;
    for (int i = 0; i < n; i++) key(w, VK_DOWN);
    key(w, VK_RETURN);
}
static void act_shot_esc(HWND w, void *ctx) {
    if (ctx) capture_window(w, ctx);
    key(w, VK_ESCAPE);
}

static void skips_when_no_translation_is_loaded(void) {
    Driver dr;
    setup_home(NULL); copy_self_as(L"0.16-03", L"diavo.exe");
    CHECK_INT(lang_count(), 1);
    CHECK_INT(run_shelf(act_esc, NULL, &dr), 0); CHECK(!dr.seen);
}

static int with_a_line(const wchar_t *from, const wchar_t *to) {
    if (!CopyFileW(from, to, FALSE)) return 0;
    FILE *f = _wfopen(to, L"ab");
    return f && fputs("\nはい\tOK\n", f) >= 0 && !fclose(f);
}
static void load_langs(void) {
    wchar_t dir[MAX_PATH], dst[MAX_PATH];
    GetTempPathW(MAX_PATH, dir); wcscat(dir, L"diavo-shelf-lang\\"); CreateDirectoryW(dir, NULL);
    swprintf(dst, MAX_PATH, L"%lsko.txt", dir); CHECK(with_a_line(L"translations\\ko.header.txt", dst));
    swprintf(dst, MAX_PATH, L"%lsen.txt", dir); CHECK(with_a_line(L"translations\\en.header.txt", dst));
    CHECK(lang_load_all(dir) >= 3);
}

static void skips_when_shelved_or_nothing_to_choose(void) {
    wchar_t sub_dll[MAX_PATH]; Driver dr;
    setup_home(L"ko");
    RemoveDirectoryW(vers);                                                                     /* versions 폴더 자체가 없다 */
    CHECK_INT(run_shelf(act_esc, NULL, &dr), 0); CHECK(!dr.seen);
    mkdir_in(home, L"versions");                                                                /* 빈 versions 폴더 */
    CHECK_INT(run_shelf(act_esc, NULL, &dr), 0); CHECK(!dr.seen);
    game(L"empty", L"readme.txt", "x"); game(L"tool", L"other.exe", "x");                       /* 게임 exe가 없다 */
    CHECK_INT(run_shelf(act_esc, NULL, &dr), 0); CHECK(!dr.seen);
    copy_self_as(L"0.16-03", L"diavo.exe");
    swprintf(sub_dll, MAX_PATH, L"%ls0.16-03\\winmm.dll", vers); make_our_dll(sub_dll, "sub");
    folder_at(sub_dll); CHECK(folder_shelved());                                                /* versions 안에서 켜진 경우 */
    CHECK_INT(run_shelf(act_esc, NULL, &dr), 0); CHECK(!dr.seen);
}

static void chooses_main_game_and_esc_leaves(void) {
    wchar_t last[64]; Driver dr;
    setup_home(L"ko"); game(L"v1", L"diavo.exe", "x");
    settings_write(L"versions", L"last", L"v1\\diavo.exe");

    CHECK_INT(run_shelf(act_esc, NULL, &dr), 1); CHECK(dr.seen); CHECK(!wcscmp(dr.title, L"버전 고르기"));
    settings_read(L"versions", L"last", last); CHECK(!wcscmp(last, L"v1\\diavo.exe"));          /* 닫기만 하면 지난 선택은 그대로 */
    CHECK_INT(run_shelf(act_x, NULL, &dr), 1); CHECK(dr.seen);
    CHECK_INT(run_shelf(act_close, NULL, &dr), 1); CHECK(dr.seen);

    /* 커서는 v1(1번 줄)에서 시작하므로 위로 한 번 올라가 Enter를 누르면 주 폴더 게임(0번 줄) */
    CHECK_INT(run_shelf(act_up_enter, NULL, &dr), 0); CHECK(dr.seen);
    settings_read(L"versions", L"last", last); CHECK(!wcscmp(last, L""));
    /* 다음에는 0번 줄에서 시작하므로 Enter만 눌러도 주 폴더 게임 */
    CHECK_INT(run_shelf(act_enter, NULL, &dr), 0); CHECK(dr.seen);
    /* 지워진 버전이 last에 남아 있어도 0번 줄(주 폴더)에서 시작한다 */
    settings_write(L"versions", L"last", L"없는 폴더\\diavo.exe");
    CHECK_INT(run_shelf(act_enter, NULL, &dr), 0); CHECK(dr.seen);
    settings_read(L"versions", L"last", last); CHECK(!wcscmp(last, L""));
    /* 설정에 언어가 없어도(미지원 주 게임이라 첫 언어 창이 안 뜬 때) Windows 언어로 뜬다 */
    DeleteFileW(settings_path);
    int want_lang = lang_first(GetUserDefaultUILanguage());
    CHECK_INT(run_shelf(act_esc, NULL, &dr), 1);
    CHECK(dr.seen && !wcscmp(dr.title, lang_label(want_lang, LABEL_SHELF_TITLE)));
}

static void starts_other_version_and_handles_dll_policy(void) {
    wchar_t out[MAX_PATH], exe[MAX_PATH], dll_home[MAX_PATH], dll_sub[MAX_PATH], last[64];
    char reply[512]; Driver dr; int down;
    setup_home(L"ko");
    swprintf(dll_home, MAX_PATH, L"%lswinmm.dll", home);
    swprintf(out, MAX_PATH, L"%lschild.txt", base);
    SetEnvironmentVariableW(L"DIAVO_SHELF_CHILD_OUT", out);

    /* 정렬 순서(StrCmpLogicalW): 1=0.08 옛판(알려진 미지원), 2=0.16-03 시험(번역 가능), 3=남의 dll(미지+남의 dll), 4=미지(미지) */
    copy_self_as(L"0.08 옛판", L"diavo.exe");
    swprintf(exe, MAX_PATH, L"%ls0.08 옛판\\diavo.exe", vers); seed_cache(L"v\\0.08 옛판\\diavo.exe", exe, MD5_08);
    copy_self_as(L"0.16-03 시험", L"diavo.exe");
    swprintf(exe, MAX_PATH, L"%ls0.16-03 시험\\diavo.exe", vers); seed_cache(L"v\\0.16-03 시험\\diavo.exe", exe, MD5_03);
    copy_self_as(L"남의 dll", L"diavo.exe");
    swprintf(exe, MAX_PATH, L"%ls남의 dll\\diavo.exe", vers); seed_cache(L"v\\남의 dll\\diavo.exe", exe, MD5_03);
    swprintf(dll_sub, MAX_PATH, L"%ls남의 dll\\winmm.dll", vers); write_raw(dll_sub, "foreign winmm bytes", 19);
    copy_self_as(L"미지", L"diavo.exe");

    /* 1. 번역 가능한 0.16-03 시험: 옛 우리 winmm.dll을 새 것으로 갈아 끼우고 실행하며 선택을 기억한다 */
    swprintf(dll_sub, MAX_PATH, L"%ls0.16-03 시험\\winmm.dll", vers); make_our_dll(dll_sub, "older");
    CHECK(!same_file(dll_home, dll_sub));
    DeleteFileW(out); down = 2;
    CHECK_INT(run_shelf(act_down_n_enter, &down, &dr), 1); CHECK(dr.seen);
    CHECK(same_file(dll_home, dll_sub));
    CHECK(wait_child_out(out, reply)); CHECK(strstr(reply, "0.16-03") != NULL && strstr(reply, "after=1") != NULL);
    settings_read(L"versions", L"last", last); CHECK(!wcscmp(last, L"0.16-03 시험\\diavo.exe"));

    /* 2. 다시 열면 커서가 0.16-03 시험에 있어 Enter만으로 바로 켜진다 */
    DeleteFileW(out);
    CHECK_INT(run_shelf(act_enter, NULL, &dr), 1); CHECK(dr.seen);
    CHECK(wait_child_out(out, reply)); CHECK(strstr(reply, "0.16-03") != NULL);

    /* 3. 번역하지 않는 버전(0.08 옛판)에도 winmm.dll을 넣는다: 한국어 윈도우에서 일본어가 깨지지 않는다 */
    DeleteFileW(out);
    CHECK_INT(run_shelf(act_up_enter, NULL, &dr), 1); CHECK(dr.seen);                           /* 2 → 1 */
    swprintf(dll_sub, MAX_PATH, L"%ls0.08 옛판\\winmm.dll", vers);
    CHECK(same_file(dll_home, dll_sub));
    CHECK(wait_child_out(out, reply)); CHECK(strstr(reply, "0.08") != NULL);
    settings_read(L"versions", L"last", last); CHECK(!wcscmp(last, L"0.08 옛판\\diavo.exe"));

    /* 4. 모르는 버전(미지): winmm.dll을 복사하고 켠다 */
    DeleteFileW(out); down = 3;                                                                 /* 1 → 4 */
    CHECK_INT(run_shelf(act_down_n_enter, &down, &dr), 1); CHECK(dr.seen);
    swprintf(dll_sub, MAX_PATH, L"%ls미지\\winmm.dll", vers);
    CHECK(same_file(dll_home, dll_sub));
    CHECK(wait_child_out(out, reply)); CHECK(strstr(reply, "after=1") != NULL);

    /* 5. 남의 winmm.dll이 있는 폴더: 바이트 그대로 두고 기록에 남긴 뒤 켠다 */
    DeleteFileW(out);
    CHECK_INT(run_shelf(act_up_enter, NULL, &dr), 1); CHECK(dr.seen);                           /* 4 → 3 */
    swprintf(dll_sub, MAX_PATH, L"%ls남의 dll\\winmm.dll", vers);
    size_t fsz = 0; unsigned char *fdata = file_read(dll_sub, &fsz);
    CHECK(fdata != NULL && fsz == 19 && !memcmp(fdata, "foreign winmm bytes", 19)); free(fdata);
    CHECK(wait_child_out(out, reply)); CHECK(strstr(reply, "after=1") != NULL);
    char *log = read_log();
    CHECK(strstr(log, "winmm.dll not copied") != NULL); CHECK(strstr(log, ":\\") == NULL);

    SetEnvironmentVariableW(L"DIAVO_SHELF_CHILD_OUT", NULL);
}

static void act_fail_then_main(HWND w, void *ctx) {
    int *saw_second = ctx;
    key(w, VK_DOWN); key(w, VK_RETURN);                                                         /* 1번 줄(깨진 exe)을 골라 실패 유도 */
    /* 첫 창이 닫히고 새 창이 다시 뜰 때까지 기다린다 */
    for (DWORD t0 = GetTickCount(); IsWindow(w) && GetTickCount() - t0 < 5000; Sleep(10)) {}
    HWND w2 = NULL;
    for (DWORD t0 = GetTickCount(); GetTickCount() - t0 < 5000; Sleep(10)) {
        HWND cand = FindWindowW(L"DiavoDialogWindow", NULL);
        if (cand && cand != w && IsWindowVisible(cand)) { w2 = cand; break; }
    }
    if (!w2) return;
    *saw_second = 1; Sleep(20);
    key(w2, VK_UP); key(w2, VK_RETURN);                                                         /* 커서가 1번 줄에 남았으니 위로 가서 0번(주 폴더) */
}
static void retries_when_relaunch_fails(void) {
    wchar_t last[64]; Driver dr; int saw_second = 0;
    setup_home(L"ko");
    game(L"깨진", L"diavo.exe", "not a valid pe executable");
    game(L"정상", L"diavo.exe", "x");
    settings_write(L"versions", L"last", L"");
    CHECK_INT(run_shelf(act_fail_then_main, &saw_second, &dr), 0);
    CHECK(dr.seen && saw_second);
    settings_read(L"versions", L"last", last); CHECK(!wcscmp(last, L""));
    char *log = read_log();
    CHECK(strstr(log, "could not start") != NULL); CHECK(strstr(log, ":\\") == NULL);
}

static void recognises_main_exe_with_cache_and_takes_shots(void) {
    wchar_t exe[MAX_PATH], msect[MAX_PATH], buf[64]; Driver dr;
    const wchar_t *self_name = wcsrchr(self_exe, L'\\'); self_name = self_name ? self_name + 1 : self_exe;
    swprintf(msect, MAX_PATH, L"m\\%ls", self_name);
    CreateDirectoryW(L"build", NULL); CreateDirectoryW(L"build\\shots", NULL);

    /* 먼저 빈 캐시에서 실행해 주 exe도 같은 versions.ini에 해시가 적히는지 확인 */
    setup_home(L"ko");
    game(L"0.16-03", L"diavo.exe", "x");
    CHECK_INT(run_shelf(act_esc, NULL, &dr), 1); CHECK(dr.seen);
    CHECK_INT(md5_text(msect, buf), 32);

    /* 이제 알려진 판들로 캐시를 채워 한국어·영어·일본어 창을 찍는다 */
    setup_home(L"ko");
    seed_cache(msect, self_exe, MD5_10);
    game(L"0.16-03", L"diavo.exe", "a"); swprintf(exe, MAX_PATH, L"%ls0.16-03\\diavo.exe", vers); seed_cache(L"v\\0.16-03\\diavo.exe", exe, MD5_03);
    game(L"0.15", L"diavo.exe", "b"); swprintf(exe, MAX_PATH, L"%ls0.15\\diavo.exe", vers); seed_cache(L"v\\0.15\\diavo.exe", exe, MD5_15);
    game(L"내가 받은 0.13", L"diavo.exe", "c"); swprintf(exe, MAX_PATH, L"%ls내가 받은 0.13\\diavo.exe", vers); seed_cache(L"v\\내가 받은 0.13\\diavo.exe", exe, MD5_13);
    game(L"0.16-12", L"diavo.exe", "d"); swprintf(exe, MAX_PATH, L"%ls0.16-12\\diavo.exe", vers); seed_cache(L"v\\0.16-12\\diavo.exe", exe, MD5_12);
    game(L"모르는 판", L"diavo.exe", "e");

    CHECK_INT(run_shelf(act_shot_esc, (void *)L"build\\shots\\shelf_ko.png", &dr), 1);
    CHECK(dr.seen && !wcscmp(dr.title, L"버전 고르기") && dr.rect.right >= 300 && dr.rect.right <= 600 && dr.rect.bottom <= 480);

    settings_write(L"loader", L"language", L"en");
    CHECK_INT(run_shelf(act_shot_esc, (void *)L"build\\shots\\shelf_en.png", &dr), 1);
    CHECK(dr.seen && !wcscmp(dr.title, L"Choose a version") && dr.rect.right >= 300 && dr.rect.right <= 600 && dr.rect.bottom <= 480);

    settings_write(L"loader", L"language", L"ja");
    CHECK_INT(run_shelf(act_shot_esc, (void *)L"build\\shots\\shelf_ja.png", &dr), 1);
    CHECK(dr.seen && !wcscmp(dr.title, L"バージョンを選ぶ") && dr.rect.right >= 300 && dr.rect.right <= 600 && dr.rect.bottom <= 480);

    /* 긴 이름들 */
    setup_home(L"ko");
    game(L"아주 긴 폴더 이름이 창 너비를 넘어가면 줄임표로 잘려서 오른쪽 날짜와 겹치지 않아야 한다", L"diavo.exe", "a");
    swprintf(exe, MAX_PATH, L"%ls아주 긴 폴더 이름이 창 너비를 넘어가면 줄임표로 잘려서 오른쪽 날짜와 겹치지 않아야 한다\\diavo.exe", vers);
    seed_cache(L"v\\아주 긴 폴더 이름이 창 너비를 넘어가면 줄임표로 잘려서 오른쪽 날짜와 겹치지 않아야 한다\\diavo.exe", exe, MD5_15);
    game(L"非常に長い日本語のフォルダ名テスト0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ", L"diavo.exe", "b");
    game(L"very_long_ascii_folder_name_with_two_exes_0123456789_abcdef", L"diavo.exe", "c");
    game(L"very_long_ascii_folder_name_with_two_exes_0123456789_abcdef", L"diavoH.exe", "d");
    CHECK_INT(run_shelf(act_shot_esc, (void *)L"build\\shots\\shelf_long.png", &dr), 1);
    CHECK(dr.seen && dr.rect.right == 600 && dr.rect.bottom <= 480);

    /* 30개 버전(스크롤: 맨 위 + 20번 기억). 캐시 파일은 한 번에 적어 디스크 왕복을 줄인다 */
    setup_home(L"ko");
    FILE *cf = _wfopen(ini, L"wb"); CHECK(cf != NULL);
    if (cf) {
        WIN32_FILE_ATTRIBUTE_DATA d; wchar_t line[256];
        fwrite("\xFF\xFE", 1, 2, cf);
        if (GetFileAttributesExW(self_exe, GetFileExInfoStandard, &d)) {
            long long sz = (long long)d.nFileSizeHigh << 32 | d.nFileSizeLow;
            unsigned long long st = (unsigned long long)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime;
            int k = swprintf(line, 256, L"[%ls]\r\nsize=%lld\r\ntime=%016llX\r\nmd5=%ls\r\n", msect, sz, st, MD5_10);
            fwrite(line, sizeof *line, (size_t)k, cf);
        }
        for (int i = 1; i <= 30; i++) {
            wchar_t fname[32]; swprintf(fname, 32, L"버전 %02d", i); game(fname, L"diavo.exe", "z");
            swprintf(exe, MAX_PATH, L"%ls%ls\\diavo.exe", vers, fname);
            if (GetFileAttributesExW(exe, GetFileExInfoStandard, &d)) {
                long long sz = (long long)d.nFileSizeHigh << 32 | d.nFileSizeLow;
                unsigned long long st = (unsigned long long)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime;
                int k = swprintf(line, 256, L"[v\\%ls\\diavo.exe]\r\nsize=%lld\r\ntime=%016llX\r\nmd5=%ls\r\n", fname, sz, st, i % 3 == 0 ? MD5_03 : MD5_15);
                fwrite(line, sizeof *line, (size_t)k, cf);
            }
        }
        fclose(cf);
    }
    CHECK_INT(run_shelf(act_shot_esc, (void *)L"build\\shots\\shelf_30_top.png", &dr), 1);
    CHECK(dr.seen && dr.rect.right >= 300 && dr.rect.right <= 600 && dr.rect.bottom <= 480);
    settings_write(L"versions", L"last", L"버전 20\\diavo.exe");
    CHECK_INT(run_shelf(act_shot_esc, (void *)L"build\\shots\\shelf_30_mid.png", &dr), 1);
    CHECK(dr.seen && dr.rect.right >= 300 && dr.rect.right <= 600 && dr.rect.bottom <= 480);
}

/* 폴더 이름이 settings_read의 64자보다 길어도 지난번에 고른 줄에서 시작한다 */
static void remembers_a_long_folder_name(void) {
    static const wchar_t NAME[] = L"0123456789012345678901234567890123456789012345678901234567890123456789 긴 이름";
    wchar_t last[MAX_PATH]; Driver dr;
    setup_home(L"ko"); game(NAME, L"diavo.exe", "x");
    swprintf(last, MAX_PATH, L"%ls\\diavo.exe", NAME); settings_write(L"versions", L"last", last);
    CHECK_INT(run_shelf(act_up_enter, NULL, &dr), 0); CHECK(dr.seen);                           /* 1 → 0. 못 알아보면 0에서 1로 돌아간다 */
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    wchar_t child_out[MAX_PATH];
    if (GetEnvironmentVariableW(L"DIAVO_SHELF_CHILD_OUT", child_out, MAX_PATH)) {
        wchar_t cwd[MAX_PATH], after[32]; int has_after = GetEnvironmentVariableW(L"DIAVO_AFTER", after, 32) > 0;
        GetCurrentDirectoryW(MAX_PATH, cwd);
        FILE *f = _wfopen(child_out, L"wb");
        if (f) {
            char u[512]; WideCharToMultiByte(CP_UTF8, 0, cwd, -1, u, sizeof u, NULL, NULL);
            fprintf(f, "%s|after=%d\n", u, has_after); fclose(f);
        }
        return 0;
    }
    GetModuleFileNameW(NULL, self_exe, 1024);
    wchar_t dname[64]; swprintf(dname, 64, L"diavo-shelf-%lu", GetCurrentProcessId());
    hidden_desk = CreateDesktopW(dname, NULL, NULL, 0, GENERIC_ALL, NULL);
    if (!hidden_desk || !SetThreadDesktop(hidden_desk)) { printf("FAIL no hidden desktop\n"); return 1; }

    RUN(knows_the_table) RUN(lists_the_versions_folder) RUN(recognises_and_caches_by_hash) RUN(read_only_ini_still_answers)
    RUN(a_cache_that_cannot_be_opened_is_left_alone) RUN(a_cache_held_with_delete_sharing_only_is_left_alone)
    RUN(a_zero_byte_or_ansi_ini_is_replaced) RUN(sections_keep_their_leading_spaces) RUN(long_folder_names_keep_the_exe_suffix)
    RUN(a_cache_path_too_long_still_lists) RUN(cached_refuses_non_ascii_digits) RUN(shelf_names_are_case_blind_and_files_only)
    RUN(brackets_in_a_folder_name_are_never_cached) RUN(an_interrupted_store_is_recovered)
    RUN(skips_when_no_translation_is_loaded)
    load_langs();
    RUN(skips_when_shelved_or_nothing_to_choose) RUN(chooses_main_game_and_esc_leaves) RUN(remembers_a_long_folder_name)
    RUN(starts_other_version_and_handles_dll_policy) RUN(retries_when_relaunch_fails)
    RUN(recognises_main_exe_with_cache_and_takes_shots)
    printf("%d checks, %d failures\n", test_checks, test_failures); return test_failures != 0;
}
