/* 업데이트 확인과 설치의 창 없는 부분. 파일 이름에 update가 들어가면 Windows가 설치 프로그램으로 보고 켜 주지 않는다 */
#include "test.h"
#include "crypt.h"
#include "folder.h"
#include "install.h"
#include "lang.h"
#include "settings.h"
#include "signing.h"
#include "update.h"
#include <stdlib.h>

static wchar_t ini[MAX_PATH], root[MAX_PATH];

static void write_file(const char *text) { FILE *f = _wfopen(ini, L"wb"); fputs(text, f); fclose(f); }
static const char *read_file(void) {
    static char b[4096]; FILE *f = _wfopen(ini, L"rb"); if (!f) return ""; b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f); return b;
}
static void checks_unless_it_is_turned_off(void) {
    CHECK_INT(update_checks(), 1);                                                          /* 파일이 없다 */
    write_file("[update]\r\ncheck=off\r\n"); CHECK_INT(update_checks(), 0);
    write_file("[update]\r\ncheck=OFF\r\n"); CHECK_INT(update_checks(), 0);
    write_file("[update]\r\ncheck=on\r\n"); CHECK_INT(update_checks(), 1);
    write_file("[update]\r\ncheck=\r\n[loader]\r\ncheck=off\r\n"); CHECK_INT(update_checks(), 1);
}
static void writes_the_choice_down(void) {
    update_set_checks(0); CHECK_INT(update_checks(), 0); CHECK(strstr(read_file(), "check=off"));
    update_set_checks(1); CHECK_INT(update_checks(), 1); CHECK(strstr(read_file(), "check=on"));
}
static void follows_the_choice_when_it_cannot_be_saved(void) {
    SetFileAttributesW(ini, FILE_ATTRIBUTE_READONLY);
    update_set_checks(0); CHECK_INT(update_checks(), 0);                                    /* 끈 것은 이번에도 꺼진 것이다 */
    update_set_checks(1); CHECK_INT(update_checks(), 1);
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL);
}
static void asks_the_server_once_a_day(void) {
    write_file("");
    CHECK_INT(update_due(L"20261226"), 1);
    update_answered(L"20261226"); CHECK_INT(update_due(L"20261226"), 0); CHECK(strstr(read_file(), "day=20261226"));
    CHECK_INT(update_due(L"20261227"), 1);                                                  /* 다음 날 */
    update_set_checks(0); CHECK_INT(update_due(L"20261227"), 0); update_set_checks(1);
}

/* ---- 임시 게임 폴더. home\diavo_lang과, 넣은 옛 버전의 home\versions\x ---- */
static const wchar_t *at(const char *name) {
    static wchar_t out[4][600]; static int turn; wchar_t *p = out[turn = (turn + 1) % 4];
    swprintf(p, 600, L"%ls%hs", root, name);
    for (wchar_t *c = p; *c; c++) if (*c == L'/') *c = L'\\';
    return p;
}
static void put(const char *name, const void *data, size_t size) {
    HANDLE f = CreateFileW(at(name), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); DWORD done;
    CHECK(f != INVALID_HANDLE_VALUE); CHECK(WriteFile(f, data, (DWORD)size, &done, NULL)); CloseHandle(f);
}
static void put_text(const char *name, const char *text) { put(name, text, strlen(text)); }
static const wchar_t OURS[] = L"Diavolo multi-language loader";        /* 이것이 든 winmm.dll만 우리 것으로 보고 바꾼다 */
static const char *body(const char *name) {
    static char out[4][1024]; static int turn; char *p = out[turn = (turn + 1) % 4];
    FILE *f = _wfopen(at(name), L"rb"); if (!f) return "<none>";
    p[fread(p, 1, 1023, f)] = 0; fclose(f);
    return p;
}
/* 만든 임시 폴더를 읽기 전용까지 지운다 */
static void wipe(const wchar_t *dir) {
    WIN32_FIND_DATAW d; wchar_t pattern[MAX_PATH], path[MAX_PATH];
    swprintf(pattern, MAX_PATH, L"%ls*", dir);
    HANDLE h = FindFirstFileW(pattern, &d);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(d.cFileName, L".") || !wcscmp(d.cFileName, L"..")) continue;
            swprintf(path, MAX_PATH, L"%ls%ls", dir, d.cFileName);
            if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { wcscat(path, L"\\"); wipe(path); }
            else { SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL); DeleteFileW(path); }
        } while (FindNextFileW(h, &d));
        FindClose(h);
    }
    RemoveDirectoryW(dir);
}
/* shelved면 versions\x의 게임이 켜진 것으로 본다. ko.txt의 버전은 2026.12.3, en.txt는 2026.12.10 */
static void game_folder(int shelved) {
    static int made; wchar_t temp[MAX_PATH]; GetTempPathW(MAX_PATH, temp);
    if (made) wipe(root);
    swprintf(root, MAX_PATH, L"%lsdiavo-autocheck-%lu-%d\\", temp, GetCurrentProcessId(), ++made); CreateDirectoryW(root, NULL);
    CreateDirectoryW(at("diavo_lang"), NULL); CreateDirectoryW(at("versions"), NULL); CreateDirectoryW(at("versions/x"), NULL);
    put_text("winmm.dll", "old dll"); put("versions/x/winmm.dll", OURS, sizeof OURS);
    folder_at(at(shelved ? "versions/x/winmm.dll" : "winmm.dll"));
}
static void translations(void) {
    put_text("diavo_lang/ko.txt", "# language: ko\n# name: 한국어\n# version: 2026.12.3\nあ\t나\n");
    put_text("diavo_lang/en.txt", "# language: en\n# name: English\n# version: 2026.12.10\nあ\ta\n");
    lang_load_all(folder_lang(L""));
}
static void knows_the_installed_version(void) {
    wchar_t v[24];
    game_folder(0); translations();
    update_installed(folder_home(L""), v); CHECK(!wcscmp(v, L"2026.12.10"));                 /* 목록이 없으면 번역 가운데 가장 높은 것 */
    put_text("diavo_lang/version.txt", "version: 2026.12.4\n");
    update_installed(folder_home(L""), v); CHECK(!wcscmp(v, L"2026.12.4"));                  /* 있으면 그것 */
    put_text("diavo_lang/version.txt", "garbage");
    update_installed(folder_home(L""), v); CHECK(!wcscmp(v, L"2026.12.10"));
}

/* ---- 받아 온 update.txt ---- */
static Signer signer;
static unsigned char package[4096]; static size_t package_size;
static size_t announcement(char *out, const char *head, const char *version, const unsigned char *zip, size_t size) {
    unsigned char sum[32], sig[64]; CHECK(crypt_sha256(zip, size, sum));
    int n = sprintf(out, "%s\nversion: %s\nfile: diavolo-multilang-%s.zip\nsize: %zu\nsha256: ", head, version, version, size);
    for (int i = 0; i < 32; i++) n += sprintf(out + n, "%02x", sum[i]);
    n += sprintf(out + n, "\nko: 새 소식\nen: News\n");
    CHECK(signer_sign(&signer, out, n, sig));
    n += sprintf(out + n, "sign: ");
    for (int i = 0; i < 64; i++) n += sprintf(out + n, "%02x", sig[i]);
    n += sprintf(out + n, "\n");
    return n;
}
static UpdateResult judged(const char *head, const char *version, const char *installed, News *news) {
    char text[1024]; wchar_t wide[24]; size_t n = announcement(text, head, version, (const unsigned char *)"zip", 3);
    swprintf(wide, 24, L"%hs", installed);
    return update_judge((const unsigned char *)text, n, signer.open, "ko", wide, news);
}
static void decides_what_to_do_with_the_answer(void) {
    News news; const char *head = "diavolo-multilang update 1";
    CHECK_INT(update_judge(NULL, 0, signer.open, "ko", L"2026.12.4", &news), UPDATE_NO_LINE);
    CHECK_INT(judged(head, "2026.12.5", "2026.12.4", &news), UPDATE_NEWER);
    CHECK(!wcscmp(news.version, L"2026.12.5")); CHECK(!wcscmp(news.notes[0], L"새 소식")); CHECK_INT(news.size, 3);
    CHECK_INT(judged(head, "2026.12.5", "2026.12.5", &news), UPDATE_LATEST);
    CHECK_INT(judged(head, "2026.12.5", "2026.12.10", &news), UPDATE_LATEST);
    CHECK_INT(judged(head, "2026.12.5", "", &news), UPDATE_NEWER);                          /* 무엇이 깔렸는지 모른다 */
    CHECK_INT(judged("diavolo-multilang update 2", "2026.12.5", "2026.12.4", &news), UPDATE_BY_HAND);
    char text[1024]; size_t n = announcement(text, head, "2026.12.5", (const unsigned char *)"zip", 3);
    text[n - 3] = text[n - 3] == '0' ? '1' : '0';                                           /* 서명이 틀리다 */
    CHECK_INT(update_judge((const unsigned char *)text, n, signer.open, "ko", L"2026.12.4", &news), UPDATE_BAD);
    CHECK_INT(news.size, 0);
}

/* ---- 받은 압축 파일 (압축하지 않는 항목) ---- */
static void number(unsigned v, int n) { while (n--) { package[package_size++] = (unsigned char)v; v >>= 8; } }
static void raw(const char *t, size_t n) { memcpy(package + package_size, t, n); package_size += n; }
static unsigned crc32(const char *p, size_t n) {
    unsigned crc = ~0u;
    while (n--) { crc ^= (unsigned char)*p++; for (int k = 0; k < 8; k++) crc = crc >> 1 ^ (0xEDB88320 & (0u - (crc & 1))); }
    return ~crc;
}
static void pack(const char *const (*item)[2], int count) {
    size_t where[8]; package_size = 0;
    for (int i = 0; i < count; i++) {
        size_t n = strlen(item[i][1]), name = strlen(item[i][0]); where[i] = package_size;
        number(0x04034b50, 4); number(20, 2); number(0, 4); number(0, 4); number(crc32(item[i][1], n), 4); number((unsigned)n, 4); number((unsigned)n, 4); number((unsigned)name, 4);
        raw(item[i][0], name); raw(item[i][1], n);
    }
    size_t list = package_size;
    for (int i = 0; i < count; i++) {
        size_t n = strlen(item[i][1]), name = strlen(item[i][0]);
        number(0x02014b50, 4); number(20, 2); number(20, 2); number(0, 4); number(0, 4); number(crc32(item[i][1], n), 4); number((unsigned)n, 4); number((unsigned)n, 4);
        number((unsigned)name, 2); number(0, 4); number(0, 4); number(0, 4); number((unsigned)where[i], 4); raw(item[i][0], name);
    }
    size_t length = package_size - list;
    number(0x06054b50, 4); number(0, 4); number(count, 2); number(count, 2); number((unsigned)length, 4); number((unsigned)list, 4); number(0, 2);
}
/* 새 판: winmm.dll, ko.txt와 그것들을 적은 version.txt. 알린 것(news)도 그것에 맞춘다 */
static void new_release(News *news, const char *version) {
    static char list[512]; unsigned char sum[32];
    const char *item[3][2] = {{"winmm.dll", "new dll"}, {"diavo_lang/ko.txt", "new words"}, {"diavo_lang/version.txt", list}};
    int n = sprintf(list, "version: %s\n", version);
    for (int i = 0; i < 2; i++) {
        CHECK(crypt_sha256(item[i][1], strlen(item[i][1]), sum));
        for (int k = 0; k < 32; k++) n += sprintf(list + n, "%02x", sum[k]);
        n += sprintf(list + n, "  %s\n", item[i][0]);
    }
    pack(item, 3);
    memset(news, 0, sizeof *news); swprintf(news->version, 24, L"%hs", version); news->size = (unsigned)package_size;
    CHECK(crypt_sha256(package, package_size, news->sha256));
}
static void installed_old(int shelved) { game_folder(shelved); put_text("diavo_lang/version.txt", "version: 2026.12.4\n"); put_text("diavo_lang/ko.txt", "old words"); }
static void untouched(void) { CHECK_STR(body("diavo_lang/ko.txt"), "old words"); CHECK_STR(body("winmm.dll"), "old dll"); }
static void installs_only_what_was_announced(void) {
    News news; int kept;
    installed_old(0); new_release(&news, "2026.12.5");
    news.size++; CHECK_INT(update_apply(&news, package, package_size, &kept), UPDATE_BAD); news.size--; untouched();
    news.sha256[5] ^= 1; CHECK_INT(update_apply(&news, package, package_size, &kept), UPDATE_BAD); news.sha256[5] ^= 1; untouched();
    new_release(&news, "2026.12.4"); CHECK_INT(update_apply(&news, package, package_size, &kept), UPDATE_LATEST); untouched();   /* 새것이 아니다 */
    new_release(&news, "2026.12.5");
    CHECK_INT(update_apply(&news, package, package_size, &kept), UPDATE_DONE); CHECK_INT(kept, 1);                   /* ko.txt는 목록에 없어 고친 것으로 본다 */
    CHECK_STR(body("diavo_lang/ko.txt"), "new words"); CHECK_STR(body("winmm.dll"), "new dll");
    CHECK_STR(body("diavo_lang/mine/ko (2026.12.4).txt"), "old words");
    CHECK_STR(body("versions/x/winmm.dll"), "D");                                           /* 켜진 자리가 아니다: 그대로(UTF-16의 첫 글자) */
}
static void a_package_it_cannot_take_or_write_changes_nothing(void) {
    News news; int kept; static const char *const wrong[1][2] = {{"diavo_lang/ko.txt", "x"}};
    installed_old(0); pack(wrong, 1);
    memset(&news, 0, sizeof news); wcscpy(news.version, L"2026.12.5"); news.size = (unsigned)package_size; CHECK(crypt_sha256(package, package_size, news.sha256));
    CHECK_INT(update_apply(&news, package, package_size, &kept), UPDATE_BAD); untouched();   /* winmm.dll이 없는 묶음 */
    new_release(&news, "2026.12.5");
    HANDLE held = CreateFileW(at("diavo_lang/ko.txt"), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    CHECK_INT(update_apply(&news, package, package_size, &kept), UPDATE_BLOCKED);
    CloseHandle(held); untouched();
}
static void brings_the_loader_to_the_version_it_was_started_from(void) {
    News news; int kept;
    installed_old(1); new_release(&news, "2026.12.5");
    CHECK_INT(update_apply(&news, package, package_size, &kept), UPDATE_DONE);
    CHECK_STR(body("versions/x/winmm.dll"), "new dll"); CHECK_STR(body("winmm.dll"), "new dll");
}

/* versions의 게임을 업데이트하면 켜져 있던 로더가 winmm.old로 남는다. 다음에 그 버전을 켤 때 우리 것만 지운다 */
static void removes_only_its_own_old_loader(void) {
    game_folder(1);
    put("versions/x/winmm.old", OURS, sizeof OURS);
    install_forget_old(at("versions/x/"));
    CHECK(GetFileAttributesW(at("versions/x/winmm.old")) == INVALID_FILE_ATTRIBUTES);
    put_text("versions/x/winmm.old", "somebody else's");
    install_forget_old(at("versions/x/"));
    CHECK_STR(body("versions/x/winmm.old"), "somebody else's");
}

static void prepare(void) {
    GetTempPathW(MAX_PATH, ini); wcscat(ini, L"diavo-update-settings.ini");
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL); DeleteFileW(ini); settings_open(ini);
    CHECK(signer_new(&signer));
}
TEST_MAIN(prepare(); RUN(checks_unless_it_is_turned_off) RUN(writes_the_choice_down) RUN(follows_the_choice_when_it_cannot_be_saved) RUN(asks_the_server_once_a_day)
    RUN(knows_the_installed_version) RUN(decides_what_to_do_with_the_answer) RUN(installs_only_what_was_announced)
    RUN(a_package_it_cannot_take_or_write_changes_nothing) RUN(brings_the_loader_to_the_version_it_was_started_from)
    RUN(removes_only_its_own_old_loader) wipe(root);)
