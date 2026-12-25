/* 게임이 시작되기 전의 창은 하나만. 이 시험 실행 파일을 자식으로 켜서 한 번 더 켠 것의 노릇을 시킨다. 창은 보이지 않는 데스크톱에만 만든다 */
#include "test.h"
#include "start.h"
#include <stdlib.h>
#include <wchar.h>

static wchar_t self[1024], desktop[64] = L"WinSta0\\", home[MAX_PATH];

static PROCESS_INFORMATION launch(const wchar_t *where, const wchar_t *role, DWORD limit) {
    wchar_t command[1100], text[16]; STARTUPINFOW si = {.cb = sizeof si, .lpDesktop = desktop}; PROCESS_INFORMATION pi = {0};
    swprintf(command, 1100, L"\"%ls\"", self); swprintf(text, 16, L"%lu", limit);
    SetEnvironmentVariableW(L"DIAVO_TEST_HOME", where); SetEnvironmentVariableW(L"DIAVO_TEST_ROLE", role); SetEnvironmentVariableW(L"DIAVO_TEST_LIMIT", text);
    CHECK(CreateProcessW(self, command, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi));
    SetEnvironmentVariableW(L"DIAVO_TEST_HOME", NULL); CloseHandle(pi.hThread); return pi;
}
/* 한 번 더 켠다. 끝날 때까지 이 스레드의 창을 돌리고, after밀리초 뒤에 then을 부른다. 종료 코드를 돌려준다: 0은 물러남, 7은 그대로 감 */
static DWORD again(const wchar_t *where, DWORD limit, DWORD after, void (*then)(void), DWORD *took) {
    PROCESS_INFORMATION pi = launch(where, L"again", limit); DWORD since = GetTickCount(), code = 99; MSG m;
    while (GetTickCount() - since < 20000 && WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT) {
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        if (then && GetTickCount() - since >= after) { then(); then = NULL; }
        MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, 20, QS_ALLINPUT);
    }
    *took = GetTickCount() - since;
    GetExitCodeProcess(pi.hProcess, &code); TerminateProcess(pi.hProcess, 99); CloseHandle(pi.hProcess); return code;
}
static HWND window(const wchar_t *name) {
    WNDCLASSW c = {.lpfnWndProc = DefWindowProcW, .hInstance = GetModuleHandleW(NULL), .lpszClassName = name}; RegisterClassW(&c);
    HWND w = CreateWindowExW(0, name, name, WS_POPUP | WS_VISIBLE, 0, 0, 100, 100, NULL, NULL, c.hInstance, NULL); CHECK(w != NULL); return w;
}

/* 내려 둔 창이면 새로 켠 것이 그냥 사라진 것처럼 보인다. 앞으로 가져오는 것(SetForegroundWindow)은 입력이 없는 보이지 않는 데스크톱에서는 볼 수 없다 */
static void brings_back_a_window_that_was_minimised(void) {
    DWORD took; HWND w = window(L"DiavoLangWindow");
    start_hold(home);
    ShowWindow(w, SW_MINIMIZE); CHECK(IsIconic(w));
    CHECK_INT(again(home, 10000, 0, NULL, &took), 0); CHECK(!IsIconic(w));
    start_release(); DestroyWindow(w);
}
static void steps_back_for_the_window_of_the_first(void) {
    static const wchar_t *const CLASSES[] = {L"DiavoLangWindow", L"DiavoDialogWindow"};
    wchar_t upper[MAX_PATH]; wcscpy(upper, home); CharUpperW(upper); DWORD took;
    start_hold(home);
    for (int i = 0; i < 2; i++) {
        HWND w = window(CLASSES[i]);
        CHECK_INT(again(home, 10000, 0, NULL, &took), 0); CHECK(took < 5000);
        CHECK_INT(again(upper, 10000, 0, NULL, &took), 0);                          /* 폴더 이름의 대소문자는 같은 것이다 */
        DestroyWindow(w);
    }
    start_release();
}
static void goes_on_when_the_first_lets_go(void) {
    DWORD took;
    start_hold(home);
    CHECK_INT(again(home, 10000, 700, start_release, &took), 7); CHECK(took >= 600 && took < 5000);
}
static void goes_on_after_the_limit(void) {
    DWORD took;
    CHECK_INT(start_limit, 10000);
    start_hold(home);
    CHECK_INT(again(home, 1200, 0, NULL, &took), 7); CHECK(took >= 1100 && took < 6000);
    start_release();
}
static void leaves_another_folder_alone(void) {
    wchar_t other[MAX_PATH]; swprintf(other, MAX_PATH, L"%lsother\\", home); DWORD took;
    HWND w = window(L"DiavoLangWindow"); start_hold(home);
    CHECK_INT(again(other, 10000, 0, NULL, &took), 7); CHECK(took < 5000);
    start_release(); DestroyWindow(w);
}
static PROCESS_INFORMATION keeper;
static void kill_the_keeper(void) { TerminateProcess(keeper.hProcess, 1); }
static void goes_on_when_the_first_dies(void) {
    DWORD took;
    keeper = launch(home, L"keep", 10000); Sleep(700);
    CHECK_INT(again(home, 10000, 700, kill_the_keeper, &took), 7); CHECK(took >= 600 && took < 5000);
    WaitForSingleObject(keeper.hProcess, 5000); CloseHandle(keeper.hProcess);
}

/* B 폴더의 창이 떠 있어도 A를 기다리는 것은 B를 건드리지 않는다. 창은 A를 잡은 프로세스의 것만 본다 */
static void does_not_touch_the_window_of_another_folder(void) {
    wchar_t other[MAX_PATH]; swprintf(other, MAX_PATH, L"%lsother\\", home); DWORD took; HWND w = NULL;
    PROCESS_INFORMATION b = launch(other, L"show", 10000);
    for (int i = 0; i < 200 && !(w && IsIconic(w)); i++) { Sleep(50); w = FindWindowW(L"DiavoLangWindow", NULL); }
    CHECK(w && IsIconic(w));
    start_hold(home);                                                        /* A를 잡은 것은 이 프로세스이고 창이 없다 */
    CHECK_INT(again(home, 1200, 0, NULL, &took), 7); CHECK(took >= 1100 && took < 6000);
    CHECK(IsIconic(w));
    start_release();
    TerminateProcess(b.hProcess, 0); WaitForSingleObject(b.hProcess, 5000); CloseHandle(b.hProcess);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    wchar_t role[16], where[MAX_PATH], limit[16];
    if (GetEnvironmentVariableW(L"DIAVO_TEST_HOME", where, MAX_PATH)) {
        GetEnvironmentVariableW(L"DIAVO_TEST_ROLE", role, 16); GetEnvironmentVariableW(L"DIAVO_TEST_LIMIT", limit, 16);
        start_limit = wcstoul(limit, NULL, 10); start_hold(where);
        if (!wcscmp(role, L"keep")) Sleep(20000);
        if (!wcscmp(role, L"show")) {                                    /* 내려 둔 언어 창을 가진 채 잡고 있는다 */
            ShowWindow(window(L"DiavoLangWindow"), SW_MINIMIZE); MSG m;
            while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
        }
        start_release(); return 7;
    }
    GetModuleFileNameW(NULL, self, 1024);
    swprintf(desktop + 8, 56, L"diavo-start-%lu", GetCurrentProcessId());
    swprintf(home, MAX_PATH, L"C:\\diavo-start-시험-%lu\\", GetCurrentProcessId());    /* 있는 폴더가 아니어도 된다. 이름만 쓴다 */
    HDESK hidden = CreateDesktopW(desktop + 8, NULL, NULL, 0, GENERIC_ALL, NULL);
    if (!hidden || !SetThreadDesktop(hidden)) { printf("FAIL no hidden desktop\n"); return 1; }    /* 화면에는 아무것도 띄우지 않는다 */
    RUN(steps_back_for_the_window_of_the_first) RUN(brings_back_a_window_that_was_minimised) RUN(goes_on_when_the_first_lets_go) RUN(goes_on_after_the_limit) RUN(leaves_another_folder_alone) RUN(goes_on_when_the_first_dies) RUN(does_not_touch_the_window_of_another_folder)
    printf("%d checks, %d failures\n", test_checks, test_failures); return test_failures != 0;
}
