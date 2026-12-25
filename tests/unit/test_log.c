#include "test.h"
#include "log.h"

static wchar_t path[MAX_PATH];
static char *content(void) {
    static char b[4096]; FILE *f = _wfopen(path, L"rb"); if (!f) return NULL;
    b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f); return b;
}
static void writing_before_opening_is_harmless(void) { log_line("아직 안 열림 %d", 1); CHECK(1); }
static void writes_lines(void) {
    GetTempPathW(MAX_PATH, path); wcscat(path, L"diavo-log-시험.txt"); DeleteFileW(path);
    log_open(path); log_line("번역 %d줄", 3); log_line("%s", "둘째");
    char *b = content(); CHECK(b != NULL);
    CHECK_STR(b ? b : "", "번역 3줄\r\n둘째\r\n");           /* 게임이 갑자기 꺼져도 남도록 줄마다 바로 쓴다 */
}
static void wide_text_is_written_too(void) {
    log_open(path); log_line("%ls: %d개", L"한국어 번역.txt", 2); char *b = content();
    CHECK_STR(b ? b : "", "한국어 번역.txt: 2개\r\n");      /* 번역 파일의 이름은 만든 사람 마음이다 */
}
static void a_long_line_is_cut(void) {
    static char longer[3000]; memset(longer, 'a', sizeof longer - 1);
    log_open(path); log_line("%s", longer); log_line("다음"); char *b = content();
    CHECK(b && strlen(b) < 1100 && strstr(b, "aaa\r\n다음\r\n"));
}
static void starts_over_on_each_run(void) {
    log_open(path); log_line("새로"); char *b = content();
    CHECK_STR(b ? b : "", "새로\r\n"); DeleteFileW(path);
}
/* 함께 켠 다른 것이 기록 파일을 잡고 있었으면, 그것이 끝난 뒤의 줄부터 그 뒤에 이어 적는다 */
static void goes_on_writing_when_the_other_copy_lets_go(void) {
    HANDLE other = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); DWORD wrote;
    CHECK(other != INVALID_HANDLE_VALUE); WriteFile(other, "first\r\n", 7, &wrote, NULL);
    log_open(path); log_line("lost");
    CloseHandle(other);
    log_line("second"); char *b = content();
    CHECK_STR(b ? b : "", "first\r\nsecond\r\n"); DeleteFileW(path);
}
static void a_folder_we_cannot_write_to_is_harmless(void) { log_open(L"C:\\no such folder\\log.txt"); log_line("x"); CHECK(1); }
TEST_MAIN(RUN(writing_before_opening_is_harmless) RUN(writes_lines) RUN(wide_text_is_written_too) RUN(a_long_line_is_cut) RUN(starts_over_on_each_run) RUN(goes_on_writing_when_the_other_copy_lets_go) RUN(a_folder_we_cannot_write_to_is_harmless))
