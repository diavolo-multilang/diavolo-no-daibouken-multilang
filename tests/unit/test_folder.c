/* 우리 파일의 자리. versions\<이름>\에 넣은 게임은 두 단계 위의 diavo_lang을 쓴다 */
#include "test.h"
#include "folder.h"

static wchar_t base[MAX_PATH];

static const wchar_t *under(const wchar_t *rest) {
    static wchar_t paths[8][MAX_PATH]; static int next; wchar_t *p = paths[next++ % 8];
    swprintf(p, MAX_PATH, L"%ls%ls", base, rest); return p;
}
static void make(const wchar_t *rest) { CreateDirectoryW(under(rest), NULL); }

static void finds_everything_next_to_the_dll(void) {
    folder_at(under(L"game\\winmm.dll"));
    CHECK(!wcscmp(folder_here(L"a.txt"), under(L"game\\a.txt"))); CHECK(!wcscmp(folder_home(L"a.txt"), under(L"game\\a.txt")));
    CHECK(!wcscmp(folder_lang(L"log.txt"), under(L"game\\diavo_lang\\log.txt"))); CHECK(!wcscmp(folder_lang(L""), under(L"game\\diavo_lang\\")));
    CHECK(!folder_shelved());
}
static void uses_the_translations_two_levels_up_from_a_version(void) {
    folder_at(under(L"game\\versions\\0.15\\winmm.dll"));
    CHECK(folder_shelved());
    CHECK(!wcscmp(folder_here(L"a"), under(L"game\\versions\\0.15\\a"))); CHECK(!wcscmp(folder_home(L"a"), under(L"game\\a")));
    CHECK(!wcscmp(folder_lang(L"a"), under(L"game\\diavo_lang\\a")));
    folder_at(under(L"game\\Versions\\0.15\\winmm.dll")); CHECK(folder_shelved());
}
static void keeps_to_a_version_that_has_its_own_translations(void) {
    folder_at(under(L"game\\versions\\own\\winmm.dll"));
    CHECK(!folder_shelved()); CHECK(!wcscmp(folder_lang(L"a"), under(L"game\\versions\\own\\diavo_lang\\a")));
}
static void stays_put_anywhere_else(void) {
    static const wchar_t *const HERE[] = {L"game\\others\\y\\", L"bare\\versions\\x\\", L"game\\versions\\", L"game\\oldversions\\x\\"};
    for (int i = 0; i < 4; i++) {
        wchar_t dll[MAX_PATH]; swprintf(dll, MAX_PATH, L"%lswinmm.dll", under(HERE[i]));
        folder_at(dll);
        CHECK(!folder_shelved()); CHECK(!wcscmp(folder_home(L""), under(HERE[i])));
    }
}
static void gives_two_paths_at_once(void) {
    folder_at(under(L"game\\versions\\0.15\\winmm.dll"));
    CHECK(wcscmp(folder_here(L"f"), folder_home(L"f")));
    const wchar_t *one = folder_lang(L"1"), *two = folder_lang(L"2"); CHECK(wcscmp(one, two));
}
static void reads_its_own_place(void) {
    folder_find(NULL);                                    /* NULL은 이 시험 실행 파일이다 */
    CHECK(GetFileAttributesW(folder_here(L"test_folder.exe")) != INVALID_FILE_ATTRIBUTES);
}
static void prepare(void) {
    GetTempPathW(MAX_PATH, base); wcscat(base, L"diavo folder's 시험\\"); CreateDirectoryW(base, NULL);
    static const wchar_t *const ALL[] = {L"game", L"game\\diavo_lang", L"game\\versions", L"game\\versions\\0.15", L"game\\versions\\own", L"game\\versions\\own\\diavo_lang",
                                         L"game\\others", L"game\\others\\y", L"bare", L"bare\\versions", L"bare\\versions\\x", L"game\\oldversions", L"game\\oldversions\\x"};
    for (int i = 0; i < 13; i++) make(ALL[i]);
}
TEST_MAIN(prepare(); RUN(finds_everything_next_to_the_dll) RUN(uses_the_translations_two_levels_up_from_a_version) RUN(keeps_to_a_version_that_has_its_own_translations)
          RUN(stays_put_anywhere_else) RUN(gives_two_paths_at_once) RUN(reads_its_own_place))
