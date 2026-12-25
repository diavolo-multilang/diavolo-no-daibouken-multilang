/* 업데이트 확인을 켜고 끄는 설정. 파일 이름에 update가 들어가면 Windows가 설치 프로그램으로 보고 켜 주지 않는다 */
#include "test.h"
#include "settings.h"
#include "update.h"

static wchar_t ini[MAX_PATH];

static void write_file(const char *text) { FILE *f = _wfopen(ini, L"wb"); fputs(text, f); fclose(f); }
static const char *read_file(void) {
    static char b[4096]; FILE *f = _wfopen(ini, L"rb"); if (!f) return ""; b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f); return b;
}
static void checks_unless_it_is_turned_off(void) {
    CHECK_INT(update_checks(), 1);                                                          /* 파일이 없다 */
    write_file("[update]\r\ncheck=off\r\n"); CHECK_INT(update_checks(), 0);
    write_file("[update]\r\ncheck=OFF\r\n"); CHECK_INT(update_checks(), 0);
    write_file("[update]\r\ncheck=on\r\n"); CHECK_INT(update_checks(), 1);
    write_file("[update]\r\ncheck=\r\n[loader]\r\ncheck=off\r\n"); CHECK_INT(update_checks(), 1);
}
static void writes_the_choice_down(void) {
    update_set_checks(0); CHECK_INT(update_checks(), 0); CHECK(strstr(read_file(), "check=off"));
    update_set_checks(1); CHECK_INT(update_checks(), 1); CHECK(strstr(read_file(), "check=on"));
}
static void follows_the_choice_when_it_cannot_be_saved(void) {
    SetFileAttributesW(ini, FILE_ATTRIBUTE_READONLY);
    update_set_checks(0); CHECK_INT(update_checks(), 0);                                    /* 끈 것은 이번에도 꺼진 것이다 */
    update_set_checks(1); CHECK_INT(update_checks(), 1);
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL);
}
static void prepare(void) {
    GetTempPathW(MAX_PATH, ini); wcscat(ini, L"diavo-update-settings.ini");
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL); DeleteFileW(ini); settings_open(ini);
}
TEST_MAIN(prepare(); RUN(checks_unless_it_is_turned_off) RUN(writes_the_choice_down) RUN(follows_the_choice_when_it_cannot_be_saved))
