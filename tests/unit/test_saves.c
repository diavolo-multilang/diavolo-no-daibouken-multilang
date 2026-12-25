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

static void a_temp_that_cannot_be_written(void) {
    wchar_t save[MAX_PATH], kept[MAX_PATH];
    scene(save, kept); put(save, L"03.dat.tmp", tag, 4); lock(save, L"03.dat.tmp", 1);          /* 03의 임시 파일을 쓸 수 없다 */
    CHECK_INT(saves_fix(save, kept, 80), -1);
    CHECK(same(save, L"01.dat", a, SAVE_SMALL)); CHECK(same(save, L"03.dat", c, SAVE_SMALL));
    CHECK(!exists(save, L"01.dat.tmp")); CHECK(!exists(kept, L"01.dat")); CHECK(!exists(kept, L"03.dat"));
    CHECK(!exists(base, L"kept\\2026-12-26 153012"));                                           /* 새로 만든 폴더는 지운다 */
}

TEST_MAIN(RUN(knows_the_two_builds) RUN(widens_the_way_the_table_says) RUN(narrows_and_clamps_the_way_the_table_says)
    RUN(round_trip_gives_the_same_bytes) RUN(refuses_other_sizes_and_the_same_version) RUN(record_zero_does_nothing)
    RUN(converts_the_slots_that_need_it) RUN(flips_back_with_the_other_record) RUN(refuses_a_locked_save_and_changes_nothing)
    RUN(a_copy_that_fails_undoes_the_others) RUN(kept_that_cannot_be_made) RUN(a_temp_that_cannot_be_written))
