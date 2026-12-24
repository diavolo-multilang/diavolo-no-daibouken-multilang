#include "game_exe.h"
#include "game_text.h"
#include "lang.h"
#include "menu.h"

enum { JA, EN, FR, KO, ZH, ALL };       /* 폴더에서 찾은 차례 */

static void load_languages(void) {
    const struct { const wchar_t *file; const char *text; } FILES[] = {
        {L"en.txt", "# language: en\n# name: English\nあ\ta\n"}, {L"fr.txt", "# language: fr\n# name: Français\n# menu: Langue\nあ\ta\n"},
        {L"ko.txt", "# language: ko\n# name: 한국어\n# menu: 언어\nあ\t가\n"},
        {L"zh.txt", "# language: zh\n# name: Traditional Chinese\nあ\ta\n"}};
    wchar_t folder[MAX_PATH], path[MAX_PATH]; GetTempPathW(MAX_PATH, folder); wcscat(folder, L"diavo-menu-시험\\"); CreateDirectoryW(folder, NULL);
    for (int i = 0; i < 4; i++) {
        swprintf(path, MAX_PATH, L"%ls%ls", folder, FILES[i].file);
        FILE *f = _wfopen(path, L"wb"); fputs(FILES[i].text, f); fclose(f);
    }
    CHECK_INT(lang_load_all(folder), ALL);
}
static void says_the_language_in_its_own_words(void) {
    MenuWords w;
    menu_words(KO, &w); CHECK_STR(w.label, T(L"언어")); CHECK_STR(w.name, T(L"한국어")); CHECK_STR(w.title, T(L"언어: 한국어"));
    menu_words(JA, &w); CHECK_STR(w.label, T(L"言語")); CHECK_STR(w.name, T(L"日本語")); CHECK_STR(w.title, T(L"言語: 日本語"));
    menu_words(EN, &w); CHECK_STR(w.label, "Language"); CHECK_STR(w.name, "English"); CHECK_STR(w.title, "Language");      /* 둘을 함께 쓰면 타이틀의 상자를 넘는다 */
}
static void shows_the_code_when_the_name_cannot_be_drawn_or_is_too_long(void) {
    MenuWords w;
    menu_words(FR, &w); CHECK_STR(w.label, "Langue"); CHECK_STR(w.name, "fr"); CHECK_STR(w.title, "Langue: fr");
    menu_words(ZH, &w); CHECK_STR(w.label, "Language"); CHECK_STR(w.name, "zh"); CHECK_STR(w.title, "Language: zh");
}
static void moves_only_into_and_out_of_our_row(void) {
    CHECK_INT(menu_move(0, 1, 0), 7); CHECK_INT(menu_move(7, 1, 0), 6);          /* 위 */
    CHECK_INT(menu_move(6, 0, 1), 7); CHECK_INT(menu_move(7, 0, 1), 0);          /* 아래 */
    for (int row = 1; row < 7; row++) CHECK_INT(menu_move(row, 1, 0), -1);       /* 나머지는 게임이 옮긴다 */
    for (int row = 0; row < 6; row++) CHECK_INT(menu_move(row, 0, 1), -1);
    for (int row = 0; row < 8; row++) CHECK_INT(menu_move(row, 0, 0), -1);
    CHECK_INT(menu_move(7, 1, 1), 6); CHECK_INT(menu_move(6, 1, 1), -1);         /* 함께 누르면 게임처럼 위가 먼저다 */
}
/* 게임 코드 안의 자리. 로더는 이 주소를 모르고 모양으로 찾는다 */
static const struct { const char *build; unsigned drawing, ok, move, last, show, title_row, title_ok; } BUILDS[] = {
    {"10", 0x78b50, 0x336b7, 0x33664, 0x33806, 0x33598, 0x160042, 0x15eae5}, {"03", 0x77ac0, 0x32f0f, 0x32ebe, 0x33235, 0x32e48, 0x15d692, 0x15c135}};
static const struct { unsigned at; int size; } BOX[] = {{0x18, 0xAD}, {0x8f, 0xEF}, {0x99, 0xEF}, {0xa8, 0xEE}, {0xbe, 0xEE}, {0xec, 0xEE}, {0xf9, 0xEE}};
enum { ROW_TEXT = 0x1c4, ARROW = 0x371 };

static int number_at(const unsigned char *p) { int v; memcpy(&v, p, 4); return v; }
static const unsigned char *called(const unsigned char *site) { return site + 5 + number_at(site + 1); }

static void changes_the_same_places_in_both_builds(void) {
    for (int i = 0; i < 2; i++) {
        unsigned char *m = map_exe(BUILDS[i].build); Image im; if (!m || !image_open(&im, m)) continue;
        unsigned char *drawing = m + BUILDS[i].drawing; const unsigned char *end = m + im.text + im.text_size;
        const unsigned char *const sites[] = {drawing + ROW_TEXT, drawing + ARROW, m + BUILDS[i].ok, m + BUILDS[i].move, m + BUILDS[i].show, m + BUILDS[i].title_row, m + BUILDS[i].title_ok};
        for (int k = 0; k < 7; k++) CHECK_INT(number_at(drawing + BOX[k].at), BOX[k].size);
        for (int k = 0; k < 7; k++) CHECK(k < 4 ? sites[k][0] != 0xE8 : called(sites[k]) >= m && called(sites[k]) < end);
        CHECK(menu_install(&im));
        for (int k = 0; k < 7; k++) CHECK_INT(number_at(drawing + BOX[k].at), BOX[k].size + 20);
        for (int k = 0; k < 7; k++) { CHECK_INT(sites[k][0], 0xE8); CHECK(called(sites[k]) < m || called(sites[k]) >= end); }
        CHECK(!menu_install(&im));                                              /* 이미 바꾼 것은 다시 바꾸지 않는다 */
    }
}
static void changes_nothing_when_one_place_is_different(void) {
    for (int i = 0; i < 2; i++) {
        unsigned char *m = map_exe(BUILDS[i].build); Image im; if (!m || !image_open(&im, m)) continue;
        const unsigned at[] = {BUILDS[i].drawing + BOX[2].at, BUILDS[i].drawing + ROW_TEXT, BUILDS[i].drawing + ARROW, BUILDS[i].ok, BUILDS[i].move, BUILDS[i].last, BUILDS[i].show - 2, BUILDS[i].title_row - 2, BUILDS[i].title_ok - 10};
        unsigned char *before = malloc(im.text_size);
        for (int k = 0; k < 9; k++) {
            unsigned char *p = m + at[k], old = *p, other = old ^ 1;
            CHECK(image_poke(p, &other, 1)); memcpy(before, m + im.text, im.text_size);
            CHECK(!menu_install(&im)); CHECK(!memcmp(before, m + im.text, im.text_size));
            CHECK(image_poke(p, &old, 1));
        }
        free(before);
    }
    Image own; CHECK(image_open(&own, GetModuleHandleW(NULL))); CHECK(!menu_install(&own));
}
TEST_MAIN(RUN(load_languages) RUN(says_the_language_in_its_own_words) RUN(shows_the_code_when_the_name_cannot_be_drawn_or_is_too_long) RUN(moves_only_into_and_out_of_our_row)
          RUN(changes_nothing_when_one_place_is_different) RUN(changes_the_same_places_in_both_builds))
