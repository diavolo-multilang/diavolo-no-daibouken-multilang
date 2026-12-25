#include "start.h"
#include <stdio.h>
#include <wchar.h>

DWORD start_limit = 10000;
static HANDLE held;

/* 게임 폴더마다 따로. 대소문자가 달라도 같은 폴더다 */
static HANDLE folder_mutex(const wchar_t *home) {
    wchar_t lower[1024], name[64]; unsigned hash = 2166136261u;
    lstrcpynW(lower, home, 1024); CharLowerW(lower);
    for (const wchar_t *p = lower; *p; p++) hash = (hash ^ *p) * 16777619u;           /* FNV-1a */
    swprintf(name, 64, L"Local\\diavo-start-%08x", hash);
    return CreateMutexW(NULL, FALSE, name);
}
void start_hold(const wchar_t *home) {
    HANDLE mutex = folder_mutex(home);
    if (!mutex) return;
    DWORD since = GetTickCount(), got = WaitForSingleObject(mutex, 0);
    while (got != WAIT_OBJECT_0 && got != WAIT_ABANDONED) {                          /* 버려진 것: 먼저 켠 것이 놓지 않고 죽었다 */
        HWND w = FindWindowW(L"DiavoLangWindow", NULL);
        if (!w) w = FindWindowW(L"DiavoDialogWindow", NULL);
        if (w) {
            if (IsIconic(w)) ShowWindow(w, SW_RESTORE);
            SetForegroundWindow(w); ExitProcess(0);
        }
        if (GetTickCount() - since >= start_limit) { CloseHandle(mutex); return; }
        got = WaitForSingleObject(mutex, 100);
    }
    held = mutex;
}
void start_release(void) {
    if (held) { ReleaseMutex(held); CloseHandle(held); held = NULL; }
}
