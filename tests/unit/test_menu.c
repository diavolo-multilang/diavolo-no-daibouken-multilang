#include "game_exe.h"
#include "game_text.h"
#include "lang.h"
#include "menu.h"
#include "pic_bytes.h"

enum { JA, EN, FR, KO, ZH, ALL };       /* 폴더에서 찾은 차례 */

static void load_languages(void) {
    const struct { const wchar_t *file; const char *text; } FILES[] = {
        {L"en.txt", "# language: en\n# name: English\nあ\ta\n"}, {L"fr.txt", "# language: fr\n# name: Français\n# menu: Langue\nあ\ta\n"},
        {L"ko.txt", "# language: ko\n# name: 한국어\n# menu: 언어\n# menu_font: 글꼴\n# menu_effects: 효과음 글자\n# font: hangul.otf | 본고딕\n# font: NanumSquareB.ttf | 상자보다 긴 글꼴 이름\nあ\t가\n"},
        {L"zh.txt", "# language: zh\n# name: Traditional Chinese\nあ\ta\n"}};
    wchar_t folder[MAX_PATH], path[MAX_PATH]; GetTempPathW(MAX_PATH, folder); wcscat(folder, L"diavo-menu-시험\\"); CreateDirectoryW(folder, NULL);
    for (int i = 0; i < 4; i++) {
        swprintf(path, MAX_PATH, L"%ls%ls", folder, FILES[i].file);
        FILE *f = _wfopen(path, L"wb"); fputs(FILES[i].text, f); fclose(f);
    }
    static const wchar_t *const FONT_FILES[] = {L"hangul.otf", L"NanumSquareB.ttf"};
    for (int i = 0; i < 2; i++) { wchar_t from[64]; swprintf(from, 64, L"assets\\%ls", FONT_FILES[i]); swprintf(path, MAX_PATH, L"%ls%ls", folder, FONT_FILES[i]); CHECK(CopyFileW(from, path, FALSE)); }
    start(1); s(2); s(1); s(2); s(1); b(0); b(0); b(0); b(1); l(2); run(KEEP, 2, 0, 0);           /* 효과음이 하나 든 그림 글자 파일 */
    swprintf(path, MAX_PATH, L"%lsko.pic", folder); FILE *f = _wfopen(path, L"wb"); fwrite(file, 1, size, f); fclose(f);
    CHECK_INT(lang_load_all(folder), ALL);
}
static MenuWords words(int lang, Pick what) { MenuWords w; lang_use(lang); menu_words(what, &w); return w; }
static void says_the_language_in_its_own_words(void) {
    MenuWords w = words(KO, PICK_LANGUAGE); CHECK_STR(w.label, T(L"언어")); CHECK_STR(w.name, T(L"한국어")); CHECK_STR(w.title, T(L"언어: 한국어"));
    w = words(JA, PICK_LANGUAGE); CHECK_STR(w.label, T(L"言語")); CHECK_STR(w.name, T(L"日本語")); CHECK_STR(w.title, T(L"言語: 日本語"));
    w = words(EN, PICK_LANGUAGE); CHECK_STR(w.label, "Language"); CHECK_STR(w.name, "English"); CHECK_STR(w.title, "Language");      /* 둘을 함께 쓰면 타이틀의 상자를 넘는다 */
}
static void shows_the_code_when_the_name_cannot_be_drawn_or_is_too_long(void) {
    MenuWords w = words(FR, PICK_LANGUAGE); CHECK_STR(w.label, "Langue"); CHECK_STR(w.name, "fr"); CHECK_STR(w.title, "Langue: fr");
    w = words(ZH, PICK_LANGUAGE); CHECK_STR(w.label, "Language"); CHECK_STR(w.name, "zh"); CHECK_STR(w.title, "Language: zh");
}
static void says_the_font_and_the_sound_effects(void) {
    MenuWords w = words(KO, PICK_FONT); CHECK_STR(w.label, T(L"글꼴")); CHECK_STR(w.name, T(L"본고딕"));
    w = words(KO, PICK_EFFECTS); CHECK_STR(w.label, T(L"효과음 글자")); CHECK_STR(w.name, T(L"한국어"));
    lang_next(PICK_EFFECTS); w = words(KO, PICK_EFFECTS); CHECK_STR(w.name, T(L"日本語")); lang_next(PICK_EFFECTS);
    lang_next(PICK_FONT); w = words(KO, PICK_FONT); CHECK_STR(w.name, "2"); lang_next(PICK_FONT);           /* 칸보다 긴 이름이면 몇 번째인지 */
}
static void has_a_row_for_everything_that_can_be_chosen(void) {
    lang_use(KO); CHECK_INT(menu_rows(), 10); CHECK_INT(menu_pick(7), PICK_LANGUAGE); CHECK_INT(menu_pick(8), PICK_FONT); CHECK_INT(menu_pick(9), PICK_EFFECTS);
    lang_use(JA); CHECK_INT(menu_rows(), 8); CHECK_INT(menu_pick(7), PICK_LANGUAGE); lang_use(EN); CHECK_INT(menu_rows(), 8);
}
static void moves_only_into_out_of_and_between_our_rows(void) {
    for (int rows = 8; rows <= 10; rows++) {
        CHECK_INT(menu_move(0, rows, 1, 0), rows - 1); CHECK_INT(menu_move(7, rows, 1, 0), 6);       /* 위 */
        CHECK_INT(menu_move(6, rows, 0, 1), 7); CHECK_INT(menu_move(rows - 1, rows, 0, 1), 0);       /* 아래 */
        for (int row = 1; row < 7; row++) CHECK_INT(menu_move(row, rows, 1, 0), -1);                 /* 나머지는 게임이 옮긴다 */
        for (int row = 0; row < 6; row++) CHECK_INT(menu_move(row, rows, 0, 1), -1);
        for (int row = 0; row < rows; row++) CHECK_INT(menu_move(row, rows, 0, 0), -1);
        CHECK_INT(menu_move(7, rows, 1, 1), 6); CHECK_INT(menu_move(6, rows, 1, 1), -1);             /* 함께 누르면 게임처럼 위가 먼저다 */
    }
    CHECK_INT(menu_move(7, 10, 0, 1), 8); CHECK_INT(menu_move(8, 10, 0, 1), 9); CHECK_INT(menu_move(9, 10, 1, 0), 8);
    for (int row = 8; row < 10; row++) {                                                               /* F9로 언어를 바꿔 줄이 줄어든 바로 뒤: 마지막 줄에 있는 것과 같다 */
        CHECK_INT(menu_move(row, 8, 0, 0), -1); CHECK_INT(menu_move(row, 8, 1, 0), 6); CHECK_INT(menu_move(row, 8, 0, 1), 0);
    }
}
/* 게임 코드 안의 자리. 로더는 이 주소를 모르고 모양으로 찾는다 */
static const struct { const char *build; unsigned drawing, ok, move, last, show, title_row, title_ok, cursor; } BUILDS[] = {
    {"10", 0x78b50, 0x336b7, 0x33664, 0x33806, 0x33598, 0x160042, 0x15eae5, 0xcb7727}, {"03", 0x77ac0, 0x32f0f, 0x32ebe, 0x33235, 0x32e48, 0x15d692, 0x15c135, 0xcb3243},
    {"run", 0x78700, 0x33373, 0x33320, 0x334c2, 0x332a8, 0x1611e2, 0x15fc85, 0xcbb71f}};
static const struct { unsigned at; int size; } BOX[] = {{0x18, 0xAD}, {0x8f, 0xEF}, {0x99, 0xEF}, {0xa8, 0xEE}, {0xbe, 0xEE}, {0xec, 0xEE}, {0xf9, 0xEE}};
enum { START = 8, ROW_TEXT = 0x1c4, ARROW = 0x371 };

static int number_at(const unsigned char *p) { int v; memcpy(&v, p, 4); return v; }
static const unsigned char *called(const unsigned char *site) { return site + 5 + number_at(site + 1); }

static void changes_the_same_places_in_every_build(void) {
    for (int i = 0; i < 3; i++) {
        unsigned char *m = map_exe(BUILDS[i].build); Image im; if (!m || !image_open(&im, m)) continue;
        unsigned char *drawing = m + BUILDS[i].drawing; const unsigned char *end = m + im.text + im.text_size; signed char *cursor = (signed char *)m + BUILDS[i].cursor;
        const unsigned char *const sites[] = {drawing + ROW_TEXT, drawing + ARROW, m + BUILDS[i].ok, m + BUILDS[i].move, drawing + START, m + BUILDS[i].show, m + BUILDS[i].title_row, m + BUILDS[i].title_ok};
        for (int k = 0; k < 7; k++) CHECK_INT(number_at(drawing + BOX[k].at), BOX[k].size);
        for (int k = 0; k < 8; k++) CHECK(k < 4 ? sites[k][0] != 0xE8 : called(sites[k]) >= m && called(sites[k]) < end);
        lang_use(JA); CHECK(menu_install(&im));
        for (int k = 0; k < 8; k++) { CHECK_INT(sites[k][0], 0xE8); CHECK(called(sites[k]) < m || called(sites[k]) >= end); }
        /* 화면을 그리기 전마다 상자를 줄 수에 맞추고, 줄이 줄었으면 커서를 안으로 옮긴다 */
        const struct { int lang, before, after, more; } STEPS[] = {{JA, 3, 3, 20}, {KO, 7, 7, 60}, {KO, 9, 9, 60}, {EN, 9, 7, 20}, {KO, 0, 0, 60}, {JA, 8, 7, 20}};
        for (int n = 0; n < 6; n++) {
            lang_use(STEPS[n].lang); *cursor = (signed char)STEPS[n].before; menu_fit(); CHECK_INT(*cursor, STEPS[n].after);
            for (int k = 0; k < 7; k++) CHECK_INT(number_at(drawing + BOX[k].at), BOX[k].size + STEPS[n].more);
        }
        CHECK(!menu_install(&im));                                              /* 이미 바꾼 것은 다시 바꾸지 않는다 */
    }
}
static void changes_nothing_when_one_place_is_different(void) {
    for (int i = 0; i < 3; i++) {
        unsigned char *m = map_exe(BUILDS[i].build); Image im; if (!m || !image_open(&im, m)) continue;
        const unsigned at[] = {BUILDS[i].drawing + BOX[2].at, BUILDS[i].drawing + ROW_TEXT, BUILDS[i].drawing + ARROW, BUILDS[i].ok, BUILDS[i].move, BUILDS[i].last, BUILDS[i].show - 2, BUILDS[i].title_row - 2, BUILDS[i].title_ok - 10, BUILDS[i].drawing + START};
        unsigned char *before = malloc(im.text_size);
        for (int k = 0; k < 10; k++) {
            unsigned char *p = m + at[k], old = *p, other = old ^ 1;
            CHECK(image_poke(p, &other, 1)); memcpy(before, m + im.text, im.text_size);
            CHECK(!menu_install(&im)); CHECK(!memcmp(before, m + im.text, im.text_size));
            CHECK(image_poke(p, &old, 1));
        }
        free(before);
    }
    Image own; CHECK(image_open(&own, GetModuleHandleW(NULL))); CHECK(!menu_install(&own));
}
/* 화면 번호를 적는 자리를 못 찾아도 「언어」 줄은 놓는다. 앞의 시험이 바꾼 것과 섞이지 않게 사본을 펼친다 */
static void keeps_the_rows_without_the_screen_number(void) {
    for (int i = 0; i < 3; i++) {
        wchar_t name[32], path[600], temp[MAX_PATH], copy[MAX_PATH];
        swprintf(name, 32, L"DIAVO_EXE_%S", BUILDS[i].build);
        if (!GetEnvironmentVariableW(name, path, 600) || GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) { printf("  건너뜀: 원본 %s 없음\n", BUILDS[i].build); continue; }
        GetTempPathW(MAX_PATH, temp); GetTempFileNameW(temp, L"dia", 0, copy);
        unsigned char *m = CopyFileW(path, copy, FALSE) ? (unsigned char *)LoadLibraryExW(copy, NULL, DONT_RESOLVE_DLL_REFERENCES) : NULL;
        Image im; CHECK(m && image_open(&im, m)); if (!m) continue;
        unsigned char *number = m + BUILDS[i].title_ok - 10 - 816, other = 10;     /* title_ok는 모양의 처음에서 10바이트 뒤의 call */
        CHECK(number[0] == 0xC7 && number[1] == 0x05 && number[6] == 9);
        CHECK(image_poke(number + 6, &other, 1));
        lang_use(JA); CHECK(menu_install(&im));
        CHECK(called(m + BUILDS[i].title_row) < m || called(m + BUILDS[i].title_row) >= m + im.text + im.text_size);
        CHECK(!menu_on_title());
        FreeLibrary((HMODULE)m); DeleteFileW(copy);
    }
}
TEST_MAIN(RUN(load_languages) RUN(says_the_language_in_its_own_words) RUN(shows_the_code_when_the_name_cannot_be_drawn_or_is_too_long) RUN(says_the_font_and_the_sound_effects) RUN(has_a_row_for_everything_that_can_be_chosen)
          RUN(moves_only_into_out_of_and_between_our_rows)
          RUN(changes_nothing_when_one_place_is_different) RUN(changes_the_same_places_in_every_build) RUN(keeps_the_rows_without_the_screen_number))
