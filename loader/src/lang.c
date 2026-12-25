#include "lang.h"
#include "file.h"
#include "glyph.h"
#include "guard.h"
#include "log.h"
#include "patcher.h"
#include "pictures.h"
#include "strings.h"
#include "winapi.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct { const TextFile *file; wchar_t id[64]; } langs[64] = {{NULL, L"ja"}};      /* id: 확장자를 뺀 파일 이름 */
static int count = 1, current;
static wchar_t folder[1024];
static const TextFile *font_owner;                     /* 지금 글꼴을 연 언어 */

static const wchar_t *in_folder(const wchar_t *name) {
    static wchar_t path[1100];
    wcscpy(path, folder); wcsncat(path, name, 1099 - wcslen(path));
    return path;
}

static void load(const wchar_t *name) {
    size_t size; void *bytes = file_read(in_folder(name), &size);
    const TextFile *f = bytes ? textfile_parse(bytes, size) : NULL;
    free(bytes);
    if (!f || count == 64 || strings_add(f) != count) return;       /* 안내문처럼 번역 파일이 아닌 것도 있다 */
    langs[count].file = f;
    wcsncpy(langs[count].id, name, 63); *wcsrchr(langs[count].id, L'.') = 0;
    log_line("%ls: %s %ls, %d lines, %d bad", name, f->code, f->version, f->count, f->error_count);
    for (int i = 0; i < f->error_count && i < 100; i++) log_line("%ls line %d: %s", name, f->errors[i].line, f->errors[i].reason);
    wchar_t pictures[24] = L""; swprintf(pictures, 24, L"%hs.pic", f->code);
    pictures_load(count++, in_folder(pictures));
}

int lang_load_all(const wchar_t *where) {
    WIN32_FIND_DATAW found;
    wcsncpy(folder, where, 1000);
    HANDLE h = FindFirstFileW(in_folder(L"*.txt"), &found);
    if (h != INVALID_HANDLE_VALUE) {
        do if (wcslen(found.cFileName) < 64 && _wcsicmp(found.cFileName, L"log.txt")) load(found.cFileName); while (FindNextFileW(h, &found));
        FindClose(h);
    }
    return count;
}

int lang_pick_default(unsigned short windows_language, const char *const *codes, int n) {
    char iso[16] = "";
    GetLocaleInfoA(MAKELCID(windows_language, SORT_DEFAULT), LOCALE_SISO639LANGNAME, iso, sizeof iso);
    for (int i = 0; i < n; i++) if (!strcmp(codes[i], iso)) return i;
    for (int i = 0; i < n; i++) if (!strcmp(codes[i], "en")) return i;
    return 0;
}

int lang_first(unsigned short windows_language) {
    wchar_t saved[64]; const char *codes[64];
    GetPrivateProfileStringW(L"loader", L"language", L"", saved, 64, in_folder(L"settings.ini"));
    for (int i = 0; i < count; i++) if (!_wcsicmp(saved, langs[i].id)) return i;
    for (int i = 0; i < count; i++) codes[i] = i ? langs[i].file->code : "ja";
    int picked = lang_pick_default(windows_language, codes, count); wchar_t own[24];
    swprintf(own, 24, L"%hs", codes[picked]);
    for (int i = 1; picked && i < count; i++) if (!_wcsicmp(langs[i].id, own)) return i;     /* 고치기 전에 남겨 둔 "ko - 복사본.txt"보다 ko.txt가 먼저다 */
    return picked;
}

void lang_use(int i) {
    if (i < 0 || i >= count) return;
    const TextFile *f = langs[i].file; int filled, changed;
    if (f && f->font_count) {
        static GlyphFont font;
        if (font_owner != f && !glyph_open(in_folder(f->fonts->file), font.family)) log_line("font %ls cannot be used: keeping the current one", f->fonts->file);
        font_owner = f; font.size = f->fonts->size; font.width = f->fonts->width; font.shift = f->fonts->shift;
        if (*font.family) glyph_use(&font, &font);
    }
    patcher_apply(i);
    int cells = guard_switch(i, &filled, &changed);
    winapi_switch(i);
    pictures_use(i, 1);
    current = i;
    log_line("language: %ls (names: %d cells, %d filled, %d changed)", langs[i].id, cells, filled, changed);
}

void lang_set(int i) {
    if (i < 0 || i >= count) return;
    lang_use(i);
    if (!WritePrivateProfileStringW(L"loader", L"language", langs[i].id, in_folder(L"settings.ini")))
        log_line("settings.ini cannot be written: the choice lasts until the game closes");
}

void lang_next(void) { lang_set((current + 1) % count); }

int lang_count(void) { return count; }
int lang_current(void) { return current; }
const wchar_t *lang_name(int i) { return i ? langs[i].file->name : L"日本語"; }
const wchar_t *lang_version(int i) {
    if (i) return langs[i].file->version;
    return current ? lang_label(current, LABEL_ORIGINAL) : L"オリジナル";
}
const wchar_t *lang_help(int i) { return lang_label(i, LABEL_HELP); }
const char *lang_code(int i) { return i ? langs[i].file->code : "ja"; }
const wchar_t *lang_label(int i, int label) {
    static const wchar_t *const ENGLISH[LABELS] = {L"↑↓   Enter   Esc", L"original", L"Name", L"Up to 10 wide or 20 narrow letters", L"Enter: OK   Esc: letter grid", L"Cannot be used: ", L"Language", L"Font", L"SFX text"};
    static const wchar_t *const JAPANESE[LABELS] = {[LABEL_HELP] = L"↑↓ 選ぶ   Enter 決定   Esc 閉じる", [LABEL_MENU] = L"言語"};
    const wchar_t *own = i ? langs[i].file->labels[label] : JAPANESE[label];
    return own && *own ? own : ENGLISH[label];
}
