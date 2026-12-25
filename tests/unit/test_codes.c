#include "test.h"
#include "codes.h"
#include "game_text.h"

static void round_trip(void) {
    char b[64]; wchar_t w[64];
    CHECK_INT(codes_from_wide(L"가a힝、", b, 64), 7);
    CHECK((unsigned char)b[0] == 0xF0 && b[1] == 0x40 && b[2] == 'a' && b[7] == 0);
    CHECK_INT(codes_to_wide(b, -1, w, 64), 4); CHECK(!wcscmp(w, L"가a힝、"));
    CHECK_INT(codes_from_wide(L"ｱﾊﾞ ディアボロ%d\n", b, 64), 17); CHECK_INT(codes_to_wide(b, -1, w, 64), 12); CHECK(!wcscmp(w, L"ｱﾊﾞ ディアボロ%d\n"));
}
static void refuses_unknown_characters(void) {
    char b[64];
    CHECK_INT(codes_from_wide(L"뷁", b, 64), -1);
    CHECK_INT(codes_from_wide(L"\xE000", b, 64), -1);         /* 사용자 영역 글자를 직접 쓰면 한글로 보이므로 막는다 */
    CHECK_INT(codes_from_wide(L"é", b, 64), -1);
}
static void refuses_a_small_buffer(void) {
    char b[8] = "zzzzzzz";
    CHECK_INT(codes_from_wide(L"가가", b, 4), -2);              /* 끝 표시까지 5바이트가 필요하다 */
    CHECK_INT(codes_from_wide(L"가가", b, 5), 4);
}
static void replaces_similar_symbols(void) {
    char b[64]; wchar_t w[64];
    CHECK_INT(codes_from_wide(L"A·B〜C—D", b, 64), 10);
    codes_to_wide(b, -1, w, 64); CHECK(!wcscmp(w, L"A・B～C―D"));
}
static void maps_what_dxlib_hands_us(void) {
    char b[8]; unsigned char *u = (unsigned char *)b; wchar_t w;
    int user = 0, borrowed = 0;
    for (wchar_t ch = 0xAC00; ch <= 0xD7A3; ch++) {            /* 모든 한글: 코드 → 932 변환 → 다시 한글 */
        if (!codes_encode_char(ch, u)) continue;
        CHECK(codes_decode_pair(u[0], u[1]) == ch);
        CHECK_INT(MultiByteToWideChar(932, 0, b, 2, &w, 1), 1);
        CHECK(codes_hangul_from_wide(w) == ch);
        if (u[0] >= 0xF0) user++; else borrowed++;
    }
    CHECK_INT(user, 1870); CHECK_INT(borrowed, 480);
    CHECK_INT(codes_hangul_from_wide(L'冒'), 0); CHECK_INT(codes_hangul_from_wide(L'あ'), 0); CHECK_INT(codes_hangul_from_wide(L'A'), 0);
    CHECK_INT(codes_decode_pair(0x82, 0xA0), 0);
}
static void fit_never_splits_a_character(void) {
    CHECK_INT(codes_fit("\xF0\x40\xF0\x41", 4), 4);
    CHECK_INT(codes_fit("\xF0\x40\xF0\x41", 3), 2);
    CHECK_INT(codes_fit("a\x82\xA0", 2), 1);
    CHECK_INT(codes_fit("\xB1\xB2\xB3", 2), 2);                /* 반각 가나는 한 바이트 */
    CHECK_INT(codes_fit("abc", 9), 3);
    CHECK_INT(codes_fit("a\x82", 9), 1);                       /* 원래부터 반쪽인 글자는 버린다 */
}
static void narrows_texts_made_only_of_wide_letters(void) {
    char b[64] = "?";
    CHECK_INT(codes_narrow(T(L"４６００＋"), b, sizeof b), 5); CHECK_STR(b, "4600+");
    CHECK_INT(codes_narrow(T(L"ＡＣＴ　３？"), b, sizeof b), 6); CHECK_STR(b, "ACT 3?");
    CHECK_INT(codes_narrow(T(L"５０％"), b, sizeof b), 4); CHECK_STR(b, T(L"50％"));         /* 반각 %는 게임이 서식으로 읽는다 */
    CHECK_INT(codes_narrow(T(L"１＼"), b, sizeof b), 3); CHECK_STR(b, T(L"1＼"));             /* 반각은 원화 기호로 보인다 */
}
static void leaves_other_texts_wide(void) {
    char b[64];
    const wchar_t *others[] = {L"レア１", L"가１", L"？？？", L"！！", L"　", L"123", L"", L"１(5)"};
    for (int i = 0; i < 8; i++) { strcpy(b, "same"); CHECK_INT(codes_narrow(T(others[i]), b, sizeof b), 0); CHECK_STR(b, "same"); }
    strcpy(b, "same"); CHECK_INT(codes_narrow(T(L"４６００"), b, 4), 0); CHECK_STR(b, "same");      /* 끝 표시까지 5바이트가 필요하다 */
}
TEST_MAIN(RUN(round_trip) RUN(refuses_unknown_characters) RUN(refuses_a_small_buffer) RUN(replaces_similar_symbols) RUN(maps_what_dxlib_hands_us) RUN(fit_never_splits_a_character)
          RUN(narrows_texts_made_only_of_wide_letters) RUN(leaves_other_texts_wide))
