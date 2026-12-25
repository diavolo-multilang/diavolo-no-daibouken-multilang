#include "game_text.h"

#define HEAD "# language: ko\n# name: 한국어\n"

static void reads_the_header_and_the_rows(void) {
    TextFile *f = parse("# language: ko\n# name: 한국어\n# version: 2026.12.1\n# help: ↑↓ 고르기: Enter\n# name_title: 이름 짓기\n# menu: 언어\n# menu_font: 글꼴\n# menu_effects: 효과음 글자\n"
                        "# 설명은 이렇게 적는다\n\n冒険に出る\t모험 떠나기\n");
    CHECK(f != NULL); if (!f) return;
    CHECK_STR(f->code, "ko"); CHECK(!wcscmp(f->name, L"한국어")); CHECK(!wcscmp(f->version, L"2026.12.1"));
    CHECK(!wcscmp(f->labels[LABEL_HELP], L"↑↓ 고르기: Enter")); CHECK(!wcscmp(f->labels[LABEL_MENU_FONT], L"글꼴")); CHECK(!wcscmp(f->labels[LABEL_MENU_EFFECTS], L"효과음 글자"));
    CHECK(!wcscmp(f->labels[LABEL_NAME_TITLE], L"이름 짓기")); CHECK(!wcscmp(f->labels[LABEL_MENU], L"언어")); CHECK(!*f->labels[LABEL_NAME_HELP]);
    CHECK_INT(f->count, 1); CHECK_INT(f->error_count, 0); CHECK_STR(lookup(f, L"冒険に出る"), T(L"모험 떠나기"));
}
static int font_is(const TextFile *f, int i, const wchar_t *file, const wchar_t *name, int size, int width, int shift) {
    const TextFont *t = f->fonts + i;
    return !wcscmp(t->file, file) && !wcscmp(t->name, name) && t->size == size && t->width == width && t->shift == shift;
}
static void reads_several_fonts_with_their_own_metrics(void) {
    TextFile *f = parse("# language: ko\n# advance: 92\n# font: hangul.otf | 본고딕\n# font: 둥근 글꼴.ttf|둥근 것  \n# size: 95\n# width: 90\n# shift: -1\n# font: plain.ttf\nあ\t가\n");
    CHECK(f && f->font_count == 3); if (!f) return;
    CHECK_INT(f->advance, 92);
    CHECK(font_is(f, 0, L"hangul.otf", L"본고딕", 100, 100, 0)); CHECK(font_is(f, 1, L"둥근 글꼴.ttf", L"둥근 것", 95, 90, -1));      /* 바로 위의 글꼴에만 쓴다 */
    CHECK(font_is(f, 2, L"plain.ttf", L"plain.ttf", 100, 100, 0));                                                          /* 이름이 없으면 파일 이름 */
    f = parse("# language: ko\n# width: 90\n# font: a.ttf\n# size: 0\n# width: 9999\n# shift: 500\n# advance: 5\nあ\t가\n");
    CHECK(f && f->font_count == 1 && font_is(f, 0, L"a.ttf", L"a.ttf", 100, 100, 0)); CHECK_INT(f->advance, 0);              /* 말이 안 되는 값은 무시한다 */
}
static void keeps_no_more_fonts_than_it_can(void) {
    char many[600] = "# language: ko\n"; for (int i = 0; i < FONTS + 2; i++) sprintf(many + strlen(many), "# font: %d.ttf | %d\n", i, i);
    strcat(many, "# width: 50\nあ\t가\n"); TextFile *f = parse(many);
    CHECK(f && f->font_count == FONTS && font_is(f, FONTS - 1, L"7.ttf", L"7", 100, 100, 0));                                /* 버린 글꼴의 폭이 앞 글꼴로 가지 않는다 */
    f = parse("# language: ko\n# font:\n# font: | 이름만\nあ\t가\n"); CHECK(f && f->font_count == 0);
}
static void leaves_out_what_the_header_does_not_say(void) {
    TextFile *f = parse("# language: en\nあ\ta");
    CHECK(f != NULL); if (!f) return;
    CHECK(!wcscmp(f->name, L"en")); CHECK(!f->version[0]); CHECK_INT(f->font_count, 0); CHECK_INT(f->advance, 0);
    CHECK_STR(lookup(f, L"あ"), "a");                                     /* 마지막 줄에 줄바꿈이 없어도 읽는다 */
}
static void reports_bad_rows_and_keeps_the_rest(void) {
    TextFile *f = parse(HEAD "あ\t가\r\nい  나\n\t다\n\nう\t뷁\nあ\t라\nえ\t\n");
    CHECK(f != NULL); if (!f) return;
    CHECK_INT(f->error_count, 3);
    CHECK_INT(f->errors[0].line, 4); CHECK_STR(f->errors[0].reason, "no tab");
    CHECK_INT(f->errors[1].line, 5); CHECK_STR(f->errors[1].reason, "empty japanese");
    CHECK_INT(f->errors[2].line, 7); CHECK_STR(f->errors[2].reason, "unknown character");
    CHECK_STR(lookup(f, L"あ"), T(L"라"));                                /* 같은 문장이 두 번이면 뒤엣것 */
    CHECK_STR(lookup(f, L"え"), "(없음)");                                /* 빈 번역은 아직 번역하지 않은 줄이다 */
}
static void counts_errors_beyond_the_list(void) {
    static char big[4000]; strcpy(big, HEAD); for (int i = 0; i < 150; i++) strcat(big, "x\n");
    strcat(big, "あ\t가\n"); TextFile *f = parse(big);
    CHECK(f && f->error_count == 150 && f->errors[99].line == 102 && f->count == 1);
}
static void understands_escapes(void) {
    TextFile *f = parse(HEAD "あ\\nい\\%\t가\\n나\\t다\\\\라\\%\n問題\\\\%s\tx%s\n");
    CHECK(f != NULL); if (!f) return;
    CHECK_STR(lookup(f, L"あ\nい\\%"), T(L"가\n나\t다\\라\\%")); CHECK_STR(lookup(f, L"問題\\%s"), "x%s");
}
/* 숫자가 올 자리를 %s로 바꾸면 게임이 그 숫자를 글의 주소로 읽어 꺼진다 */
static void refuses_rows_whose_placeholders_differ(void) {
    TextFile *f = parse(HEAD "%sに%dの\t%s에게 %d의\n%2dF\t%2d층\n100%\t100%\nあ\t가\n"         /* 4줄: 모두 맞다 */
                        "%dの\t%s의\n%dは\t는\nい\t%d나\n%s%d\t%d%s\nう\t100% 다\nえ\t%라\n%dが\t%2d이\n");
    CHECK(f != NULL); if (!f) return;
    CHECK_INT(f->count, 4); CHECK_INT(f->error_count, 7);
    for (int i = 0; i < 7 && i < f->error_count; i++) { CHECK_INT(f->errors[i].line, 7 + i); CHECK_STR(f->errors[i].reason, "%s or %d differs from the japanese"); }
    CHECK_STR(lookup(f, L"%sに%dの"), T(L"%s에게 %d의")); CHECK_STR(lookup(f, L"い"), "(없음)");
}
static int same_rows(const TextFile *a, const TextFile *b) {
    if (!a || !b || a->count != b->count || wcscmp(a->name, b->name)) return 0;
    for (int i = 0; i < a->count; i++) if (strcmp(a->rows[i].ja, b->rows[i].ja) || strcmp(a->rows[i].text, b->rows[i].text)) return 0;
    return 1;
}
static void reads_every_encoding_notepad_offers(void) {
    static const char text[] = HEAD "冒険に出る\t모험 떠나기\r\nあ\t가\r\n"; static char bom[300], ansi[300]; static wchar_t wide[300], be[300];
    TextFile *plain = parse(text); CHECK(plain && plain->count == 2);
    strcpy(bom, "\xEF\xBB\xBF"); strcat(bom, text); CHECK(same_rows(plain, parse(bom)));
    wide[0] = 0xFEFF; int n = 1 + MultiByteToWideChar(CP_UTF8, 0, text, -1, wide + 1, 298) - 1;
    CHECK(same_rows(plain, textfile_parse(wide, n * 2)));
    for (int i = 0; i < n; i++) be[i] = (wchar_t)(wide[i] << 8 | wide[i] >> 8);
    CHECK(same_rows(plain, textfile_parse(be, n * 2)));
    WideCharToMultiByte(949, 0, wide + 1, -1, ansi, 300, NULL, NULL); TextFile *a = parse(ansi);
    CHECK(a && !wcscmp(a->name, L"한국어")); CHECK_STR(a ? lookup(a, L"あ") : "", T(L"가"));     /* 949에 없는 한자가 든 줄만 못 쓴다 */
}
static void rejects_files_that_are_not_translations(void) {
    CHECK(parse("冒険に出る\t모험\n") == NULL); CHECK(parse("") == NULL); CHECK(textfile_parse(NULL, 0) == NULL);
    CHECK(textfile_parse("\xFF\xFE", 2) == NULL); CHECK(textfile_parse("\xEF\xBB\xBF", 3) == NULL);
    static char binary[5000]; for (int i = 0; i < 5000; i++) binary[i] = (char)(i * 7919 >> 3);
    CHECK(textfile_parse(binary, sizeof binary) == NULL);
}
TEST_MAIN(RUN(reads_the_header_and_the_rows) RUN(reads_several_fonts_with_their_own_metrics) RUN(keeps_no_more_fonts_than_it_can)
          RUN(leaves_out_what_the_header_does_not_say) RUN(reports_bad_rows_and_keeps_the_rest)
          RUN(counts_errors_beyond_the_list) RUN(understands_escapes) RUN(refuses_rows_whose_placeholders_differ) RUN(reads_every_encoding_notepad_offers) RUN(rejects_files_that_are_not_translations))
