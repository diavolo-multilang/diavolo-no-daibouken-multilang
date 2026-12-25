/* settings.ini 읽고 쓰기 */
#include "test.h"
#include "log.h"
#include "settings.h"

static wchar_t folder[MAX_PATH], ini[MAX_PATH], log_path[MAX_PATH];

/* 파일의 바이트. UTF-16 표시가 있으면 UTF-8로 풀어 준다 */
static const char *read_file(const wchar_t *path) {
    static char b[4096], u[4096]; FILE *f = _wfopen(path, L"rb"); if (!f) return ""; size_t n = fread(b, 1, sizeof b - 2, f); b[n] = b[n + 1] = 0; fclose(f);
    if ((unsigned char)b[0] != 0xFF || (unsigned char)b[1] != 0xFE) return b;
    WideCharToMultiByte(CP_UTF8, 0, (const wchar_t *)b + 1, -1, u, sizeof u, NULL, NULL); return u;
}
static const wchar_t *value(const wchar_t *section, const wchar_t *key) { static wchar_t out[64]; wcscpy(out, L"그대로"); settings_read(section, key, out); return out; }

static void does_nothing_before_it_is_opened(void) {
    CHECK(!*value(L"loader", L"language")); CHECK(!settings_write(L"loader", L"language", L"ko"));
}
static void reads_back_what_it_wrote(void) {
    settings_open(ini);
    CHECK(!*value(L"update", L"check"));                                           /* 파일이 아직 없다 */
    CHECK(settings_write(L"update", L"check", L"off")); CHECK(settings_write(L"loader", L"language", L"ko"));
    CHECK(!wcscmp(value(L"update", L"check"), L"off")); CHECK(!wcscmp(value(L"loader", L"language"), L"ko")); CHECK(!*value(L"update", L"none"));
    CHECK(strstr(read_file(ini), "[update]") && strstr(read_file(ini), "check=off"));
    CHECK(strstr(read_file(log_path), "chosen: [update] check=off"));
}
static void says_so_when_the_file_cannot_be_written(void) {
    SetFileAttributesW(ini, FILE_ATTRIBUTE_READONLY);
    CHECK(!settings_write(L"update", L"check", L"on")); CHECK(!wcscmp(value(L"update", L"check"), L"off"));
    CHECK(strstr(read_file(log_path), "settings.ini cannot be written"));
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL);
}
/* ANSI로 만들면 그 PC의 문자 코드에 없는 글자가 ?가 되어, 다음에 켤 때 그 번역 파일을 찾지 못하고 첫 창이 또 뜬다 */
static void keeps_every_letter_in_a_file_it_makes(void) {
    static const wchar_t *const NAMES[] = {L"Ti\u1ebfng Vi\u1ec7t", L"Fran\u00e7ais", L"한국어 고친 것", L"日本語 なおし"};
    DeleteFileW(ini);
    for (int i = 0; i < 4; i++) { CHECK(settings_write(L"loader", L"language", NAMES[i])); CHECK(!wcscmp(value(L"loader", L"language"), NAMES[i])); }
    FILE *f = _wfopen(ini, L"rb"); CHECK(f && fgetc(f) == 0xFF && fgetc(f) == 0xFE); if (f) fclose(f);
}
static void leaves_a_file_that_is_there_as_it_is(void) {
    static const char *const OLD[] = {"[loader]\r\nlanguage=ko\r\n", ""};                /* 배포판 2026.12.4가 만든 것과 빈 파일 */
    for (int i = 0; i < 2; i++) {
        FILE *f = _wfopen(ini, L"wb"); fputs(OLD[i], f); fclose(f);
        CHECK(settings_write(L"update", L"check", L"off"));
        CHECK(strstr(read_file(ini), "check=off")); CHECK((unsigned char)read_file(ini)[0] == '[');
    }
}
static void prepare(void) {
    GetTempPathW(MAX_PATH, folder); wcscat(folder, L"diavo-settings-시험\\"); CreateDirectoryW(folder, NULL);
    swprintf(ini, MAX_PATH, L"%lssettings.ini", folder); swprintf(log_path, MAX_PATH, L"%lslog.txt", folder);
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL); DeleteFileW(ini); log_open(log_path);
}
TEST_MAIN(prepare(); RUN(does_nothing_before_it_is_opened) RUN(reads_back_what_it_wrote) RUN(says_so_when_the_file_cannot_be_written)
          RUN(keeps_every_letter_in_a_file_it_makes) RUN(leaves_a_file_that_is_there_as_it_is))
