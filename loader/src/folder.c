#include "folder.h"
#include <stdio.h>
#include <wchar.h>

static wchar_t here[1024], home[1024];          /* 끝에 \ */
static int shelved;

static const wchar_t *join(const wchar_t *folder, const wchar_t *middle, const wchar_t *name) {
    static wchar_t paths[8][1024]; static int next;
    wchar_t *p = paths[next++ % 8];
    _snwprintf(p, 1023, L"%ls%ls%ls", folder, middle, name); p[1023] = 0;
    return p;
}
static int has_translations(const wchar_t *folder) {
    DWORD kind = GetFileAttributesW(join(folder, L"", L"diavo_lang"));
    return kind != INVALID_FILE_ATTRIBUTES && kind & FILE_ATTRIBUTE_DIRECTORY;
}
/* a\b\c\ → a\b\. 더 올라갈 곳이 없으면 0 */
static int up(wchar_t *path) {
    size_t n = wcslen(path);
    if (n < 2) return 0;
    for (n--; n && path[n - 1] != L'\\'; n--) {}
    path[n] = 0;
    return n > 0;
}

void folder_at(const wchar_t *module) {
    wcsncpy(here, module, 1023); here[1023] = 0;
    wchar_t *slash = wcsrchr(here, L'\\');
    if (slash) slash[1] = 0; else here[0] = 0;
    wcscpy(home, here); shelved = 0;
    if (has_translations(here)) return;
    wchar_t above[1024]; wcscpy(above, here);
    if (!up(above) || wcslen(above) < 10 || _wcsicmp(above + wcslen(above) - 10, L"\\versions\\")) return;
    if (up(above) && has_translations(above)) { wcscpy(home, above); shelved = 1; }
}
void folder_find(HINSTANCE self) {
    wchar_t module[1024]; module[GetModuleFileNameW(self, module, 1023)] = 0;
    folder_at(module);
}
const wchar_t *folder_here(const wchar_t *name) { return join(here, L"", name); }
const wchar_t *folder_home(const wchar_t *name) { return join(home, L"", name); }
const wchar_t *folder_lang(const wchar_t *name) { return join(home, L"diavo_lang\\", name); }
int folder_shelved(void) { return shelved; }
