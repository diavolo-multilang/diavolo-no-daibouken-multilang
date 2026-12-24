#include "test.h"
#include "lang.h"
#include "log.h"

static wchar_t folder[MAX_PATH];
enum { JA, EN, COPY, KO, ALL };         /* 폴더에서 찾은 차례 */

static void write_file(const wchar_t *name, const char *text) {
    wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls%ls", folder, name);
    FILE *f = _wfopen(p, L"wb"); fputs(text, f); fclose(f);
}
static const char *read_file(const wchar_t *name) {
    static char b[4096]; wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls%ls", folder, name);
    FILE *f = _wfopen(p, L"rb"); if (!f) return ""; b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f); return b;
}
static void follows_the_windows_language(void) {
    const char *all[] = {"ja", "ko", "en"}, *two[] = {"ja", "ko"}, *one[] = {"ja"};
    CHECK_INT(lang_pick_default(0x0412, all, 3), 1); CHECK_INT(lang_pick_default(0x0411, all, 3), 0);
    CHECK_INT(lang_pick_default(0x0409, all, 3), 2); CHECK_INT(lang_pick_default(0x0804, all, 3), 2);     /* 맞는 것이 없으면 영어 */
    CHECK_INT(lang_pick_default(0x0804, two, 2), 0); CHECK_INT(lang_pick_default(0x0412, one, 1), 0);    /* 영어도 없으면 일본어 */
}
static void loads_only_translation_files(void) {
    GetTempPathW(MAX_PATH, folder); wcscat(folder, L"diavo-lang-시험\\"); CreateDirectoryW(folder, NULL);
    wchar_t ini[MAX_PATH]; swprintf(ini, MAX_PATH, L"%lssettings.ini", folder);
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL); DeleteFileW(ini);
    write_file(L"ko.txt", "# language: ko\n# name: 한국어\n# version: 2026.12.1\n# help: 도움말\n# original: 원본\n# name_title: 이름 짓기\n# menu: 언어\nあ\t가\n나쁜 줄\nい\t뷁\n");
    write_file(L"en.txt", "# language: en\n# name: English\nあ\ta\n"); write_file(L"README.txt", "번역 안내\n일본어\t한국어\n");
    write_file(L"ko - 복사본.txt", "# language: ko\n# name: 한국어\n# version: 옛것\nあ\t나\n"); write_file(L"empty.txt", "");
    wchar_t log[MAX_PATH]; swprintf(log, MAX_PATH, L"%lslog.txt", folder); log_open(log);
    CHECK_INT(lang_load_all(folder), ALL); CHECK_INT(lang_count(), ALL); CHECK_INT(lang_current(), 0);
    CHECK(!wcscmp(lang_name(JA), L"日本語")); CHECK(!wcscmp(lang_name(EN), L"English")); CHECK(!wcscmp(lang_name(KO), L"한국어"));
    CHECK(!wcscmp(lang_version(KO), L"2026.12.1")); CHECK(!wcscmp(lang_help(KO), L"도움말")); CHECK(!wcscmp(lang_label(KO, LABEL_NAME_TITLE), L"이름 짓기"));
    for (int i = 0; i < LABELS; i++) CHECK(*lang_label(EN, i) && *lang_label(JA, i));                      /* 파일에 없는 말은 영어로 */
    CHECK(!wcscmp(lang_label(KO, LABEL_MENU), L"언어")); CHECK(!wcscmp(lang_label(EN, LABEL_MENU), L"Language")); CHECK(!wcscmp(lang_label(JA, LABEL_MENU), L"言語"));
    CHECK_STR(lang_code(KO), "ko"); CHECK_STR(lang_code(JA), "ja");
    CHECK(lang_version(JA)[0] && lang_help(JA)[0] && lang_help(EN)[0]);
}
static void reports_bad_lines_with_their_numbers(void) {
    const char *log = read_file(L"log.txt");
    CHECK(strstr(log, "ko.txt") && strstr(log, "line 9") && strstr(log, "line 10")); CHECK(!strstr(log, "README")); CHECK(!strstr(log, "diavo-lang"));
}
static void starts_with_the_windows_language_and_remembers_the_choice(void) {
    CHECK_INT(lang_first(0x0412), KO); CHECK_INT(lang_first(0x0411), JA); CHECK_INT(lang_first(0x0407), EN);
    lang_use(EN); CHECK_INT(lang_current(), EN); CHECK_INT(lang_first(0x0412), KO);                       /* 직접 고른 것만 적어 둔다 */
    CHECK(!wcscmp(lang_version(JA), L"original")); lang_use(KO); CHECK(!wcscmp(lang_version(JA), L"원본"));       /* 지금 언어로 보여 준다 */
    lang_set(JA); CHECK(!wcscmp(lang_version(JA), L"オリジナル")); CHECK_INT(lang_current(), JA); CHECK_INT(lang_first(0x0412), JA);                       /* 고른 일본어가 이긴다 */
    lang_set(KO); CHECK_INT(lang_current(), KO); CHECK_INT(lang_first(0x0411), KO); CHECK(strstr(read_file(L"settings.ini"), "ko"));
    write_file(L"settings.ini", "[loader]\r\nlanguage=gone\r\n"); CHECK_INT(lang_first(0x0412), KO);     /* 지워진 언어 */
}
static void works_when_the_choice_cannot_be_saved(void) {
    wchar_t ini[MAX_PATH]; swprintf(ini, MAX_PATH, L"%lssettings.ini", folder); SetFileAttributesW(ini, FILE_ATTRIBUTE_READONLY);
    lang_set(EN); CHECK_INT(lang_current(), EN); CHECK(strstr(read_file(L"log.txt"), "settings.ini"));
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL); lang_set(99); CHECK_INT(lang_current(), EN); lang_set(-1); CHECK_INT(lang_current(), EN);
}
static void goes_to_the_next_language_and_round_to_the_first(void) {
    lang_set(EN); lang_next(); CHECK_INT(lang_current(), COPY); lang_next(); CHECK_INT(lang_current(), KO); CHECK_INT(lang_first(0x0411), KO);
    lang_next(); CHECK_INT(lang_current(), JA); CHECK_INT(lang_first(0x0412), JA); lang_next(); CHECK_INT(lang_current(), EN);
}
TEST_MAIN(RUN(follows_the_windows_language) RUN(loads_only_translation_files) RUN(reports_bad_lines_with_their_numbers)
          RUN(starts_with_the_windows_language_and_remembers_the_choice) RUN(works_when_the_choice_cannot_be_saved)
          RUN(goes_to_the_next_language_and_round_to_the_first))
