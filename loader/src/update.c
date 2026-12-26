#include "update.h"
#include "crypt.h"
#include "file.h"
#include "folder.h"
#include "install.h"
#include "lang.h"
#include "log.h"
#include "settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int chosen = -1;             /* 이번에 고른 것. settings.ini에 적지 못해도 끈 것은 꺼진 것이어야 한다 */

int update_checks(void) {
    if (chosen >= 0) return chosen;
    wchar_t saved[64]; settings_read(L"update", L"check", saved);
    return _wcsicmp(saved, L"off") != 0;
}
void update_set_checks(int on) { chosen = !!on; settings_write(L"update", L"check", on ? L"on" : L"off"); }

void update_installed(const wchar_t *home, wchar_t out[24]) {
    wchar_t path[600]; size_t size; Installed list;
    swprintf(path, 600, L"%lsdiavo_lang\\version.txt", home);
    char *text = file_read(path, &size);
    out[0] = 0;
    if (text && installed_parse(text, size, &list)) wcscpy(out, list.version);
    else for (int i = 1; i < lang_count(); i++)
        if (version_compare(lang_version(i), out) > 0) { wcsncpy(out, lang_version(i), 23); out[23] = 0; }
    free(text);
}
int update_due(const wchar_t *today) {
    wchar_t day[64]; settings_read(L"update", L"day", day);
    return update_checks() && wcscmp(day, today);
}
void update_answered(const wchar_t *today) { settings_write(L"update", L"day", today); }

UpdateResult update_judge(const unsigned char *text, size_t size, const unsigned char key[64], const char *language, const wchar_t *installed, News *news) {
    memset(news, 0, sizeof *news);
    if (!text) return UPDATE_NO_LINE;
    NewsStatus status = news_parse((const char *)text, size, key, language, news);
    if (status != NEWS_OK) return status == NEWS_OTHER_FORMAT ? UPDATE_BY_HAND : UPDATE_BAD;
    return version_compare(news->version, installed) > 0 ? UPDATE_NEWER : UPDATE_LATEST;
}
UpdateResult update_apply(const News *news, const unsigned char *zip, size_t size, int *kept) {
    unsigned char sum[32]; wchar_t installed[24];
    *kept = 0;
    if (size != news->size || !crypt_sha256(zip, size, sum) || memcmp(sum, news->sha256, 32)) return UPDATE_BAD;
    update_installed(folder_home(L""), installed);            /* 확인한 뒤에 다른 게임이 먼저 깔았을 수 있다 */
    if (version_compare(news->version, installed) <= 0) return UPDATE_LATEST;
    InstallStatus status = install_zip(folder_home(L""), zip, size, kept);
    if (status != INSTALL_OK) return status == INSTALL_BAD ? UPDATE_BAD : UPDATE_BLOCKED;
    if (folder_shelved() && !install_dll(folder_home(L"winmm.dll"), folder_here(L""))) log_line("update: the loader next to this version could not be replaced");
    return UPDATE_DONE;
}
