#include "settings.h"
#include "log.h"
#include <windows.h>

static wchar_t file[1100];

/* 새 파일은 UTF-16 표시를 먼저 적어 둔다. 없으면 Windows가 ANSI로 만들어, 그 PC의 문자 코드에 없는 글자가 든 파일 이름이 깨진다. 있는 파일은 두지 않는다 */
static void begin_unicode(void) {
    HANDLE h = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL); DWORD wrote;
    if (h != INVALID_HANDLE_VALUE) { WriteFile(h, "\xff\xfe", 2, &wrote, NULL); CloseHandle(h); }
}
void settings_open(const wchar_t *path) { wcsncpy(file, path, 1099); }
/* 빈 이름을 넘기면 Windows는 자기 폴더에서 찾는다 */
void settings_read(const wchar_t *section, const wchar_t *key, wchar_t out[64]) {
    out[0] = 0;
    if (*file) GetPrivateProfileStringW(section, key, L"", out, 64, file);
}
int settings_write(const wchar_t *section, const wchar_t *key, const wchar_t *value) {
    if (!*file) return 0;
    log_line("chosen: [%ls] %ls=%ls", section, key, value);
    begin_unicode();
    if (WritePrivateProfileStringW(section, key, value, file)) return 1;
    log_line("settings.ini cannot be written: the choice lasts until the game closes");
    return 0;
}
