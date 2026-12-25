/* versions 폴더 목록과 MD5 기억 시험. 파일은 임시 폴더 아래에 만들고 시험마다 비운다 */
#include "test.h"
#include "crypt.h"
#include "file.h"
#include "shelf.h"
#include <stdlib.h>

static wchar_t base[MAX_PATH], home[MAX_PATH], vers[MAX_PATH], ini[MAX_PATH];
static const wchar_t MD5_08[] = L"7141db715d00e7ca445ae9967a95e6d6";     /* 0.08의 MD5. docs/versions.tsv의 첫 줄 */
static const char MD5_08_TEXT[] = "7141db715d00e7ca445ae9967a95e6d6";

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

TEST_MAIN(RUN(knows_the_table) RUN(lists_the_versions_folder) RUN(recognises_and_caches_by_hash) RUN(read_only_ini_still_answers)
    RUN(a_cache_that_cannot_be_opened_is_left_alone) RUN(a_cache_held_with_delete_sharing_only_is_left_alone)
    RUN(a_zero_byte_or_ansi_ini_is_replaced) RUN(sections_keep_their_leading_spaces) RUN(long_folder_names_keep_the_exe_suffix)
    RUN(a_cache_path_too_long_still_lists) RUN(cached_refuses_non_ascii_digits) RUN(shelf_names_are_case_blind_and_files_only)
    RUN(brackets_in_a_folder_name_are_never_cached) RUN(an_interrupted_store_is_recovered))
