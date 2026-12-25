#include "settings.h"
#include "log.h"
#include <windows.h>

static wchar_t file[1100];

void settings_open(const wchar_t *path) { wcsncpy(file, path, 1099); }
/* 빈 이름을 넘기면 Windows는 자기 폴더에서 찾는다 */
void settings_read(const wchar_t *section, const wchar_t *key, wchar_t out[64]) {
    out[0] = 0;
    if (*file) GetPrivateProfileStringW(section, key, L"", out, 64, file);
}
int settings_write(const wchar_t *section, const wchar_t *key, const wchar_t *value) {
    if (!*file) return 0;
    log_line("chosen: [%ls] %ls=%ls", section, key, value);
    if (WritePrivateProfileStringW(section, key, value, file)) return 1;
    log_line("settings.ini cannot be written: the choice lasts until the game closes");
    return 0;
}
