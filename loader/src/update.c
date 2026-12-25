#include "update.h"
#include "settings.h"
#include <wchar.h>

static int chosen = -1;             /* 이번에 고른 것. settings.ini에 적지 못해도 끈 것은 꺼진 것이어야 한다 */

int update_checks(void) {
    if (chosen >= 0) return chosen;
    wchar_t saved[64]; settings_read(L"update", L"check", saved);
    return _wcsicmp(saved, L"off") != 0;
}
void update_set_checks(int on) { chosen = !!on; settings_write(L"update", L"check", on ? L"on" : L"off"); }
