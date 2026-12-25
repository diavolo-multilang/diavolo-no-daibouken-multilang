/* DLL이 올라오는 곳. 게임의 첫 명령이 실행되기 직전에 loader_init을 부른다.
   DllMain 안에서는 글꼴을 열거나 창을 만들 수 없으므로, 진입점을 잠깐 바꿔 그때로 미룬다. */
#include <windows.h>
#include "glyph.h"
#include "guard.h"
#include "hooks.h"
#include "lang.h"
#include "naming.h"
#include "log.h"
#include "menu.h"
#include "notice.h"
#include "patcher.h"
#include "pictures.h"
#include "ui.h"
#include "version.h"
#include "winapi.h"


static HINSTANCE self;
static unsigned char first_bytes[5];
void *loader_entry;                       /* 아래 어셈블리에서 쓴다 */
void loader_enter(void);

/* 레지스터를 그대로 돌려놓고 원래 진입점으로 간다 */
__attribute__((naked)) static void entry_stub(void) {
    __asm__("pushal\n pushfl\n cld\n call _loader_enter\n popfl\n popal\n jmp *_loader_entry\n");
}

/* DLL이 있는 폴더 아래 diavo_lang의 파일 */
static const wchar_t *lang_path(const wchar_t *name) {
    static wchar_t path[1024];
    DWORD n = GetModuleFileNameW(self, path, 900);
    while (n && path[n - 1] != L'\\') n--;
    wcscpy(path + n, L"diavo_lang\\"); wcscat(path, name);
    return path;
}

/* 바꿀 수 있는지 먼저 모두 확인한다. LOADER_OK가 아니면 아직 아무것도 바꾸지 않은 상태다 */
static LoaderStatus check(const Image *game) {
    ScanStats st;
    if (lang_load_all(lang_path(L"")) < 2) return LOADER_NO_TRANSLATION;
    int known = patcher_scan(game, &st);
    log_line("strings: %d of %d found, %d references, %d name slots", st.keys_found, st.keys_total, st.refs, st.slots);
    if (!st.keys_total) return LOADER_NO_TRANSLATION;
    if (!known) return st.already_translated ? LOADER_OLD_KOREAN_PATCH : LOADER_UNKNOWN_EXE;
    return guard_install(game) ? LOADER_OK : LOADER_UNKNOWN_EXE;
}
static void loader_init(void) {
    static const char *const RESULT[] = {"ready", "this diavo.exe is already translated: nothing changed", "this diavo.exe is not supported: nothing changed", "no translation files: nothing changed"};
    Image game; LANGID windows = GetUserDefaultUILanguage();
    log_open(lang_path(L"log.txt"));
    log_line("Diavolo language loader " VERSION);
    if (!image_open(&game, GetModuleHandleW(NULL)) || !hooks_install(&game)) { log_line("not the game: nothing changed"); return; }
    log_line("game: built %08x, code %u bytes; windows: language %04x, code page %u", game.built, game.text_size, windows, GetACP());
    LoaderStatus status = check(&game);
    log_line("%s", RESULT[status]);
    if (status != LOADER_OK) { MessageBoxW(NULL, notice_text(status, windows), notice_title(windows), MB_ICONINFORMATION | MB_SETFOREGROUND); return; }
    hooks_start();
    winapi_install(&game);
    if (!naming_install(&game)) log_line("naming screen not found: names can only be chosen from the letter grid");
    if (!menu_install(&game)) log_line("language rows not found: use F9");
    if (!glyph_install(&game)) log_line("kept letters not found: letters already drawn keep their font until the game is started again");
    if (!pictures_install(&game)) log_line("drawing functions not found: texts in pictures stay Japanese");
    lang_use(lang_first(windows));
    ui_start();
}
void loader_enter(void) {
    image_poke(loader_entry, first_bytes, sizeof first_bytes);
    loader_init();
}

static void catch_entry(void) {
    Image game;
    if (!image_open(&game, GetModuleHandleW(NULL)) || !game.entry) return;
    loader_entry = game.base + game.entry;
    unsigned char jump[5] = {0xE9};
    int distance = (int)((unsigned char *)entry_stub - ((unsigned char *)loader_entry + 5));
    memcpy(jump + 1, &distance, 4); memcpy(first_bytes, loader_entry, sizeof first_bytes);
    image_poke(loader_entry, jump, sizeof jump);
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        self = module; DisableThreadLibraryCalls(module);
        catch_entry();
    }
    return TRUE;
}
