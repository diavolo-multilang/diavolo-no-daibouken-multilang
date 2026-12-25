/* 다시 켜기. 이 시험 실행 파일을 자식 프로세스로 켜서 맡은 일(DIAVO_TEST_ROLE)을 시킨다 */
#include "test.h"
#include "relaunch.h"
#include <stdlib.h>
#include <wchar.h>

static wchar_t self[1024], result[MAX_PATH];

static int get(const wchar_t *name, wchar_t *out, int cap) { *out = 0; return GetEnvironmentVariableW(name, out, cap); }
static int has(const wchar_t *name) { SetLastError(0); return GetEnvironmentVariableW(name, NULL, 0) || GetLastError() != ERROR_ENVVAR_NOT_FOUND; }
static void set_after(const wchar_t *format, DWORD pid) { wchar_t text[32]; swprintf(text, 32, format, pid); SetEnvironmentVariableW(L"DIAVO_AFTER", text); }

/* 맡은 일을 적어 자신을 켠다. folder가 없으면 지금 폴더에서 */
static PROCESS_INFORMATION start(const wchar_t *role, const wchar_t *folder) {
    STARTUPINFOW si = {.cb = sizeof si}; PROCESS_INFORMATION pi = {0}; wchar_t command[1100];
    swprintf(command, 1100, L"\"%ls\"", self);
    SetEnvironmentVariableW(L"DIAVO_TEST_ROLE", role);
    CHECK(CreateProcessW(self, command, NULL, NULL, FALSE, 0, NULL, folder, &si, &pi));
    SetEnvironmentVariableW(L"DIAVO_TEST_ROLE", NULL);
    CloseHandle(pi.hThread); return pi;
}
static void finish(PROCESS_INFORMATION pi) { TerminateProcess(pi.hProcess, 0); WaitForSingleObject(pi.hProcess, 5000); CloseHandle(pi.hProcess); }
static DWORD waited(void) { DWORD t = GetTickCount(); relaunch_wait(); return GetTickCount() - t; }

static void waits_for_the_process_named_in_the_environment(void) {
    PROCESS_INFORMATION other = start(L"sleep700", NULL);
    set_after(L"%lu", other.dwProcessId);
    DWORD t = waited();
    CHECK(WaitForSingleObject(other.hProcess, 0) == WAIT_OBJECT_0); CHECK(t >= 500);
    CHECK(!has(L"DIAVO_AFTER"));                                                    /* 나중에 켜는 것이 물려받지 않게 */
    finish(other);
}
static void gives_up_after_the_limit(void) {
    CHECK_INT(relaunch_limit, 30000);
    PROCESS_INFORMATION other = start(L"sleep20000", NULL);
    set_after(L"%lu", other.dwProcessId); relaunch_limit = 300;
    DWORD t = waited(); relaunch_limit = 30000;
    CHECK(t >= 250 && t < 5000); CHECK(WaitForSingleObject(other.hProcess, 0) == WAIT_TIMEOUT);
    finish(other);
}
static void does_nothing_with_what_is_not_a_process_id(void) {
    PROCESS_INFORMATION other = start(L"sleep20000", NULL); relaunch_limit = 3000;
    static const wchar_t *const WRONG[] = {L"%luabc", L" %lu", L"-%lu", L"+%lu", L"%lu;1", L"x%lu"};      /* 살아 있는 번호가 섞여 있어도 */
    for (int i = 0; i < 6; i++) {
        set_after(WRONG[i], other.dwProcessId);
        CHECK(waited() < 1000); CHECK(!has(L"DIAVO_AFTER"));
    }
    static const wchar_t *const OTHERS[] = {L"", L"abc", L"0", L"99999999999999999999999999999999"};
    for (int i = 0; i < 4; i++) {
        SetEnvironmentVariableW(L"DIAVO_AFTER", OTHERS[i]);
        CHECK(waited() < 1000); CHECK(!has(L"DIAVO_AFTER"));
    }
    set_after(L"%lu", GetCurrentProcessId()); CHECK(waited() < 1000);              /* 자신은 기다리지 않는다 */
    CHECK(waited() < 1000);                                                         /* 변수가 없다 */
    relaunch_limit = 30000; finish(other);
}
static void does_not_wait_for_what_has_ended(void) {
    PROCESS_INFORMATION other = start(L"sleep0", NULL); DWORD id = other.dwProcessId;
    CHECK(WaitForSingleObject(other.hProcess, 10000) == WAIT_OBJECT_0);
    set_after(L"%lu", id); CHECK(waited() < 1000);                  /* 손잡이가 남아 번호가 살아 있을 때 */
    CloseHandle(other.hProcess);
    set_after(L"%lu", id); CHECK(waited() < 1000); CHECK(!has(L"DIAVO_AFTER"));
}
static void does_not_start_what_is_not_there(void) {
    SetEnvironmentVariableW(L"DIAVO_AFTER", L"keep"); wchar_t now[32];
    CHECK(!relaunch(L"C:\\no such folder\\diavo.exe"));
    get(L"DIAVO_AFTER", now, 32); CHECK(!wcscmp(now, L"keep"));
    SetEnvironmentVariableW(L"DIAVO_AFTER", NULL);
}
static void puts_its_own_environment_back(void) {
    SetEnvironmentVariableW(L"DIAVO_AFTER", L"keep"); SetEnvironmentVariableW(L"DIAVO_TEST_ROLE", L"sleep100"); wchar_t now[32];
    CHECK(relaunch(self));
    SetEnvironmentVariableW(L"DIAVO_TEST_ROLE", NULL);
    get(L"DIAVO_AFTER", now, 32); CHECK(!wcscmp(now, L"keep"));
    SetEnvironmentVariableW(L"DIAVO_AFTER", NULL);
}
static void puts_back_a_value_of_any_length(void) {
    static wchar_t long_one[600], now[600]; static const int LENGTHS[] = {31, 32, 40, 599};
    for (int i = 0; i < 4; i++) {
        for (int c = 0; c < LENGTHS[i]; c++) long_one[c] = L'7';
        long_one[LENGTHS[i]] = 0; SetEnvironmentVariableW(L"DIAVO_AFTER", long_one);
        CHECK(!relaunch(L"C:\\no such folder\\diavo.exe"));
        get(L"DIAVO_AFTER", now, 600); CHECK(!wcscmp(now, long_one));
    }
    SetEnvironmentVariableW(L"DIAVO_AFTER", L""); CHECK(!relaunch(L"C:\\no such folder\\diavo.exe")); CHECK(has(L"DIAVO_AFTER"));
    SetEnvironmentVariableW(L"DIAVO_AFTER", NULL); CHECK(!relaunch(L"C:\\no such folder\\diavo.exe")); CHECK(!has(L"DIAVO_AFTER"));
}
/* 켜는 쪽이 끝난 뒤에야 새로 켠 것이 움직이는지, 그 폴더에서 켜지는지. 결과는 새로 켠 것이 파일에 적는다 */
static void starts_the_program_to_wait_for_us(void) {
    wchar_t temp[MAX_PATH]; GetTempPathW(MAX_PATH, temp);
    DeleteFileW(result); SetEnvironmentVariableW(L"DIAVO_TEST_OUT", result);
    PROCESS_INFORMATION middle = start(L"restart", temp); DWORD code = 99;
    CHECK(WaitForSingleObject(middle.hProcess, 10000) == WAIT_OBJECT_0); GetExitCodeProcess(middle.hProcess, &code); CHECK_INT(code, 0);
    CloseHandle(middle.hProcess);
    char text[128] = "";
    for (int i = 0; i < 100 && !strchr(text, '\n'); i++) {
        Sleep(100); FILE *f = _wfopen(result, L"rb");
        if (f) { text[fread(text, 1, sizeof text - 1, f)] = 0; fclose(f); }
    }
    CHECK_STR(text, "waited=1 removed=1 folder=1 quoted=1\n");
    SetEnvironmentVariableW(L"DIAVO_TEST_OUT", NULL);
}

/* ---- 자식이 하는 일 ---- */
static int new_process(void) {
    wchar_t after[32], here[1024], folder[1024], out[MAX_PATH];
    get(L"DIAVO_AFTER", after, 32);
    HANDLE before = OpenProcess(SYNCHRONIZE, FALSE, wcstoul(after, NULL, 10));
    relaunch_wait();
    int ended = before && WaitForSingleObject(before, 0) == WAIT_OBJECT_0;
    GetCurrentDirectoryW(1024, here); wcscpy(folder, self); *wcsrchr(folder, L'\\') = 0;
    get(L"DIAVO_TEST_OUT", out, MAX_PATH);
    FILE *f = _wfopen(out, L"wb"); if (!f) return 1;
    fprintf(f, "waited=%d removed=%d folder=%d quoted=%d\n", ended, !has(L"DIAVO_AFTER"), !_wcsicmp(here, folder), *GetCommandLineW() == L'"');
    fclose(f); return 0;
}
static int restart(void) {
    SetEnvironmentVariableW(L"DIAVO_TEST_ROLE", L"new");
    if (!relaunch(self)) return 1;
    if (has(L"DIAVO_AFTER")) return 2;
    Sleep(700); return 0;
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    GetModuleFileNameW(NULL, self, 1024);
    wchar_t role[32];
    if (get(L"DIAVO_TEST_ROLE", role, 32)) {
        if (!wcsncmp(role, L"sleep", 5)) { Sleep(wcstoul(role + 5, NULL, 10)); return 0; }
        return !wcscmp(role, L"restart") ? restart() : new_process();
    }
    if (has(L"DIAVO_AFTER")) return 0;                /* 맡은 일 없이 켜졌다. 시험을 되풀이하면 끝없이 늘어난다 */
    GetTempPathW(MAX_PATH, result); wcscat(result, L"diavo-relaunch-result.txt");
    RUN(waits_for_the_process_named_in_the_environment) RUN(gives_up_after_the_limit) RUN(does_nothing_with_what_is_not_a_process_id) RUN(does_not_wait_for_what_has_ended)
    RUN(does_not_start_what_is_not_there) RUN(puts_its_own_environment_back) RUN(puts_back_a_value_of_any_length) RUN(starts_the_program_to_wait_for_us)
    printf("%d checks, %d failures\n", test_checks, test_failures); return test_failures != 0;
}
