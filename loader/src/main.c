/* DLL이 올라오는 곳. 게임의 첫 명령이 실행되기 직전에 loader_init을 부른다.
   DllMain 안에서는 글꼴을 열거나 창을 만들 수 없으므로, 진입점을 잠깐 바꿔 그때로 미룬다. */
#include <windows.h>
#include <wchar.h>
#include "dialog.h"
#include "folder.h"
#include "glyph.h"
#include "guard.h"
#include "hooks.h"
#include "install.h"
#include "lang.h"
#include "naming.h"
#include "log.h"
#include "menu.h"
#include "notice.h"
#include "patcher.h"
#include "pictures.h"
#include "relaunch.h"
#include "saves.h"
#include "settings.h"
#include "shelf.h"
#include "start.h"
#include "ui.h"
#include "update.h"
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

/* 바꿀 수 있는지 먼저 모두 확인한다. LOADER_OK가 아니면 아직 아무것도 바꾸지 않은 상태다 */
static LoaderStatus check(const Image *game) {
    ScanStats st;
    if (lang_load_all(folder_lang(L"")) < 2) return LOADER_NO_TRANSLATION;
    int known = patcher_scan(game, &st);
    log_line("strings: %d of %d found, %d references, %d name slots", st.keys_found, st.keys_total, st.refs, st.slots);
    if (!st.keys_total) return LOADER_NO_TRANSLATION;
    if (!known) return st.already_translated ? LOADER_OLD_KOREAN_PATCH : LOADER_UNKNOWN_EXE;
    return guard_install(game) ? LOADER_OK : LOADER_UNKNOWN_EXE;
}
/* winmm.dll을 가져오는 다른 32비트 프로그램도 같은 폴더에서 이 DLL을 올린다. 내용으로 알아본 게임이 아니면 diavo*만 게임으로 다룬다 */
static int named_like_the_game(void) {
    wchar_t path[1024]; DWORD n = GetModuleFileNameW(NULL, path, 1024);
    if (!n || n >= 1024) return 0;
    const wchar_t *slash = wcsrchr(path, L'\\');
    return !_wcsnicmp(slash ? slash + 1 : path, L"diavo", 5);
}
/* 세이브 창 하나. 둘째 줄에는 원래 파일이 있는 곳이나 조심할 것을 적는다 */
static void tell_saves(int lang, int title, int body) {
    DialogRow ok = {lang_label(lang, LABEL_OK), NULL};
    Dialog d = {lang_label(lang, title), NULL, lang_label(lang, body), NULL, &ok, 1, 0, NULL};
    dialog_run(NULL, &d);
}
/* 다른 버전의 세이브를 이 버전 것으로 바꾸고, 읽으면 안 되는 것은 따로 옮긴다. 한 것이 있으면 창으로 알리고, 원래 파일은 diavo_lang 밑 saves에 남긴다.
   바꾸거나 옮기지 못한 칸이 있으면 게임이 그것을 읽기 전에 알린다. 그 칸이 남아 있는 동안은 켤 때마다 뜬다 */
static void settle_saves(const Image *game, int lang) {
    wchar_t name[40]; SYSTEMTIME t; GetLocalTime(&t);
    swprintf(name, 40, L"saves\\%04d-%02d-%02d %02d%02d%02d\\", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    SavesDone done = saves_settle(folder_here(L""), folder_lang(name), game->built, &saves_real_io);
    if (done.converted < 0) log_line("saves: from the other version, but they could not be converted: nothing changed");
    if (done.converted > 0) log_line("saves: %d converted from the other version", done.converted);
    if (done.moved > 0) log_line("saves: %d set aside from another version", done.moved);
    if (done.moved < 0) log_line("saves: another game kept the saves busy: nothing was set aside");
    if (done.converted > 0) tell_saves(lang, LABEL_SAVES_DONE, LABEL_SAVES_KEPT);
    if (done.moved > 0) tell_saves(lang, LABEL_SAVES_ASIDE, LABEL_SAVES_KEPT);
    if (done.stuck > 0) tell_saves(lang, LABEL_SAVES_STUCK, LABEL_SAVES_RISK);
}
/* 게임을 시작하기 전의 일. 창이 뜨는 동안 한 번 더 켜면 안 되므로 loader_init이 start_hold와 start_release 사이에서 부른다 */
static void before_game(Image *game, LoaderStatus status, LANGID windows) {
    if (status == LOADER_OK && !lang_is_chosen()) ui_first();     /* 게임이 시작되기 전이라 첫 화면부터 고른 언어다 */
    /* 여기까지 오는 것은 알아본 게임이나 diavo*뿐이다. 안내창보다 앞이어야 번역하지 않는 버전에서도 다른 버전을 고를 수 있다 */
    if (status != LOADER_NO_TRANSLATION && shelf_run()) { start_release(); ExitProcess(0); }
    if (status == LOADER_OK) settle_saves(game, lang_first(windows));      /* 이 버전으로 하기로 정한 뒤, 게임이 세이브를 읽기 전 */
    if (status != LOADER_OK) {
        start_release();            /* 안내창이 떠 있는 동안 하나 더 켠 것이 10초를 기다리지 않게 */
        if (status != LOADER_UNKNOWN_EXE || !folder_shelved())    /* versions의 다른 버전은 버전 창에 이미 日本語라고 나와 있다 */
            MessageBoxW(NULL, notice_text(status, windows), notice_title(windows), MB_ICONINFORMATION | MB_SETFOREGROUND);
        return;
    }
    hooks_start();
    winapi_install(game);
    if (!naming_install(game)) log_line("naming screen not found: names can only be chosen from the letter grid");
    if (!menu_install(game)) log_line("language rows not found: use F9");
    if (!glyph_install(game)) log_line("kept letters not found: letters already drawn keep their font until the game is started again");
    if (!pictures_install(game)) log_line("drawing functions not found: texts in pictures stay Japanese");
    lang_use(lang_first(windows));
    ui_start();
    update_start();
}
static void loader_init(void) {
    static const char *const RESULT[] = {"ready", "this diavo.exe is already translated: nothing changed", "this diavo.exe is not supported: nothing changed", "no translation files: nothing changed"};
    Image game; LANGID windows = GetUserDefaultUILanguage();
    relaunch_wait();                  /* 게임은 한 화면에 하나만 뜬다. 다시 켜졌으면 앞의 것이 끝나야 한다. 기록 파일도 그때 열린다 */
    folder_find(self);
    log_open(folder_lang(L"log.txt"));
    log_line("Diavolo language loader " VERSION);
    /* 다른 번역 로더(diavo_locale.dll)가 이미 이 게임을 번역한다. 팬 모음집의 게임 가운데 그것을 가져오는 것이 있다.
       그런 폴더를 versions\에 넣으면 버전 고르기가 우리 winmm.dll을 거기에 복사해, 두 로더가 같은 게임을 바꾸게 된다 */
    if (GetModuleHandleW(L"diavo_locale.dll")) { log_line("another translation (diavo_locale.dll) is in use: nothing changed"); return; }
    settings_open(folder_lang(L"settings.ini"));
    if (!install_clean(folder_home(L""))) log_line("update: an unfinished update could not be undone yet");     /* 번역을 읽기 전에 끊긴 업데이트를 되돌린다 */
    if (folder_shelved()) install_forget_old(folder_here(L""));     /* 그 버전에서 업데이트하고 남은 옛 로더 */
    if (!image_open(&game, GetModuleHandleW(NULL))) { log_line("not the game: nothing changed"); return; }
    log_line("game: built %08x, code %u bytes; windows: language %04x, code page %u", game.built, game.text_size, windows, GetACP());
    LoaderStatus status = check(&game);
    log_line("%s", RESULT[status]);
    if (status != LOADER_OK && status != LOADER_OLD_KOREAN_PATCH && !named_like_the_game()) return;      /* 게임이 아니다: 함수를 바꾸지도 알리지도 않는다 */
    if (!hooks_install(&game)) { log_line("not the game: nothing changed"); return; }
    start_hold(folder_home(L""));     /* 처음 켤 때의 창이 떠 있으면 그것을 앞으로 가져오고 여기서 끝난다. 설정은 그 뒤에 읽는다 */
    before_game(&game, status, windows);
    start_release();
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
