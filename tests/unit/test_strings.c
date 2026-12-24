#include "game_text.h"
#include "strings.h"

static int ko, en;

static void starts_with_japanese_only(void) { CHECK_INT(strings_count(), 0); CHECK_INT(strings_languages(), 1); CHECK_INT(strings_find("abc"), -1); }
static void looks_up_translations(void) {
    ko = strings_add(parse("# language: ko\n冒険に出る\t모험 떠나기\nあ\t가\nあ\t나\n"));
    en = strings_add(parse("# language: en\n冒険に出る\tGo on an adventure\nい\tb\n"));
    CHECK_INT(ko, 1); CHECK_INT(en, 2); CHECK_INT(strings_count(), 3); CHECK_INT(strings_languages(), 3);
    int k = strings_find(T(L"冒険に出る")), a = strings_find(T(L"あ")), i = strings_find(T(L"い"));
    CHECK(k >= 0 && a >= 0 && i >= 0 && k != a && a != i);
    CHECK_STR(strings_text(ko, k), T(L"모험 떠나기")); CHECK_STR(strings_text(en, k), "Go on an adventure"); CHECK_STR(strings_text(0, k), T(L"冒険に出る"));
    CHECK_STR(strings_text(ko, a), T(L"나"));
    CHECK(strings_text(en, a) == strings_text(0, a)); CHECK(strings_text(ko, i) == strings_text(0, i));      /* 번역이 없으면 일본어 */
    CHECK_INT(strings_find(T(L"冒険に出")), -1);                                                              /* 부분만 같으면 다른 문장 */
}
static void knows_what_must_not_be_translated(void) {
    CHECK_INT(strings_kind(T(L"白")), KIND_NEVER); CHECK_INT(strings_kind(T(L"問題\\%s.btq")), KIND_NEVER); CHECK_INT(strings_kind(T(L"ＭＳ ゴシック")), KIND_NEVER);
    CHECK_INT(strings_kind(T(L"赤")), KIND_PUSH); CHECK_INT(strings_kind(T(L"黄")), KIND_PUSH);
    CHECK_INT(strings_kind(T(L"話文テスト")), KIND_NEVER); CHECK_INT(strings_kind(T(L"行橙")), KIND_NEVER);
    CHECK_INT(strings_kind(T(L"冒険に出る")), KIND_TEXT); CHECK_INT(strings_kind(T(L"白い")), KIND_TEXT);
    int lang = strings_add(parse("# language: xx\n白\t하양\n話文\t말\n赤\t빨강\n"));
    CHECK_INT(strings_find(T(L"白")), -1); CHECK_INT(strings_find(T(L"話文")), -1); CHECK_STR(strings_text(lang, strings_find(T(L"赤"))), T(L"빨강"));
}
static void shows_names_from_the_data_files(void) {
    CHECK_INT(strings_kind(T(L"薄灰色")), KIND_DATA); CHECK_INT(strings_kind(T(L"ほぞん")), KIND_DATA);
    int lang = strings_add(parse("# language: yy\n薄灰色\t옅은 회색\n冒険に出る\t모험\n銀色\t\n")); const char *grey = T(L"薄灰色"), *other = T(L"冒険に出る"), *none = T(L"銀灰色");
    CHECK_STR(strings_shown(lang, grey), T(L"옅은 회색")); CHECK(strings_shown(0, grey) == grey);
    CHECK(strings_shown(lang, other) == other);                                                              /* 실행 파일의 문장은 이미 바뀌어 있다 */
    CHECK(strings_shown(lang, none) == none); CHECK(strings_shown(lang, "") != NULL && !*strings_shown(lang, "")); CHECK(strings_shown(ko, grey) == grey || !strcmp(strings_shown(ko, grey), grey));
}
static void recognises_its_own_pointers(void) {
    static const char original[] = "\x96\x60\x8C\xAF\x82\xC9\x8F\x6F\x82\xE9", twin[] = "\x96\x60\x8C\xAF\x82\xC9\x8F\x6F\x82\xE9";
    int k = strings_find(original);
    CHECK_INT(strings_key_of(original), -1); strings_register(k, original); strings_register(k, twin); strings_register(k, original);
    CHECK_INT(strings_key_of(original), k); CHECK_INT(strings_key_of(twin), k);
    CHECK_INT(strings_key_of(strings_text(ko, k)), k); CHECK_INT(strings_key_of(strings_text(en, k)), k); CHECK_INT(strings_key_of(strings_text(0, k)), k);
    CHECK_INT(strings_key_of(strings_text(ko, k) + 2), -1); CHECK_INT(strings_key_of(NULL), -1);
}
static void holds_many_strings(void) {
    static char big[1200000]; char *p = big + sprintf(big, "# language: big\n");
    for (int i = 0; i < 30000; i++) p += sprintf(p, "ja%d\tko%d\n", i, i);
    DWORD t = GetTickCount(); int lang = strings_add(parse(big)), wrong = 0; char a[20], b[20];
    for (int i = 0; i < 30000; i++) {
        sprintf(a, "ja%d", i); sprintf(b, "ko%d", i); int k = strings_find(a);
        if (k < 0 || strcmp(strings_text(lang, k), b) || strings_key_of(strings_text(lang, k)) != k) wrong++;
    }
    CHECK_INT(wrong, 0); CHECK(GetTickCount() - t < 1000); CHECK_INT(strings_key_of(strings_text(ko, 0)), 0);
}
TEST_MAIN(RUN(starts_with_japanese_only) RUN(looks_up_translations) RUN(knows_what_must_not_be_translated) RUN(shows_names_from_the_data_files)
          RUN(recognises_its_own_pointers) RUN(holds_many_strings))
