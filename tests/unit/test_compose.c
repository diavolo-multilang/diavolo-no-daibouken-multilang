#include "compose.h"
#include "game_text.h"

static char out[256]; static int cut; static const char *(*shown)(const char *);

static const char *make(size_t size, const wchar_t *format, ...) {
    va_list a; va_start(a, format); compose_format(out, size, T(format), a, shown, &cut); va_end(a); return out;
}
static const char *with(const wchar_t *format, const wchar_t *name) { return make(sizeof out, format, T(name)); }

static void picks_the_particle_by_the_last_sound(void) {
    CHECK_STR(with(L"%s을(를) 주웠다.", L"개구리"), T(L"개구리를 주웠다."));   CHECK_STR(with(L"%s을(를) 주웠다.", L"화살"), T(L"화살을 주웠다."));
    CHECK_STR(with(L"%s은(는)", L"폴나레프"), T(L"폴나레프는"));             CHECK_STR(with(L"%s은(는)", L"압둘"), T(L"압둘은"));
    CHECK_STR(with(L"%s이(가)", L"디아볼로"), T(L"디아볼로가"));             CHECK_STR(with(L"%s이(가)", L"죠나단"), T(L"죠나단이"));
    CHECK_STR(with(L"%s와(과)", L"피자"), T(L"피자와"));                     CHECK_STR(with(L"%s과(와)", L"푸딩"), T(L"푸딩과"));
    CHECK_STR(with(L"%s아(야)!", L"보잉고"), T(L"보잉고야!"));               CHECK_STR(with(L"%s아(야)!", L"죠르노 녀석"), T(L"죠르노 녀석아!"));
    CHECK_STR(with(L"%s(으)로", L"벽"), T(L"벽으로"));                       CHECK_STR(with(L"%s(으)로", L"화살"), T(L"화살로"));
    CHECK_STR(with(L"%s(으)로", L"지도"), T(L"지도로"));
    CHECK_STR(with(L"%s(이)었다!", L"화살"), T(L"화살이었다!"));             CHECK_STR(with(L"%s(이)었다!", L"지도"), T(L"지도였다!"));
    CHECK_STR(with(L"%s(이)다!", L"화살"), T(L"화살이다!"));                 CHECK_STR(with(L"%s(이)다!", L"지도"), T(L"지도다!"));
}
static void reads_numbers_and_letters_aloud(void) {
    static const wchar_t *const eul[] = {L"0을", L"1을", L"2를", L"3을", L"4를", L"5를", L"6을", L"7을", L"8을", L"9를"};
    static const wchar_t *const ro[] = {L"0으로", L"1로", L"2로", L"3으로", L"4로", L"5로", L"6으로", L"7로", L"8로", L"9로"};
    for (int i = 0; i < 10; i++) { CHECK_STR(make(64, L"%d을(를)", i), T(eul[i])); CHECK_STR(make(64, L"%d(으)로", i), T(ro[i])); }
    CHECK_STR(make(64, L"%d을(를)", 120), T(L"120을"));                      CHECK_STR(make(64, L"%d이(가)", 34), T(L"34가"));
    CHECK_STR(with(L"%s을(를)", L"회복 DISC"), T(L"회복 DISC를"));           CHECK_STR(with(L"%s은(는)", L"DIO"), T(L"DIO는"));
    CHECK_STR(with(L"%s은(는)", L"노토리어스 BIG"), T(L"노토리어스 BIG은")); CHECK_STR(with(L"%s이(가)", L"에코즈 ACT3"), T(L"에코즈 ACT3이"));
    CHECK_STR(with(L"%s은(는)", L"BOL"), T(L"BOL은"));                       CHECK_STR(with(L"%s은(는)", L"ＤＩＯ"), T(L"ＤＩＯ는"));
}
static void looks_past_closing_marks(void) {
    CHECK_STR(with(L"「%s」을(를) 찾아내고!", L"화살"), T(L"「화살」을 찾아내고!"));  CHECK_STR(with(L"『%s』은(는)", L"지도"), T(L"『지도』는"));
    CHECK_STR(with(L"%s 은(는)", L"지도 "), T(L"지도  는"));
    CHECK_STR(make(64, L"☆%s+%d을(를)", T(L"화살"), 2), T(L"☆화살+2를"));     CHECK_STR(make(64, L"%s(%d)을(를)", T(L"지도"), 3), T(L"지도(3)을"));
}
static void reads_kana_and_leaves_kanji_undecided(void) {
    CHECK_STR(with(L"%s을(를)", L"ほぞん"), T(L"ほぞん을"));  CHECK_STR(with(L"%s을(를)", L"ﾗｰﾒﾝ"), T(L"ﾗｰﾒﾝ을"));
    CHECK_STR(with(L"%s을(를)", L"カエル"), T(L"カエル를"));  CHECK_STR(with(L"%s을(를)", L"ｶﾞｰ"), T(L"ｶﾞｰ를"));
    CHECK_STR(with(L"%s을(를)", L"承太郎"), T(L"承太郎을(를)")); CHECK_STR(with(L"%s을(를)", L""), T(L"을(를)"));
}
static void leaves_names_and_other_brackets_alone(void) {
    CHECK_STR(with(L"%s을(를)", L"100%은(는)"), T(L"100%은(는)을"));     /* 이름 속의 표시는 글자일 뿐이다 */
    CHECK_STR(with(L"%s", L"%d%s"), "%d%s");
    CHECK_STR(make(64, L"%s(%d)", T(L"화살"), 5), T(L"화살(5)"));             CHECK_STR(make(64, L"(이히히) %d", 5), T(L"(이히히) 5"));
    CHECK_STR(make(64, L"%d은(는) %s을(를)", 2, T(L"화살")), T(L"2는 화살을"));
}
static void formats_like_the_original(void) {
    CHECK_INT(cut, 0);
    CHECK_STR(make(64, L"%s %3d %-4d| %02x %5.1f%% %c", "ab", 7, 8, 10, 1.25, 'z'), "ab   7 8   | 0a   1.2% z");
    CHECK_STR(make(64, L"%*d|%.*s|%I64d|%lld|%u", 4, 7, 2, "abc", 1LL << 40, -5LL, 9u), "   7|ab|1099511627776|-5|9");
    CHECK_STR(make(64, L"%.2s|%5s|%-5s|", "abc", "x", "y"), "ab|    x|y    |");  CHECK_STR(make(64, L"%%d %", 1), "%d ");
}
static const char *colour(const char *name) { return strcmp(name, T(L"銀色")) ? name : T(L"은빛"); }
static void shows_names_in_the_current_language(void) {
    shown = colour;
    CHECK_STR(with(L"%s을(를)", L"銀色"), T(L"은빛을")); CHECK_STR(make(64, L"%-6s|%.2s", T(L"銀色"), T(L"銀色")), T(L"은빛  |은"));      /* 폭과 조사는 바뀐 말로 정한다 */
    CHECK_STR(with(L"%s", L"銀色の"), T(L"銀色の")); CHECK_STR(with(L"銀色 %s", L"화살"), T(L"銀色 화살"));
    shown = NULL;
}
static void shortens_the_longest_name_when_the_line_is_too_long(void) {
    CHECK_STR(make(42, L"%s을(를) 사용했다.", T(L"그린 그린 그래스 오브 홈 DISC")), T(L"그린 그린 그래스 오브 홈 DISC를 사용했다.")); CHECK_INT(cut, 0);
    CHECK_STR(make(40, L"%s을(를) 사용했다.", T(L"그린 그린 그래스 오브 홈 DISC")), T(L"그린 그린 그래스 오브 홈…를 사용했다."));   CHECK_INT(cut, 1);
    CHECK_STR(make(20, L"%s이(가) %s을(를)", T(L"개구리"), T(L"가나다라마바사")), T(L"개구리가 가나다…를"));                         CHECK_INT(cut, 1);
    CHECK_STR(make(20, L"%s이(가) %s을(를)", T(L"가나다라마바사"), T(L"개구리")), T(L"가나다…가 개구리를"));                         CHECK_INT(cut, 1);
    CHECK_STR(make(8, L"%s%d", T(L"가나다"), 123), T(L"가…123"));           CHECK_INT(cut, 1);
}
static void cuts_the_end_when_no_name_is_long_enough(void) {
    CHECK_STR(make(13, L"%s을(를)", T(L"가나다라마")), T(L"가나다라마를")); CHECK_INT(cut, 0);      /* 표시가 줄어든 뒤의 길이로 본다 */
    CHECK_STR(make(8, L"%s!%d", T(L"가나"), 12345), T(L"가나!12"));         CHECK_INT(cut, 1);
    CHECK_STR(make(8, L"%d%s", 12, T(L"가나")), T(L"12가나"));              CHECK_INT(cut, 0);
    CHECK_STR(make(8, L"가나다라 %d", 12), T(L"가나다"));                   CHECK_INT(cut, 1);
    CHECK_STR(make(1, L"%s", "a"), "");                                     CHECK_INT(cut, 1);
}
static void may_write_over_its_own_argument(void) {
    strcpy(out, T(L"화살")); CHECK_STR(make(sizeof out, L"%s을(를)", out), T(L"화살을"));
    strcpy(out, T(L"화살")); CHECK_STR(make(sizeof out, L"☆%s", out), T(L"☆화살"));
}
/* 번역 표의 조사 문장 전부. 표시를 미리 하나로 바꾼 글을 C 표준 함수로 조합한 것과 같아야 한다 */
static const wchar_t *const MARKS[][3] = {{L"은(는)", L"는", L"은"}, {L"이(가)", L"가", L"이"}, {L"을(를)", L"를", L"을"}, {L"과(와)", L"와", L"과"},
                                          {L"와(과)", L"와", L"과"}, {L"아(야)", L"야", L"아"}, {L"(으)로", L"로", L"으로"}, {L"(이)었", L"였", L"이었"}, {L"(이)", L"", L"이"}};
static int settle(char *text, int closed) {                      /* closed: 앞말에 받침이 있으면 1 */
    int marks = 0;
    for (char *p = text; *p; p += ((unsigned char)*p > 0x80 && (unsigned char)*p < 0xA0) || (unsigned char)*p >= 0xE0 ? 2 : 1)
        for (int i = 0; i < 9; i++) {
            const char *mark = T(MARKS[i][0]), *one = T(MARKS[i][1 + closed]); size_t n = strlen(mark), k = strlen(one);
            if (!strncmp(p, mark, n)) { memmove(p + k, p + n, strlen(p + n) + 1); memcpy(p, one, k); marks++; }
        }
    return marks;
}
static void call(char *dst, const char *format, ...) { va_list a; va_start(a, format); compose_format(dst, 512, format, a, NULL, &cut); va_end(a); }
static void every_sentence_of_the_table_gets_the_right_particle(void) {
    static char file[2000000]; FILE *f = fopen("build/dist/diavo_lang/ko.txt", "rb"); CHECK(f != NULL); if (!f) return;
    size_t size = fread(file, 1, sizeof file, f); fclose(f);
    TextFile *t = textfile_parse(file, size); int sentences = 0;
    for (int i = 0; t && i < t->count; i++) for (int closed = 0; closed < 2; closed++) {
        char one[512], want[512], got[512]; int a[8] = {0}, n = 0;
        strcpy(one, t->rows[i].text); if (!settle(one, closed)) continue;
        for (const char *p = one; (p = strchr(p, '%')) && n < 8; p += strcspn(p, "sdux%") + 1)
            if (*++p != '%') a[n++] = p[strcspn(p, "sdux")] == 's' ? (int)(size_t)T(closed ? L"가난" : L"가나") : closed ? 3 : 2;
        sprintf(want, one, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
        call(got, t->rows[i].text, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
        CHECK_STR(got, want); sentences++;
    }
    CHECK(sentences > 130);
}
TEST_MAIN(RUN(picks_the_particle_by_the_last_sound) RUN(reads_numbers_and_letters_aloud) RUN(looks_past_closing_marks)
          RUN(reads_kana_and_leaves_kanji_undecided) RUN(leaves_names_and_other_brackets_alone) RUN(formats_like_the_original) RUN(shows_names_in_the_current_language)
          RUN(shortens_the_longest_name_when_the_line_is_too_long) RUN(cuts_the_end_when_no_name_is_long_enough) RUN(may_write_over_its_own_argument)
          RUN(every_sentence_of_the_table_gets_the_right_particle))
