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
static int armed, calls, fail_at, fail_rest, crash_at, no_links, held_list;
static int stop(void) {                                       /* 이번 부름을 실패시켜야 하면 1 */
    if (!armed) return 0;
    calls++;
    if (crash_at == calls) TerminateProcess(GetCurrentProcess(), 77);
    if (!fail_at || (calls != fail_at && !(fail_rest && calls > fail_at))) return 0;
    SetLastError(ERROR_DISK_FULL);
    return 1;
}
#define HOOK(ret, name, params, args, failed) static ret (WINAPI *real_##name) params; \
    static ret WINAPI my_##name params { if (stop()) return failed; return real_##name args; }
static int flushes, last_flush, first_swap;                   /* 새 파일이 디스크에 닿기 전에 바꾸기 시작하지 않는지 */
/* 정말로 전원을 끄지는 않으므로 디스크까지 내려보내기를 기다리지 않는다. 시험이 30초 안에 끝나야 한다 */
static BOOL (WINAPI *real_MoveFileExW)(LPCWSTR, LPCWSTR, DWORD);
static const wchar_t *stuck; static HANDLE grabbed;          /* 이 이름의 파일이 놓이자마자 누가 잡는다(백신 같은 것) */
static BOOL WINAPI my_MoveFileExW(LPCWSTR a, LPCWSTR b, DWORD f) {
    if (stop()) return FALSE;
    if (!first_swap) first_swap = calls;
    BOOL moved = real_MoveFileExW(a, b, f & ~MOVEFILE_WRITE_THROUGH);
    if (moved && stuck && !grabbed && wcsstr(b, stuck) && !wcsstr(b, L"\\update\\")) grabbed = CreateFileW(b, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    return moved;
}
static BOOL (WINAPI *real_FlushFileBuffers)(HANDLE);
static BOOL WINAPI my_FlushFileBuffers(HANDLE f) {
    if (stop()) return FALSE;
    if (armed) { flushes++; last_flush = calls; }
    return TRUE;
}
HOOK(BOOL, DeleteFileW, (LPCWSTR a), (a), FALSE)
HOOK(BOOL, RemoveDirectoryW, (LPCWSTR a), (a), FALSE)
HOOK(BOOL, CreateDirectoryW, (LPCWSTR a, LPSECURITY_ATTRIBUTES s), (a, s), FALSE)
HOOK(BOOL, WriteFile, (HANDLE f, LPCVOID d, DWORD n, LPDWORD w, LPOVERLAPPED o), (f, d, n, w, o), FALSE)
static BOOL (WINAPI *real_CreateHardLinkW)(LPCWSTR, LPCWSTR, LPSECURITY_ATTRIBUTES);
static BOOL WINAPI my_CreateHardLinkW(LPCWSTR a, LPCWSTR b, LPSECURITY_ATTRIBUTES s) {
    if (no_links) { SetLastError(ERROR_INVALID_FUNCTION); return FALSE; }       /* FAT처럼 하드 링크가 없는 디스크 */
    if (stop()) return FALSE;
    if (!first_swap) first_swap = calls;
    return real_CreateHardLinkW(a, b, s);
}
static HANDLE (WINAPI *real_CreateFileW)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static HANDLE WINAPI my_CreateFileW(LPCWSTR a, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES s, DWORD how, DWORD flags, HANDLE like) {
    if (access & GENERIC_WRITE && stop()) return INVALID_HANDLE_VALUE;
    return real_CreateFileW(a, access, share, s, how, flags, like);
}
#define ON(name) (MH_CreateHookApi(L"kernel32", #name, (void *)my_##name, (void **)&real_##name) == MH_OK)
static int hook(void) {
    return MH_Initialize() == MH_OK && ON(MoveFileExW) && ON(DeleteFileW) && ON(RemoveDirectoryW) && ON(CreateDirectoryW)
        && ON(WriteFile) && ON(FlushFileBuffers) && ON(CreateHardLinkW) && ON(CreateFileW) && MH_EnableHook(MH_ALL_HOOKS) == MH_OK;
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
static void fresh_folder(void) {
    static int made; wchar_t temp[MAX_PATH]; GetTempPathW(MAX_PATH, temp);
    swprintf(home, MAX_PATH, L"%lsdiavo-install-%lu-%d\\", temp, GetCurrentProcessId(), ++made);
    CreateDirectoryW(home, NULL);
}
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
        if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..")) continue;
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
static char old_list[1024], new_list[1024];
#define EDITED "ko old, edited by the player"
#define COPY "diavo_lang/mine/ko (2026.12.4).txt"

static void fresh_home(void) {
    fresh_folder(); folder("diavo_lang");
    for (int i = 0; i < 4; i++) put_text(OLD[i].name, OLD[i].body);
    for (int i = 0; i < 6; i++) put_text(PLAYER[i].name, PLAYER[i].body);
    put_text("diavo_lang/version.txt", old_list);
}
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
    CHECK_INT(flushes, 5);                                               /* 고친 파일의 사본과 새 파일 넷 */
    CHECK(first_swap && last_flush < first_swap);
    done();
}

static void installs_into_an_empty_folder(void) {
    int mine; fresh_folder();
    CHECK_INT(update(&mine), INSTALL_OK); CHECK_INT(mine, 0);
    CHECK_STR(body("winmm.dll"), "new dll"); CHECK_STR(body("diavo_lang/ko.txt"), "ko new"); CHECK(!there("diavo_lang/update"));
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
}

/* 새 파일을 놓자마자 백신 같은 것이 잡으면 되돌리지 못한다. 그때는 고친 파일의 사본이 플레이어의 것을 지킨다 */
static void keeps_the_copy_when_it_cannot_undo(void) {
    int mine = 9;
    fresh_home(); put_text("diavo_lang/ko.txt", EDITED);
    HANDLE h = grab("diavo_lang/version.txt"); stuck = L"\\ko.txt";
    CHECK_INT(update(&mine), INSTALL_CANNOT_WRITE); CHECK_INT(mine, 0);
    CHECK(grabbed && grabbed != INVALID_HANDLE_VALUE);
    CloseHandle(grabbed); grabbed = NULL; stuck = NULL; CloseHandle(h);
    CHECK_STR(body("diavo_lang/ko.txt"), "ko new"); CHECK_STR(body("winmm.dll"), "old dll"); CHECK_STR(body(COPY), EDITED);
    install_clean(home); check_sound(0); check_finishes(0);
    done();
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
    strcpy(before, tree(0));
    CHECK_INT(update(&mine), INSTALL_CANNOT_WRITE); install_clean(home);
    CHECK_STR(tree(0), before); CHECK_STR(body("diavo_lang/update/1/old/winmm.dll"), "kept");   /* 남이 바꾸는 중이면 손대지 않는다 */
    CloseHandle(h); install_clean(home); CHECK(!there("diavo_lang/update"));
    /* 우리도 혼자 잡아야 잠금이다: 함께 쓰기를 허락하며 잡은 것이 있어도 물러난다 */
    folder("diavo_lang/update");
    h = CreateFileW(at("diavo_lang/update/lock"), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_ALWAYS, 0, NULL);
    CHECK_INT(update(&mine), INSTALL_CANNOT_WRITE); CHECK_STR(body("winmm.dll"), "old dll");
    CloseHandle(h);
    done();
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
    if (cut) { snprintf(path, sizeof path, "diavo_lang/update/%s/new/diavo_lang/version.txt", run); put_text(path, "new list"); }
    snprintf(path, sizeof path, "diavo_lang/update/%s/old/%s", run, name); put_text(path, old);
}

static void puts_back_what_a_power_cut_left_aside(void) {
    fresh_home();
    DeleteFileW(at("diavo_lang/ko.txt")); DeleteFileW(at("winmm.dll"));
    leftover("1", 1, "diavo_lang/ko.txt", "older"); leftover("2", 1, "diavo_lang/ko.txt", "newer"); leftover("10", 1, "winmm.dll", "dll");
    install_clean(home);
    CHECK_STR(body("diavo_lang/ko.txt"), "newer"); CHECK_STR(body("winmm.dll"), "dll"); CHECK(!there("diavo_lang/update"));
    /* 끝난 것에서는 돌려놓지 않는다: 새 판에서 뺀 파일이다 */
    DeleteFileW(at("diavo_lang/old.ttf")); leftover("1", 0, "diavo_lang/old.ttf", "old font");
    install_clean(home);
    CHECK(!there("diavo_lang/old.ttf")); CHECK(!there("diavo_lang/update"));
    done();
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
static int one_of(const char *name, const char *a, const char *b) { const char *is = body(name); return !strcmp(is, a) || !strcmp(is, b); }
/* 무슨 일이 있었든 치운 뒤에는 게임이 켜지고, 옛 버전이거나 새 버전이다 */
static void check_sound(int step) {
    int before = test_failures;
    CHECK(one_of("winmm.dll", "old dll", "new dll"));
    CHECK(one_of("diavo_lang/ko.txt", EDITED, "ko new"));
    CHECK_STR(body("diavo_lang/en.txt"), "en same");
    CHECK(one_of("diavo_lang/new.ttf", "<none>", "new font"));
    CHECK(one_of("diavo_lang/version.txt", old_list, new_list));
    if (!strcmp(body("diavo_lang/version.txt"), old_list)) CHECK_STR(body("diavo_lang/old.ttf"), "old font");
    else { CHECK_STR(body("winmm.dll"), "new dll"); CHECK_STR(body("diavo_lang/ko.txt"), "ko new"); CHECK_STR(body("diavo_lang/new.ttf"), "new font"); }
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
}

static void a_disk_that_stops_working_leaves_a_sound_folder(void) {
    for (int links = 0; links < 2; links++) {
        no_links = !links;
        int reached = 1, n = 0;
        while (reached) {
            int mine;
            fresh_home(); put_text("diavo_lang/ko.txt", EDITED); pack_new();
            arm(++n, 1); install_zip(home, zip, zip_size, &mine); reached = disarm();
            CHECK(kept_somewhere(EDITED));
            install_clean(home); check_sound(n); check_finishes(n);
            done();
        }
        CHECK(n > 25);
        no_links = 0;
    }
}

/* 시험 프로그램을 하나 더 켜서 step번째 부름 앞에서 죽게 한다. 환경 변수는 켜는 순간에 베껴지므로 여럿을 함께 켤 수 있다 */
static HANDLE start_cut(int step) {
    wchar_t self[MAX_PATH], number[16]; STARTUPINFOW si = {.cb = sizeof si}; PROCESS_INFORMATION pi = {0};
    GetModuleFileNameW(NULL, self, MAX_PATH); swprintf(number, 16, L"%d", step);
    SetEnvironmentVariableW(L"DIAVO_CUT", number); SetEnvironmentVariableW(L"DIAVO_CUT_HOME", home);
    SetEnvironmentVariableW(L"DIAVO_CUT_NOLINK", no_links ? L"1" : NULL); SetEnvironmentVariableW(L"DIAVO_CUT_LOCK", held_list ? L"1" : NULL);
    CHECK(CreateProcessW(self, NULL, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi));
    SetEnvironmentVariableW(L"DIAVO_CUT", NULL); CloseHandle(pi.hThread);
    return pi.hProcess;
}
static int was_cut(HANDLE p) {                                /* 죽었으면 1. 부름이 그보다 적어 끝까지 갔으면 0 */
    DWORD code = 1;
    WaitForSingleObject(p, 20000); GetExitCodeProcess(p, &code); CloseHandle(p);
    CHECK(code == 0 || code == 77);
    return code == 77;
}
static int child(const wchar_t *step) {
    wcsncpy(home, _wgetenv(L"DIAVO_CUT_HOME"), MAX_PATH - 1); no_links = getenv("DIAVO_CUT_NOLINK") != NULL;
    int mine;
    listing(old_list, "2026.12.4", OLD, 4); listing(new_list, "2026.12.5", NEW, 4); pack_new();
    if (getenv("DIAVO_CUT_LOCK") && grab("diavo_lang/version.txt") == INVALID_HANDLE_VALUE) return 3;    /* 마지막에 실패해 되돌리게 된다 */
    if (!hook()) return 2;
    crash_at = _wtoi(step); arm(0, 0);
    install_zip(home, zip, zip_size, &mine);
    return 0;
}

static void a_power_cut_at_any_step_is_repaired(void) {
    for (int way = 0; way < 4; way++) {                          /* 링크가 있는 디스크와 없는 디스크, 바꾸는 중과 되돌리는 중 */
        int links = way & 1; no_links = !links; held_list = way >> 1;
        int crashed = 1, n = 0, holes = 0;
        while (crashed) {
            wchar_t homes[8][MAX_PATH]; HANDLE running[8];
            for (int i = 0; i < 8; i++) { fresh_home(); put_text("diavo_lang/ko.txt", EDITED); wcscpy(homes[i], home); running[i] = start_cut(n + i + 1); }
            for (int i = 0; i < 8; i++) {
                wcscpy(home, homes[i]); crashed = was_cut(running[i]); n++;
                if (links) CHECK(there("winmm.dll"));            /* 없으면 게임이 번역 없이 켜지고 고칠 코드도 올라오지 않는다 */
                CHECK(kept_somewhere(EDITED));
                if (!there("winmm.dll") || !there("diavo_lang/ko.txt") || !there("diavo_lang/version.txt")) {
                    holes++;                                     /* 두 번에 옮기는 사이에 끊겼다. 치우다 또 끊겨도 된다 */
                    for (int rest = 0; !held_list && rest < 2; rest++) {          /* 치우는 일은 같으므로 바꾸던 쪽에서만 */
                        int reached = 1, m = 0;
                        while (reached) {
                            fresh_folder(); copy_tree(homes[i], home);
                            arm(++m, rest); install_clean(home); reached = disarm();
                            CHECK(kept_somewhere(EDITED));
                            install_clean(home); check_sound(n);
                            done();
                        }
                        CHECK(m > 3);
                    }
                    wcscpy(home, homes[i]);
                }
                install_clean(home); check_sound(n); check_finishes(n);
                done();
            }
        }
        CHECK(n > 25);
        CHECK(holes >= (links ? 2 : 3));                          /* ko.txt와 version.txt는 옮기는 사이에 빌 수 있고, 켤 때 돌려놓는다 */
        no_links = held_list = 0;
    }
}

/* ---- install_dll ---- */
#define MARK L"Diavolo multi-language loader"
static char dll[2][200]; static size_t dll_size;             /* 옛 것과 새 것 */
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
static int nothing_left(void) { return !there("v/winmm.old") && !there("v/diavolo-winmm.new"); }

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
        CHECK_INT(copy_dll(), 1); CHECK(holds("v/winmm.dll", dll[1], dll_size));
        CHECK(there("v/winmm.old")); CHECK(!there("v/diavolo-winmm.new"));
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
    static char before[8192];
    dll_home(0); folder("v/winmm.dll"); strcpy(before, tree(1));
    CHECK_INT(copy_dll(), 0); CHECK_STR(tree(1), before); done();
    dll_home(1); folder("v/diavolo-winmm.new"); strcpy(before, tree(1));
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
}

static void dll_survives_any_single_failure(void) {
    for (int links = 0; links < 2; links++) {
        no_links = !links;
        int reached = 1, n = 0;
        while (reached) {
            dll_home(0); real_old("v/winmm.dll");
            HMODULE loaded = LoadLibraryW(at("v/winmm.dll")); size_t size; char *old = file_read(at("v/winmm.dll"), &size);
            arm(++n, 0); int ok = copy_dll(); reached = disarm();
            CHECK(ok ? holds("v/winmm.dll", dll[1], dll_size) : holds("v/winmm.dll", old, size));
            CHECK(!there("v/diavolo-winmm.new"));
            free(old); FreeLibrary(loaded); done();
        }
        CHECK(n > 4);
        no_links = 0;
    }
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

static int run_all(void) {
    listing(old_list, "2026.12.4", OLD, 4); listing(new_list, "2026.12.5", NEW, 4);
    if (!hook()) { printf("FAIL cannot hook\n"); return 1; }
    RUN(names_it_accepts) RUN(an_ordinary_update) RUN(flushes_every_new_file_before_it_swaps) RUN(installs_into_an_empty_folder) RUN(keeps_what_the_player_edited)
    RUN(leaves_an_edited_file_that_is_gone_from_the_package) RUN(without_a_good_list_every_difference_counts)
    RUN(never_removes_what_the_list_should_not_name) RUN(a_bad_package_changes_nothing) RUN(a_locked_file_undoes_everything) RUN(keeps_the_copy_when_it_cannot_undo)
    RUN(a_loaded_dll_is_replaced) RUN(a_font_the_game_has_open_is_replaced) RUN(gives_up_when_it_cannot_keep_a_copy) RUN(gives_up_when_a_folder_is_in_the_way)
    RUN(replaces_read_only_files) RUN(one_update_at_a_time) RUN(cleaning_without_leftovers_does_nothing)
    RUN(puts_back_what_a_power_cut_left_aside) RUN(cleaning_spares_what_it_did_not_make)
    RUN(any_single_failure_is_all_or_nothing) RUN(a_disk_that_stops_working_leaves_a_sound_folder) RUN(a_power_cut_at_any_step_is_repaired)
    RUN(dll_is_made_the_same) RUN(dll_of_somebody_else_stays) RUN(dll_that_is_running_is_replaced)
    RUN(dll_can_be_copied_from_the_running_one) RUN(dll_gives_up_and_changes_nothing) RUN(dll_survives_any_single_failure)
    printf("%d checks, %d failures\n", test_checks, test_failures);
    return test_failures != 0;
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    const wchar_t *step = _wgetenv(L"DIAVO_CUT"), *package = _wgetenv(L"DIAVO_ZIP");
    if (step) return child(step);
    if (!package) return run_all();
    installs_our_package(package);
    printf("%d checks, %d failures\n", test_checks, test_failures);
    return test_failures != 0;
}
