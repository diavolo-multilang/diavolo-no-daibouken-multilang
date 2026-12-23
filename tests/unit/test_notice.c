#include "test.h"
#include "notice.h"

static const LoaderStatus PROBLEMS[] = {LOADER_OLD_KOREAN_PATCH, LOADER_UNKNOWN_EXE, LOADER_NO_TRANSLATION};
static int has(const wchar_t *text, const wchar_t *word) { return text && wcsstr(text, word) != NULL; }

static void speaks_the_language_of_windows(void) {
    CHECK(has(notice_text(LOADER_NO_TRANSLATION, 0x0412), L"번역 파일"));
    CHECK(has(notice_text(LOADER_NO_TRANSLATION, 0x0411), L"翻訳ファイル"));
    CHECK(has(notice_text(LOADER_NO_TRANSLATION, 0x0409), L"translation files"));
    CHECK(notice_text(LOADER_NO_TRANSLATION, 0x0407) == notice_text(LOADER_NO_TRANSLATION, 0x0409));      /* 나머지는 영어 */
    CHECK(has(notice_title(0x0412), L"디아볼로") && has(notice_title(0x0411), L"ディアボロ") && has(notice_title(0x0809), L"Diavolo"));
}
static void each_problem_has_its_own_text(void) {
    for (int i = 0; i < 3; i++) for (int j = i + 1; j < 3; j++) CHECK(wcscmp(notice_text(PROBLEMS[i], 0x0412), notice_text(PROBLEMS[j], 0x0412)));
    CHECK(has(notice_text(LOADER_OLD_KOREAN_PATCH, 0x0412), L"원본"));      /* 무엇을 해야 하는지 알려 준다 */
    for (int i = 0; i < 3; i++) CHECK(has(notice_text(LOADER_OLD_KOREAN_PATCH, (unsigned short)(0x0412 - i)), L"version 0.16 -10"));   /* 저장 파일은 버전이 같아야 통한다 */
    CHECK(has(notice_text(LOADER_UNKNOWN_EXE, 0x0412), L"log.txt"));
    CHECK(has(notice_text(LOADER_NO_TRANSLATION, 0x0412), L"diavo_lang"));
}
static void says_nothing_when_all_is_well(void) { CHECK(notice_text(LOADER_OK, 0x0412) == NULL); }
TEST_MAIN(RUN(speaks_the_language_of_windows) RUN(each_problem_has_its_own_text) RUN(says_nothing_when_all_is_well))
