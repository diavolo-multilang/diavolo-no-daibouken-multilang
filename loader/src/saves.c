/* 세이브 바꾸기. -10(한 칸 80바이트)과 -03(한 칸 76바이트)의 세이브는 300칸만 다르고, 나머지 바이트는 그대로 옮긴다. */
#include "saves.h"
#include "file.h"
#include <windows.h>
#include <stdlib.h>
#include <string.h>

enum { SAVE_AT = 108566, SAVE_ROWS = 300, SAVE_BIG = 299006, SAVE_SMALL = 297806, SAVE_SLOTS = 3 };   /* SAVE_AT: 조각 앞 30개의 합 */
typedef struct { int slot; size_t size, out_size; unsigned char *data, *out; } Job;                 /* 바꿀 세이브 한 칸 */
typedef struct { wchar_t path[SAVE_SLOTS * 3][MAX_PATH]; int count, leaf_new; } Made;               /* 이번에 새로 만든 백업. 실패하면 지운다 */

static int needs(size_t size, int record) { return (size == SAVE_SMALL && record == 80) || (size == SAVE_BIG && record == 76); }

/* 76바이트 한 칸 → 80바이트. 36번 자리에 69번 바이트를 넣고 나머지를 뒤로 민다 */
static void widen(const unsigned char *r, unsigned char *e) {
    memcpy(e, r, 36); memset(e + 36, 0, 4); e[36] = r[69];
    memcpy(e + 40, r + 36, 33); memcpy(e + 73, r + 70, 6); e[79] = 0;
}
/* 80바이트 한 칸 → 76바이트. 36번 정수는 부호를 보고 0~255로 자른다. 79번 바이트는 버린다 */
static void narrow(const unsigned char *e, unsigned char *r) {
    unsigned v = e[36] | e[37] << 8 | e[38] << 16 | (unsigned)e[39] << 24;
    memcpy(r, e, 36); r[69] = v >> 31 ? 0 : v > 255 ? 255 : (unsigned char)v;
    memcpy(r + 36, e + 40, 33); memcpy(r + 70, e + 73, 6);
}

int saves_record(unsigned built) { return built == 0x6162537bu ? 80 : built == 0x61583147u ? 76 : 0; }

unsigned char *saves_convert(const unsigned char *data, size_t size, int record, size_t *out_size) {
    if (!needs(size, record)) return NULL;
    int grow = record == 80, from = grow ? 76 : 80, to = grow ? 80 : 76;                 /* from은 읽는 칸, to는 쓰는 칸의 크기 */
    size_t tail = SAVE_AT + SAVE_ROWS * from, total = SAVE_AT + SAVE_ROWS * to + (size - tail);
    unsigned char *out = malloc(total);
    if (!out) return NULL;
    memcpy(out, data, SAVE_AT);
    for (int i = 0; i < SAVE_ROWS; i++) {
        if (grow) widen(data + SAVE_AT + from * i, out + SAVE_AT + to * i);
        else narrow(data + SAVE_AT + from * i, out + SAVE_AT + to * i);
    }
    memcpy(out + SAVE_AT + SAVE_ROWS * to, data + tail, size - tail);
    *out_size = total;
    return out;
}

/* 폴더(\로 끝난다) + 0N + 꼬리 */
static int name_of(wchar_t *out, const wchar_t *folder, int slot, const wchar_t *tail) {
    int n = swprintf(out, MAX_PATH, L"%ls0%d%ls", folder, slot, tail);
    return n > 0 && n < MAX_PATH;
}
static long long size_of(const wchar_t *path) {                                         /* 없으면 -1 */
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &d)) return -1;
    return (long long)d.nFileSizeHigh << 32 | d.nFileSizeLow;
}
/* 쓸 수 있는 파일인지. 읽기 전용이거나 다른 프로그램이 열고 있으면 0. 파일은 바뀌지 않는다 */
static int writable(const wchar_t *path) {
    HANDLE f = CreateFileW(path, GENERIC_WRITE | DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    CloseHandle(f);
    return 1;
}
static void unslash(wchar_t *p) { size_t n = wcslen(p); if (n > 1 && p[n - 1] == '\\') p[n - 1] = 0; }
/* 없는 폴더를 위에서부터 만든다. 만든 뒤 폴더가 아니면 0 */
static int make_folders(const wchar_t *path) {
    wchar_t at[MAX_PATH];
    if (wcslen(path) >= MAX_PATH) return 0;
    wcscpy(at, path); unslash(at);
    for (size_t i = 1, n = wcslen(at); i <= n; i++) {
        if (i < n && at[i] != '\\') continue;
        wchar_t keep = at[i]; at[i] = 0; CreateDirectoryW(at, NULL); at[i] = keep;
    }
    DWORD attr = GetFileAttributesW(at);
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
}
/* 백업 한 파일. 원본이 없으면 건너뛴다. 이미 있는 백업은 덮어쓰지 않는다(남의 파일일 수 있다) */
static int copy_one(const wchar_t *from, const wchar_t *to, Made *made) {
    long long size = size_of(from);
    if (size < 0) return 1;
    if (!CopyFileW(from, to, TRUE)) return 0;
    wcscpy(made->path[made->count++], to);
    return size_of(to) == size;
}
/* 이번에 만든 백업을 지운다. 새로 만든 폴더는 비었을 때만 지운다 */
static void undo(const Made *made, const wchar_t *leaf) {
    for (int i = made->count; i-- > 0;) { SetFileAttributesW(made->path[i], FILE_ATTRIBUTE_NORMAL); DeleteFileW(made->path[i]); }
    if (made->leaf_new) RemoveDirectoryW(leaf);
}
/* 새 파일을 쓰고 디스크까지 내린다. 있던 파일은 덮어쓴다(임시 이름이라서) */
static int write_all(const wchar_t *path, const unsigned char *data, size_t size) {
    DWORD got = 0;
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    int ok = WriteFile(f, data, (DWORD)size, &got, NULL) && got == size && FlushFileBuffers(f);
    return CloseHandle(f) && ok;
}

static void release(Job *jobs, int n) { for (int i = 0; i < n; i++) { free(jobs[i].data); free(jobs[i].out); } }

/* 세 칸을 읽고 바꿀 것을 메모리에서 미리 바꾼다. 파일은 쓰지 않는다. 실패하면 -1 */
static int plan(const wchar_t *folder, int record, Job *jobs) {
    int n = 0;
    for (int slot = 1; slot <= SAVE_SLOTS; slot++) {
        wchar_t path[MAX_PATH]; size_t size = 0; unsigned char *data;
        if (!name_of(path, folder, slot, L".dat")) { release(jobs, n); return -1; }
        data = file_read(path, &size);
        if (!data) continue;                                                            /* 없거나 읽지 못한 칸은 건드리지 않는다 */
        if (!needs(size, record)) { free(data); continue; }
        Job *j = &jobs[n++];
        *j = (Job){slot, size, 0, data, NULL};
        j->out = saves_convert(data, size, record, &j->out_size);
        if (!j->out) { release(jobs, n); return -1; }
    }
    return n;
}

/* 백업 → 임시 파일 쓰기 → 바꾸기 순서로 한다. 바꾸기 전에 실패하면 백업도 지워서 아무것도 남기지 않는다 */
static int apply(const wchar_t *folder, const wchar_t *kept, const Job *jobs, int n) {
    static const wchar_t *const tails[] = {L".dat", L"n.dat", L"e.dat"};
    wchar_t leaf[MAX_PATH], path[SAVE_SLOTS][MAX_PATH], tmp[SAVE_SLOTS][MAX_PATH];
    Made made = {0}; int ok = 1, replaced = 0;
    for (int i = 0; i < n; i++) {
        if (!name_of(path[i], folder, jobs[i].slot, L".dat") || !writable(path[i])) return -1;
        if (!name_of(tmp[i], folder, jobs[i].slot, L".dat.tmp")) return -1;
    }
    wcscpy(leaf, kept); unslash(leaf);
    made.leaf_new = GetFileAttributesW(leaf) == INVALID_FILE_ATTRIBUTES;
    if (!make_folders(kept)) return -1;
    for (int i = 0; ok && i < n; i++)
        for (int t = 0; ok && t < 3; t++) {
            wchar_t from[MAX_PATH], to[MAX_PATH];
            ok = name_of(from, folder, jobs[i].slot, tails[t]) && name_of(to, kept, jobs[i].slot, tails[t]) && copy_one(from, to, &made);
        }
    if (!ok) { undo(&made, leaf); return -1; }
    for (int i = 0; ok && i < n; i++) ok = write_all(tmp[i], jobs[i].out, jobs[i].out_size);
    for (int i = 0; ok && i < n; i++) { ok = MoveFileExW(tmp[i], path[i], MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH); replaced += ok; }
    for (int i = 0; i < n; i++) DeleteFileW(tmp[i]);                                    /* 바꾸지 못한 임시 파일은 남기지 않는다 */
    if (ok) return n;
    if (!replaced) undo(&made, leaf);                                                   /* 하나라도 바뀌었으면 백업을 남긴다. 바뀐 것의 원래 파일이다 */
    return -1;
}

int saves_fix(const wchar_t *folder, const wchar_t *kept, int record) {
    Job jobs[SAVE_SLOTS];
    int n = plan(folder, record, jobs), done;
    if (n <= 0) return n;                                                               /* 0이면 바꿀 것이 없고, -1이면 읽지 못했다 */
    done = apply(folder, kept, jobs, n);
    release(jobs, n);
    return done;
}
