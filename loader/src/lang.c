#include "lang.h"
#include "file.h"
#include "glyph.h"
#include "guard.h"
#include "log.h"
#include "patcher.h"
#include "pictures.h"
#include "settings.h"
#include "strings.h"
#include "winapi.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct Language {
    const TextFile *file; wchar_t id[64];                                  /* id: 확장자를 뺀 파일 이름 */
    struct { const TextFont *text; GlyphFont use; } fonts[FONTS];          /* 번역 파일에 적힌 것 중 열리는 글꼴 */
    int font_count, font, effects;                                         /* 고른 글꼴. effects가 0이면 효과음은 원래 그림으로 */
} langs[64] = {{.id = L"ja"}};
static int count = 1, current, decided = -1;          /* decided: 첫 창에서 정한 언어. settings.ini에 적지 못해도 이번에는 이것이다 */
static wchar_t folder[1024];

static const wchar_t *in_folder(const wchar_t *name) {
    static wchar_t path[1100];
    wcscpy(path, folder); wcsncat(path, name, 1099 - wcslen(path));
    return path;
}

static void open_fonts(struct Language *l) {
    wchar_t saved[64]; settings_read(L"font", l->id, saved);
    for (int i = 0; i < l->file->font_count; i++) {
        const TextFont *t = l->file->fonts + i; GlyphFont font = {.size = t->size, .width = t->width, .shift = t->shift};
        if (!glyph_open(in_folder(t->file), font.family)) { log_line("font %ls cannot be used", t->file); continue; }
        if (!_wcsicmp(saved, t->file)) l->font = l->font_count;
        l->fonts[l->font_count].text = t; l->fonts[l->font_count++].use = font;
    }
}

static void load(const wchar_t *name) {
    size_t size; void *bytes = file_read(in_folder(name), &size);
    const TextFile *f = bytes ? textfile_parse(bytes, size) : NULL;
    free(bytes);
    if (f && !f->count) log_line("%ls: no usable line, not loaded", name);    /* 읽어 들이면 첫 창도 안내도 없이 일본어만 보인다 */
    if (!f || !f->count || count == 64 || strings_add(f) != count) return;       /* 안내문처럼 번역 파일이 아닌 것도 있다 */
    langs[count].file = f;
    wcsncpy(langs[count].id, name, 63); *wcsrchr(langs[count].id, L'.') = 0;
    log_line("%ls: %s %ls, %d lines, %d bad", name, f->code, f->version, f->count, f->error_count);
    for (int i = 0; i < f->error_count && i < 100; i++) log_line("%ls line %d: %s", name, f->errors[i].line, f->errors[i].reason);
    wchar_t pictures[24] = L""; swprintf(pictures, 24, L"%hs.pic", f->code);
    pictures_load(count, in_folder(pictures));
    open_fonts(&langs[count]);
    wchar_t saved[64]; settings_read(L"effects", langs[count].id, saved);
    langs[count++].effects = _wcsicmp(saved, langs[0].id) != 0;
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

static int saved_language(void) {                     /* settings.ini에 적힌 언어. 없거나 읽어 들이지 않은 언어면 -1 */
    wchar_t saved[64]; settings_read(L"loader", L"language", saved);
    for (int i = 0; i < count; i++) if (!_wcsicmp(saved, langs[i].id)) return i;
    return -1;
}
int lang_is_chosen(void) { return decided >= 0 || saved_language() >= 0; }
void lang_decide(int i) {
    if (i < 0 || i >= count) return;
    decided = i; settings_write(L"loader", L"language", langs[i].id);
}

int lang_first(unsigned short windows_language) {
    const char *codes[64]; int chosen = decided >= 0 ? decided : saved_language();
    if (chosen >= 0) return chosen;
    for (int i = 0; i < count; i++) codes[i] = i ? langs[i].file->code : "ja";
    int picked = lang_pick_default(windows_language, codes, count); wchar_t own[24];
    swprintf(own, 24, L"%hs", codes[picked]);
    for (int i = 1; picked && i < count; i++) if (!_wcsicmp(langs[i].id, own)) return i;     /* 고치기 전에 남겨 둔 "ko - 복사본.txt"보다 ko.txt가 먼저다 */
    return picked;
}

/* 한글 글꼴이 없는 언어에서도 한글로 지은 이름은 나온다. 그때는 글꼴이 있는 첫 언어의 것을 쓴다 */
static void use_font(void) {
    int i = current;
    for (int k = 0; k < count && !langs[i].font_count; k++) i = k;
    if (langs[i].font_count) glyph_use(&langs[i].fonts[langs[i].font].use, &langs[i].fonts[0].use);
}

void lang_use(int i) {
    if (i < 0 || i >= count) return;
    int filled, changed;
    current = i;
    use_font();
    patcher_apply(i);
    int cells = guard_switch(i, &filled, &changed);
    winapi_switch(i);
    pictures_use(i, langs[i].effects);
    log_line("language: %ls (names: %d cells, %d filled, %d changed)", langs[i].id, cells, filled, changed);
}

int lang_choices(Pick what) {
    int n = what == PICK_LANGUAGE ? count : what == PICK_FONT ? langs[current].font_count : pictures_effects(current) ? 2 : 1;
    return n > 1 ? n : 1;
}
int lang_chosen(Pick what) {
    return what == PICK_LANGUAGE ? current : lang_choices(what) == 1 ? 0 : what == PICK_FONT ? langs[current].font : langs[current].effects;
}
const wchar_t *lang_choice(Pick what, int i) {
    if (what == PICK_FONT) return i < langs[current].font_count ? langs[current].fonts[i].text->name : L"";
    return lang_name(what == PICK_LANGUAGE ? i : i ? current : 0);
}
const wchar_t *lang_pick_label(Pick what) {
    static const int LABEL[PICKS] = {LABEL_MENU, LABEL_MENU_FONT, LABEL_MENU_EFFECTS};
    return lang_label(current, LABEL[what]);
}
const wchar_t *lang_font_family(int i) { return i < langs[current].font_count ? langs[current].fonts[i].use.family : L""; }

void lang_choose(Pick what, int i) {
    struct Language *l = &langs[current];
    if (i < 0 || i >= lang_choices(what) || lang_choices(what) == 1) return;
    if (what == PICK_LANGUAGE) { lang_use(i); if (decided >= 0) decided = i; settings_write(L"loader", L"language", langs[i].id); }
    else if (what == PICK_FONT) { l->font = i; use_font(); settings_write(L"font", l->id, l->fonts[i].text->file); }
    else { l->effects = i; pictures_use(current, i); settings_write(L"effects", l->id, i ? l->id : langs[0].id); }
}
void lang_next(Pick what) { lang_choose(what, (lang_chosen(what) + 1) % lang_choices(what)); }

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
    static const wchar_t *const ENGLISH[LABELS] = {L"↑↓   Enter   Esc", L"original", L"Name", L"Up to 10 wide or 20 narrow letters", L"Enter: OK   Esc: letter grid", L"Cannot be used: ", L"Language", L"Font", L"SFX text",
        L"On", L"Off", L"OK", L"Later", L"Cancel",
        L"Check for updates", L"Check now", L"A new translation is available", L"Update now", L"Open the GitHub page",
        L"Your save files are not touched", L"Checking…", L"Downloading…", L"You have the latest translation", L"Could not connect to GitHub",
        L"The downloaded file is not valid, so it was not installed", L"The files could not be replaced. Nothing was changed", L"This update has to be installed by hand", L"Updated", L"Restart the game",
        L"Restart the game to use the new translation", L"Files you edited were kept in diavo_lang\\mine", L"Saves from another version were converted for this one", L"The original files are in diavo_lang\\saves", L"Saves from another version were moved aside", L"Saves from another version could not be handled", L"Loading that slot may destroy the original save", L"Choose a version",
        L"Each version keeps its own saves"};
    static const wchar_t *const JAPANESE[LABELS] = {[LABEL_HELP] = L"↑↓ 選ぶ   Enter 決定   Esc 閉じる", [LABEL_MENU] = L"言語",
        [LABEL_ON] = L"オン", [LABEL_OFF] = L"オフ", [LABEL_OK] = L"OK",
        [LABEL_LATER] = L"あとで", [LABEL_CANCEL] = L"キャンセル", [LABEL_UPDATE_CHECK] = L"更新の確認",
        [LABEL_UPDATE_ASK] = L"今すぐ確認", [LABEL_UPDATE_FOUND] = L"新しい翻訳があります", [LABEL_UPDATE_DO] = L"今すぐ更新",
        [LABEL_UPDATE_PAGE] = L"GitHubのページを開く", [LABEL_UPDATE_SAFE] = L"セーブデータには触れません", [LABEL_UPDATE_ASKING] = L"確認中…",
        [LABEL_UPDATE_GETTING] = L"ダウンロード中…", [LABEL_UPDATE_LATEST] = L"最新の翻訳です", [LABEL_UPDATE_NO_LINE] = L"GitHubに接続できませんでした",
        [LABEL_UPDATE_BAD] = L"ダウンロードしたファイルが正しくないため、更新しませんでした", [LABEL_UPDATE_BLOCKED] = L"ファイルを置き換えられませんでした。何も変わっていません", [LABEL_UPDATE_BY_HAND] = L"今回の更新は手動で入れる必要があります",
        [LABEL_UPDATE_DONE] = L"更新しました", [LABEL_UPDATE_RESTART] = L"ゲームを再起動", [LABEL_UPDATE_NEXT] = L"ゲームを再起動すると新しい翻訳になります",
        [LABEL_UPDATE_MINE] = L"自分で直したファイルは diavo_lang\\mine に残しました", [LABEL_SAVES_DONE] = L"別のバージョンのセーブをこのバージョン用に変換しました", [LABEL_SAVES_KEPT] = L"元のファイルは diavo_lang\\saves にあります",
        [LABEL_SAVES_ASIDE] = L"別のバージョンのセーブを別の場所に移しました", [LABEL_SAVES_STUCK] = L"別のバージョンのセーブを処理できませんでした",
        [LABEL_SAVES_RISK] = L"その枠をロードすると元のセーブが消えることがあります",
        [LABEL_SHELF_TITLE] = L"バージョンを選ぶ", [LABEL_SHELF_NOTE] = L"セーブはバージョンごとに別々です"};
    const wchar_t *own = i ? langs[i].file->labels[label] : JAPANESE[label];
    return own && *own ? own : ENGLISH[label];
}
