/* 세이브 바꾸기. -10(한 칸 80바이트)과 -03(한 칸 76바이트)의 세이브는 300칸만 다르고, 나머지 바이트는 그대로 옮긴다. */
#include "saves.h"
#include "file.h"
#include "log.h"
#include <windows.h>
#include <stdlib.h>
#include <string.h>

enum { SAVE_AT = 108566, SAVE_ROWS = 300, SAVE_BIG = 299006, SAVE_SMALL = 297806, SAVE_SLOTS = 3,
       SAVE_BACKUPS = SAVE_SLOTS * 3 };   /* SAVE_AT: 조각 앞 30개의 합. 백업은 칸마다 세 개까지 */
typedef struct { int slot; size_t size, out_size; unsigned char *data, *out; } Job;                 /* 바꿀 세이브 한 칸 */
/* 이번에 만든 백업과 처음 만든 가장 위의 폴더. 실패하면 백업을 지우고 폴더는 비었을 때만 지운다 */
typedef struct { wchar_t path[SAVE_BACKUPS][MAX_PATH]; int count; wchar_t top[MAX_PATH]; int top_new; } Made;

static int needs(long long size, int record) { return (size == SAVE_SMALL && record == 80) || (size == SAVE_BIG && record == 76); }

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

/* 0.16-12(The Run, 만든 시각 0x61c94b52)는 칸이 80바이트이지만 첫 조각의 구조가 -10, -03과 다르다(-10의 0x150 자리 4바이트가 없어 그 뒤가 밀린다).
   서로 넣으면 층과 레벨이 엉뚱하게 읽힌다. 크기가 같아 크기로는 -10과 가려내지 못한다. 그래서 바꾸지 않는다.
   가려내려면 첫 조각의 암호를 풀어 레벨(1 이상)이 0x258에 있는지(-12) 0x25c에 있는지(-10, -03) 보면 된다 */
int saves_record(unsigned built) { return built == 0x6162537bu ? 80 : built == 0x61583147u ? 76 : 0; }

unsigned char *saves_convert(const unsigned char *data, size_t size, int record, size_t *out_size) {
    if (!needs((long long)size, record)) return NULL;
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

/* 폴더(\로 끝난다) + 0N + 꼬리. 경로가 MAX_PATH에 들어가지 않으면 0 */
static int name_of(wchar_t *out, const wchar_t *folder, int slot, const wchar_t *tail) {
    int n = swprintf(out, MAX_PATH, L"%ls0%d%ls", folder, slot, tail);
    return n > 0 && n < MAX_PATH;
}
/* 파일 크기. 있으면 1(*size에 넣는다), 없으면 0, 알 수 없으면 -1 */
static int size_of(const wchar_t *path, long long *size) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &d)) {
        DWORD e = GetLastError();
        return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? 0 : -1;
    }
    *size = (long long)d.nFileSizeHigh << 32 | d.nFileSizeLow;
    return 1;
}
/* 바꿀 수 있는 파일인지 본다. 다른 프로그램이 조금이라도 열고 있으면(공유 0으로 열리지 않으면) 0. 파일은 바뀌지 않는다 */
static int writable(const wchar_t *path) {
    HANDLE f = CreateFileW(path, GENERIC_WRITE | DELETE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    CloseHandle(f);
    return 1;
}
static void unslash(wchar_t *p) { size_t n = wcslen(p); if (n > 1 && p[n - 1] == '\\') p[n - 1] = 0; }
/* 끝의 \를 뗀 폴더 이름. MAX_PATH를 넘으면 0이고 leaf에는 아무것도 쓰지 않는다 */
static int leaf_of(wchar_t *leaf, const wchar_t *kept) {
    if (wcslen(kept) >= MAX_PATH) return 0;
    wcscpy(leaf, kept); unslash(leaf);
    return 1;
}
/* 없는 폴더를 위에서부터 만든다. 처음 만든 가장 위의 폴더는 made->top에 적는다. 만든 뒤 폴더가 아니면 0 */
static int make_folders(const wchar_t *path, Made *made) {
    wchar_t at[MAX_PATH];
    if (!leaf_of(at, path)) return 0;
    for (size_t i = 1, n = wcslen(at); i <= n; i++) {
        if (i < n && at[i] != '\\') continue;
        wchar_t keep = at[i]; at[i] = 0;
        if (CreateDirectoryW(at, NULL) && !made->top_new) { wcscpy(made->top, at); made->top_new = 1; }
        at[i] = keep;
    }
    DWORD attr = GetFileAttributesW(at);
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
}
/* 백업 한 파일. 이미 있는 파일은 건드리지 않고 0. 이번 호출이 만든 것이 확실해진 뒤에만 made에 적는다.
   쓴 뒤 크기가 다르면 우리 파일이므로 0을 돌려주고, 호출하는 쪽이 undo로 지운다 */
static int backup_one(const SavesIo *io, const wchar_t *to, const unsigned char *data, size_t size, Made *made) {
    long long now = 0;
    if (size_of(to, &now) != 0 || made->count >= SAVE_BACKUPS) return 0;
    if (!io->write(to, data, size, 0)) return 0;                                        /* 그사이 생긴 파일이면 쓰기가 실패하고 우리 파일이 아니다 */
    wcscpy(made->path[made->count++], to);
    return size_of(to, &now) == 1 && now == (long long)size;
}
/* 원래 파일과 보조 파일(n.dat, e.dat)을 kept에 백업한다. 슬롯 파일은 계획할 때 읽은 바이트를 그대로 쓴다. 없는 보조 파일은 건너뛴다 */
static int backups(const SavesIo *io, const wchar_t *folder, const wchar_t *kept, const Job *jobs, int n, Made *made) {
    static const wchar_t *const tails[] = {L".dat", L"n.dat", L"e.dat"};
    for (int i = 0; i < n; i++)
        for (int t = 0; t < 3; t++) {
            wchar_t from[MAX_PATH], to[MAX_PATH]; long long now = 0; size_t len = 0; unsigned char *bytes = jobs[i].data;
            if (!name_of(from, folder, jobs[i].slot, tails[t]) || !name_of(to, kept, jobs[i].slot, tails[t])) return 0;
            if (t == 0) len = jobs[i].size;
            else {
                int st = size_of(from, &now);
                if (st < 0) return 0;
                if (st == 0) continue;
                bytes = file_read(from, &len);
                if (!bytes) return 0;
            }
            int ok = backup_one(io, to, bytes, len, made);
            if (t) free(bytes);
            if (!ok) return 0;
        }
    return 1;
}
/* 이번에 만든 백업을 지운다. 우리가 만든 폴더는 비었을 때만 위로 지운다 */
static void undo(const Made *made, const wchar_t *leaf) {
    for (int i = made->count; i-- > 0;) { SetFileAttributesW(made->path[i], FILE_ATTRIBUTE_NORMAL); DeleteFileW(made->path[i]); }
    if (!made->top_new) return;
    wchar_t at[MAX_PATH];
    wcscpy(at, leaf);
    for (;;) {
        RemoveDirectoryW(at);
        if (!wcscmp(at, made->top)) break;
        wchar_t *cut = wcsrchr(at, L'\\');
        if (!cut) break;
        *cut = 0;
    }
}
/* 파일 하나를 쓰고 디스크까지 내린다. temp이면 남아 있던 파일을 먼저 지운다(임시 이름이라 지워도 된다). 있는 파일은 덮지 않는다 */
static int write_file(const wchar_t *path, const unsigned char *data, size_t size, int temp) {
    DWORD got = 0; int ok;
    if (temp) { SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL); DeleteFileW(path); }
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    ok = WriteFile(f, data, (DWORD)size, &got, NULL) && got == size && FlushFileBuffers(f);
    ok = CloseHandle(f) && ok;
    if (!ok) DeleteFileW(path);                                                         /* 만든 파일이 덜 쓰였으면 지운다. CREATE_NEW가 성공했으니 우리 파일이다 */
    return ok;
}
static int move_file(const wchar_t *from, const wchar_t *to) { return MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH); }
const SavesIo saves_real_io = {write_file, move_file, 10000};

static void release(Job *jobs, int n) { for (int i = 0; i < n; i++) { free(jobs[i].data); free(jobs[i].out); } }

/* 세 칸을 읽고 바꿀 것을 메모리에서 미리 바꾼다. 파일은 쓰지 않는다. 실패하면 -1이고 메모리는 비운다.
   없는 칸은 건너뛴다. 크기가 다른 버전의 것이면 건드리지 않는다. 같은 크기인데 못 읽으면 -1이다 */
static int plan(const wchar_t *folder, int record, Job *jobs) {
    int n = 0;
    for (int slot = 1; slot <= SAVE_SLOTS; slot++) {
        wchar_t path[MAX_PATH]; long long now = 0; size_t size = 0; unsigned char *data;
        if (!name_of(path, folder, slot, L".dat")) { release(jobs, n); return -1; }
        int st = size_of(path, &now);
        if (st < 0) { release(jobs, n); return -1; }
        if (st == 0 || !needs(now, record)) continue;
        data = file_read(path, &size);
        if (!data || (long long)size != now) { free(data); release(jobs, n); return -1; }
        Job *j = &jobs[n++];
        *j = (Job){slot, size, 0, data, NULL};
        j->out = saves_convert(data, size, record, &j->out_size);
        if (!j->out) { release(jobs, n); return -1; }
    }
    return n;
}

/* 백업 → 임시 파일 쓰기 → 바꾸기 순서다. 바꾸기에 실패하면 바꾼 칸을 메모리의 원래 바이트로 되돌리고 백업을 지운다.
   되돌리지 못하면 백업을 남기고 로그를 한 줄 쓴다 */
static int apply(const SavesIo *io, const wchar_t *folder, const wchar_t *kept, const Job *jobs, int n) {
    wchar_t leaf[MAX_PATH], path[SAVE_SLOTS][MAX_PATH], tmp[SAVE_SLOTS][MAX_PATH];
    Made made = {0}; int replaced = 0, back = 1;
    if (!leaf_of(leaf, kept)) return -1;                                                 /* 길이를 본 뒤에야 어느 것도 복사한다 */
    for (int i = 0; i < n; i++) {
        if (!name_of(path[i], folder, jobs[i].slot, L".dat") || !writable(path[i])) return -1;
        if (!name_of(tmp[i], folder, jobs[i].slot, L".dat.tmp")) return -1;
    }
    if (!make_folders(kept, &made) || !backups(io, folder, kept, jobs, n, &made)) { undo(&made, leaf); return -1; }
    int written = 0;
    while (written < n && io->write(tmp[written], jobs[written].out, jobs[written].out_size, 1)) written++;
    if (written == n) {
        for (; replaced < n; replaced++) if (!io->move(tmp[replaced], path[replaced])) break;
        if (replaced == n) return n;                                                     /* 다 바꿨다. 백업은 kept에 남는다 */
    }
    for (int i = replaced; i < written; i++) DeleteFileW(tmp[i]);                        /* 이번에 쓴 임시 파일 중 바꾸지 못한 것만 지운다. 남이 만든 임시 파일은 건드리지 않는다 */
    for (int i = 0; i < replaced; i++) {                                                 /* 바꾼 칸을 메모리의 원래 바이트로 되돌린다 */
        if (io->write(tmp[i], jobs[i].data, jobs[i].size, 1) && io->move(tmp[i], path[i])) continue;
        back = 0; DeleteFileW(tmp[i]);
    }
    if (back) { undo(&made, leaf); return -1; }
    log_line("saves: a replaced save could not be put back; the originals are in the kept folder");
    return -1;
}

/* 세이브 바꾸기 한 번. 이름 있는 mutex로 나란히 부르는 것을 막는다. 10초 안에 얻지 못하면 -1 */
int saves_fix_with(const wchar_t *folder, const wchar_t *kept, int record, const SavesIo *io) {
    Job jobs[SAVE_SLOTS]; int n, done; DWORD waited;
    if (record != 80 && record != 76) return 0;                                          /* 바꿀 것이 없다. 경로는 건드리지 않는다 */
    HANDLE m = CreateMutexW(NULL, FALSE, L"Local\\diavo-saves");
    if (!m) return -1;
    waited = WaitForSingleObject(m, io->wait_ms);
    if (waited != WAIT_OBJECT_0 && waited != WAIT_ABANDONED) { CloseHandle(m); return -1; }
    n = plan(folder, record, jobs);
    if (n > 0) { done = apply(io, folder, kept, jobs, n); release(jobs, n); }
    else done = n;
    ReleaseMutex(m); CloseHandle(m);
    return done;
}

int saves_fix(const wchar_t *folder, const wchar_t *kept, int record) { return saves_fix_with(folder, kept, record, &saves_real_io); }
