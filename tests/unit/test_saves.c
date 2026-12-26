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
typedef struct { const wchar_t *save, *kept; const SavesIo *io; int delay, result, stuck; } Start;
static DWORD WINAPI start_fix(void *p) {
    Start *s = p; Sleep(s->delay); s->result = saves_fix_with(s->save, s->kept, 80, s->io); return 0;
}
static DWORD WINAPI start_aside(void *p) {
    Start *s = p; Sleep(s->delay); SavesDone d = saves_settle(s->save, s->kept, 0x61c94b52u, s->io); s->result = d.moved; s->stuck = d.stuck; return 0;
}
static void two_starts_at_staggered_times(void) {
    static const int delays[] = {0, 1, 2, 3, 4, 5, 7, 9, 12, 15, 20, 30, 60};            /* 겹치는 간격만 본다. 한 번 바꾸는 데 수십 밀리초 */
    wchar_t save[MAX_PATH], keep1[MAX_PATH], keep2[MAX_PATH];
    for (size_t k = 0; k < sizeof delays / sizeof delays[0]; k++) {
        Start s[2] = {{NULL, NULL, &saves_real_io, 0, -9, -9}, {NULL, NULL, &saves_real_io, 0, -9, -9}}; HANDLE t[2];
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
    wchar_t save[MAX_PATH], kept[MAX_PATH]; SavesIo io = saves_real_io; Start s = {NULL, NULL, NULL, 0, -9, -9}; HANDLE t, m; DWORD began, took;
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

/* ---- 버전이 다른 세이브를 섞지 않기 ---- */
#define BUILD10 0x6162537bu
#define BUILD03 0x61583147u
#define BUILD12 0x61c94b52u
static unsigned get32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
/* 게임이 저장하는 모양의 첫 조각. y(0x24c), -12의 레벨(0x258), -10·-03의 레벨(0x25c)을 적고, 204개의 합을 0x330에 붙여 바이트마다 암호를 건다. 나머지는 임의의 바이트다 */
static void save_of(unsigned char *out, size_t size, unsigned y, unsigned run_level, unsigned level) {
    unsigned char p[0x330]; unsigned sum = 0;
    fill(out, size); fill(p, sizeof p);
    put32(p + 0x24c, y); put32(p + 0x258, run_level); put32(p + 0x25c, level);
    for (int i = 0; i < 0x330; i += 4) sum += get32(p + i);
    for (int i = 0; i < 0x330; i++) {
        int k = 8 * (i & 3); unsigned row = (unsigned)i >> 4;
        unsigned add = (0xa82bedf8u >> k & 255) + row * (0x10dd2399u >> k & 255), mix = (sum >> k & 255) + row * (0x58d2c678u >> k & 255);
        out[i] = (unsigned char)((p[i] ^ (mix & 255)) - add);
    }
    put32(out + 0x330, sum);
}
static unsigned char run[SAVE_BIG], old10[SAVE_BIG], old03[SAVE_SMALL], odd10[SAVE_BIG], odd03[SAVE_SMALL];
static void make_saves(void) {
    save_of(run, SAVE_BIG, 0, 7, 3); save_of(old10, SAVE_BIG, 9, 0, 1); save_of(old03, SAVE_SMALL, 4, 0, 12);
    save_of(odd10, SAVE_BIG, 9, 0, 1); odd10[100] ^= 1;                                       /* 합이 맞지 않는다 */
    save_of(odd03, SAVE_SMALL, 9, 0, 1); odd03[0x330] ^= 1;
}
/* 칸 slot에 세이브와 짝 파일(n.dat, e.dat)을 놓는다. 짝 파일의 내용은 칸마다 다르다 */
static const unsigned char *pair_of(int slot, int e) { static unsigned char p[3][2][4]; unsigned char *q = p[slot - 1][e]; q[0] = 'p'; q[1] = (unsigned char)slot; q[2] = (unsigned char)e; q[3] = '.'; return q; }
static const wchar_t *slot_name(int slot, const wchar_t *tail) { static wchar_t n[4][16]; static int next; wchar_t *o = n[next++ % 4]; swprintf(o, 16, L"0%d%ls", slot, tail); return o; }
static void put_slot(const wchar_t *dir, int slot, const unsigned char *data, size_t size) {
    put(dir, slot_name(slot, L".dat"), data, size); put(dir, slot_name(slot, L"n.dat"), pair_of(slot, 0), 4); put(dir, slot_name(slot, L"e.dat"), pair_of(slot, 1), 4);
}
/* 세 파일이 모두 dir에 바이트 그대로 있는지 */
static int whole(const wchar_t *dir, int slot, const unsigned char *data, size_t size) {
    return same(dir, slot_name(slot, L".dat"), data, size) && same(dir, slot_name(slot, L"n.dat"), pair_of(slot, 0), 4) && same(dir, slot_name(slot, L"e.dat"), pair_of(slot, 1), 4);
}
static int nothing_of(const wchar_t *dir, int slot) { return !exists(dir, slot_name(slot, L".dat")) && !exists(dir, slot_name(slot, L"n.dat")) && !exists(dir, slot_name(slot, L"e.dat")); }
static void table_scene(wchar_t *save, wchar_t *kept) {
    reset(); sub(save, L"save"); make_saves();
    swprintf(kept, MAX_PATH, L"%ls%ls\\", base, L"kept\\2026-12-26 153012");
}

static void tells_the_versions_apart_by_the_first_piece(void) {
    make_saves();
    CHECK_INT(saves_kind(run, SAVE_BIG, SAVE_BIG), SAVE_RUN); CHECK_INT(saves_kind(run, 820, SAVE_BIG), SAVE_RUN);
    CHECK_INT(saves_kind(old10, SAVE_BIG, SAVE_BIG), SAVE_OLD); CHECK_INT(saves_kind(old03, SAVE_SMALL, SAVE_SMALL), SAVE_OLD);
    CHECK_INT(saves_kind(odd10, SAVE_BIG, SAVE_BIG), SAVE_UNKNOWN); CHECK_INT(saves_kind(odd03, SAVE_SMALL, SAVE_SMALL), SAVE_UNKNOWN);
    CHECK_INT(saves_kind(run, 819, SAVE_BIG), SAVE_UNKNOWN); CHECK_INT(saves_kind(run, 0, 0), SAVE_UNKNOWN);
    CHECK_INT(saves_kind(run, SAVE_BIG, SAVE_SMALL), SAVE_UNKNOWN);                          /* The Run의 세이브는 299006바이트뿐이다 */
    static const struct { unsigned y, run_level, level; int kind; } rows[] = {
        {0, 1, 0, SAVE_RUN}, {0, 99, 99, SAVE_RUN}, {1, 0, 1, SAVE_OLD}, {0, 0, 1, SAVE_UNKNOWN}, {1, 0, 0, SAVE_UNKNOWN}, {1, 1, 1, SAVE_UNKNOWN}, {0, 0, 0, SAVE_UNKNOWN}};
    for (size_t i = 0; i < sizeof rows / sizeof *rows; i++) {
        save_of(want, SAVE_BIG, rows[i].y, rows[i].run_level, rows[i].level);
        CHECK_INT(saves_kind(want, SAVE_BIG, SAVE_BIG), rows[i].kind);
    }
}

/* 명세의 표: 켜는 게임과 세이브의 종류마다 그대로 두는지, 바꾸는지, 따로 옮기는지 */
static void does_what_the_table_says(void) {
    enum { LEAVE, CONVERT, ASIDE };
    static const unsigned builds[] = {BUILD10, BUILD03, BUILD12, 0x12345678u};
    static const int what[4][5] = {          /* run, old10, old03, odd10, odd03 */
        {ASIDE, LEAVE, CONVERT, LEAVE, CONVERT}, {ASIDE, CONVERT, LEAVE, CONVERT, LEAVE}, {LEAVE, ASIDE, ASIDE, LEAVE, LEAVE}, {LEAVE, LEAVE, LEAVE, LEAVE, LEAVE}};
    wchar_t save[MAX_PATH], kept[MAX_PATH];
    for (int b = 0; b < 4; b++)
        for (int k = 0; k < 5; k++) {
            table_scene(save, kept);
            const unsigned char *data = (const unsigned char *[]){run, old10, old03, odd10, odd03}[k];
            size_t size = k == 2 || k == 4 ? SAVE_SMALL : SAVE_BIG, out = 0;
            put_slot(save, 1, data, size); make_old(save, L"01.dat");
            SavesDone done = saves_settle(save, kept, builds[b], &saves_real_io);
            int ok = done.converted == (what[b][k] == CONVERT) && done.moved == (what[b][k] == ASIDE) && done.stuck == 0;
            if (what[b][k] == LEAVE) ok &= whole(save, 1, data, size) && untouched(save, L"01.dat") && !exists(base, L"kept");
            else if (what[b][k] == ASIDE) ok &= nothing_of(save, 1) && whole(kept, 1, data, size);
            else {
                unsigned char *made = saves_convert(data, size, saves_record(builds[b]), &out);
                ok &= made && same(save, L"01.dat", made, out) && whole(kept, 1, data, size); free(made);
            }
            if (!ok) printf("  build %d kind %d: converted %d moved %d\n", b, k, done.converted, done.moved);
            CHECK(ok);
        }
}

/* 다른 버전의 칸을 옮겨도 옆의 제 버전 칸은 그대로다. 바꾼 것의 백업과 옮긴 것이 한 폴더에 남는다. 다시 켜면 아무것도 하지 않는다 */
static void a_foreign_slot_leaves_the_others_alone(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH], again[MAX_PATH]; size_t out = 0;
    table_scene(save, kept); put_slot(save, 1, run, SAVE_BIG); put_slot(save, 2, old10, SAVE_BIG); put_slot(save, 3, old03, SAVE_SMALL);
    put(save, L"00.dat", run, SAVE_BIG); make_old(save, L"00.dat"); make_old(save, L"02.dat");
    SavesDone done = saves_settle(save, kept, BUILD10, &saves_real_io);
    CHECK_INT(done.converted, 1); CHECK_INT(done.moved, 1); CHECK_INT(done.stuck, 0);
    CHECK(nothing_of(save, 1)); CHECK(whole(kept, 1, run, SAVE_BIG));
    CHECK(whole(save, 2, old10, SAVE_BIG)); CHECK(untouched(save, L"02.dat")); CHECK(!exists(kept, L"02.dat")); CHECK(untouched(save, L"00.dat"));
    unsigned char *made = saves_convert(old03, SAVE_SMALL, 80, &out); CHECK(made && same(save, L"03.dat", made, out)); free(made);
    CHECK(whole(kept, 3, old03, SAVE_SMALL));
    swprintf(again, MAX_PATH, L"%ls%ls\\", base, L"again");
    done = saves_settle(save, again, BUILD10, &saves_real_io);
    CHECK_INT(done.converted, 0); CHECK_INT(done.moved, 0); CHECK(!exists(base, L"again"));

    table_scene(save, kept); put_slot(save, 1, old10, SAVE_BIG); put_slot(save, 2, run, SAVE_BIG); put_slot(save, 3, old03, SAVE_SMALL); make_old(save, L"02.dat");
    done = saves_settle(save, kept, BUILD12, &saves_real_io);
    CHECK_INT(done.converted, 0); CHECK_INT(done.moved, 2); CHECK_INT(done.stuck, 0);
    CHECK(whole(kept, 1, old10, SAVE_BIG)); CHECK(whole(kept, 3, old03, SAVE_SMALL)); CHECK(nothing_of(save, 1)); CHECK(nothing_of(save, 3));
    CHECK(whole(save, 2, run, SAVE_BIG)); CHECK(untouched(save, L"02.dat"));
}

/* 옮기기를 바꿔 끼운다: 순서를 적고, refuse에 있는 이름으로 끝나는 곳에서 떠나는 옮기기는 실패한다 */
static wchar_t shifted[16][MAX_PATH]; static int shifts; static const wchar_t *refuse_from[2];
static int ends_with(const wchar_t *path, const wchar_t *tail) { size_t n = wcslen(path), m = wcslen(tail); return n >= m && !wcscmp(path + n - m, tail); }
static int shift_refusing(const wchar_t *from, const wchar_t *to) {
    if (shifts < 16) wcscpy(shifted[shifts++], from);
    for (int i = 0; i < 2; i++) if (refuse_from[i] && ends_with(from, refuse_from[i])) return 0;
    return saves_real_io.shift(from, to);
}
/* .dat을 마지막에 옮긴다. 도중에 꺼져도 .dat이 남아 있어 다음에 켤 때 다시 가려 마저 옮긴다 */
static void the_save_itself_moves_last(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH]; SavesIo io = saves_real_io; io.shift = shift_refusing;
    table_scene(save, kept); put_slot(save, 1, old10, SAVE_BIG); shifts = 0; refuse_from[0] = refuse_from[1] = NULL;
    CHECK_INT(saves_settle(save, kept, BUILD12, &io).moved, 1);
    CHECK_INT(shifts, 3); CHECK(ends_with(shifted[2], L"\\01.dat"));
}

static void a_move_that_fails_puts_the_whole_slot_back(void) {
    static const wchar_t *const fails[] = {L"save\\01n.dat", L"save\\01e.dat", L"save\\01.dat"};
    wchar_t save[MAX_PATH], kept[MAX_PATH]; SavesIo io = saves_real_io; io.shift = shift_refusing;
    for (int i = 0; i < 3; i++) {
        table_scene(save, kept); put_slot(save, 1, old10, SAVE_BIG); shifts = 0; refuse_from[0] = fails[i]; refuse_from[1] = NULL;
        SavesDone done = saves_settle(save, kept, BUILD12, &io);
        CHECK_INT(done.moved, 0); CHECK_INT(done.stuck, 1);                                     /* 옮기지 못한 칸을 센다 */
        CHECK(whole(save, 1, old10, SAVE_BIG)); CHECK(!exists(base, L"kept"));                  /* 우리가 만든 빈 폴더는 지운다 */
        table_scene(save, kept); put_slot(save, 1, old10, SAVE_BIG); put_slot(save, 2, old03, SAVE_SMALL); shifts = 0;
        done = saves_settle(save, kept, BUILD12, &io);
        CHECK_INT(done.moved, 1); CHECK_INT(done.stuck, 1);                                     /* 다른 칸은 옮긴다 */
        CHECK(whole(save, 1, old10, SAVE_BIG)); CHECK(nothing_of(kept, 1)); CHECK(whole(kept, 2, old03, SAVE_SMALL));
    }
}

/* 되돌리기까지 실패해도 잃는 파일은 없다. 옮긴 것은 kept에, 못 옮긴 것은 게임 폴더에 있다 */
static void a_put_back_that_fails_loses_nothing(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH], back_from[MAX_PATH]; SavesIo io = saves_real_io; io.shift = shift_refusing;
    table_scene(save, kept); put_slot(save, 1, old10, SAVE_BIG); shifts = 0;
    swprintf(back_from, MAX_PATH, L"%ls01n.dat", kept); refuse_from[0] = L"save\\01.dat"; refuse_from[1] = back_from;
    SavesDone done = saves_settle(save, kept, BUILD12, &io);
    CHECK_INT(done.moved, 0); CHECK_INT(done.stuck, 1);
    CHECK(same(save, L"01.dat", old10, SAVE_BIG)); CHECK(same(save, L"01e.dat", pair_of(1, 1), 4));
    CHECK(same(kept, L"01n.dat", pair_of(1, 0), 4)); CHECK(!exists(save, L"01n.dat"));
    CHECK_INT(saves_settle(save, kept, BUILD12, &io).stuck, 1);                               /* 남아 있는 동안은 켤 때마다 센다 */
    refuse_from[0] = refuse_from[1] = NULL;
}

/* 읽기 전용이거나 다른 프로그램이 연 파일이 하나라도 있으면 그 칸은 통째로 남는다. 남은 The Run 세이브도 -03은 바꾸지 않는다 */
static void a_file_that_cannot_move_keeps_its_whole_slot(void) {
    static const wchar_t *const names[] = {L"01.dat", L"01n.dat", L"01e.dat"};
    wchar_t save[MAX_PATH], kept[MAX_PATH], p[MAX_PATH];
    for (int held = 0; held < 2; held++)
        for (int i = 0; i < 3; i++) {
            table_scene(save, kept); put_slot(save, 1, run, SAVE_BIG); put_slot(save, 2, run, SAVE_BIG); path_of(p, save, names[i]);
            HANDLE h = INVALID_HANDLE_VALUE;
            if (held) { h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); CHECK(h != INVALID_HANDLE_VALUE); }
            else lock(save, names[i], 1);
            SavesDone done = saves_settle(save, kept, BUILD03, &saves_real_io);
            if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
            CHECK_INT(done.converted, 0); CHECK_INT(done.moved, 1); CHECK_INT(done.stuck, 1);
            CHECK(whole(save, 1, run, SAVE_BIG)); CHECK(nothing_of(kept, 1)); CHECK(whole(kept, 2, run, SAVE_BIG));
        }
}

static void a_file_already_in_the_kept_folder_is_not_overwritten(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH], leaf[MAX_PATH];
    table_scene(save, kept); put_slot(save, 1, old10, SAVE_BIG); put_slot(save, 2, old10, SAVE_BIG);
    swprintf(leaf, MAX_PATH, L"%ls%ls", base, L"kept"); CreateDirectoryW(leaf, NULL);
    wcscpy(leaf, kept); leaf[wcslen(leaf) - 1] = 0; CreateDirectoryW(leaf, NULL);
    put(kept, L"01e.dat", tag, 4);
    SavesDone done = saves_settle(save, kept, BUILD12, &saves_real_io);
    CHECK_INT(done.moved, 1); CHECK_INT(done.stuck, 1);
    CHECK(whole(save, 1, old10, SAVE_BIG)); CHECK(same(kept, L"01e.dat", tag, 4)); CHECK(!exists(kept, L"01.dat")); CHECK(!exists(kept, L"01n.dat"));
    CHECK(whole(kept, 2, old10, SAVE_BIG));
}

static void a_kept_folder_that_cannot_be_made_moves_nothing(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH], longkept[600];
    table_scene(save, kept); put_slot(save, 1, old10, SAVE_BIG); put(base, L"blocker", tag, 4);
    swprintf(kept, MAX_PATH, L"%ls%ls\\2026-12-26 153012\\", base, L"blocker");
    SavesDone done = saves_settle(save, kept, BUILD12, &saves_real_io);
    CHECK_INT(done.moved, 0); CHECK_INT(done.stuck, 1); CHECK(whole(save, 1, old10, SAVE_BIG));
    long_dir(longkept, 600);
    done = saves_settle(save, longkept, BUILD12, &saves_real_io);
    CHECK_INT(done.moved, 0); CHECK_INT(done.stuck, 1); CHECK(whole(save, 1, old10, SAVE_BIG));
    int did = 0, did_not = 0;
    for (size_t n = 225; n < 262; n++) {                                                       /* MAX_PATH 언저리: 다 옮기거나 하나도 옮기지 않는다 */
        table_scene(save, kept); put_slot(save, 1, old10, SAVE_BIG);
        size_t have = wcslen(base);
        swprintf(longkept, 600, L"%ls", base); for (size_t i = have; i < n; i++) longkept[i] = (i - have) % 40 == 39 ? L'\\' : L'k';
        longkept[n] = L'\\'; longkept[n + 1] = 0;
        done = saves_settle(save, longkept, BUILD12, &saves_real_io);
        int moved = done.moved;
        CHECK_INT(done.moved + done.stuck, 1);
        CHECK(moved == 1 ? nothing_of(save, 1) : whole(save, 1, old10, SAVE_BIG));
        did += moved == 1; did_not += moved == 0;
    }
    CHECK(did && did_not);                                                                     /* 양쪽을 다 지나갔다 */
}

static void setting_aside_waits_for_the_same_lock(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH]; SavesIo io = saves_real_io; HANDLE t, m; Start s = {NULL, NULL, NULL, 0, -9, -9};
    table_scene(save, kept); put_slot(save, 1, old10, SAVE_BIG); io.wait_ms = 200;
    m = CreateMutexW(NULL, FALSE, L"Local\\diavo-saves"); CHECK(m != NULL);
    if (m) CHECK(WaitForSingleObject(m, 1000) == WAIT_OBJECT_0);
    s.save = save; s.kept = kept; s.io = &io;
    t = CreateThread(NULL, 0, start_aside, &s, 0, NULL); CHECK(t != NULL);
    if (t) { WaitForSingleObject(t, 30000); CloseHandle(t); }
    CHECK_INT(s.result, -1); CHECK_INT(s.stuck, 1);                                           /* 차례가 없어도 다른 칸이 있으면 센다 */
    CHECK(whole(save, 1, old10, SAVE_BIG)); CHECK(!exists(base, L"kept"));
    table_scene(save, kept); put_slot(save, 1, run, SAVE_BIG);                                /* 제 버전 칸만 있으면 셀 것이 없다 */
    t = CreateThread(NULL, 0, start_aside, &s, 0, NULL); CHECK(t != NULL);
    if (t) { WaitForSingleObject(t, 30000); CloseHandle(t); }
    CHECK_INT(s.result, -1); CHECK_INT(s.stuck, 0);
    if (m) { ReleaseMutex(m); CloseHandle(m); }
}

static void two_starts_set_each_slot_aside_once(void) {
    static const int delays[] = {0, 1, 2, 3, 5, 9, 15, 30};
    wchar_t save[MAX_PATH], keep1[MAX_PATH], keep2[MAX_PATH];
    for (size_t k = 0; k < sizeof delays / sizeof delays[0]; k++) {
        Start s[2] = {{NULL, NULL, &saves_real_io, 0, -9, -9}, {NULL, NULL, &saves_real_io, 0, -9, -9}}; HANDLE t[2];
        table_scene(save, keep1); swprintf(keep2, MAX_PATH, L"%ls%ls\\", base, L"kept\\second");
        put_slot(save, 1, old10, SAVE_BIG); put_slot(save, 3, old03, SAVE_SMALL);
        s[0].save = s[1].save = save; s[0].kept = keep1; s[1].kept = keep2; s[1].delay = delays[k];
        for (int i = 0; i < 2; i++) t[i] = CreateThread(NULL, 0, start_aside, &s[i], 0, NULL);
        for (int i = 0; i < 2; i++) { CHECK(t[i] != NULL); if (t[i]) { WaitForSingleObject(t[i], 20000); CloseHandle(t[i]); } }
        CHECK_INT(s[0].result + s[1].result, 2); CHECK_INT(s[0].stuck + s[1].stuck, 0);
        CHECK(nothing_of(save, 1)); CHECK(nothing_of(save, 3));
        CHECK(whole(keep1, 1, old10, SAVE_BIG) || whole(keep2, 1, old10, SAVE_BIG));
        CHECK(whole(keep1, 3, old03, SAVE_SMALL) || whole(keep2, 3, old03, SAVE_SMALL));
    }
}

/* 바꾸기가 실패해 백업을 지워도(undo) 따로 옮긴 파일은 그대로다. 옮길 칸이 앞이든 뒤든 같다 */
static void a_failed_conversion_never_touches_what_was_set_aside(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH]; SavesIo io = saves_real_io; io.move = move_fails_for_03;
    table_scene(save, kept); put_slot(save, 1, run, SAVE_BIG); put_slot(save, 3, old03, SAVE_SMALL);
    SavesDone done = saves_settle(save, kept, BUILD10, &io);
    CHECK_INT(done.converted, -1); CHECK_INT(done.moved, 1); CHECK_INT(done.stuck, 1);      /* 바꾸지 못한 칸도 게임이 잘못 읽으므로 센다 */
    CHECK(whole(kept, 1, run, SAVE_BIG)); CHECK(whole(save, 3, old03, SAVE_SMALL)); CHECK(!exists(kept, L"03.dat"));
    table_scene(save, kept); put_slot(save, 1, old03, SAVE_SMALL); put_slot(save, 3, run, SAVE_BIG);
    io.write = short_backup_write;
    done = saves_settle(save, kept, BUILD10, &io);
    CHECK_INT(done.converted, -1); CHECK_INT(done.moved, 1); CHECK_INT(done.stuck, 1);      /* 바꾸지 못한 칸도 게임이 잘못 읽으므로 센다 */
    CHECK(whole(kept, 3, run, SAVE_BIG)); CHECK(whole(save, 1, old03, SAVE_SMALL)); CHECK(!exists(kept, L"01.dat"));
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
    RUN(a_temp_another_call_writes_after_a_move_survives)
    RUN(tells_the_versions_apart_by_the_first_piece) RUN(does_what_the_table_says) RUN(a_foreign_slot_leaves_the_others_alone)
    RUN(the_save_itself_moves_last) RUN(a_move_that_fails_puts_the_whole_slot_back) RUN(a_put_back_that_fails_loses_nothing)
    RUN(a_file_that_cannot_move_keeps_its_whole_slot) RUN(a_file_already_in_the_kept_folder_is_not_overwritten)
    RUN(a_kept_folder_that_cannot_be_made_moves_nothing) RUN(setting_aside_waits_for_the_same_lock) RUN(two_starts_set_each_slot_aside_once)
    RUN(a_failed_conversion_never_touches_what_was_set_aside))
