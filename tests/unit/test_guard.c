#include "game_exe.h"
#include "game_text.h"
#include "guard.h"
#include "log.h"
#include "patterns.h"
#include "strings.h"

static char b5[5], b6[6], b7[7], b8[8];

static void copies_without_splitting_characters(void) {
    CHECK_INT(guard_copy(b5, 5, T(L"가나다")), 1); CHECK_STR(b5, T(L"가나"));        /* 4바이트 + 끝 표시 */
    CHECK_INT(guard_copy(b6, 6, T(L"가나다")), 1); CHECK_STR(b6, T(L"가나"));        /* 반쪽 글자를 남기지 않는다 */
    CHECK_INT(guard_copy(b7, 7, T(L"가나다")), 0); CHECK_STR(b7, T(L"가나다"));
    CHECK_INT(guard_copy(b5, 5, ""), 0); CHECK_STR(b5, "");
    CHECK_INT(guard_copy(b5, 1, "a"), 1); CHECK_STR(b5, "");
}
static void appends_without_splitting_characters(void) {
    strcpy(b5, "a"); CHECK_INT(guard_append(b5, 5, T(L"가나")), 1); CHECK_STR(b5, T(L"a가"));
    strcpy(b8, "a"); CHECK_INT(guard_append(b8, 8, T(L"가나")), 0); CHECK_STR(b8, T(L"a가나"));
    strcpy(b5, "abcd"); CHECK_INT(guard_append(b5, 5, "e"), 1); CHECK_STR(b5, "abcd"); CHECK_INT(guard_append(b5, 5, ""), 0);
}
typedef int (*Copy)(char *, size_t, const char *); typedef int (*Format)(char *, size_t, const char *, ...);
static Image im; static unsigned char *base; static Copy cpy, cat; static Format fmt; static int k, ko; static wchar_t logfile[MAX_PATH];

static void finds_each_function_once(void) {
    const struct { const char *build; unsigned cpy, cat, fmt, text, draw, fonts, fixed; } known[] = {
        {"10", 0x31f49f, 0x31fb55, 0x1060, 0x1ae020, 0x1adb70, 0x13ce03, 0x13cf2a}, {"03", 0x31ca9f, 0x31d156, 0x1060, 0x1ab610, 0x1ab160, 0x13a5f3, 0x13a71a},
        {"run", 0x323c0f, 0x3242c5, 0x1060, 0x1b2730, 0x1b2280, 0x13d883, 0x13d9aa}};
    for (int i = 0; i < 3; i++) {
        unsigned char *m = map_exe(known[i].build); Image x; int n; if (!m || !image_open(&x, m)) continue;
        CHECK(image_find(&x, PATTERN_STRCPY_S, &n) == m + known[i].cpy); CHECK_INT(n, 1);
        CHECK(image_find(&x, PATTERN_STRCAT_S, &n) == m + known[i].cat); CHECK_INT(n, 1);
        CHECK(image_find(&x, PATTERN_SPRINTF_S, &n) == m + known[i].fmt); CHECK_INT(n, 1);
        CHECK(image_find(&x, PATTERN_DRAW_TEXT, &n) == m + known[i].text); CHECK_INT(n, 1);
        CHECK(image_find(&x, PATTERN_DRAW_FORMAT, &n) == m + known[i].draw); CHECK_INT(n, 1);
        CHECK(image_find(&x, PATTERN_FONT_TEXT, &n) == m + known[i].fonts); CHECK_INT(n, 1);
        CHECK(image_find(&x, PATTERN_FONT_FIXED, &n) == m + known[i].fixed); CHECK_INT(n, 1);
    }
    unsigned char *old = map_exe("KR"); Image x; if (old && image_open(&x, old)) CHECK(!guard_install(&x));
}
static void protects_the_functions_inside_the_game(void) {
    if (!(base = map_exe("10")) || !image_open(&im, base)) return;
    cpy = (Copy)(base + 0x31f49f); cat = (Copy)(base + 0x31fb55); fmt = (Format)(base + 0x1060);
    GetTempPathW(MAX_PATH, logfile); wcscat(logfile, L"diavo-guard.txt"); log_open(logfile);
    CHECK_INT(cpy(b8, 8, "abc"), 0); CHECK_STR(b8, "abc");
    CHECK(guard_install(&im));
    CHECK_INT(cpy(b8, 8, "abc"), 0); CHECK_STR(b8, "abc"); CHECK_INT(cat(b8, 8, "de"), 0); CHECK_STR(b8, "abcde");
    CHECK_INT(cpy(b6, 6, T(L"가나다")), 0); CHECK_STR(b6, T(L"가나"));               /* 원래는 여기서 게임이 꺼진다 */
    CHECK_INT(cat(b8, 8, T(L"가나")), 0); CHECK_STR(b8, T(L"abcde가"));
    CHECK_INT(fmt(b8, 8, "%s-%d", "ab", 12), 5); CHECK_STR(b8, "ab-12"); CHECK_INT(fmt(b8, 8, "%d%s", 12, T(L"가나다")), 6); CHECK_STR(b8, T(L"12가…"));
}
static void writes_each_cut_string_once(void) {
    if (!base) return;
    for (int i = 0; i < 3; i++) cpy(b6, 6, T(L"라마바"));
    char text[4096]; FILE *f = _wfopen(logfile, L"rb"); CHECK(f != NULL); if (!f) return;
    text[fread(text, 1, sizeof text - 1, f)] = 0; fclose(f);
    const char *at = strstr(text, "라마바"); CHECK(at != NULL); CHECK(!at || !strstr(at + 1, "라마바"));
}
static void switches_only_cells_that_still_hold_our_text(void) {
    if (!base) return;
    char *data = (char *)base + im.data + 0x200000, *item = data, *other = data + 40, *small = data + 80, *renamed = data + 120, outside[40]; int filled, changed;
    ko = strings_add(parse("# language: ko\nあいう\t가나다라\nえ\t마\n")); k = strings_find(T(L"あいう")); int e = strings_find(T(L"え"));
    cpy(item, 40, strings_text(ko, k)); cpy(other, 40, strings_text(ko, e)); cpy(small, 6, strings_text(ko, k)); cpy(renamed, 40, strings_text(ko, e));
    cpy(outside, 40, strings_text(ko, k)); cpy(data + 160, 40, "not ours"); strcpy(renamed, "player");
    CHECK_INT(guard_switch(0, &filled, &changed), 4); CHECK_INT(filled, 4); CHECK_INT(changed, 3);
    CHECK_STR(item, T(L"あいう")); CHECK_STR(other, T(L"え")); CHECK_STR(small, T(L"あい")); CHECK_STR(renamed, "player"); CHECK_STR(outside, T(L"가나다라"));
    CHECK_INT(guard_switch(ko, &filled, &changed), 4); CHECK_INT(changed, 3); CHECK_STR(item, T(L"가나다라")); CHECK_STR(small, T(L"가나"));
    cpy(item, 40, strings_text(0, e)); guard_switch(ko, &filled, &changed); CHECK_STR(item, T(L"마"));      /* 다른 문장으로 다시 채워진 칸 */
    item[0] = 0; guard_switch(0, &filled, &changed); CHECK_INT(filled, 3); CHECK_STR(item, "");
}
static void data_file_names_change_only_on_the_way_to_the_screen(void) {
    if (!base) return;
    char *cell = (char *)base + im.data + 0x202000, *kept = cell + 40, screen[40]; int filled, changed;
    int lang = strings_add(parse("# language: zz\n銀色\t은색\n%sを拾った。\t%s을(를) 주웠다.\n")); const char *found = strings_text(lang, strings_find(T(L"%sを拾った。")));
    strcpy(cell, T(L"銀色")); guard_switch(lang, &filled, &changed);
    CHECK_INT(fmt(screen, 40, found, cell), 14); CHECK_STR(screen, T(L"은색을 주웠다."));
    cpy(screen, 40, cell); CHECK_STR(screen, T(L"은색"));
    cpy(kept, 40, cell); CHECK_STR(kept, T(L"은색")); CHECK_STR(cell, T(L"銀色"));                          /* 게임의 칸은 그대로다 */
    guard_store_names(1); cpy(kept, 40, cell); CHECK_STR(kept, T(L"銀色"));                                  /* 이름을 저장할 칸에 옮길 때 */
    fmt(screen, 40, "%s", cell); CHECK_STR(screen, T(L"은색")); guard_store_names(0);
    char mine[40]; strcpy(mine, T(L"銀色")); cpy(screen, 40, mine); CHECK_STR(screen, T(L"銀色"));           /* 게임의 칸에서 온 것이 아니다 */
    fmt(screen, 40, cell); CHECK_STR(screen, T(L"은색"));                                                  /* 이름을 서식으로 쓰는 곳도 있다 */
    guard_switch(0, &filled, &changed); cpy(screen, 40, cell); CHECK_STR(screen, T(L"銀色")); fmt(screen, 40, "%s", cell); CHECK_STR(screen, T(L"銀色"));
}
/* 능력 설명만 고정폭 글꼴로 그린다. 일본어가 아니면 다른 설명과 같은 글꼴로 그린다 */
static void typed_names_with_wide_letters_are_narrow_on_the_screen(void) {
    if (!base) return;
    char *price = (char *)base + im.data + 0x203000, *act = price + 40, *kept = price + 80, screen[60]; int filled, changed;
    strcpy(price, T(L"４６００＋")); strcpy(act, T(L"ＡＣＴ３")); guard_switch(ko, &filled, &changed);
    CHECK_INT(fmt(screen, 60, "%s(%d)", price, 4), 8); CHECK_STR(screen, "4600+(4)"); CHECK_STR(price, T(L"４６００＋"));      /* 게임의 칸은 그대로다 */
    fmt(screen, 60, "%s/%s", price, act); CHECK_STR(screen, "4600+/ACT3");                                        /* 한 문장에 이름이 둘 */
    guard_store_names(1); cpy(kept, 40, price); fmt(screen, 60, "%s", price); guard_store_names(0);
    CHECK_STR(kept, T(L"４６００＋")); CHECK_STR(screen, T(L"４６００＋"));                                              /* 글자판에서는 넣은 그대로 */
    guard_switch(0, &filled, &changed); fmt(screen, 60, "%s(%d)", price, 4); CHECK_STR(screen, T(L"４６００＋(4)"));    /* 일본어는 원본 그대로 */
}
static void ability_lines_use_the_narrow_font_in_other_languages(void) {
    if (!base) return;
    int filled, changed, *text = (int *)(base + 0xcac1ac), *fixed = (int *)(base + 0xcc63cc); *text = 222; *fixed = 111;
    guard_switch(ko, &filled, &changed); CHECK_INT(guard_font(111), 222); CHECK_INT(guard_font(222), 222); CHECK_INT(guard_font(7), 7);
    guard_switch(0, &filled, &changed); CHECK_INT(guard_font(111), 111); CHECK_INT(guard_font(222), 222);
    *text = *fixed = 0;
}
static void high_score_titles_move_to_the_middle(void) {
    if (!base) return;
    int filled, changed, *title = (int *)(base + 0xcb7720); *title = 333;
    guard_switch(ko, &filled, &changed);
    CHECK_INT(guard_x(130, 5, "Outside the Hotel", 333), 88);                  /* 170픽셀이면 173의 양쪽으로 85씩 */
    CHECK_INT(guard_x(130, 5, T(L"가나 다"), 333), 141);                       /* 한글은 한 자에 18로 본다 */
    CHECK_INT(guard_x(130, 90, "Outside the Hotel", 333), 130);                /* 같은 글꼴을 쓰는 다른 자리 */
    CHECK_INT(guard_x(130, 5, "Outside the Hotel", 7), 130);
    guard_switch(0, &filled, &changed); CHECK_INT(guard_x(130, 5, "Outside the Hotel", 333), 130);
    *title = 0;
}
static DWORD WINAPI elsewhere(void *cell) { cpy(cell, 40, strings_text(ko, k)); return 0; }
static void ignores_other_threads(void) {
    if (!base) return;
    int filled, changed, before = guard_switch(ko, &filled, &changed); char *cell = (char *)base + im.data + 0x201000;
    HANDLE t = CreateThread(NULL, 0, elsewhere, cell, 0, NULL); WaitForSingleObject(t, INFINITE); CloseHandle(t);
    CHECK_STR(cell, T(L"가나다라")); CHECK_INT(guard_switch(ko, &filled, &changed), before);
}
TEST_MAIN(RUN(copies_without_splitting_characters) RUN(appends_without_splitting_characters)
          RUN(finds_each_function_once) RUN(protects_the_functions_inside_the_game) RUN(writes_each_cut_string_once)
          RUN(switches_only_cells_that_still_hold_our_text) RUN(data_file_names_change_only_on_the_way_to_the_screen)
          RUN(typed_names_with_wide_letters_are_narrow_on_the_screen)
          RUN(ability_lines_use_the_narrow_font_in_other_languages) RUN(high_score_titles_move_to_the_middle)
          RUN(ignores_other_threads))
