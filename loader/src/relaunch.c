#include "relaunch.h"
#include <stdio.h>
#include <wchar.h>
#include <wctype.h>

#define AFTER L"DIAVO_AFTER"                    /* 끝나기를 기다릴 프로세스의 번호 */

DWORD relaunch_limit = 30000;

int relaunch(const wchar_t *exe) {
    wchar_t folder[1024], command[1100], id[16], before[32];
    wcsncpy(folder, exe, 1023); folder[1023] = 0;
    wchar_t *slash = wcsrchr(folder, L'\\'); if (slash) slash[1] = 0;
    _snwprintf(command, 1099, L"\"%ls\"", exe); command[1099] = 0;
    swprintf(id, 16, L"%lu", GetCurrentProcessId());
    DWORD had = GetEnvironmentVariableW(AFTER, before, 32);
    STARTUPINFOW si = {.cb = sizeof si}; PROCESS_INFORMATION pi;
    SetEnvironmentVariableW(AFTER, id);                                                    /* 켜는 동안만 두면 새 프로세스만 물려받는다 */
    int started = CreateProcessW(exe, command, NULL, NULL, FALSE, 0, NULL, slash ? folder : NULL, &si, &pi);
    SetEnvironmentVariableW(AFTER, had && had < 32 ? before : NULL);
    if (!started) return 0;
    AllowSetForegroundWindow(pi.dwProcessId);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return 1;
}

void relaunch_wait(void) {
    wchar_t text[16], *end;
    DWORD length = GetEnvironmentVariableW(AFTER, text, 16);
    SetEnvironmentVariableW(AFTER, NULL);
    if (!length || length >= 16 || !iswdigit(text[0])) return;
    DWORD id = wcstoul(text, &end, 10);
    if (*end || id == GetCurrentProcessId()) return;
    HANDLE before = OpenProcess(SYNCHRONIZE, FALSE, id);                                   /* 이미 끝났으면 열리지 않는다 */
    if (!before) return;
    WaitForSingleObject(before, relaunch_limit);                                           /* 번호가 다른 프로세스에 다시 쓰였어도 여기서 풀린다 */
    CloseHandle(before);
}
