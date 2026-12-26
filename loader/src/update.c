#include "update.h"
#include "crypt.h"
#include "dialog.h"
#include "file.h"
#include "folder.h"
#include "install.h"
#include "lang.h"
#include "log.h"
#include "menu.h"
#include "net.h"
#include "panel.h"
#include "relaunch.h"
#include "settings.h"
#include "textfile.h"
#include <shellapi.h>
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

/* ---- 받기: 작업 스레드 하나가 하나를 받는다 ---- */
typedef struct {
    wchar_t path[160]; size_t cap, size;
    unsigned char *data;
    NetProgress progress;
    volatile LONG done, users;              /* users: 스레드와 게임 쪽. 늦게 놓는 쪽이 치운다 */
} Job;

static void let_go(Job *j) { if (!InterlockedDecrement(&j->users)) { free(j->data); free(j); } }
static DWORD WINAPI fetch(void *arg) {
    Job *j = arg;
    j->data = net_get(&update_source, j->path, j->cap, &j->size, &j->progress);
    InterlockedExchange(&j->done, 1); let_go(j);
    return 0;
}
static Job *start(const wchar_t *path, size_t cap) {
    Job *j = calloc(1, sizeof *j); HANDLE thread;
    if (!j) return NULL;
    wcsncpy(j->path, path, 159); j->cap = cap; j->users = 2;
    if (!(thread = CreateThread(NULL, 0, fetch, j, 0, NULL))) { free(j); return NULL; }
    CloseHandle(thread);
    return j;
}
static int finished(Job *j) { return InterlockedCompareExchange(&j->done, 0, 0) != 0; }
static void give_up(Job *j) { InterlockedExchange(&j->progress.cancel, 1); let_go(j); }    /* 기다리지 않는다. 스레드가 끝나며 치운다 */
static Job *ask_server(void) { return start(L"latest/download/update.txt", 64 << 10); }

/* ---- 창 ---- */
static Job *automatic;              /* 저절로 하는 확인. 하지 않았거나 답을 이미 읽었으면 NULL */
static News found;                  /* 저절로 확인해서 알게 된 새 판. 타이틀에서 물을 때까지 둔다 */
static int has_found, asked, installed, kept, on_title;   /* asked: 이번에 이미 물었다. on_title: 지난번 화면이 타이틀이었다 */

static const wchar_t *say(int label) { return lang_label(lang_current(), label); }
static void today(wchar_t out[16]) { SYSTEMTIME t; GetLocalTime(&t); swprintf(out, 16, L"%04d%02d%02d", t.wYear, t.wMonth, t.wDay); }
static void answered(void) { wchar_t day[16]; today(day); update_answered(day); }

static void open_page(void) {
    if (!update_source.secure) { log_line("update: a test does not open the page http://%ls:%d%lslatest", update_source.host, update_source.port, update_source.path); return; }
    wchar_t url[256]; swprintf(url, 256, L"https://%ls%lslatest", update_source.host, update_source.path);
    ShellExecuteW(NULL, L"open", url, NULL, NULL, SW_SHOWNORMAL);
}
/* 알리고 끝나는 창. page면 GitHub 페이지를 여는 줄을 더 둔다 */
static void inform(HWND window, int label, const wchar_t *body, int page) {
    DialogRow rows[2] = {{say(LABEL_OK), NULL}, {say(LABEL_UPDATE_PAGE), NULL}};
    Dialog d = {.title = say(label), .body = body, .rows = rows, .count = page ? 2 : 1};
    if (dialog_run(window, &d) == 1) open_page();
}
static void report(HWND window, UpdateResult r) {
    static const int LABEL[] = {[UPDATE_LATEST] = LABEL_UPDATE_LATEST, [UPDATE_NO_LINE] = LABEL_UPDATE_NO_LINE, [UPDATE_BAD] = LABEL_UPDATE_BAD,
        [UPDATE_BY_HAND] = LABEL_UPDATE_BY_HAND, [UPDATE_BLOCKED] = LABEL_UPDATE_BLOCKED};
    /* 믿을 수 없는 답을 받았으면 그 페이지로 보내지 않는다 */
    inform(window, LABEL[r], NULL, r == UPDATE_NO_LINE || r == UPDATE_BY_HAND || r == UPDATE_BLOCKED);
}
static void note(UpdateResult r, const News *news) {
    static const char *const WHAT[] = {"", "up to date", "no connection", "the answer or the file is not valid", "this update has to be installed by hand",
        "the files could not be replaced", ""};
    if (r == UPDATE_NEWER) log_line("update: %ls is available", news->version);
    else if (r != UPDATE_DONE) log_line("update: %s", WHAT[r]);
}

static Job *watched; static unsigned watched_size;
static const wchar_t *watch(int *answer) {
    static wchar_t percent[16];
    if (finished(watched)) { *answer = -2; return NULL; }
    if (!watched_size) return NULL;
    swprintf(percent, 16, L"%d%%", (int)(InterlockedCompareExchange(&watched->progress.got, 0, 0) * 100LL / watched_size));
    return percent;
}
/* 다 받을 때까지의 창. 다 받았으면 1, 플레이어가 그만두었으면 0. size를 알면 몇 %인지 보인다 */
static int wait_for(HWND window, Job *job, int label, unsigned size) {
    if (finished(job)) return 1;
    DialogRow cancel = {say(LABEL_CANCEL), NULL};
    Dialog d = {.title = say(label), .small = size ? L"0%" : NULL, .rows = &cancel, .count = 1, .tick = watch};
    watched = job; watched_size = size;
    return dialog_run(window, &d) == -2;
}

static void restart(HWND window) {
    wchar_t exe[1024]; DWORD n = GetModuleFileNameW(NULL, exe, 1024);
    if (n && n < 1024 && relaunch(exe)) PostMessageW(window, WM_CLOSE, 0, 0);      /* 플레이어가 닫는 것과 같이 끝낸다 */
    else inform(window, LABEL_UPDATE_DONE, say(LABEL_UPDATE_NEXT), 0);
}
/* 다 바꾼 뒤의 창. 타이틀이 아니면 저장하지 않은 것이 있을 수 있어 게임을 닫지 않는다 */
static void show_done(HWND window, int title) {
    wchar_t body[256];
    swprintf(body, 256, L"%ls%ls%ls", title ? L"" : say(LABEL_UPDATE_NEXT), !title && kept ? L"\n" : L"", kept ? say(LABEL_UPDATE_MINE) : L"");
    DialogRow rows[2] = {{say(title ? LABEL_UPDATE_RESTART : LABEL_OK), NULL}, {say(LABEL_LATER), NULL}};
    Dialog d = {.title = say(LABEL_UPDATE_DONE), .body = body[0] ? body : NULL, .rows = rows, .count = title ? 2 : 1};
    if (dialog_run(window, &d) == 0 && title) restart(window);
}
static void install(HWND window, const News *news, int title) {
    wchar_t path[160]; swprintf(path, 160, L"download/%ls/%hs", news->version, news->file);
    Job *job = start(path, news->size);
    if (!job) { report(window, UPDATE_NO_LINE); return; }
    if (!wait_for(window, job, LABEL_UPDATE_GETTING, news->size)) { give_up(job); log_line("update: cancelled"); return; }
    UpdateResult r = job->data ? update_apply(news, job->data, job->size, &kept) : UPDATE_NO_LINE;
    let_go(job);
    note(r, news);
    if (r != UPDATE_DONE) { report(window, r); return; }
    installed = 1; log_line("update: installed, %d edited file(s) kept", kept);
    show_done(window, title);
}
static void offer(HWND window, const News *news, int title) {
    wchar_t now[24], small[80], body[400]; int n = 0;
    update_installed(folder_home(L""), now);
    swprintf(small, 80, L"%ls%ls%ls   %.1fMB", now, now[0] ? L" → " : L"", news->version, news->size / 1048576.0);
    body[0] = 0;
    for (int i = 0; i < news->note_count; i++) n += swprintf(body + n, 400 - n, L"%ls· %ls", i ? L"\n" : L"", news->notes[i]);
    DialogRow rows[3] = {{say(LABEL_UPDATE_DO), NULL}, {say(LABEL_LATER), NULL}, {say(LABEL_UPDATE_PAGE), NULL}};
    Dialog d = {.title = say(LABEL_UPDATE_FOUND), .small = small, .body = n ? body : NULL, .foot = say(LABEL_UPDATE_SAFE), .rows = rows, .count = 3};
    asked = 1; answered();
    int row = dialog_run(window, &d);
    if (row == 0) install(window, news, title);
    else if (row == 2) open_page();
}
/* 받아 온 답을 읽는다 */
static UpdateResult read_answer(Job *job, News *news) {
    wchar_t now[24]; update_installed(folder_home(L""), now);
    UpdateResult r = update_judge(job->data, job->size, update_source.key, lang_code(lang_current()), now, news);
    note(r, news);
    return r;
}

void update_start(void) {
    wchar_t day[16]; today(day);
    if (update_due(day)) automatic = ask_server();
}
void update_idle(HWND window) {
    on_title = menu_on_title();
    if (automatic && finished(automatic)) {                   /* 저절로 한 것의 잘못은 기록에만 남긴다 */
        UpdateResult r = read_answer(automatic, &found);
        if (r == UPDATE_LATEST) answered();
        has_found = r == UPDATE_NEWER;
        let_go(automatic); automatic = NULL;
    }
    if (!has_found || asked || installed || !on_title || !window || !update_checks()) return;
    has_found = 0;
    panel_wait_for_release();                                  /* 타이틀에서 누르던 키가 창으로 이어지지 않게 */
    offer(window, &found, 1);
}
void update_ask(HWND window) {
    if (installed) { show_done(window, on_title); return; }
    Job *job = automatic ? automatic : ask_server();           /* 저절로 하는 중이면 그것을 기다린다 */
    if (!job) { report(window, UPDATE_NO_LINE); return; }
    if (!wait_for(window, job, LABEL_UPDATE_ASKING, 0)) {
        if (job != automatic) give_up(job);
        return;
    }
    News news; UpdateResult r = read_answer(job, &news);
    if (job == automatic) automatic = NULL;
    let_go(job); has_found = 0;
    if (r == UPDATE_NEWER) offer(window, &news, on_title);
    else { if (r == UPDATE_LATEST) answered(); report(window, r); }
}
