#include "game_exe.h"
#include "game_text.h"
#include "MinHook.h"
#include "naming.h"

static NameCells n; static wchar_t bad;

/* 게임은 40바이트에서 0이 아닌 것만 이어 붙여 이름으로 저장한다 */
static const char *stored(void) {
    static char s[64]; int k = 0;
    for (int i = 0; i < 40; i++) if (((char *)n.text)[i]) s[k++] = ((char *)n.text)[i];
    s[k] = 0; return s;
}
static NameResult fill(const wchar_t *text) { memset(&n, 0x55, sizeof n); bad = 0; return naming_fill(text, &n, &bad); }

static void puts_one_character_in_each_cell(void) {
    CHECK_INT(fill(L"회복"), NAME_OK); CHECK_INT(n.count, 2); CHECK_INT(n.width, 4); CHECK_STR(stored(), T(L"회복"));
    CHECK_INT(n.bytes[0], 2); CHECK_INT(n.bytes[1], 2); CHECK_INT(n.bytes[2], 0); CHECK_INT(n.bytes[19], 0);
    CHECK_INT(fill(L"A 회복+1"), NAME_OK); CHECK_INT(n.count, 6); CHECK_INT(n.width, 8); CHECK_STR(stored(), T(L"A 회복+1"));
    CHECK_INT(n.bytes[0], 1); CHECK_INT(n.bytes[1], 1); CHECK_INT(n.bytes[2], 2); CHECK_INT(n.bytes[5], 1);
    CHECK_INT(fill(L"ほぞんｱﾊﾞ冒険"), NAME_OK); CHECK_STR(stored(), T(L"ほぞんｱﾊﾞ冒険")); CHECK_INT(n.width, 13);
}
static void holds_twenty_half_width_columns(void) {
    CHECK_INT(fill(L"가나다라마바사아자차"), NAME_OK); CHECK_INT(n.width, 20); CHECK_INT(n.count, 10);
    CHECK_INT(fill(L"가나다라마바사아자차1"), NAME_TOO_LONG); CHECK_INT(n.width, 21);
    CHECK_INT(fill(L"12345678901234567890"), NAME_OK); CHECK_INT(n.count, 20); CHECK_STR(stored(), "12345678901234567890");
    CHECK_INT(fill(L"123456789012345678901"), NAME_TOO_LONG); CHECK_INT(fill(L"1234567890123456789가"), NAME_TOO_LONG); CHECK_INT(n.width, 21);
    wchar_t long_text[200]; for (int i = 0; i < 199; i++) long_text[i] = L'가'; long_text[199] = 0; CHECK_INT(fill(long_text), NAME_TOO_LONG); CHECK_INT(n.width, 398);
}
static void trims_spaces_at_both_ends(void) {
    CHECK_INT(fill(L"  회복　 "), NAME_OK); CHECK_STR(stored(), T(L"회복")); CHECK_INT(n.count, 2);
    CHECK_INT(fill(L""), NAME_EMPTY); CHECK_INT(n.count, 0); CHECK_INT(fill(L" 　 "), NAME_EMPTY); CHECK_INT(n.width, 0);
}
static void names_the_character_the_game_cannot_show(void) {
    CHECK_INT(fill(L"회뷁복"), NAME_UNKNOWN); CHECK_INT(bad, L'뷁'); CHECK_INT(fill(L"ㅋㅋ"), NAME_UNKNOWN); CHECK_INT(bad, L'ㅋ');
    CHECK_INT(fill(L"é"), NAME_UNKNOWN); CHECK_INT(fill(L"가\n나"), NAME_UNKNOWN); CHECK_INT(fill(L"가\t나"), NAME_UNKNOWN);
}
static void a_percent_sign_becomes_the_wide_one(void) {
    CHECK_INT(fill(L"100%s"), NAME_OK); CHECK_STR(stored(), T(L"100％s"));      /* 게임이 이름을 서식으로 쓰는 곳이 있어, %s가 남으면 꺼진다 */
}
static void finds_the_function_in_every_build(void) {
    CHECK_INT(MH_Initialize(), MH_OK);
    const struct { const char *build; unsigned start, frame; } known[] = {{"10", 0x101cc0, 0x101def}, {"03", 0xff930, 0xffa04}, {"run", 0x102220, 0x1022f4}};
    for (int i = 0; i < 3; i++) {
        unsigned char *m = map_exe(known[i].build); Image im; if (!m || !image_open(&im, m)) continue;
        unsigned char before = m[known[i].start]; CHECK_INT(m[known[i].frame], 0xA0);
        CHECK(naming_install(&im)); CHECK_INT(m[known[i].frame], 0xE8); CHECK(m[known[i].start] != before);
    }
    Image own; CHECK(image_open(&own, GetModuleHandleW(NULL))); CHECK(!naming_install(&own));
}
TEST_MAIN(RUN(puts_one_character_in_each_cell) RUN(holds_twenty_half_width_columns) RUN(trims_spaces_at_both_ends) RUN(names_the_character_the_game_cannot_show)
          RUN(a_percent_sign_becomes_the_wide_one) RUN(finds_the_function_in_every_build))
