/* install.c의 시험. 임시 폴더에서 한다. 디스크의 실패와 정전은 Windows의 파일 함수를 가로채 만든다
   (실행 파일 이름에 install이 들어가면 Windows가 설치 프로그램으로 여겨 관리자 권한을 묻는다) */
#include "test.h"
#include "file.h"
#include "crypt.h"
#include "install.h"
#include "news.h"
#include "MinHook.h"
#include <sddl.h>
#include <stdlib.h>

/* ---- 가로채기: armed일 때 디스크를 바꾸는 부름을 센다 ---- */
static int armed, calls, fail_at, fail_rest, no_links;
static int lax;                                               /* 디스크까지 내려보내라고 하지 않은 옮기기 */
static const char *watched; static int gaps;                  /* 한 순간도 비면 안 되는 파일과, 빈 것이 보인 횟수 */
static int vanish, blind, hurry; static ULONGLONG skipped;    /* 잠그기 직전에 폴더가 사라진다, new를 읽지 못한다, 기다리는 시계를 빨리 돌린다 */
static int busy;                                              /* 덮어 옮기기가 이만큼 거절된다(백신이 잠깐 잡은 것) */
static int there(const char *name);
static wchar_t *at(const char *name);
static void watch(void) { if (watched && !there(watched)) { gaps++; DWORD a = GetFileAttributesW(at(watched)); printf("    gap: error %lu again %lx %ls\n", GetLastError(), a, at(watched)); } }
static int recording; static void record(void);               /* recording이면 디스크가 바뀔 때마다 그 모습을 베껴 둔다 */
/* 파일 함수가 한 일을 살핀 뒤에도 실패한 까닭은 그대로 남긴다 */
static BOOL after(BOOL done) { DWORD why = GetLastError(); watch(); if (done) record(); SetLastError(why); return done; }
static int stop(void) {                                       /* 이번 부름을 실패시켜야 하면 1 */
    if (!armed) return 0;
    calls++;
    if (!fail_at || (calls != fail_at && !(fail_rest && calls > fail_at))) return 0;
    SetLastError(ERROR_DISK_FULL);
    return 1;
}
#define HOOK(name, params, args) static BOOL (WINAPI *real_##name) params; \
    static BOOL WINAPI my_##name params { if (stop()) return FALSE; return after(real_##name args); }
static int flushes, last_flush, first_swap;                   /* 새 파일이 디스크에 닿기 전에 바꾸기 시작하지 않는지 */
/* 정말로 전원을 끄지는 않으므로 디스크까지 내려보내기를 기다리지 않는다. 시험이 30초 안에 끝나야 한다 */
static BOOL (WINAPI *real_MoveFileExW)(LPCWSTR, LPCWSTR, DWORD);
static const wchar_t *stuck; static HANDLE grabbed;          /* 이 이름의 파일이 놓이자마자 누가 잡는다(백신 같은 것) */
static BOOL WINAPI my_MoveFileExW(LPCWSTR a, LPCWSTR b, DWORD f) {
    if (!(f & MOVEFILE_WRITE_THROUGH)) lax++;
    if (stop()) return FALSE;
    if (!first_swap) first_swap = calls;
    if (busy && f & MOVEFILE_REPLACE_EXISTING) { busy--; SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    BOOL moved = real_MoveFileExW(a, b, f & ~MOVEFILE_WRITE_THROUGH); DWORD why = GetLastError();
    if (moved && stuck && !grabbed && wcsstr(b, stuck) && !wcsstr(b, L"\\update\\")) grabbed = CreateFileW(b, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    SetLastError(why);
    return after(moved);
}
static BOOL (WINAPI *real_FlushFileBuffers)(HANDLE);
static BOOL WINAPI my_FlushFileBuffers(HANDLE f) {
    if (stop()) return FALSE;
    if (armed) { flushes++; last_flush = calls; }
    return TRUE;
}
HOOK(DeleteFileW, (LPCWSTR a), (a))
HOOK(RemoveDirectoryW, (LPCWSTR a), (a))
HOOK(CreateDirectoryW, (LPCWSTR a, LPSECURITY_ATTRIBUTES s), (a, s))
static BOOL (WINAPI *real_WriteFile)(HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED);
static BOOL WINAPI my_WriteFile(HANDLE f, LPCVOID d, DWORD n, LPDWORD w, LPOVERLAPPED o) { if (stop()) return FALSE; return real_WriteFile(f, d, n, w, o); }
static BOOL (WINAPI *real_CreateHardLinkW)(LPCWSTR, LPCWSTR, LPSECURITY_ATTRIBUTES);
static BOOL WINAPI my_CreateHardLinkW(LPCWSTR a, LPCWSTR b, LPSECURITY_ATTRIBUTES s) {
    if (no_links) { SetLastError(ERROR_INVALID_FUNCTION); return FALSE; }       /* FAT처럼 하드 링크가 없는 디스크 */
    if (stop()) return FALSE;
    if (!first_swap) first_swap = calls;
    return after(real_CreateHardLinkW(a, b, s));
}
static HANDLE (WINAPI *real_CreateFileW)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static HANDLE WINAPI my_CreateFileW(LPCWSTR a, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES s, DWORD how, DWORD flags, HANDLE like) {
    if (access & GENERIC_WRITE && stop()) return INVALID_HANDLE_VALUE;
    if (access & GENERIC_WRITE) record();                     /* 앞의 파일을 다 쓴 모습 */
    if (vanish && access & GENERIC_WRITE && wcsstr(a, L"\\update\\lock")) {     /* 치우는 쪽이 그 사이에 폴더를 지웠다 */
        wchar_t dir[600]; wcscpy(dir, a); *wcsrchr(dir, L'\\') = 0; vanish = !real_RemoveDirectoryW(dir);
    }
    return real_CreateFileW(a, access, share, s, how, flags, like);
}
static HANDLE (WINAPI *real_FindFirstFileW)(LPCWSTR, LPWIN32_FIND_DATAW);
static HANDLE WINAPI my_FindFirstFileW(LPCWSTR a, LPWIN32_FIND_DATAW f) {
    if (blind && (blind == 1 ? wcsstr(a, L"\\new\\") : wcsstr(a, L"\\update\\*"))) { SetLastError(ERROR_ACCESS_DENIED); return INVALID_HANDLE_VALUE; }
    return real_FindFirstFileW(a, f);
}
static ULONGLONG (WINAPI *real_GetTickCount64)(void);
static ULONGLONG WINAPI my_GetTickCount64(void) { return real_GetTickCount64() + skipped; }
static void (WINAPI *real_Sleep)(DWORD);
static void WINAPI my_Sleep(DWORD ms) { if (hurry) skipped += ms; else real_Sleep(ms); }
#define ON(name) (MH_CreateHookApi(L"kernel32", #name, (void *)my_##name, (void **)&real_##name) == MH_OK)
static int hook(void) {
    return MH_Initialize() == MH_OK && ON(MoveFileExW) && ON(DeleteFileW) && ON(RemoveDirectoryW) && ON(CreateDirectoryW)
        && ON(WriteFile) && ON(FlushFileBuffers) && ON(CreateHardLinkW) && ON(CreateFileW)
        && ON(FindFirstFileW) && ON(GetTickCount64) && ON(Sleep) && MH_EnableHook(MH_ALL_HOOKS) == MH_OK;
}
static void arm(int at, int rest) { calls = flushes = last_flush = first_swap = 0; fail_at = at; fail_rest = rest; armed = 1; }
static int disarm(void) { armed = 0; int reached = fail_at && calls >= fail_at; fail_at = fail_rest = 0; return reached; }

/* ---- 폴더와 파일 ---- */
static wchar_t home[MAX_PATH];
static wchar_t *at(const char *name) {
    static wchar_t out[4][600]; static int turn; wchar_t *p = out[turn = (turn + 1) % 4];
    swprintf(p, 600, L"%ls%hs", home, name);
    for (wchar_t *c = p; *c; c++) if (*c == L'/') *c = L'\\';
    return p;
}
static void put_bytes(const char *name, const void *data, size_t size) {
    HANDLE f = CreateFileW(at(name), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); DWORD done;
    CHECK(f != INVALID_HANDLE_VALUE); CHECK(WriteFile(f, data, (DWORD)size, &done, NULL)); CloseHandle(f);
}
static void put_text(const char *name, const char *t) { put_bytes(name, t, strlen(t)); }
static const char *body(const char *name) {                   /* 파일의 내용. 없으면 "<none>" */
    static char out[4][4096]; static int turn; char *p = out[turn = (turn + 1) % 4]; size_t size;
    char *data = file_read(at(name), &size);
    if (!data) return strcpy(p, "<none>");
    if (size > 4095) size = 4095;
    memcpy(p, data, size); p[size] = 0; free(data);
    return p;
}
static int there(const char *name) { return GetFileAttributesW(at(name)) != INVALID_FILE_ATTRIBUTES; }
static void folder(const char *name) { CreateDirectoryW(at(name), NULL); }
static void new_folder(wchar_t out[MAX_PATH]) {
    static int made; wchar_t temp[MAX_PATH]; GetTempPathW(MAX_PATH, temp);
    do swprintf(out, MAX_PATH, L"%lsdiavo-install-%lu-%d\\", temp, GetCurrentProcessId(), ++made);          /* 지난번에 남은 것은 건너뛴다 */
    while (!CreateDirectoryW(out, NULL) && GetLastError() == ERROR_ALREADY_EXISTS);
}
static void fresh_folder(void) { new_folder(home); }
static void wipe(const wchar_t *dir) {
    wchar_t path[600]; WIN32_FIND_DATAW f; swprintf(path, 600, L"%ls*", dir);
    HANDLE h = FindFirstFileW(path, &f);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..")) continue;
            int deeper = f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY;
            swprintf(path, 600, L"%ls%ls%ls", dir, f.cFileName, deeper ? L"\\" : L"");
            if (deeper) wipe(path); else { SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL); DeleteFileW(path); }
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    RemoveDirectoryW(dir);
}
/* 폴더 안의 모든 것을 글 하나로. 견주어서 「그대로다」를 확인한다. leftovers가 0이면 update 폴더는 빼고 본다 */
static void walk(char *out, size_t *n, const char *under, int leftovers) {
    WIN32_FIND_DATAW f; char pattern[300]; snprintf(pattern, sizeof pattern, "%s*", under);
    HANDLE h = FindFirstFileW(at(pattern), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        char name[300]; snprintf(name, sizeof name, "%s%ls", under, f.cFileName);
        if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..") || (!leftovers && !strcmp(name, "diavo_lang/update"))) continue;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { *n += snprintf(out + *n, 8192 - *n, "%s/\n", name); strcat(name, "/"); walk(out, n, name, leftovers); }
        else *n += snprintf(out + *n, 8192 - *n, "%s=%s\n", name, body(name));
    } while (FindNextFileW(h, &f));
    FindClose(h);
}
static const char *tree(int leftovers) {
    static char out[4][8192]; static int turn; char *p = out[turn = (turn + 1) % 4]; size_t n = 0;
    p[0] = 0; walk(p, &n, "", leftovers);
    return p;
}

static void copy_tree(const wchar_t *from, const wchar_t *to) {
    wchar_t a[600], b[600]; WIN32_FIND_DATAW f; swprintf(a, 600, L"%ls*", from);
    HANDLE h = FindFirstFileW(a, &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..") || !wcscmp(f.cFileName, L"lock")) continue;    /* 잠금 파일은 프로세스가 죽으면 사라진다 */
        int deeper = f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY;
        swprintf(a, 600, L"%ls%ls%ls", from, f.cFileName, deeper ? L"\\" : L""); swprintf(b, 600, L"%ls%ls%ls", to, f.cFileName, deeper ? L"\\" : L"");
        if (deeper) { CreateDirectoryW(b, NULL); copy_tree(a, b); } else CHECK(CopyFileW(a, b, TRUE));
    } while (FindNextFileW(h, &f));
    FindClose(h);
}

/* ---- 압축 파일 만들기 (압축하지 않는 항목) ---- */
typedef struct { const char *name, *body; } Item;
static unsigned char zip[16384]; static size_t zip_size;
static void put_number(unsigned v, int n) { while (n--) { zip[zip_size++] = (unsigned char)v; v >>= 8; } }
static void put_raw(const char *t, size_t n) { memcpy(zip + zip_size, t, n); zip_size += n; }
static unsigned crc32(const char *p, size_t n) {
    unsigned crc = ~0u;
    while (n--) { crc ^= (unsigned char)*p++; for (int k = 0; k < 8; k++) crc = crc >> 1 ^ (0xEDB88320 & (0u - (crc & 1))); }
    return ~crc;
}
static void pack(const Item *items, int count) {
    size_t where[80];
    zip_size = 0;
    for (int i = 0; i < count; i++) {
        size_t n = strlen(items[i].body), name = strlen(items[i].name); where[i] = zip_size;
        put_number(0x04034b50, 4); put_number(20, 2); put_number(0, 2); put_number(0, 2); put_number(0, 4);
        put_number(crc32(items[i].body, n), 4); put_number((unsigned)n, 4); put_number((unsigned)n, 4); put_number((unsigned)name, 2); put_number(0, 2);
        put_raw(items[i].name, name); put_raw(items[i].body, n);
    }
    size_t list = zip_size;
    for (int i = 0; i < count; i++) {
        size_t n = strlen(items[i].body), name = strlen(items[i].name);
        put_number(0x02014b50, 4); put_number(20, 2); put_number(20, 2); put_number(0, 2); put_number(0, 2); put_number(0, 4);
        put_number(crc32(items[i].body, n), 4); put_number((unsigned)n, 4); put_number((unsigned)n, 4); put_number((unsigned)name, 2);
        put_number(0, 2); put_number(0, 2); put_number(0, 2); put_number(0, 2); put_number(0, 4); put_number((unsigned)where[i], 4);
        put_raw(items[i].name, name);
    }
    size_t length = zip_size - list;
    put_number(0x06054b50, 4); put_number(0, 4); put_number(count, 2); put_number(count, 2); put_number((unsigned)length, 4); put_number((unsigned)list, 4); put_number(0, 2);
}
static void listing(char *out, const char *version, const Item *items, int count) {
    out += sprintf(out, "version: %s\n", version);
    for (int i = 0; i < count; i++) {
        unsigned char sum[32]; CHECK(crypt_sha256(items[i].body, strlen(items[i].body), sum));
        for (int k = 0; k < 32; k++) out += sprintf(out, "%02x", sum[k]);
        out += sprintf(out, "  %s\n", items[i].name);
    }
}

/* ---- 깔려 있는 것(2026.12.4)과 새 것(2026.12.5) ---- */
static const Item OLD[] = {{"winmm.dll", "old dll"}, {"diavo_lang/ko.txt", "ko old"}, {"diavo_lang/en.txt", "en same"}, {"diavo_lang/old.ttf", "old font"}};
static const Item NEW[] = {{"winmm.dll", "new dll"}, {"diavo_lang/ko.txt", "ko new"}, {"diavo_lang/en.txt", "en same"}, {"diavo_lang/new.ttf", "new font"}};
static const Item PLAYER[] = {{"diavo.exe", "game"}, {"01.dat", "save one"}, {"diavo_lang/settings.ini", "lang=ko"}, {"diavo_lang/log.txt", "log"},
    {"diavo_lang/my-ko.txt", "my words"}, {"diavo_lang/note.txt", "who knows"}};
static const Item NEWER[] = {{"winmm.dll", "newer dll"}, {"diavo_lang/ko.txt", "ko newer"}, {"diavo_lang/en.txt", "en newer"}, {"diavo_lang/newer.ttf", "newer font"}};
static char old_list[1024], new_list[1024], newer_list[1024];
#define EDITED "ko old, edited by the player"
#define COPY "diavo_lang/mine/ko (2026.12.4).txt"

static void lay_out(void) {                                  /* home에 옛 판과 플레이어의 것을 놓는다 */
    folder("diavo_lang");
    for (int i = 0; i < 4; i++) put_text(OLD[i].name, OLD[i].body);
    for (int i = 0; i < 6; i++) put_text(PLAYER[i].name, PLAYER[i].body);
    put_text("diavo_lang/version.txt", old_list);
}
static void fresh_home(void) { fresh_folder(); lay_out(); }
static void done(void) { wipe(home); }
static void pack_new(void) {
    Item items[5]; memcpy(items, NEW, sizeof NEW); items[4] = (Item){"diavo_lang/version.txt", new_list};
    pack(items, 5);
}
static InstallStatus update(int *mine) { pack_new(); return install_zip(home, zip, zip_size, mine); }
/* 새 것을 손으로 놓은 모습. edited면 고친 ko.txt의 사본도 있다 */
static void want_new(char *out, int edited) {
    fresh_home();
    for (int i = 0; i < 4; i++) put_text(NEW[i].name, NEW[i].body);
    DeleteFileW(at("diavo_lang/old.ttf")); put_text("diavo_lang/version.txt", new_list);
    if (edited) { folder("diavo_lang/mine"); put_text(COPY, EDITED); }
    strcpy(out, tree(1)); done();
}

static void check_sound(int step);
static void check_finishes(int step);
static HANDLE grab(const char *name);
static int kept_somewhere(const char *text);
static void leftover(const char *run, int cut, const char *name, const char *old);
static void make_dlls(void);
static void dll_home(int with_old);
static int copy_dll(void);
static int holds(const char *name, const char *want, size_t size);
static char dll[2][200]; static size_t dll_size;             /* 옛 로더와 새 로더 */

static void names_it_accepts(void) {
    static const char *const good[] = {"winmm.dll", "diavo_lang/ko.txt", "diavo_lang/version.txt", "diavo_lang/GmarketSansTTFMedium.ttf",
        "diavo_lang/LICENSE-MinHook.txt", "diavo_lang/a.b.c", "diavo_lang/console.txt", "diavo_lang/com10", "diavo_lang/my.txt", "diavo_lang/settings.ini.bak"};
    static const char *const bad[] = {"", "WINMM.DLL", "winmm.dll/x", "/winmm.dll", "diavo.exe", "data.dat", "01.dat", "C:x", "diavo_lang", "diavo_lang/",
        "diavo_lang//x", "diavo_lang/../x", "diavo_lang\\x", "diavo_lang/a/b", "diavo_lang/a\\b", "diavo_lang/a:b", "diavo_lang/a b", "diavo_lang/x.",
        "diavo_lang/.x", "diavo_lang/..", "DIAVO_LANG/settings.INI", "Diavo_Lang/ko.txt", "diavo_lang/settings.ini", "diavo_lang/Settings.INI",
        "diavo_lang/log.txt", "diavo_lang/LOG.TXT", "diavo_lang/versions.ini", "diavo_lang/nul.txt", "diavo_lang/CON", "diavo_lang/prn.x.y",
        "diavo_lang/aux.txt", "diavo_lang/com1", "diavo_lang/LPT9.txt", "diavo_lang/com0.txt", "diavo_lang/my-ko.txt", "diavo_lang/MY-en.TXT",
        "diavo_lang/mine", "diavo_lang/update", "diavo_lang/Saves", "diavo_lang/\xed\x95\x9c.txt"};
    for (int i = 0; i < (int)(sizeof good / sizeof *good); i++) if (!install_name_ok(good[i])) CHECK_STR(good[i], "accepted");
    for (int i = 0; i < (int)(sizeof bad / sizeof *bad); i++) if (install_name_ok(bad[i])) CHECK_STR(bad[i], "refused");
    CHECK(install_name_ok("winmm.dll"));
}

static FILETIME written(const char *name) { WIN32_FILE_ATTRIBUTE_DATA d = {0}; GetFileAttributesExW(at(name), GetFileExInfoStandard, &d); return d.ftLastWriteTime; }
static void backdate(const char *name) {
    HANDLE f = CreateFileW(at(name), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); FILETIME old = {0, 0x01c00000};
    CHECK(SetFileTime(f, NULL, NULL, &old)); CloseHandle(f);
}
static int same_time(const char *name) { FILETIME t = written(name); return t.dwHighDateTime == 0x01c00000 && !t.dwLowDateTime; }

static void an_ordinary_update(void) {
    static char want[8192]; int mine = 9;
    want_new(want, 0);
    fresh_home(); backdate("diavo_lang/en.txt"); backdate("01.dat"); backdate("diavo_lang/settings.ini");
    CHECK_INT(update(&mine), INSTALL_OK); CHECK_INT(mine, 0);
    CHECK_STR(tree(1), want);                                            /* 세이브와 설정, 남의 파일은 그대로이고 update와 mine은 남지 않는다 */
    CHECK(same_time("diavo_lang/en.txt")); CHECK(same_time("01.dat")); CHECK(same_time("diavo_lang/settings.ini"));
    static const char *const all[] = {"winmm.dll", "diavo_lang/ko.txt", "diavo_lang/new.ttf", "diavo_lang/version.txt"};
    for (int i = 0; i < 4; i++) backdate(all[i]);
    CHECK_INT(update(&mine), INSTALL_OK); CHECK_INT(mine, 0); CHECK_STR(tree(1), want);
    for (int i = 0; i < 4; i++) CHECK(same_time(all[i]));                /* 같은 것은 다시 쓰지 않는다 */
    done();
}

static void flushes_every_new_file_before_it_swaps(void) {
    int mine;
    fresh_home(); put_text("diavo_lang/ko.txt", EDITED); pack_new();
    arm(0, 0); CHECK_INT(install_zip(home, zip, zip_size, &mine), INSTALL_OK); disarm();
    CHECK_INT(flushes, 6);                                               /* 고친 파일의 사본, 새 파일 넷, 새로 놓는 것의 목록 */
    CHECK(first_swap && last_flush < first_swap);
    done();
}

static void installs_into_an_empty_folder(void) {
    int mine; fresh_folder();
    CHECK_INT(update(&mine), INSTALL_OK); CHECK_INT(mine, 0);
    CHECK_STR(body("winmm.dll"), "new dll"); CHECK_STR(body("diavo_lang/ko.txt"), "ko new"); CHECK(!there("diavo_lang/update"));
    done();
    wchar_t slashed[MAX_PATH]; fresh_folder(); wcscpy(slashed, home);    /* 경로를 '/'로 적어 켠 게임에도 깔린다 */
    for (wchar_t *c = slashed; *c; c++) if (*c == L'\\') *c = L'/';
    pack_new(); CHECK_INT(install_zip(slashed, zip, zip_size, &mine), INSTALL_OK); CHECK_STR(body("winmm.dll"), "new dll");
    done();
}

static void keeps_what_the_player_edited(void) {
    int mine;
    fresh_home(); put_text("diavo_lang/ko.txt", EDITED); put_text("winmm.dll", "somebody patched it");
    CHECK_INT(update(&mine), INSTALL_OK); CHECK_INT(mine, 1);             /* winmm.dll은 세지 않는다 */
    CHECK_STR(body(COPY), EDITED); CHECK_STR(body("diavo_lang/ko.txt"), "ko new"); CHECK_STR(body("winmm.dll"), "new dll");
    CHECK(!there("diavo_lang/mine/winmm (2026.12.4).dll"));
    /* 이름이 이미 있으면 번호를 붙이고 있던 것은 그대로 둔다 */
    put_text("diavo_lang/version.txt", old_list); put_text("diavo_lang/ko.txt", "edited again");
    CHECK_INT(update(&mine), INSTALL_OK); CHECK_INT(mine, 1);
    CHECK_STR(body(COPY), EDITED); CHECK_STR(body("diavo_lang/mine/ko (2026.12.4) 2.txt"), "edited again");
    put_text("diavo_lang/version.txt", old_list); put_text("diavo_lang/ko.txt", "and again"); folder("diavo_lang/mine/ko (2026.12.4) 3.txt");
    CHECK_INT(update(&mine), INSTALL_OK); CHECK_STR(body("diavo_lang/mine/ko (2026.12.4) 4.txt"), "and again");
    done();
}

static void leaves_an_edited_file_that_is_gone_from_the_package(void) {
    int mine;
    fresh_home(); put_text("diavo_lang/old.ttf", "my own font");
    CHECK_INT(update(&mine), INSTALL_OK); CHECK_INT(mine, 0);
    CHECK_STR(body("diavo_lang/old.ttf"), "my own font"); CHECK(!there("diavo_lang/mine"));
    done();
}

static void without_a_good_list_every_difference_counts(void) {
    static const char *const lists[] = {NULL, "", "version: x\n", "garbage"};
    for (int i = 0; i < 4; i++) {
        int mine;
        fresh_home();
        if (lists[i]) put_text("diavo_lang/version.txt", lists[i]); else DeleteFileW(at("diavo_lang/version.txt"));
        CHECK_INT(update(&mine), INSTALL_OK); CHECK_INT(mine, 1);           /* ko.txt. version.txt는 고친 파일로 치지 않는다 */
        CHECK_STR(body("diavo_lang/mine/ko (old).txt"), "ko old"); CHECK_STR(body("diavo_lang/old.ttf"), "old font");
        done();
    }
}

static void never_removes_what_the_list_should_not_name(void) {
    int mine; static char list[2048]; Item evil[6]; memcpy(evil, OLD, sizeof OLD);
    evil[4] = (Item){"diavo_lang/settings.ini", "lang=ko"}; evil[5] = (Item){"01.dat", "save one"};
    fresh_home(); listing(list, "2026.12.4", evil, 6); put_text("diavo_lang/version.txt", list);
    CHECK_INT(update(&mine), INSTALL_OK);
    CHECK_STR(body("diavo_lang/settings.ini"), "lang=ko"); CHECK_STR(body("01.dat"), "save one"); CHECK(!there("diavo_lang/old.ttf"));
    done();
    /* 같은 이름이 두 번 적혀 있어도 한 번만 지운다 */
    memcpy(evil + 4, OLD + 3, sizeof *evil); fresh_home(); listing(list, "2026.12.4", evil, 5); put_text("diavo_lang/version.txt", list);
    CHECK_INT(update(&mine), INSTALL_OK); CHECK(!there("diavo_lang/old.ttf"));
    done();
}

static void refused(const Item *items, int count, size_t damage) {
    int mine = 9; static char before[8192];
    fresh_home(); strcpy(before, tree(1));
    pack(items, count);
    if (damage) zip[damage] ^= 1;
    CHECK_INT(install_zip(home, zip, zip_size, &mine), INSTALL_BAD); CHECK_INT(mine, 0);
    CHECK_STR(tree(1), before);
    done();
}
static void a_bad_package_changes_nothing(void) {
    Item items[8]; memcpy(items, NEW, sizeof NEW); items[4] = (Item){"diavo_lang/version.txt", new_list};
    static const char *const names[] = {"diavo_lang/../x", "diavo_lang/settings.ini", "diavo_lang/KO.TXT", "diavo_lang/ko.txt", "01.dat", "diavo_lang/a/b"};
    for (int i = 0; i < 6; i++) { items[5] = (Item){names[i], "x"}; refused(items, 6, 0); }
    refused(items + 1, 4, 0);                                            /* winmm.dll이 없다 */
    refused(items, 4, 0);                                                /* version.txt가 없다 */
    items[4].body = "version: broken"; refused(items, 5, 0); items[4].body = new_list;
    refused(items, 5, 30 + strlen("winmm.dll"));                          /* 첫 항목의 내용이 CRC와 다르다 */
    refused(items, 0, 0);
    int mine; fresh_home(); CHECK_INT(install_zip(home, (const unsigned char *)"not a zip", 9, &mine), INSTALL_BAD); done();
}

/* 읽기만 함께 하게 잡는다: 읽히지만 이름을 바꿀 수도 지울 수도 없다 */
static HANDLE grab(const char *name) { return CreateFileW(at(name), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); }

static void a_locked_file_undoes_everything(void) {
    hurry = 1;
    static const char *const held[] = {"winmm.dll", "diavo_lang/ko.txt", "diavo_lang/old.ttf", "diavo_lang/version.txt"};
    static char before[8192];
    for (int links = 0; links < 2; links++) for (int i = 0; i < 4; i++) {
        int mine = 9; no_links = !links;
        fresh_home(); put_text("diavo_lang/ko.txt", EDITED); strcpy(before, tree(1));
        HANDLE h = grab(held[i]); CHECK(h != INVALID_HANDLE_VALUE);
        CHECK_INT(update(&mine), INSTALL_CANNOT_WRITE); CHECK_INT(mine, 0);
        CHECK_STR(tree(0), before);                                      /* 앞에서 바꾼 것도 돌아오고 mine의 사본도 남지 않는다 */
        CloseHandle(h); install_clean(home);
        CHECK_STR(tree(1), before);
        done(); no_links = 0;
    }
    hurry = 0;
}

/* 새 파일을 놓자마자 백신 같은 것이 잡으면 되돌리지 못한다. 옛 파일을 버리지 않고 남겨 두었다가 풀리면 마저 되돌린다 */
static void finishes_a_restore_it_could_not(void) {
    static const wchar_t *const names[] = {L"\\ko.txt", L"\\new.ttf"};            /* 갈아 끼운 것과 새로 놓은 것 */
    for (int i = 0; i < 2; i++) {
        int mine = 9;
        fresh_home(); put_text("diavo_lang/ko.txt", EDITED);
        HANDLE h = grab("diavo_lang/version.txt"); stuck = names[i];
        CHECK_INT(update(&mine), INSTALL_CANNOT_WRITE); CHECK_INT(mine, 0);
        CHECK(grabbed && grabbed != INVALID_HANDLE_VALUE); CloseHandle(h);
        CHECK_STR(body("diavo_lang/version.txt"), old_list); CHECK_STR(body("winmm.dll"), "old dll"); CHECK(kept_somewhere(EDITED));
        CHECK_INT(install_clean(home), 0);                                /* 아직 잡혀 있다 */
        CHECK_INT(update(&mine), INSTALL_CANNOT_WRITE);                   /* 반쯤 바뀐 것 위에는 깔지 않는다 */
        CHECK(there(i ? "diavo_lang/update/1/added" : "diavo_lang/update/1/old/diavo_lang/ko.txt"));
        CloseHandle(grabbed); grabbed = NULL; stuck = NULL;
        CHECK_INT(install_clean(home), 1); CHECK_STR(body("diavo_lang/ko.txt"), EDITED); CHECK(!there("diavo_lang/update"));
        check_sound(i); check_finishes(i);
        done();
    }
}

/* 목록이 같아도 마지막에 갈아 끼운다. 그 전까지 new에 남아 있어야 끝내지 못한 것으로 보인다 */
static void the_list_goes_in_last_even_when_it_is_the_same(void) {
    static char list[1024]; Item all[5], items[5]; int mine;
    memcpy(all, NEW, sizeof NEW); all[4] = OLD[3];                      /* 목록이 묶음에 없는 old.ttf도 적는다 */
    listing(list, "2026.12.5", all, 5); memcpy(items, NEW, sizeof NEW); items[4] = (Item){"diavo_lang/version.txt", list};
    fresh_home(); put_text("diavo_lang/version.txt", list); pack(items, 5);
    HANDLE h = grab("diavo_lang/old.ttf"); stuck = L"\\new.ttf";
    CHECK_INT(install_zip(home, zip, zip_size, &mine), INSTALL_CANNOT_WRITE);
    CloseHandle(h); CHECK(grabbed && grabbed != INVALID_HANDLE_VALUE); CloseHandle(grabbed); grabbed = NULL; stuck = NULL;
    CHECK_INT(install_clean(home), 1);
    CHECK_STR(body("winmm.dll"), "old dll"); CHECK_STR(body("diavo_lang/ko.txt"), "ko old"); CHECK_STR(body("diavo_lang/old.ttf"), "old font");
    CHECK(!there("diavo_lang/new.ttf")); CHECK_STR(body("diavo_lang/version.txt"), list);
    done();
}

/* winmm.dll이 읽기 전용이어도 한 순간도 비지 않는다 */
static void winmm_is_never_missing_even_read_only(void) {
    wchar_t system[MAX_PATH]; GetSystemDirectoryW(system, MAX_PATH); wcscat(system, L"\\version.dll");
    for (int way = 0; way < 3; way++) {                                  /* 되는 것, 되돌리는 것, 켜져 있는 것 */
        int mine; HMODULE loaded = NULL; fresh_home();
        if (way == 2) { CHECK(CopyFileW(system, at("winmm.dll"), FALSE)); loaded = LoadLibraryW(at("winmm.dll")); CHECK(loaded != NULL); }
        CHECK(SetFileAttributesW(at("winmm.dll"), FILE_ATTRIBUTE_READONLY));
        HANDLE h = way == 1 ? grab("diavo_lang/version.txt") : NULL;
        watched = "winmm.dll"; gaps = 0;
        CHECK_INT(update(&mine), way == 1 ? INSTALL_CANNOT_WRITE : INSTALL_OK);
        watched = NULL; CHECK_INT(gaps, 0); CHECK_STR(body("winmm.dll"), way == 1 ? "old dll" : "new dll");
        if (h) CloseHandle(h);
        if (loaded) FreeLibrary(loaded);
        done();
    }
    int mine; fresh_home(); CHECK(SetFileAttributesW(at("winmm.dll"), FILE_ATTRIBUTE_READONLY));
    HANDLE h = grab("winmm.dll");                                        /* 갈아 끼우지 못하면 읽기 전용은 그대로다 */
    CHECK_INT(update(&mine), INSTALL_CANNOT_WRITE); CHECK(GetFileAttributesW(at("winmm.dll")) & FILE_ATTRIBUTE_READONLY);
    CloseHandle(h); done();
}

/* 갈아 끼우기가 잠깐 거절되어도 두 번에 옮기지 않는다. 그 사이에 winmm.dll이 빈다 */
static void a_busy_winmm_is_waited_for_not_moved_away(void) {
    for (int way = 0; way < 4; way++) {                                  /* 잠깐과 끝까지 × 압축 파일과 DLL 하나 */
        int forever = way & 1, dll_only = way >> 1, mine; static char before[8192];
        if (dll_only) dll_home(1); else fresh_home();
        strcpy(before, tree(1));
        hurry = 1; busy = forever ? 1000 : 2; watched = dll_only ? "v/winmm.dll" : "winmm.dll"; gaps = 0;
        if (dll_only) CHECK_INT(copy_dll(), !forever);
        else CHECK_INT(update(&mine), forever ? INSTALL_CANNOT_WRITE : INSTALL_OK);
        busy = 0; watched = NULL; hurry = 0; CHECK_INT(gaps, 0);
        if (forever) CHECK_STR(tree(1), before);
        else if (dll_only) CHECK(holds("v/winmm.dll", dll[1], dll_size));
        else CHECK_STR(body("winmm.dll"), "new dll");
        done();
    }
}

static void a_loaded_dll_is_replaced(void) {
    wchar_t system[MAX_PATH]; GetSystemDirectoryW(system, MAX_PATH); wcscat(system, L"\\version.dll");
    for (int links = 0; links < 2; links++) {
        int mine; no_links = !links;
        fresh_home(); CHECK(CopyFileW(system, at("winmm.dll"), FALSE));
        HMODULE loaded = LoadLibraryW(at("winmm.dll")); CHECK(loaded != NULL);
        CHECK_INT(update(&mine), INSTALL_OK); CHECK_STR(body("winmm.dll"), "new dll");
        install_clean(home); CHECK(there("diavo_lang/update"));          /* 아직 쓰는 중이라 옛 것은 남는다 */
        CHECK_STR(body("winmm.dll"), "new dll");
        /* 켜 둔 채로 한 번 더 */
        put_text("winmm.dll", "old dll"); CHECK_INT(update(&mine), INSTALL_OK); CHECK_STR(body("winmm.dll"), "new dll");
        FreeLibrary(loaded); install_clean(home);
        CHECK(!there("diavo_lang/update"));
        done(); no_links = 0;
    }
}

/* 게임은 글꼴을 AddFontResourceEx로 잡는다. 잡힌 글꼴은 덮어 옮길 수도 지울 수도 없고 이름만 바꿀 수 있다 */
static void a_font_the_game_has_open_is_replaced(void) {
    wchar_t font[MAX_PATH]; GetModuleFileNameW(NULL, font, MAX_PATH);
    for (int up = 0; up < 3; up++) *wcsrchr(font, L'\\') = 0;           /* build\tests\이 시험 → 저장소 */
    wcscat(font, L"\\assets\\NanumSquareB.ttf");
    for (int way = 0; way < 4; way++) {                                  /* 링크가 있고 없는 디스크, 되는 것과 되돌리는 것 */
        int links = way & 1, fails = way >> 1, mine = 9; no_links = !links;
        static char list[1024]; unsigned char sum[32]; size_t size; fresh_home();
        CHECK(CopyFileW(font, at("diavo_lang/new.ttf"), FALSE)); CHECK(CopyFileW(font, at("diavo_lang/old.ttf"), FALSE));
        char *data = file_read(at("diavo_lang/old.ttf"), &size); CHECK(data && crypt_sha256(data, size, sum)); free(data);
        listing(list, "2026.12.4", OLD, 3);                              /* 두 글꼴은 깔린 그대로다 */
        for (int i = 0; i < 2; i++) {
            char *end = list + strlen(list);
            for (int k = 0; k < 32; k++) end += sprintf(end, "%02x", sum[k]);
            sprintf(end, "  diavo_lang/%s.ttf\n", i ? "new" : "old");
        }
        put_text("diavo_lang/version.txt", list);
        CHECK(AddFontResourceExW(at("diavo_lang/new.ttf"), FR_PRIVATE, 0) > 0); CHECK(AddFontResourceExW(at("diavo_lang/old.ttf"), FR_PRIVATE, 0) > 0);
        HANDLE h = fails ? grab("diavo_lang/version.txt") : NULL;
        CHECK_INT(update(&mine), fails ? INSTALL_CANNOT_WRITE : INSTALL_OK); CHECK_INT(mine, 0); CHECK(!there("diavo_lang/mine"));
        if (!fails) { CHECK_STR(body("diavo_lang/new.ttf"), "new font"); CHECK(!there("diavo_lang/old.ttf")); CHECK_STR(body("winmm.dll"), "new dll"); }
        else for (int i = 0; i < 2; i++) {
            unsigned char now[32] = {0}; data = file_read(at(i ? "diavo_lang/new.ttf" : "diavo_lang/old.ttf"), &size);
            CHECK(data && crypt_sha256(data, size, now) && !memcmp(now, sum, 32)); free(data);
        }
        if (h) CloseHandle(h);
        RemoveFontResourceExW(at("diavo_lang/new.ttf"), FR_PRIVATE, 0); RemoveFontResourceExW(at("diavo_lang/old.ttf"), FR_PRIVATE, 0);
        done(); no_links = 0;
    }
}

static void gives_up_when_it_cannot_keep_a_copy(void) {
    int mine; static char before[8192];
    fresh_home(); put_text("diavo_lang/ko.txt", EDITED); put_text("diavo_lang/mine", "a file where the folder goes"); strcpy(before, tree(1));
    CHECK_INT(update(&mine), INSTALL_CANNOT_WRITE); CHECK_INT(mine, 0); CHECK_STR(tree(1), before);
    done();
}

static void gives_up_when_a_folder_is_in_the_way(void) {
    static const char *const places[] = {"diavo_lang/new.ttf", "diavo_lang/ko.txt"};
    static char before[8192];
    for (int i = 0; i < 2; i++) {
        int mine; fresh_home(); DeleteFileW(at(places[i])); folder(places[i]); strcpy(before, tree(1));
        CHECK_INT(update(&mine), INSTALL_CANNOT_WRITE); CHECK_STR(tree(1), before);
        done();
    }
}

static void replaces_read_only_files(void) {
    int mine; static char want[8192];
    want_new(want, 0); fresh_home();
    static const char *const all[] = {"winmm.dll", "diavo_lang/ko.txt", "diavo_lang/old.ttf", "diavo_lang/version.txt"};
    for (int i = 0; i < 4; i++) CHECK(SetFileAttributesW(at(all[i]), FILE_ATTRIBUTE_READONLY));
    CHECK_INT(update(&mine), INSTALL_OK); CHECK_STR(tree(1), want);
    done();
}

static void one_update_at_a_time(void) {
    int mine; static char before[8192];
    fresh_home(); folder("diavo_lang/update"); folder("diavo_lang/update/1"); folder("diavo_lang/update/1/old");
    put_text("diavo_lang/update/1/old/winmm.dll", "kept");
    HANDLE h = CreateFileW(at("diavo_lang/update/lock"), GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL); CHECK(h != INVALID_HANDLE_VALUE);
    strcpy(before, tree(0)); hurry = 1;
    for (int i = 0; i < 2; i++) {                                        /* 5초까지 기다리고 물러난다 */
        ULONGLONG from = GetTickCount64();
        if (i) CHECK_INT(install_clean(home), 0); else CHECK_INT(update(&mine), INSTALL_CANNOT_WRITE);
        ULONGLONG waited = GetTickCount64() - from; CHECK(waited >= 5000 && waited < 8000);
    }
    CHECK_STR(tree(0), before); CHECK_STR(body("diavo_lang/update/1/old/winmm.dll"), "kept");   /* 남이 바꾸는 중이면 손대지 않는다 */
    CloseHandle(h); CHECK_INT(install_clean(home), 1); CHECK(!there("diavo_lang/update"));
    /* 우리도 혼자 잡아야 잠금이다: 함께 쓰기를 허락하며 잡은 것이 있어도 물러난다 */
    folder("diavo_lang/update");
    h = CreateFileW(at("diavo_lang/update/lock"), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_ALWAYS, 0, NULL);
    CHECK_INT(update(&mine), INSTALL_CANNOT_WRITE); CHECK_STR(body("winmm.dll"), "old dll");
    CloseHandle(h); hurry = 0;
    done();
}

static DWORD WINAPI let_go(void *h) { Sleep(60); CloseHandle(h); return 0; }
/* 잠깐 잡혀 있거나 지워지는 중이면 기다리고, 읽기 전용 찌꺼기는 풀고 지나간다 */
static void waits_for_the_lock(void) {
    for (int way = 0; way < 6; way++) {                                  /* 남이 잡았다, 지워지는 중이다, 읽기 전용이다 × 치우기와 깔기 */
        int kind = way % 3, install = way / 3, mine; HANDLE h = NULL, thread = NULL;
        fresh_home(); leftover("1", 1, "diavo_lang/ko.txt", "older"); DeleteFileW(at("diavo_lang/ko.txt"));
        if (kind == 2) { put_text("diavo_lang/update/lock", ""); CHECK(SetFileAttributesW(at("diavo_lang/update/lock"), FILE_ATTRIBUTE_READONLY)); }
        else {
            h = CreateFileW(at("diavo_lang/update/lock"), GENERIC_WRITE | DELETE, 0, NULL, OPEN_ALWAYS, 0, NULL); CHECK(h != INVALID_HANDLE_VALUE);
            FILE_DISPOSITION_INFO gone = {TRUE};
            if (kind == 1) CHECK(SetFileInformationByHandle(h, FileDispositionInfo, &gone, sizeof gone));
            thread = CreateThread(NULL, 0, let_go, h, 0, NULL);
        }
        if (install) { CHECK_INT(update(&mine), INSTALL_OK); CHECK_STR(body("diavo_lang/ko.txt"), "ko new"); }
        else { CHECK_INT(install_clean(home), 1); CHECK_STR(body("diavo_lang/ko.txt"), "older"); }
        CHECK(!there("diavo_lang/update"));
        if (thread) { WaitForSingleObject(thread, INFINITE); CloseHandle(thread); }
        done();
    }
}

static void makes_the_update_folder_again(void) {
    int mine; fresh_home(); vanish = 1;
    CHECK_INT(update(&mine), INSTALL_OK); CHECK_INT(vanish, 0); CHECK_STR(body("winmm.dll"), "new dll"); CHECK(!there("diavo_lang/update"));
    done();
}

/* 게임이 켜지는 자리(260자 안)면, 받아 두는 자리가 260자를 넘어도 된다. 222자 깊이: 번역 파일은 260자 안이다 */
static void installs_deep_in_the_disk(void) {
    wchar_t top[MAX_PATH]; int mine; fresh_folder(); wcscpy(top, home);
    while (wcslen(home) < 222) {
        size_t n = wcslen(home), room = 222 - n - 1, more = room > 42 ? 40 : room;
        wmemset(home + n, L'a', more); wcscpy(home + n + more, L"\\"); CHECK(CreateDirectoryW(home, NULL));
    }
    lay_out(); put_text("diavo_lang/ko.txt", EDITED);
    HANDLE h = grab("diavo_lang/version.txt");                           /* 되돌리는 것도 그 자리에서 */
    CHECK_INT(update(&mine), INSTALL_CANNOT_WRITE); CloseHandle(h);
    CHECK_INT(install_clean(home), 1); check_sound(0); check_finishes(0);
    make_dlls(); put_bytes("from.dll", dll[1], dll_size); folder("vvvvvvvvvvvv");
    CHECK_INT(install_dll(at("from.dll"), at("vvvvvvvvvvvv/")), 1); CHECK(holds("vvvvvvvvvvvv/winmm.dll", dll[1], dll_size));
    wipe(top);
}

static void cleaning_without_leftovers_does_nothing(void) {
    static char before[8192];
    fresh_home(); strcpy(before, tree(1));
    arm(0, 0); install_clean(home); disarm(); CHECK_INT(calls, 0);
    CHECK_STR(tree(1), before);
    done();
    install_clean(home);                                                 /* 폴더가 아예 없어도 */
    CHECK(!there(""));
}

/* 끊긴 모습을 만든다: run의 new에 아직 놓지 못한 파일이, old에 옮겨 둔 옛 파일이 있다 */
static void leftover(const char *run, int cut, const char *name, const char *old) {
    char path[200];
    static const char *const inside[] = {"", "/new", "/new/diavo_lang", "/old", "/old/diavo_lang"};
    folder("diavo_lang/update");
    for (int i = 0; i < 5; i++) { snprintf(path, sizeof path, "diavo_lang/update/%s%s", run, inside[i]); folder(path); }
    if (cut) {                                                /* 새로 놓는 것의 목록은 바꾸기 전에 써 둔다 */
        snprintf(path, sizeof path, "diavo_lang/update/%s/new/diavo_lang/version.txt", run); put_text(path, "new list");
        snprintf(path, sizeof path, "diavo_lang/update/%s/added", run); put_text(path, "");
    }
    snprintf(path, sizeof path, "diavo_lang/update/%s/old/%s", run, name); put_text(path, old);
}

static void puts_back_what_a_power_cut_left_aside(void) {
    fresh_home();
    DeleteFileW(at("diavo_lang/ko.txt")); DeleteFileW(at("winmm.dll"));
    leftover("2", 1, "diavo_lang/ko.txt", "older"); leftover("10", 1, "diavo_lang/ko.txt", "newer"); leftover("3", 1, "winmm.dll", "dll");
    CHECK_INT(install_clean(home), 1);                                   /* 새 것부터 되돌려 가장 처음 모습이 된다 */
    CHECK_STR(body("diavo_lang/ko.txt"), "older"); CHECK_STR(body("winmm.dll"), "dll"); CHECK(!there("diavo_lang/update"));
    /* 끝난 것에서는 돌려놓지 않는다: 새 판에서 뺀 파일이다 */
    DeleteFileW(at("diavo_lang/old.ttf")); leftover("1", 0, "diavo_lang/old.ttf", "old font");
    CHECK_INT(install_clean(home), 1);
    CHECK(!there("diavo_lang/old.ttf")); CHECK(!there("diavo_lang/update"));
    done();
}

/* 되돌릴 때는 version.txt가 먼저다: 옛 파일 위에 새 목록이 남아 있는 동안이 없게 */
static void the_list_goes_back_first(void) {
    fresh_home(); leftover("1", 1, "diavo_lang/ko.txt", "older"); put_text("diavo_lang/update/1/old/diavo_lang/version.txt", old_list);
    put_text("diavo_lang/version.txt", new_list);
    DeleteFileW(at("diavo_lang/update/1/new/diavo_lang/version.txt")); put_text("diavo_lang/update/1/new/diavo_lang/new.ttf", "not placed yet");
    arm(4, 1); CHECK_INT(install_clean(home), 0); disarm();             /* 잠금과, 옮기기 두 번만 되고 끊긴다 */
    CHECK_STR(body("diavo_lang/version.txt"), old_list); CHECK_STR(body("diavo_lang/ko.txt"), "ko old");
    CHECK_INT(install_clean(home), 1); CHECK_STR(body("diavo_lang/ko.txt"), "older"); CHECK(!there("diavo_lang/update"));
    done();
}

/* added는 우리가 만드는 이름의 끝난 줄만 믿는다 */
static void takes_only_its_own_names_from_added(void) {
    fresh_home(); DeleteFileW(at("diavo_lang/ko.txt")); leftover("1", 1, "diavo_lang/ko.txt", "older"); put_text("diavo_lang/new.ttf", "new font");
    put_text("diavo_lang/update/1/added", "diavo_lang/settings.ini\n01.dat\ndiavo.exe\ndiavo_lang/../diavo.exe\n\ndiavo_lang/new.ttf\ndiavo_lang/note.txt");
    CHECK_INT(install_clean(home), 1);
    for (int i = 0; i < 6; i++) CHECK_STR(body(PLAYER[i].name), PLAYER[i].body);
    CHECK(!there("diavo_lang/new.ttf")); CHECK_STR(body("diavo_lang/ko.txt"), "older"); CHECK(!there("diavo_lang/update"));
    done();
}

static void touches_nothing_it_cannot_read(void) {
    static char before[8192];
    for (int way = 0; way < 3; way++) {                                  /* added를 못 읽는다, new를 못 읽는다, update 안을 못 읽는다 */
        fresh_home(); leftover("1", 1, "diavo_lang/ko.txt", "older"); strcpy(before, tree(1));
        HANDLE h = way ? NULL : CreateFileW(at("diavo_lang/update/1/added"), GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
        blind = way;
        CHECK_INT(install_clean(home), 0);
        blind = 0; if (h) CloseHandle(h);
        CHECK_STR(tree(1), before);
        CHECK_INT(install_clean(home), 1); CHECK_STR(body("diavo_lang/ko.txt"), "older"); CHECK(!there("diavo_lang/update"));
        done();
    }
}

static void cleaning_spares_what_it_did_not_make(void) {
    fresh_home();
    leftover("3", 0, "diavo_lang/ko.txt", "ours"); leftover("3", 0, "diavo_lang/settings.ini", "not ours");
    put_text("diavo_lang/update/keep.txt", "mine"); folder("diavo_lang/update/notes"); put_text("diavo_lang/update/notes/a.txt", "a");
    install_clean(home);
    CHECK(!there("diavo_lang/update/3/old/diavo_lang/ko.txt"));
    CHECK_STR(body("diavo_lang/update/3/old/diavo_lang/settings.ini"), "not ours");
    CHECK_STR(body("diavo_lang/update/keep.txt"), "mine"); CHECK_STR(body("diavo_lang/update/notes/a.txt"), "a");
    done();
}

/* ---- 한 군데씩 실패시키고 끊는다 ---- */
static int kept_somewhere(const char *text) {                 /* 플레이어가 고친 내용이 제자리나 mine에 있다 */
    return !strcmp(body("diavo_lang/ko.txt"), text) || !strcmp(body(COPY), text) || !strcmp(body("diavo_lang/mine/ko (2026.12.4) 2.txt"), text);
}
/* 무슨 일이 있었든 치운 뒤에는 옛 것 전부이거나 새 것 전부다. 섞인 것은 없고, 게임과 플레이어의 것은 그대로다 */
static void check_sound(int step) {
    int before = test_failures, is_new = !strcmp(body("diavo_lang/version.txt"), new_list);
    CHECK_STR(body("diavo_lang/version.txt"), is_new ? new_list : old_list);
    CHECK_STR(body("winmm.dll"), is_new ? "new dll" : "old dll");
    CHECK_STR(body("diavo_lang/ko.txt"), is_new ? "ko new" : EDITED);
    CHECK_STR(body("diavo_lang/en.txt"), "en same");
    CHECK_STR(body("diavo_lang/old.ttf"), is_new ? "<none>" : "old font");
    CHECK_STR(body("diavo_lang/new.ttf"), is_new ? "new font" : "<none>");
    for (int i = 0; i < 6; i++) CHECK_STR(body(PLAYER[i].name), PLAYER[i].body);
    CHECK(kept_somewhere(EDITED));
    if (test_failures != before) printf("    step %d links %d\n", step, !no_links);
}
static void check_finishes(int step) {                        /* 다음에 다시 받으면 새 버전이 된다 */
    int mine, before = test_failures;
    CHECK_INT(update(&mine), INSTALL_OK);
    CHECK_STR(body("winmm.dll"), "new dll"); CHECK_STR(body("diavo_lang/ko.txt"), "ko new"); CHECK_STR(body("diavo_lang/new.ttf"), "new font");
    CHECK(!there("diavo_lang/old.ttf")); CHECK_STR(body("diavo_lang/version.txt"), new_list); CHECK(!there("diavo_lang/update"));
    CHECK(kept_somewhere(EDITED));
    if (test_failures != before) printf("    step %d links %d\n", step, !no_links);
}

static void any_single_failure_is_all_or_nothing(void) {
    hurry = 1;
    static char before[8192], want[8192];
    want_new(want, 1);
    for (int links = 0; links < 2; links++) {
        no_links = !links;
        int reached = 1, gave_up = 0, finished = 0, n = 0;
        while (reached) {
            int mine, failed = test_failures;
            fresh_home(); put_text("diavo_lang/ko.txt", EDITED); strcpy(before, tree(1)); pack_new();
            arm(++n, 0); InstallStatus got = install_zip(home, zip, zip_size, &mine); reached = disarm();
            CHECK(got != INSTALL_BAD);
            const char *should = got == INSTALL_OK ? want : before;
            if (got == INSTALL_OK) finished++; else gave_up++;
            CHECK_INT(mine, got == INSTALL_OK ? 1 : 0);
            CHECK_STR(tree(0), should);
            install_clean(home); CHECK_STR(tree(1), should);
            if (test_failures != failed) printf("    step %d links %d\n", n, links);
            done();
        }
        CHECK(n > 25 && gave_up > 15 && finished > 1);                   /* 정말로 여러 곳에서 실패시켰다 */
        no_links = 0;
    }
    hurry = 0;
}

static void a_disk_that_stops_working_leaves_a_sound_folder(void) {
    int reached = 1, n = 0;
    while (reached) {
        int mine;
        fresh_home(); put_text("diavo_lang/ko.txt", EDITED); pack_new();
        arm(++n, 1); install_zip(home, zip, zip_size, &mine); reached = disarm();
        CHECK(kept_somewhere(EDITED));
        CHECK_INT(install_clean(home), 1); check_sound(n); check_finishes(n);
        done();
    }
    CHECK(n > 25);
}

/* 두 이름이 한 파일(하드 링크)인가 */
static int same_file(const wchar_t *a, const wchar_t *b) {
    BY_HANDLE_FILE_INFORMATION x, y; int same = 0;
    HANDLE f = real_CreateFileW(a, 0, 7, NULL, OPEN_EXISTING, 0, NULL), g = real_CreateFileW(b, 0, 7, NULL, OPEN_EXISTING, 0, NULL);
    if (f != INVALID_HANDLE_VALUE && g != INVALID_HANDLE_VALUE && GetFileInformationByHandle(f, &x) && GetFileInformationByHandle(g, &y))
        same = x.nFileIndexHigh == y.nFileIndexHigh && x.nFileIndexLow == y.nFileIndexLow;
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    if (g != INVALID_HANDLE_VALUE) CloseHandle(g);
    return same;
}
static const char *const TWINS[] = {"diavo_lang/update/1/old/winmm.dll", "diavo_lang/update/1/new/winmm.dll"};
static int pending(void) { return there("diavo_lang/update/1/added"); }
/* 디스크의 모습: 파일과 내용, 그리고 winmm.dll이 어느 것과 한 파일인가. 되돌릴 것이 없으면 update 안은 지울 찌꺼기일 뿐이라 보지 않는다 */
static unsigned long long shape(void) {
    unsigned long long h = 14695981039346656037ull;
    for (const char *p = tree(pending()); *p; p++) h = (h ^ (unsigned char)*p) * 1099511628211ull;
    for (int i = 0; i < 2; i++) h = (h ^ (unsigned)same_file(at("winmm.dll"), at(TWINS[i]))) * 1099511628211ull;
    return h;
}
static void copy_state(const wchar_t *from, const wchar_t *to) {      /* 하드 링크까지 그대로 베낀다 */
    wchar_t dll_from[600], dll_to[600], twin_from[600], twin_to[600]; copy_tree(from, to);
    swprintf(dll_from, 600, L"%lswinmm.dll", from); swprintf(dll_to, 600, L"%lswinmm.dll", to);
    for (int i = 0; i < 2; i++) {
        swprintf(twin_from, 600, L"%ls%hs", from, TWINS[i]); swprintf(twin_to, 600, L"%ls%hs", to, TWINS[i]);
        for (wchar_t *c = twin_from; *c; c++) if (*c == L'/') *c = L'\\';
        for (wchar_t *c = twin_to; *c; c++) if (*c == L'/') *c = L'\\';
        if (same_file(dll_from, twin_from)) { CHECK(real_DeleteFileW(twin_to)); CHECK(real_CreateHardLinkW(twin_to, dll_to, NULL)); }
    }
}

/* 적어 둔 모습들. 처음 보는 것만 */
#define STATES 256
static wchar_t states[STATES][MAX_PATH]; static unsigned long long seen[STATES]; static int state_count;
static void record(void) {
    if (!recording) return;
    recording = 0;
    unsigned long long is = shape(); int k = 0;
    while (k < state_count && seen[k] != is) k++;
    if (k == state_count && k < STATES) { seen[k] = is; new_folder(states[k]); copy_state(home, states[k]); state_count++; }
    recording = 1;
}

/* 치우는 중에 하나만 안 된다. 코드는 이어서 돈다 */
static void fail_while_tidying(int state) {
    for (int reached = 1, m = 0; reached;) {
        fresh_folder(); copy_state(states[state], home);
        arm(++m, 0); int sound = install_clean(home); reached = disarm();
        if (!no_links) CHECK(there("winmm.dll"));
        CHECK(kept_somewhere(EDITED));
        if (sound) check_sound(state);                                    /* 1이라고 했으면 성해야 한다 */
        CHECK_INT(install_clean(home), 1); check_sound(state);
        done();
    }
}

static void record_install(void) {
    state_count = 0;
    for (int way = 0; way < 2; way++) {                                   /* 다 바꾸는 것과, version.txt가 잡혀 되돌리는 것 */
        int mine; fresh_home(); put_text("diavo_lang/ko.txt", EDITED);
        HANDLE h = way ? grab("diavo_lang/version.txt") : NULL;
        recording = 1; record(); update(&mine); recording = 0;
        if (h) CloseHandle(h);
        done();
    }
}

/* 바꾸는 동안과 되돌리고 치우는 동안의 디스크 모습을 모두 베껴 두고 하나씩 켜 본다. 그 모습에서 전원이 꺼진 것과 같다.
   치우며 새로 생기는 모습도 적어 두었다가 켜 보므로, 치우다 또 꺼지고 다시 꺼져도 본다 */
static void a_power_cut_at_any_step_is_repaired(void) {
    int holes = 0, hardest = -1, swapped = 0;
    record_install();
    int installed = state_count;
    for (int i = 0; i < state_count; i++) {                               /* 치우며 늘어난다 */
        fresh_folder(); copy_state(states[i], home);
        if (!no_links) CHECK(there("winmm.dll"));                         /* 없으면 게임이 번역 없이 켜지고 고칠 코드도 올라오지 않는다 */
        CHECK(kept_somewhere(EDITED));
        holes += !there("winmm.dll") || !there("diavo_lang/ko.txt") || !there("diavo_lang/version.txt");
        int left = pending();
        swapped += left && there("diavo_lang/update/1/old/winmm.dll");
        if (hardest < 0 && left && there("diavo_lang/update/1/new/diavo_lang/version.txt") && !strcmp(body("diavo_lang/ko.txt"), "ko new")
            && there("diavo_lang/new.ttf") && !there("diavo_lang/old.ttf")) hardest = i;     /* version.txt만 남은 모습 */
        recording = left; int sound = install_clean(home); recording = 0;
        CHECK_INT(sound, 1); check_sound(i); check_finishes(i);
        done();
    }
    CHECK(state_count > 20 && state_count < STATES); CHECK(swapped > 5);
    CHECK(holes >= (no_links ? 3 : 2));                                   /* ko.txt와 version.txt는 옮기는 사이에 빌 수 있고, 켤 때 돌려놓는다 */
    CHECK(hardest >= 0);
    if (hardest >= 0) fail_while_tidying(hardest);                        /* 하나씩 실패시켜 보는 것은 오래 걸려 한 모습에서만 */
    while (state_count > installed) wipe(states[--state_count]);          /* 설치하며 적은 모습은 다음 시험이 다시 쓴다 */
}

/* 플레이어가 그 판의 압축을 손으로 풀어 덮는다. anew면 지우고 새로 만들고, 아니면 있는 파일에 덮어쓴다(winmm.dll이 old와 한 파일이면 같이 바뀐다) */
static void unpack(const Item *release, const char *list, int anew) {
    for (int i = 0; i < 4; i++) { if (anew) DeleteFileW(at(release[i].name)); put_text(release[i].name, release[i].body); }
    if (anew) DeleteFileW(at("diavo_lang/version.txt"));
    put_text("diavo_lang/version.txt", list);
}
/* 그 판이 통째로 있고 받아 둔 것은 남지 않는다. 옛 판으로 돌아간 ko.txt는 플레이어가 고친 것이어도 된다 */
static void check_release(const Item *release, const char *list, int step) {
    int before = test_failures;
    CHECK_STR(body("diavo_lang/version.txt"), list);
    for (int i = 0; i < 4; i++) {
        const char *is = body(release[i].name);
        CHECK_STR(is, release == OLD && i == 1 && !strcmp(is, EDITED) ? EDITED : release[i].body);
    }
    if (release == OLD) CHECK_STR(body("diavo_lang/new.ttf"), "<none>");
    CHECK(!there("diavo_lang/update"));
    for (int i = 0; i < 6; i++) CHECK_STR(body(PLAYER[i].name), PLAYER[i].body);
    CHECK(kept_somewhere(EDITED));
    if (test_failures != before) printf("    step %d links %d\n", step, !no_links);
}

/* 반만 바뀐 위에 같은 판, 받던 판, 더 새 판을 손으로 푼다. 같은 판을 지우고 새로 만드는 것은 모든 모습에서, 나머지는 돌아가며 본다.
   치우는 동안의 모습은 오래 걸려 네 모습에 하나만 켜 본다 */
static void an_unpack_by_hand_over_a_half_update_is_not_mixed(void) {
    static const struct { const Item *files; const char *list; int anew; } by[] =
        {{OLD, old_list, 1}, {OLD, old_list, 0}, {NEW, new_list, 0}, {NEW, new_list, 1}, {NEWER, newer_list, 0}, {NEWER, newer_list, 1}};
    int halves = 0, cuts = 0;
    if (!state_count) record_install();
    int base = state_count;
    for (int i = 0; i < base; i++) {
        wcscpy(home, states[i]);
        if (!pending() || !there("diavo_lang/update/1/new/diavo_lang/version.txt")) continue;  /* version.txt는 마지막에 놓으므로 끝나기 전에는 new에 있다 */
        for (int k = 0, other = 1 + halves++ % 5; k < 6; k += k ? 6 : other) {
            fresh_folder(); copy_state(states[i], home); unpack(by[k].files, by[k].list, by[k].anew);
            if (halves == 1 && !k) {                                      /* 지금의 version.txt를 읽지 못하면 아무것도 버리지 않는다 */
                static char before[8192]; strcpy(before, tree(1));
                HANDLE h = CreateFileW(at("diavo_lang/version.txt"), GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
                CHECK_INT(install_clean(home), 0); CloseHandle(h);
                CHECK_STR(tree(1), before);
            }
            recording = halves % 4 == 1; int sound = install_clean(home); recording = 0;
            CHECK_INT(sound, 1); check_release(by[k].files, by[k].list, i);
            done();
            while (state_count > base) {                                  /* 치우다 끊긴 모습 */
                wchar_t *was = states[--state_count];
                fresh_folder(); copy_state(was, home);
                CHECK_INT(install_clean(home), 1); check_release(by[k].files, by[k].list, i);
                done(); wipe(was); cuts++;
            }
        }
    }
    CHECK(halves > 10); CHECK(cuts > 10);
    for (int i = 0; i < base; i++) wipe(states[i]);
    state_count = 0;
    /* version.txt 없이 깔다가 끊긴 것: 지금 있으면 손으로 푼 것이다 */
    int half = 0;
    for (int n = 1; !half && n < 200; n++) {
        int mine; fresh_home(); DeleteFileW(at("diavo_lang/version.txt"));
        arm(n, 1); update(&mine); disarm();
        if ((half = there("diavo_lang/update/1/new/diavo_lang/version.txt") && !strcmp(body("winmm.dll"), "new dll"))) {
            unpack(NEWER, newer_list, 1); CHECK_INT(install_clean(home), 1);
            for (int i = 0; i < 4; i++) CHECK_STR(body(NEWER[i].name), NEWER[i].body);
            CHECK_STR(body("diavo_lang/version.txt"), newer_list); CHECK(!there("diavo_lang/update"));
        }
        done();
    }
    CHECK(half);
}

/* 다른 프로그램으로 켠다. 환경 변수는 켜는 순간에 베껴진다 */
static HANDLE launch(const wchar_t *part) {
    wchar_t self[MAX_PATH]; PROCESS_INFORMATION pi = {0};
    STARTUPINFOW si = {.cb = sizeof si, .dwFlags = STARTF_USESTDHANDLES, .hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE), .hStdError = GetStdHandle(STD_ERROR_HANDLE)};
    SetHandleInformation(si.hStdOutput, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    GetModuleFileNameW(NULL, self, MAX_PATH);
    SetEnvironmentVariableW(L"DIAVO_PART", part);
    CHECK(CreateProcessW(self, NULL, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi));
    SetEnvironmentVariableW(L"DIAVO_PART", NULL); CloseHandle(pi.hThread);
    return pi.hProcess;
}
static DWORD finished(HANDLE p) {
    DWORD code = 1;
    if (WaitForSingleObject(p, 25000) != WAIT_OBJECT_0) TerminateProcess(p, 3);
    GetExitCodeProcess(p, &code); CloseHandle(p);
    return code;
}

/* 오래 걸리는 것은 링크가 있는 디스크와 없는 디스크로 나누어 다른 프로그램에서, 다른 시험과 함께 돌린다 */
static int part(const wchar_t *name) {
    listing(old_list, "2026.12.4", OLD, 4); listing(new_list, "2026.12.5", NEW, 4); listing(newer_list, "2026.12.6", NEWER, 4);
    if (!hook()) return 2;
    hurry = 1; no_links = *name == L'0';
    RUN(a_power_cut_at_any_step_is_repaired) RUN(an_unpack_by_hand_over_a_half_update_is_not_mixed) RUN(a_disk_that_stops_working_leaves_a_sound_folder)
    return test_failures != 0;
}

/* ---- install_dll ---- */
#define MARK L"Diavolo multi-language loader"
static void make_dlls(void) {
    for (int i = 0; i < 2; i++) { memset(dll[i], 0, sizeof dll[i]); sprintf(dll[i], "MZ %s", i ? "new" : "old"); memcpy(dll[i] + 8, MARK, sizeof MARK - 2); }
    dll_size = 8 + sizeof MARK - 2;
}
static int holds(const char *name, const char *want, size_t size) {
    size_t got; char *data = file_read(at(name), &got); int same = data && got == size && !memcmp(data, want, size);
    free(data); return same;
}
static void dll_home(int with_old) {
    make_dlls(); fresh_folder(); folder("v"); put_bytes("from.dll", dll[1], dll_size);
    if (with_old) put_bytes("v/winmm.dll", dll[0], dll_size);
}
static int copy_dll(void) { wchar_t to[600]; swprintf(to, 600, L"%lsv\\", home); return install_dll(at("from.dll"), to); }
static int no_temps(void) {
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW(at("v/diavolo-winmm*"), &f);
    if (h == INVALID_HANDLE_VALUE) return 1;
    FindClose(h);
    return 0;
}
static int nothing_left(void) { return !there("v/winmm.old") && no_temps(); }
static const char *temp_name(void) {                          /* 이 스레드가 쓰는 임시 이름 */
    static char name[80]; snprintf(name, sizeof name, "v/diavolo-winmm-%lu-%lu.new", GetCurrentProcessId(), GetCurrentThreadId());
    return name;
}

static void dll_is_made_the_same(void) {
    dll_home(0);
    CHECK_INT(copy_dll(), 1); CHECK(holds("v/winmm.dll", dll[1], dll_size)); CHECK(nothing_left());
    backdate("v/winmm.dll"); CHECK_INT(copy_dll(), 1); CHECK(same_time("v/winmm.dll"));
    put_bytes("v/winmm.dll", dll[0], dll_size);
    CHECK_INT(copy_dll(), 1); CHECK(holds("v/winmm.dll", dll[1], dll_size)); CHECK(nothing_left());
    CHECK(SetFileAttributesW(at("v/winmm.dll"), FILE_ATTRIBUTE_READONLY) && DeleteFileW(at("from.dll")));
    CHECK_INT(copy_dll(), 0);                                            /* 원본이 없다 */
    CHECK(holds("v/winmm.dll", dll[1], dll_size));
    put_bytes("from.dll", dll[0], dll_size);
    CHECK_INT(copy_dll(), 1); CHECK(holds("v/winmm.dll", dll[0], dll_size)); CHECK(nothing_left());
    done();
}

static void dll_of_somebody_else_stays(void) {
    dll_home(0); put_text("v/winmm.dll", "MZ some other loader");
    CHECK_INT(copy_dll(), 0); CHECK_STR(body("v/winmm.dll"), "MZ some other loader"); CHECK(nothing_left());
    put_text("v/winmm.dll", ""); CHECK_INT(copy_dll(), 0); CHECK_STR(body("v/winmm.dll"), "");
    put_bytes("v/winmm.dll", dll[0], dll_size); put_text("v/winmm.old", "somebody kept this");
    CHECK_INT(copy_dll(), 1); CHECK_STR(body("v/winmm.old"), "somebody kept this");
    done();
}

/* 정말로 올라가는 옛 로더: Windows의 작은 DLL에 표시를 덧붙인다 */
static void real_old(const char *name) {
    wchar_t system[MAX_PATH]; GetSystemDirectoryW(system, MAX_PATH); wcscat(system, L"\\version.dll");
    CHECK(CopyFileW(system, at(name), FALSE));
    HANDLE f = CreateFileW(at(name), FILE_APPEND_DATA, 0, NULL, OPEN_EXISTING, 0, NULL); DWORD n;
    CHECK(WriteFile(f, MARK, sizeof MARK - 2, &n, NULL)); CloseHandle(f);
}

static void dll_that_is_running_is_replaced(void) {
    for (int links = 0; links < 2; links++) {
        no_links = !links;
        dll_home(0); real_old("v/winmm.dll");
        HMODULE loaded = LoadLibraryW(at("v/winmm.dll")); CHECK(loaded != NULL);
        gaps = 0;                                                        /* FAT는 두 번에 옮겨 잠깐 빈다 */
        if (links) { CHECK(SetFileAttributesW(at("v/winmm.dll"), FILE_ATTRIBUTE_READONLY)); watched = "v/winmm.dll"; }
        CHECK_INT(copy_dll(), 1); CHECK(holds("v/winmm.dll", dll[1], dll_size));
        watched = NULL; CHECK_INT(gaps, 0);
        CHECK(there("v/winmm.old")); CHECK(no_temps());
        put_bytes("from.dll", dll[0], dll_size);                         /* 켜 둔 채로 한 번 더 */
        CHECK_INT(copy_dll(), 1); CHECK(holds("v/winmm.dll", dll[0], dll_size)); CHECK(there("v/winmm.old"));
        FreeLibrary(loaded);
        CHECK_INT(copy_dll(), 1); CHECK(nothing_left());                 /* 다음에 부를 때 지운다 */
        done(); no_links = 0;
    }
}

static void dll_can_be_copied_from_the_running_one(void) {
    size_t size; dll_home(0); DeleteFileW(at("from.dll")); real_old("from.dll");
    HMODULE loaded = LoadLibraryW(at("from.dll")); CHECK(loaded != NULL);
    char *want = file_read(at("from.dll"), &size); CHECK(want != NULL);
    CHECK_INT(copy_dll(), 1); CHECK(holds("v/winmm.dll", want, size));
    free(want); FreeLibrary(loaded); done();
}

static void dll_gives_up_and_changes_nothing(void) {
    hurry = 1;
    static char before[8192];
    dll_home(0); folder("v/winmm.dll"); strcpy(before, tree(1));
    CHECK_INT(copy_dll(), 0); CHECK_STR(tree(1), before); done();
    dll_home(1); folder(temp_name()); strcpy(before, tree(1));
    CHECK_INT(copy_dll(), 0); CHECK_STR(tree(1), before); done();
    /* 켜져 있는데 옛 이름 자리에 남의 것이 있으면 물러난다 */
    for (int links = 0; links < 2; links++) {
        no_links = !links;
        dll_home(0); real_old("v/winmm.dll"); put_text("v/winmm.old", "somebody kept this");
        HMODULE loaded = LoadLibraryW(at("v/winmm.dll")); strcpy(before, tree(1));
        CHECK_INT(copy_dll(), 0); CHECK_STR(tree(1), before);
        FreeLibrary(loaded); done(); no_links = 0;
    }
    /* 파일을 만들 수 없는 폴더 */
    PSECURITY_DESCRIPTOR no = NULL, yes = NULL;
    CHECK(ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(D;;0x2;;;WD)(A;OICI;FA;;;WD)", 1, &no, NULL));
    CHECK(ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;OICI;FA;;;WD)", 1, &yes, NULL));
    dll_home(1); strcpy(before, tree(1));
    CHECK(SetFileSecurityW(at("v"), DACL_SECURITY_INFORMATION, no));
    CHECK_INT(copy_dll(), 0); CHECK_STR(tree(1), before);
    CHECK(SetFileSecurityW(at("v"), DACL_SECURITY_INFORMATION, yes)); LocalFree(no); LocalFree(yes); done();
    hurry = 0;
}

static void dll_survives_any_single_failure(void) {
    hurry = 1;
    for (int links = 0; links < 2; links++) {
        no_links = !links;
        int reached = 1, n = 0;
        while (reached) {
            dll_home(0); real_old("v/winmm.dll");
            HMODULE loaded = LoadLibraryW(at("v/winmm.dll")); size_t size; char *old = file_read(at("v/winmm.dll"), &size);
            arm(++n, 0); int ok = copy_dll(); reached = disarm();
            CHECK(ok ? holds("v/winmm.dll", dll[1], dll_size) : holds("v/winmm.dll", old, size));
            CHECK(no_temps());
            free(old); FreeLibrary(loaded); done();
        }
        CHECK(n > 4);
        no_links = 0;
    }
    hurry = 0;
}

static void dll_removes_only_its_own_temp(void) {
    dll_home(1); put_text("v/diavolo-winmm.new", "somebody is writing"); put_text("v/diavolo-winmm-1-2.new", "and another");
    CHECK_INT(copy_dll(), 1); CHECK(holds("v/winmm.dll", dll[1], dll_size));
    CHECK_STR(body("v/diavolo-winmm.new"), "somebody is writing"); CHECK_STR(body("v/diavolo-winmm-1-2.new"), "and another");
    done();
}

/* 백신이나 함께 켠 것이 잠깐 혼자 읽고 있으면 기다린다 */
static void dll_waits_while_somebody_holds_it(void) {
    dll_home(1);
    HANDLE h = CreateFileW(at("v/winmm.dll"), GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL); CHECK(h != INVALID_HANDLE_VALUE);
    HANDLE thread = CreateThread(NULL, 0, let_go, h, 0, NULL);
    CHECK_INT(copy_dll(), 1); CHECK(holds("v/winmm.dll", dll[1], dll_size)); CHECK(nothing_left());
    WaitForSingleObject(thread, INFINITE); CloseHandle(thread);
    done();
}

typedef struct { const wchar_t *from, *to; HANDLE go; int ok; } Copier;
static DWORD WINAPI copier(void *arg) { Copier *c = arg; WaitForSingleObject(c->go, INFINITE); c->ok = install_dll(c->from, c->to); return 0; }
/* 같은 판을 둘이 함께 켜도 둘 다 된다 */
static void dll_is_copied_by_two_at_once(void) {
    wchar_t from[600], to[600]; int failed = 0;
    dll_home(0); wcscpy(from, at("from.dll")); swprintf(to, 600, L"%lsv\\", home);
    for (int i = 0; i < 100; i++) {
        put_bytes("v/winmm.dll", dll[0], dll_size);
        HANDLE go = CreateEventW(NULL, TRUE, FALSE, NULL);
        Copier a = {from, to, go, 0}, b = a;
        HANDLE threads[2] = {CreateThread(NULL, 0, copier, &a, 0, NULL), CreateThread(NULL, 0, copier, &b, 0, NULL)};
        SetEvent(go); WaitForMultipleObjects(2, threads, TRUE, INFINITE);
        CloseHandle(threads[0]); CloseHandle(threads[1]); CloseHandle(go);
        failed += !a.ok + !b.ok + !holds("v/winmm.dll", dll[1], dll_size);
    }
    CHECK_INT(failed, 0); CHECK(nothing_left());
    done();
}

/* tests/tools/test_package.py가 배포할 압축 파일을 넘겨준다: 만드는 쪽과 까는 쪽이 맞는지 본다 */
static void installs_our_package(const wchar_t *path) {
    size_t size, n; int mine = 9; static Installed in; unsigned char *ours = file_read(path, &size); CHECK(ours != NULL); if (!ours) return;
    fresh_folder();
    CHECK_INT(install_zip(home, ours, size, &mine), INSTALL_OK); CHECK_INT(mine, 0);
    char *list = file_read(at("diavo_lang/version.txt"), &n); CHECK(list && installed_parse(list, n, &in)); free(list);
    for (int i = 0; i < in.count; i++) {                                  /* 적힌 그대로 깔렸다 */
        unsigned char sum[32] = {0}; unsigned char *data = file_read(at(in.files[i].name), &n);
        CHECK(data && crypt_sha256(data, n, sum) && !memcmp(sum, in.files[i].sha256, 32)); free(data);
        backdate(in.files[i].name);
    }
    CHECK_INT(install_zip(home, ours, size, &mine), INSTALL_OK); CHECK_INT(mine, 0); CHECK(!there("diavo_lang/mine"));
    for (int i = 0; i < in.count; i++) CHECK(same_time(in.files[i].name));
    /* 끝에 한 바이트가 더 있는 것은 「옛 우리 로더」다. 만든 winmm.dll에 표시가 정말 있어야 바뀐다 */
    wchar_t from[600], to[600]; wcscpy(from, at("winmm.dll")); wcscpy(to, at("v/")); folder("v"); CHECK(CopyFileW(from, at("v/winmm.dll"), TRUE));
    HANDLE f = CreateFileW(at("v/winmm.dll"), FILE_APPEND_DATA, 0, NULL, OPEN_EXISTING, 0, NULL); DWORD done_bytes;
    CHECK(WriteFile(f, "x", 1, &done_bytes, NULL)); CloseHandle(f);
    CHECK_INT(install_dll(from, to), 1);
    printf("installed: %d files, version %ls\n", in.count, in.version);
    free(ours); done();
}

static void every_move_goes_to_the_disk(void) { CHECK_INT(lax, 0); }

static int run_all(void) {
    listing(old_list, "2026.12.4", OLD, 4); listing(new_list, "2026.12.5", NEW, 4);
    HANDLE running[2] = {launch(L"0"), launch(L"1")};
    if (!hook()) { printf("FAIL cannot hook\n"); return 1; }
    RUN(names_it_accepts) RUN(an_ordinary_update) RUN(flushes_every_new_file_before_it_swaps) RUN(installs_into_an_empty_folder) RUN(keeps_what_the_player_edited)
    RUN(leaves_an_edited_file_that_is_gone_from_the_package) RUN(without_a_good_list_every_difference_counts)
    RUN(never_removes_what_the_list_should_not_name) RUN(a_bad_package_changes_nothing) RUN(a_locked_file_undoes_everything) RUN(finishes_a_restore_it_could_not)
    RUN(the_list_goes_in_last_even_when_it_is_the_same) RUN(winmm_is_never_missing_even_read_only) RUN(a_busy_winmm_is_waited_for_not_moved_away)
    RUN(a_loaded_dll_is_replaced) RUN(a_font_the_game_has_open_is_replaced) RUN(gives_up_when_it_cannot_keep_a_copy) RUN(gives_up_when_a_folder_is_in_the_way)
    RUN(replaces_read_only_files) RUN(one_update_at_a_time) RUN(waits_for_the_lock) RUN(makes_the_update_folder_again) RUN(installs_deep_in_the_disk)
    RUN(cleaning_without_leftovers_does_nothing) RUN(puts_back_what_a_power_cut_left_aside) RUN(the_list_goes_back_first) RUN(takes_only_its_own_names_from_added)
    RUN(touches_nothing_it_cannot_read) RUN(cleaning_spares_what_it_did_not_make)
    RUN(dll_is_made_the_same) RUN(dll_of_somebody_else_stays) RUN(dll_that_is_running_is_replaced)
    RUN(dll_can_be_copied_from_the_running_one) RUN(dll_gives_up_and_changes_nothing) RUN(dll_survives_any_single_failure)
    RUN(any_single_failure_is_all_or_nothing) RUN(dll_removes_only_its_own_temp) RUN(dll_waits_while_somebody_holds_it) RUN(dll_is_copied_by_two_at_once) RUN(every_move_goes_to_the_disk)
    for (int i = 0; i < 2; i++) CHECK_INT(finished(running[i]), 0);
    printf("%d checks, %d failures\n", test_checks, test_failures);
    return test_failures != 0;
}

int main(void) {
    const wchar_t *name = _wgetenv(L"DIAVO_PART"), *package = _wgetenv(L"DIAVO_ZIP");
    setvbuf(stdout, NULL, name ? _IOFBF : _IONBF, name ? 1 << 16 : 0);     /* 함께 도는 것의 글은 한 덩어리로 */
    if (name) return part(name);
    if (!package) return run_all();
    installs_our_package(package);
    printf("%d checks, %d failures\n", test_checks, test_failures);
    return test_failures != 0;
}
