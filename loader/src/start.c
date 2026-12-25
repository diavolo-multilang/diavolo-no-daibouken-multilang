#include "start.h"
#include <stdio.h>
#include <wchar.h>

DWORD start_limit = 10000;
static HANDLE held, note;                       /* note: 잡고 있는 프로세스의 번호를 적어 두는 이름 있는 메모리 */
static DWORD *holder;

typedef struct { DWORD id; HWND window; } Search;
static BOOL CALLBACK its_window(HWND w, LPARAM at) {
    Search *s = (Search *)at; DWORD id = 0; wchar_t name[32];
    GetWindowThreadProcessId(w, &id);
    if (id == s->id && GetClassNameW(w, name, 32) && (!wcscmp(name, L"DiavoLangWindow") || !wcscmp(name, L"DiavoDialogWindow"))) s->window = w;
    return !s->window;
}
/* 잡고 있는 프로세스의 창. 함께 떠 있는 다른 게임 폴더의 창은 보지 않는다 */
static HWND holder_window(const wchar_t *id_name) {
    Search s = {0, NULL}; HANDLE map = OpenFileMappingW(FILE_MAP_READ, FALSE, id_name);
    if (!map) return NULL;
    const DWORD *id = MapViewOfFile(map, FILE_MAP_READ, 0, 0, sizeof *id);
    if (id) { s.id = *id; UnmapViewOfFile(id); }
    CloseHandle(map);
    if (s.id) EnumWindows(its_window, (LPARAM)&s);
    return s.window;
}
void start_hold(const wchar_t *home) {
    wchar_t lower[1024], name[64], id_name[64]; unsigned hash = 2166136261u;
    lstrcpynW(lower, home, 1024); CharLowerW(lower);
    for (const wchar_t *p = lower; *p; p++) hash = (hash ^ *p) * 16777619u;           /* FNV-1a. 게임 폴더마다 따로, 대소문자는 가리지 않는다 */
    swprintf(name, 64, L"Local\\diavo-start-%08x", hash); swprintf(id_name, 64, L"Local\\diavo-start-pid-%08x", hash);
    HANDLE mutex = CreateMutexW(NULL, FALSE, name);
    if (!mutex) return;
    DWORD since = GetTickCount(), got = WaitForSingleObject(mutex, 0);
    while (got != WAIT_OBJECT_0 && got != WAIT_ABANDONED) {                          /* 버려진 것: 먼저 켠 것이 놓지 않고 죽었다 */
        HWND w = holder_window(id_name);
        if (w) {
            if (IsIconic(w)) ShowWindow(w, SW_RESTORE);
            SetForegroundWindow(w); ExitProcess(0);
        }
        if (GetTickCount() - since >= start_limit) { CloseHandle(mutex); return; }
        got = WaitForSingleObject(mutex, 100);
    }
    held = mutex;
    note = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof *holder, id_name);
    holder = note ? MapViewOfFile(note, FILE_MAP_WRITE, 0, 0, sizeof *holder) : NULL;
    if (holder) *holder = GetCurrentProcessId();
}
void start_release(void) {
    if (!held) return;
    if (holder) { *holder = 0; UnmapViewOfFile(holder); holder = NULL; }               /* 게임이 시작된 뒤의 창(F9)은 여기 것이 아니다 */
    if (note) { CloseHandle(note); note = NULL; }
    ReleaseMutex(held); CloseHandle(held); held = NULL;
}
