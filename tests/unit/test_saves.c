/* 세이브 바꾸기 시험. 파일은 임시 폴더 아래에 만들고 시험마다 비운다. 기대값은 명세의 표를 그대로 옮겨 적었다 */
#include "test.h"
#include "file.h"
#include "saves.h"
#include <stdlib.h>

enum { SAVE_AT = 108566, SAVE_ROWS = 300, SAVE_BIG = 299006, SAVE_SMALL = 297806 };     /* SAVE_AT: tests/ingame/savefile.py의 PIECES 앞 30개의 합 */
static unsigned char a[SAVE_SMALL], c[SAVE_SMALL], b[SAVE_BIG], want[SAVE_BIG], back[SAVE_BIG];      /* a와 c는 -03, b는 -10 */
static unsigned seed = 1;
static wchar_t base[MAX_PATH];                                                              /* 임시 폴더 아래의 시험 폴더 */
static const unsigned char tag[] = "name";
static const FILETIME OLD = {0x12345678u, 0x01D00000u};                                     /* 건드리지 않았는지 보려고 붙이는 옛 시각 */

static void fill(unsigned char *p, size_t n) { for (size_t i = 0; i < n; i++) { seed = seed * 1103515245u + 12345u; p[i] = (unsigned char)(seed >> 16); } }
static void put32(unsigned char *p, unsigned v) { for (int i = 0; i < 4; i++) p[i] = (unsigned char)(v >> 8 * i); }

/* 명세의 표 그대로: -03의 한 칸(76바이트) → -10(80바이트) */
static void widen_row(const unsigned char *r, unsigned char *e) {
    memcpy(e, r, 36); e[36] = r[69]; memset(e + 37, 0, 3); memcpy(e + 40, r + 36, 33); memcpy(e + 73, r + 70, 6); e[79] = 0;
}
/* -10의 한 칸 → -03. 36번 자리의 정수는 부호가 있는 값으로 읽고 0~255로 자른다 */
static void narrow_row(const unsigned char *e, unsigned char *r) {
    int v; memcpy(&v, e + 36, 4);
    memcpy(r, e, 36); r[69] = v < 0 ? 0 : v > 255 ? 255 : (unsigned char)v; memcpy(r + 36, e + 40, 33); memcpy(r + 70, e + 73, 6);
}
static void widen_file(const unsigned char *old, unsigned char *out) {
    memcpy(out, old, SAVE_AT);
    for (int i = 0; i < SAVE_ROWS; i++) widen_row(old + SAVE_AT + 76 * i, out + SAVE_AT + 80 * i);
    memcpy(out + SAVE_AT + 80 * SAVE_ROWS, old + SAVE_AT + 76 * SAVE_ROWS, SAVE_SMALL - SAVE_AT - 76 * SAVE_ROWS);
}
static void narrow_file(const unsigned char *old, unsigned char *out) {
    memcpy(out, old, SAVE_AT);
    for (int i = 0; i < SAVE_ROWS; i++) narrow_row(old + SAVE_AT + 80 * i, out + SAVE_AT + 76 * i);
    memcpy(out + SAVE_AT + 76 * SAVE_ROWS, old + SAVE_AT + 80 * SAVE_ROWS, SAVE_BIG - SAVE_AT - 80 * SAVE_ROWS);
}

static void knows_the_two_builds(void) {
    CHECK_INT(saves_record(0x6162537bu), 80); CHECK_INT(saves_record(0x61583147u), 76);
    CHECK_INT(saves_record(0), 0); CHECK_INT(saves_record(0x6162537au), 0); CHECK_INT(saves_record(0x61583148u), 0);
    CHECK_INT(saves_record(0x61c94b52u), 0);                                    /* 0.16-12(The Run)는 바꾸지 않는다 */
}

static void widens_the_way_the_table_says(void) {
    size_t n = 0; unsigned char *out;
    fill(a, SAVE_SMALL); widen_file(a, want);
    out = saves_convert(a, SAVE_SMALL, 80, &n);
    CHECK(out != NULL); CHECK_INT(n, SAVE_BIG);
    if (out) {
        CHECK_INT(out[SAVE_AT + 36], a[SAVE_AT + 69]); CHECK_INT(out[SAVE_AT + 40], a[SAVE_AT + 36]);
        CHECK_INT(out[SAVE_AT + 73], a[SAVE_AT + 70]); CHECK_INT(out[SAVE_AT + 79], 0);
        CHECK(!memcmp(out, want, SAVE_BIG));
    }
    free(out);
}

static void narrows_and_clamps_the_way_the_table_says(void) {
    static const unsigned values[] = {300, 0xFFFFFFFBu, 200, 255, 0x80000000u, 0};         /* 255로, 0으로, 그대로, 그대로, 0으로, 0 */
    size_t n = 0; unsigned char *out;
    fill(b, SAVE_BIG);
    for (int i = 0; i < 6; i++) put32(b + SAVE_AT + 80 * i + 36, values[i]);
    narrow_file(b, want);
    out = saves_convert(b, SAVE_BIG, 76, &n);
    CHECK(out != NULL); CHECK_INT(n, SAVE_SMALL);
    if (out) {
        CHECK_INT(out[SAVE_AT + 69], 255); CHECK_INT(out[SAVE_AT + 76 + 69], 0); CHECK_INT(out[SAVE_AT + 152 + 69], 200);
        CHECK_INT(out[SAVE_AT + 228 + 69], 255); CHECK_INT(out[SAVE_AT + 304 + 69], 0); CHECK_INT(out[SAVE_AT + 380 + 69], 0);
        CHECK(!memcmp(out, want, SAVE_SMALL));
    }
    free(out);
}

static void round_trip_gives_the_same_bytes(void) {
    size_t n = 0, m = 0; unsigned char *wide, *again;
    fill(a, SAVE_SMALL);
    wide = saves_convert(a, SAVE_SMALL, 80, &n); CHECK(wide != NULL); CHECK_INT(n, SAVE_BIG);
    again = wide ? saves_convert(wide, n, 76, &m) : NULL;
    CHECK(again != NULL); CHECK_INT(m, SAVE_SMALL);
    CHECK(again != NULL && m == SAVE_SMALL && !memcmp(again, a, SAVE_SMALL));
    free(wide); free(again);
}

static void refuses_other_sizes_and_the_same_version(void) {
    size_t n = 0;
    CHECK(!saves_convert(a, SAVE_SMALL - 1, 80, &n)); CHECK(!saves_convert(a, SAVE_SMALL + 1, 80, &n));
    CHECK(!saves_convert(b, SAVE_BIG - 1, 76, &n)); CHECK(!saves_convert(a, 0, 80, &n));
    CHECK(!saves_convert(b, SAVE_BIG, 80, &n)); CHECK(!saves_convert(a, SAVE_SMALL, 76, &n));         /* 같은 버전이면 바꿀 것이 없다 */
    CHECK(!saves_convert(a, SAVE_SMALL, 0, &n)); CHECK(!saves_convert(a, SAVE_SMALL, 79, &n));
}

/* 임시 폴더를 비운다. 지난번 시험이 남긴 것이 있어도 된다 */
static void wipe(const wchar_t *dir) {
    WIN32_FIND_DATAW d; wchar_t pattern[MAX_PATH], path[MAX_PATH];
    swprintf(pattern, MAX_PATH, L"%ls*", dir);
    HANDLE h = FindFirstFileW(pattern, &d);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(d.cFileName, L".") || !wcscmp(d.cFileName, L"..")) continue;
        swprintf(path, MAX_PATH, L"%ls%ls", dir, d.cFileName);
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { wcscat(path, L"\\"); wipe(path); path[wcslen(path) - 1] = 0; RemoveDirectoryW(path); }
        else { SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL); DeleteFileW(path); }
    } while (FindNextFileW(h, &d));
    FindClose(h);
}
static void reset(void) { GetTempPathW(MAX_PATH, base); wcscat(base, L"diavo-saves-시험\\"); CreateDirectoryW(base, NULL); wipe(base); }
static void sub(wchar_t *out, const wchar_t *name) { swprintf(out, MAX_PATH, L"%ls%ls", base, name); CreateDirectoryW(out, NULL); wcscat(out, L"\\"); }
static void path_of(wchar_t *out, const wchar_t *dir, const wchar_t *name) { swprintf(out, MAX_PATH, L"%ls%ls", dir, name); }
static void put(const wchar_t *dir, const wchar_t *name, const unsigned char *data, size_t size) {
    wchar_t p[MAX_PATH]; path_of(p, dir, name); FILE *f = _wfopen(p, L"wb"); CHECK(f != NULL);
    if (f) { fwrite(data, 1, size, f); fclose(f); }
}
static int same(const wchar_t *dir, const wchar_t *name, const unsigned char *data, size_t size) {
    wchar_t p[MAX_PATH]; size_t got = 0; path_of(p, dir, name);
    unsigned char *now = file_read(p, &got);
    int ok = now && got == size && !memcmp(now, data, size);
    free(now); return ok;
}
static int exists(const wchar_t *dir, const wchar_t *name) { wchar_t p[MAX_PATH]; path_of(p, dir, name); return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static int untouched(const wchar_t *dir, const wchar_t *name) {
    wchar_t p[MAX_PATH]; WIN32_FILE_ATTRIBUTE_DATA d = {0}; path_of(p, dir, name);
    return GetFileAttributesExW(p, GetFileExInfoStandard, &d) && !memcmp(&d.ftLastWriteTime, &OLD, sizeof OLD);
}
static void make_old(const wchar_t *dir, const wchar_t *name) {
    wchar_t p[MAX_PATH]; path_of(p, dir, name);
    HANDLE h = CreateFileW(p, FILE_WRITE_ATTRIBUTES, 0, NULL, OPEN_EXISTING, 0, NULL); CHECK(h != INVALID_HANDLE_VALUE);
    if (h != INVALID_HANDLE_VALUE) { SetFileTime(h, NULL, NULL, &OLD); CloseHandle(h); }
}
static void lock(const wchar_t *dir, const wchar_t *name, int on) { wchar_t p[MAX_PATH]; path_of(p, dir, name); SetFileAttributesW(p, on ? FILE_ATTRIBUTE_READONLY : FILE_ATTRIBUTE_NORMAL); }
static void drop(const wchar_t *dir, const wchar_t *name) { wchar_t p[MAX_PATH]; path_of(p, dir, name); SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL); DeleteFileW(p); }
/* 600칸짜리 폴더 이름. 경로가 MAX_PATH보다 길다 */
static void long_dir(wchar_t *out, size_t n) { for (size_t i = 0; i + 2 < n; i++) out[i] = L'z'; out[n - 2] = L'\\'; out[n - 1] = 0; }

/* 01은 -03이고 01n.dat이 없다. 02는 -10이라 바꿀 것이 없다. 03은 -03이고 03n.dat이 있다. 00, 04, 05는 세이브가 아니다 */
static void mixed(const wchar_t *save) {
    fill(a, SAVE_SMALL); fill(b, SAVE_BIG); fill(c, SAVE_SMALL);
    put(save, L"01.dat", a, SAVE_SMALL); put(save, L"01e.dat", tag, 4);
    put(save, L"02.dat", b, SAVE_BIG); put(save, L"02n.dat", tag, 4);
    put(save, L"03.dat", c, SAVE_SMALL); put(save, L"03n.dat", tag, 4);
    put(save, L"00.dat", c, SAVE_SMALL); put(save, L"04.dat", a, SAVE_SMALL); put(save, L"05.dat", tag, 0);
    make_old(save, L"00.dat"); make_old(save, L"02.dat"); make_old(save, L"04.dat"); make_old(save, L"05.dat");
}
static void scene(wchar_t *save, wchar_t *kept) {
    reset(); sub(save, L"save"); mixed(save);
    swprintf(kept, MAX_PATH, L"%ls%ls\\", base, L"kept\\2026-12-26 153012");                 /* 아직 없는 폴더. 위의 kept도 없다 */
}

static void record_zero_does_nothing(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH];
    scene(save, kept);
    CHECK_INT(saves_fix(save, kept, 0), 0);
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(!exists(base, L"kept"));
}

static void converts_the_slots_that_need_it(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH], again[MAX_PATH];
    scene(save, kept);
    CHECK_INT(saves_fix(save, kept, 80), 2);
    widen_file(a, want); CHECK(same(save, L"01.dat", want, SAVE_BIG));
    widen_file(c, back); CHECK(same(save, L"03.dat", back, SAVE_BIG));
    CHECK(same(save, L"02.dat", b, SAVE_BIG)); CHECK(same(save, L"00.dat", c, SAVE_SMALL));
    CHECK(same(save, L"04.dat", a, SAVE_SMALL)); CHECK(same(save, L"05.dat", tag, 0));
    CHECK(untouched(save, L"00.dat")); CHECK(untouched(save, L"02.dat")); CHECK(untouched(save, L"04.dat")); CHECK(untouched(save, L"05.dat"));
    CHECK(same(kept, L"01.dat", a, SAVE_SMALL)); CHECK(same(kept, L"01e.dat", tag, 4)); CHECK(!exists(kept, L"01n.dat"));
    CHECK(same(kept, L"03.dat", c, SAVE_SMALL)); CHECK(same(kept, L"03n.dat", tag, 4)); CHECK(!exists(kept, L"03e.dat"));
    CHECK(!exists(kept, L"02.dat")); CHECK(!exists(save, L"01.dat.tmp")); CHECK(!exists(save, L"03.dat.tmp"));
    swprintf(again, MAX_PATH, L"%ls%ls\\", base, L"again");
    CHECK_INT(saves_fix(save, again, 80), 0); CHECK(!exists(base, L"again"));                 /* 두 번째는 아무것도 하지 않는다 */
}

static void flips_back_with_the_other_record(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH], other[MAX_PATH];
    scene(save, kept);
    CHECK_INT(saves_fix(save, kept, 80), 2);
    swprintf(other, MAX_PATH, L"%ls%ls\\", base, L"other");
    CHECK_INT(saves_fix(save, other, 76), 3);
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL));
    narrow_file(b, want); CHECK(same(save, L"02.dat", want, SAVE_SMALL)); CHECK(same(other, L"02.dat", b, SAVE_BIG));
}

static void refuses_a_locked_save_and_changes_nothing(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH];
    scene(save, kept); lock(save, L"03.dat", 1);
    CHECK_INT(saves_fix(save, kept, 80), -1);
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL));
    CHECK(!exists(save, L"01.dat.tmp")); CHECK(!exists(base, L"kept"));
    lock(save, L"03.dat", 0);
    CHECK_INT(saves_fix(save, kept, 80), 2);
    widen_file(c, back); CHECK(same(save, L"03.dat", back, SAVE_BIG));
}

static void a_copy_that_fails_undoes_the_others(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH], leaf[MAX_PATH];
    scene(save, kept);
    swprintf(leaf, MAX_PATH, L"%ls%ls", base, L"kept"); CreateDirectoryW(leaf, NULL);
    wcscpy(leaf, kept); leaf[wcslen(leaf) - 1] = 0; CreateDirectoryW(leaf, NULL);
    put(kept, L"03.dat", tag, 4);                                                               /* 03의 백업 자리에 이미 파일이 있다 */
    CHECK_INT(saves_fix(save, kept, 80), -1);
    CHECK(!exists(kept, L"01.dat")); CHECK(!exists(kept, L"01e.dat"));                          /* 01의 백업은 되돌린다 */
    CHECK(same(kept, L"03.dat", tag, 4));                                                       /* 남이 만든 파일은 건드리지 않는다 */
    CHECK(exists(base, L"kept\\2026-12-26 153012"));                                            /* 시험이 먼저 만든 폴더는 남긴다 */
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL)); CHECK(!exists(save, L"01.dat.tmp"));
}

static void kept_that_cannot_be_made(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH];
    scene(save, kept); put(base, L"blocker", tag, 4);
    swprintf(kept, MAX_PATH, L"%ls%ls\\2026-12-26 153012\\", base, L"blocker");                  /* 폴더 자리에 파일이 있다 */
    CHECK_INT(saves_fix(save, kept, 80), -1);
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL));
    CHECK(same(base, L"blocker", tag, 4)); CHECK(!exists(save, L"01.dat.tmp"));
}

/* 다른 프로그램이 임시 파일을 열고 있다. 지울 수도 쓸 수도 없다 */
static void a_temp_that_cannot_be_written(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH], p[MAX_PATH]; HANDLE h;
    scene(save, kept); put(save, L"03.dat.tmp", tag, 4); path_of(p, save, L"03.dat.tmp");
    h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); CHECK(h != INVALID_HANDLE_VALUE);
    CHECK_INT(saves_fix(save, kept, 80), -1);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL));
    CHECK(!exists(save, L"01.dat.tmp")); CHECK(!exists(kept, L"01.dat")); CHECK(!exists(kept, L"03.dat"));
    CHECK(!exists(base, L"kept\\2026-12-26 153012"));                                           /* 새로 만든 폴더는 지운다 */
    CHECK(!exists(base, L"kept"));                                                              /* 그 위에 우리가 만든 폴더도 지운다 */
}

/* 지난번에 남은 숨은 읽기 전용 임시 파일은 지우고 다시 쓴다 */
static void a_leftover_temp_is_cleared_before_writing(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH], p[MAX_PATH];
    scene(save, kept); put(save, L"01.dat.tmp", tag, 4); path_of(p, save, L"01.dat.tmp");
    SetFileAttributesW(p, FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN);
    CHECK_INT(saves_fix(save, kept, 80), 2);
    widen_file(a, want); CHECK(same(save, L"01.dat", want, SAVE_BIG)); CHECK(!exists(save, L"01.dat.tmp"));
}

/* 두 번 부르기: 두 번째가 첫 번째 일이 끝나기 전에 들어와도 두 번 바꾸지 않는다 */
typedef struct { const wchar_t *save, *kept; const SavesIo *io; int delay, result; } Start;
static DWORD WINAPI start_fix(void *p) {
    Start *s = p; Sleep(s->delay); s->result = saves_fix_with(s->save, s->kept, 80, s->io); return 0;
}
static void two_starts_at_staggered_times(void) {
    static const int delays[] = {0, 1, 2, 3, 4, 5, 7, 9, 12, 15, 20, 30, 60};            /* 겹치는 간격만 본다. 한 번 바꾸는 데 수십 밀리초 */
    wchar_t save[MAX_PATH], keep1[MAX_PATH], keep2[MAX_PATH];
    for (size_t k = 0; k < sizeof delays / sizeof delays[0]; k++) {
        Start s[2] = {{NULL, NULL, &saves_real_io, 0, -9}, {NULL, NULL, &saves_real_io, 0, -9}}; HANDLE t[2];
        scene(save, keep1); swprintf(keep2, MAX_PATH, L"%ls%ls\\", base, L"kept\\second");
        s[0].save = s[1].save = save; s[0].kept = keep1; s[1].kept = keep2; s[1].delay = delays[k];
        for (int i = 0; i < 2; i++) t[i] = CreateThread(NULL, 0, start_fix, &s[i], 0, NULL);
        for (int i = 0; i < 2; i++) { CHECK(t[i] != NULL); if (t[i]) { WaitForSingleObject(t[i], 20000); CloseHandle(t[i]); } }
        CHECK_INT(s[0].result + s[1].result, 2);
        widen_file(a, want); widen_file(c, back);
        CHECK(same(save, L"01.dat", want, SAVE_BIG) || same(save, L"01.dat", a, SAVE_SMALL));   /* 바뀌었거나 원래 그대로다. 망가지면 안 된다 */
        CHECK(same(save, L"03.dat", back, SAVE_BIG) || same(save, L"03.dat", c, SAVE_SMALL));
        CHECK(same(save, L"02.dat", b, SAVE_BIG)); CHECK(!exists(save, L"01.dat.tmp")); CHECK(!exists(save, L"03.dat.tmp"));
        if (same(save, L"01.dat", want, SAVE_BIG)) CHECK(same(keep1, L"01.dat", a, SAVE_SMALL) || same(keep2, L"01.dat", a, SAVE_SMALL));   /* 바뀌었으면 원래 것이 어딘가 남아 있다 */
    }
}

/* 다른 프로그램이 세이브를 열고 있으면 mutex를 얻은 뒤에도 아무것도 바꾸지 않는다. 기다림이 다 되면 -1 */
static void a_start_that_cannot_get_the_lock_gives_up(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH]; SavesIo io = saves_real_io; Start s = {NULL, NULL, NULL, 0, -9}; HANDLE t, m; DWORD began, took;
    scene(save, kept);
    CHECK_INT(saves_real_io.wait_ms, 10000);                                                    /* 실제 게임은 10초를 기다린다 */
    io.wait_ms = 200;
    m = CreateMutexW(NULL, FALSE, L"Local\\diavo-saves"); CHECK(m != NULL);
    if (m) CHECK(WaitForSingleObject(m, 1000) == WAIT_OBJECT_0);                                /* 이 시험이 먼저 잡고 있다 */
    s.save = save; s.kept = kept; s.io = &io;
    began = GetTickCount();
    t = CreateThread(NULL, 0, start_fix, &s, 0, NULL); CHECK(t != NULL);
    if (t) { WaitForSingleObject(t, 30000); CloseHandle(t); }
    took = GetTickCount() - began;
    CHECK(took >= 150 && took < 2000);
    CHECK_INT(s.result, -1);
    if (m) { ReleaseMutex(m); CloseHandle(m); }
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL)); CHECK(!exists(base, L"kept"));
}

/* 풀지 않고 끝난 호출의 mutex는 버려진 것이다. 다음 호출은 그것을 얻고 정상으로 바꾼다 */
static HANDLE abandoned;
static int abandoned_owned;
static DWORD WINAPI abandon_lock(void *p) {
    (void)p;
    abandoned = CreateMutexW(NULL, FALSE, L"Local\\diavo-saves");
    abandoned_owned = abandoned && WaitForSingleObject(abandoned, 5000) == WAIT_OBJECT_0;
    return 0;
}
static void an_abandoned_lock_is_taken_over(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH]; HANDLE t;
    scene(save, kept);
    t = CreateThread(NULL, 0, abandon_lock, NULL, 0, NULL); CHECK(t != NULL);
    if (t) { WaitForSingleObject(t, 10000); CloseHandle(t); }
    CHECK(abandoned_owned);
    CHECK_INT(saves_fix(save, kept, 80), 2);
    widen_file(a, want); CHECK(same(save, L"01.dat", want, SAVE_BIG));
    if (abandoned) CloseHandle(abandoned);
}

static void a_kept_path_that_is_too_long_changes_nothing(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH], longkept[8200]; size_t n;
    scene(save, kept);
    swprintf(longkept, 8200, L"%ls", base); n = wcslen(longkept);
    for (size_t i = 0; i < 8000; i++) longkept[n + i] = L'k';
    longkept[n + 8000] = L'\\'; longkept[n + 8001] = 0;
    CHECK_INT(saves_fix(save, longkept, 80), -1);
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL)); CHECK(!exists(base, L"kept"));
}

/* 0이면 세이브 폴더 이름이 너무 길어도 경로를 쓰지 않고 0을 돌려준다 */
static void record_zero_does_not_touch_any_path(void) {
    wchar_t longdir[600];
    long_dir(longdir, 600);
    CHECK_INT(saves_fix(longdir, longdir, 0), 0);
    CHECK_INT(saves_fix(longdir, longdir, 80), -1);
}

/* 같은 크기인데 읽을 수 없는 세이브가 있으면 다른 칸도 건드리지 않는다 */
static void a_save_of_the_other_size_that_cannot_be_read_changes_nothing(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH], p[MAX_PATH]; HANDLE h;
    scene(save, kept); path_of(p, save, L"03.dat");
    h = CreateFileW(p, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL); CHECK(h != INVALID_HANDLE_VALUE);
    CHECK_INT(saves_fix(save, kept, 80), -1);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL)); CHECK(!exists(base, L"kept"));
}

/* 읽기와 쓰기와 지우기를 모두 허락하며 열고 있는 프로그램도 바꾸는 것을 막는다 */
static void a_reader_that_shares_everything_still_stops_the_save(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH], p[MAX_PATH]; HANDLE h;
    scene(save, kept); path_of(p, save, L"03.dat");
    h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); CHECK(h != INVALID_HANDLE_VALUE);
    CHECK_INT(saves_fix(save, kept, 80), -1);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL));
    CHECK(!exists(base, L"kept")); CHECK(!exists(save, L"01.dat.tmp"));
}

/* 없는 칸은 건너뛴다 */
static void a_missing_slot_is_skipped(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH];
    scene(save, kept); drop(save, L"03.dat");
    CHECK_INT(saves_fix(save, kept, 80), 1);
    widen_file(a, want); CHECK(same(save, L"01.dat", want, SAVE_BIG));
}

/* 바꾸기 중간 실패 시험. 옮기기나 쓰기를 바꿔 끼워서 실패하는 순간을 정한다 */
static int move_calls;
static wchar_t slot01[MAX_PATH], rival[MAX_PATH];
static int move_fails_for_03(const wchar_t *from, const wchar_t *to) {
    if (wcsstr(to, L"03.dat")) return 0;
    return saves_real_io.move(from, to);
}
/* 첫 번째 01 옮기기는 된다. 03은 실패한다. 01을 되돌리는 두 번째 옮기기도 실패한다 */
static int move_fails_03_and_put_back_01(const wchar_t *from, const wchar_t *to) {
    move_calls++;
    if (wcsstr(to, L"03.dat")) return 0;
    if (move_calls > 1 && wcsstr(to, L"01.dat")) return 0;
    return saves_real_io.move(from, to);
}
/* 백업을 한 바이트 모자라게 쓴다. 임시 파일은 그대로 쓴다 */
static int short_backup_write(const wchar_t *path, const unsigned char *data, size_t size, int temp) {
    return saves_real_io.write(path, data, temp ? size : size - 1, temp);
}
/* 01을 옮긴 뒤 남이 01.dat.tmp를 새로 만든 것과 같다. 그 뒤 03을 옮겨도 그 파일은 지워지면 안 된다 */
static wchar_t rival_tmp[MAX_PATH];
static int move_then_another_writes_a_temp(const wchar_t *from, const wchar_t *to) {
    int ok = saves_real_io.move(from, to);
    if (ok && !wcscmp(to, slot01)) {
        FILE *f = _wfopen(rival_tmp, L"wb");
        if (f) { fwrite(tag, 1, 4, f); fclose(f); }
    }
    return ok;
}
/* 백업을 쓰기 직전에 남이 같은 이름의 파일을 만든다. 그 파일은 우리 것이 아니므로 지우지 않는다 */
static int another_creates_the_backup_first(const wchar_t *path, const unsigned char *data, size_t size, int temp) {
    if (!temp && !wcscmp(path, rival)) {
        FILE *f = _wfopen(path, L"wb");
        if (f) { fwrite(tag, 1, 4, f); fclose(f); }
    }
    return saves_real_io.write(path, data, size, temp);
}

/* 바꾼 칸이 있는데 03을 옮기지 못하면 01을 원래 바이트로 되돌리고, 백업을 지우고, -1을 돌려준다 */
static void a_late_replacement_failure_puts_the_replaced_slots_back(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH]; SavesIo io = saves_real_io;
    scene(save, kept); io.move = move_fails_for_03;
    CHECK_INT(saves_fix_with(save, kept, 80, &io), -1);
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL));
    CHECK(!exists(base, L"kept")); CHECK(!exists(save, L"01.dat.tmp")); CHECK(!exists(save, L"03.dat.tmp"));
}

/* 되돌리지도 못하면 세이브는 섞이지만 원래 것이 kept에 남는다. 임시 파일은 남기지 않는다 */
static void a_put_back_that_fails_keeps_the_originals(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH]; SavesIo io = saves_real_io;
    scene(save, kept); move_calls = 0; io.move = move_fails_03_and_put_back_01;
    CHECK_INT(saves_fix_with(save, kept, 80, &io), -1);
    widen_file(a, want); CHECK(same(save, L"01.dat", want, SAVE_BIG));
    CHECK(same(save, L"03.dat", c, SAVE_SMALL));
    CHECK(same(kept, L"01.dat", a, SAVE_SMALL)); CHECK(same(kept, L"03.dat", c, SAVE_SMALL));
    CHECK(!exists(save, L"01.dat.tmp")); CHECK(!exists(save, L"03.dat.tmp"));
}

/* 백업의 크기가 원래와 다르면 백업이 실패한 것이다. 아무것도 바꾸지 않고 백업을 지운다 */
static void a_backup_that_comes_out_short_is_refused(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH]; SavesIo io = saves_real_io;
    scene(save, kept); io.write = short_backup_write;
    CHECK_INT(saves_fix_with(save, kept, 80, &io), -1);
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL));
    CHECK(!exists(base, L"kept")); CHECK(!exists(save, L"01.dat.tmp"));
}

/* 백업 자리에 남이 파일을 만든 경우: 쓰기는 실패하고 그 파일은 그대로 남는다 */
static void a_file_that_appears_before_its_backup_survives(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH]; SavesIo io = saves_real_io;
    scene(save, kept); swprintf(rival, MAX_PATH, L"%ls01.dat", kept); io.write = another_creates_the_backup_first;
    CHECK_INT(saves_fix_with(save, kept, 80, &io), -1);
    CHECK(same(kept, L"01.dat", tag, 4));
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL));
    CHECK(!exists(save, L"01.dat.tmp"));
}

/* 이번 호출이 쓰지 못한 임시 파일(03)은 남의 것이므로 지우지 않는다. 01의 임시 파일은 잠겨 있어 쓸 수 없다 */
static void a_temp_this_call_did_not_write_survives(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH], p[MAX_PATH]; HANDLE h;
    scene(save, kept); put(save, L"01.dat.tmp", tag, 4); put(save, L"03.dat.tmp", tag, 4);
    path_of(p, save, L"01.dat.tmp");
    h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); CHECK(h != INVALID_HANDLE_VALUE);
    CHECK_INT(saves_fix(save, kept, 80), -1);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    CHECK(same(save, L"03.dat.tmp", tag, 4));
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL));
    CHECK(!exists(base, L"kept"));
}

/* 01을 옮긴 뒤 남이 01.dat.tmp를 새로 만들어도, 이번 호출은 03을 옮기면서 그 파일을 지우지 않는다 */
static void a_temp_another_call_writes_after_a_move_survives(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH]; SavesIo io = saves_real_io;
    scene(save, kept); path_of(slot01, save, L"01.dat"); path_of(rival_tmp, save, L"01.dat.tmp");
    io.move = move_then_another_writes_a_temp;
    CHECK_INT(saves_fix_with(save, kept, 80, &io), 2);
    CHECK(same(save, L"01.dat.tmp", tag, 4));
    widen_file(a, want); CHECK(same(save, L"01.dat", want, SAVE_BIG));
    widen_file(c, back); CHECK(same(save, L"03.dat", back, SAVE_BIG));
}

TEST_MAIN(RUN(knows_the_two_builds) RUN(widens_the_way_the_table_says) RUN(narrows_and_clamps_the_way_the_table_says)
    RUN(round_trip_gives_the_same_bytes) RUN(refuses_other_sizes_and_the_same_version) RUN(record_zero_does_nothing)
    RUN(converts_the_slots_that_need_it) RUN(flips_back_with_the_other_record) RUN(refuses_a_locked_save_and_changes_nothing)
    RUN(a_copy_that_fails_undoes_the_others) RUN(kept_that_cannot_be_made) RUN(a_temp_that_cannot_be_written)
    RUN(a_leftover_temp_is_cleared_before_writing) RUN(two_starts_at_staggered_times) RUN(a_start_that_cannot_get_the_lock_gives_up)
    RUN(an_abandoned_lock_is_taken_over) RUN(a_kept_path_that_is_too_long_changes_nothing) RUN(record_zero_does_not_touch_any_path)
    RUN(a_save_of_the_other_size_that_cannot_be_read_changes_nothing) RUN(a_reader_that_shares_everything_still_stops_the_save)
    RUN(a_missing_slot_is_skipped) RUN(a_late_replacement_failure_puts_the_replaced_slots_back)
    RUN(a_put_back_that_fails_keeps_the_originals) RUN(a_backup_that_comes_out_short_is_refused)
    RUN(a_file_that_appears_before_its_backup_survives) RUN(a_temp_this_call_did_not_write_survives)
    RUN(a_temp_another_call_writes_after_a_move_survives))
