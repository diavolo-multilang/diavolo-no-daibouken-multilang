/* settings.ini 읽고 쓰기 */
#include "test.h"
#include "log.h"
#include "settings.h"

static wchar_t folder[MAX_PATH], ini[MAX_PATH], log_path[MAX_PATH];

static const char *read_file(const wchar_t *path) {
    static char b[4096]; FILE *f = _wfopen(path, L"rb"); if (!f) return ""; b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f); return b;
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
static void prepare(void) {
    GetTempPathW(MAX_PATH, folder); wcscat(folder, L"diavo-settings-시험\\"); CreateDirectoryW(folder, NULL);
    swprintf(ini, MAX_PATH, L"%lssettings.ini", folder); swprintf(log_path, MAX_PATH, L"%lslog.txt", folder);
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL); DeleteFileW(ini); log_open(log_path);
}
TEST_MAIN(prepare(); RUN(does_nothing_before_it_is_opened) RUN(reads_back_what_it_wrote) RUN(says_so_when_the_file_cannot_be_written))
