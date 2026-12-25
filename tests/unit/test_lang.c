#include "test.h"
#include "lang.h"
#include "log.h"
#include "pic_bytes.h"
#include "picfile.h"
#include "pictures.h"

static wchar_t folder[MAX_PATH];
enum { JA, EN, OLD_KO, KO, ALL };         /* 폴더에서 찾은 차례 */

static void write_file(const wchar_t *name, const char *text) {
    wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls%ls", folder, name);
    FILE *f = _wfopen(p, L"wb"); fputs(text, f); fclose(f);
}
static const char *read_file(const wchar_t *name) {
    static char b[4096]; wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls%ls", folder, name);
    FILE *f = _wfopen(p, L"rb"); if (!f) return ""; b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f); return b;
}
/* 두 점짜리 그림 하나와, 그 그림을 다른 색으로 바꾸는 ko.pic */
static unsigned char dots[] = {1, 2};
static BaseImage sheet = {.kind = {[4] = 1, [5] = 8}, .palette = {0, 0, 0, 0, 10, 20, 30, 0, 40, 50, 60, 0}, .w = 2, .h = 1, .pitch = 2, .pixels = dots};
static void write_picture_texts(void) {
    start(1); s(2); s(1); s(2); s(1); b(1); b(1); b(1); b(0); s(0); s(0); l(picfile_sum(dots, 2, 2, 1, sheet.palette)); b(60); b(50); b(40); b(0); l(3); run(PAINT, 2, 0, 0);
    wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%lsko.pic", folder); FILE *f = _wfopen(p, L"wb"); fwrite(file, 1, size, f); fclose(f);
}
static int make(const BaseImage *im) { return 500; }
static int release(int graph) { return 0; }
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
    write_file(L"ko - 복사본.txt", "# language: ko\n# name: 한국어\n# version: 옛것\nあ\t나\n"); write_file(L"empty.txt", ""); write_picture_texts();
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
static void changes_the_texts_in_pictures_too(void) {
    static const int want[] = {[JA] = 77, [EN] = 77, [OLD_KO] = 500, [KO] = 500};                         /* 그림 파일은 언어 코드로 찾는다 */
    pictures_made(77, &sheet, make, release);
    for (int i = 0; i < ALL; i++) { int graph = 77, x = 0, y = 0; lang_use(i); pictures_redirect(&graph, &x, &y, 2, 1); CHECK_INT(graph, want[i]); }
    CHECK(strstr(read_file(L"log.txt"), "ko.pic: 1 texts in pictures"));
}
static void works_when_the_choice_cannot_be_saved(void) {
    wchar_t ini[MAX_PATH]; swprintf(ini, MAX_PATH, L"%lssettings.ini", folder); SetFileAttributesW(ini, FILE_ATTRIBUTE_READONLY);
    lang_set(EN); CHECK_INT(lang_current(), EN); CHECK(strstr(read_file(L"log.txt"), "settings.ini"));
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL); lang_set(99); CHECK_INT(lang_current(), EN); lang_set(-1); CHECK_INT(lang_current(), EN);
}
static void goes_to_the_next_language_and_round_to_the_first(void) {
    lang_set(EN); lang_next(); CHECK_INT(lang_current(), OLD_KO); lang_next(); CHECK_INT(lang_current(), KO); CHECK_INT(lang_first(0x0411), KO);
    lang_next(); CHECK_INT(lang_current(), JA); CHECK_INT(lang_first(0x0412), JA); lang_next(); CHECK_INT(lang_current(), EN);
}
TEST_MAIN(RUN(follows_the_windows_language) RUN(loads_only_translation_files) RUN(reports_bad_lines_with_their_numbers)
          RUN(starts_with_the_windows_language_and_remembers_the_choice) RUN(changes_the_texts_in_pictures_too)
          RUN(works_when_the_choice_cannot_be_saved) RUN(goes_to_the_next_language_and_round_to_the_first))
