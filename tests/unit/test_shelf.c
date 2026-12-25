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
    const wchar_t section[] = L"캐시 폴더\\diavo.exe";                                             /* 섹션 이름에 한글이 들어간다 */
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
    const wchar_t section[] = L"잠금\\diavo.exe";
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

TEST_MAIN(RUN(knows_the_table) RUN(lists_the_versions_folder) RUN(recognises_and_caches_by_hash) RUN(read_only_ini_still_answers))
