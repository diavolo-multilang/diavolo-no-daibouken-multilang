/* 대리 winmm.dll이 진짜 winmm.dll의 함수를 빠짐없이 그대로 넘겨주는지 */
#include "test.h"
#include "proxy_names.h"   /* PROXY_NAMES, PROXY_COUNT: loader/proxy/winmm_exports.txt에서 만든다 */

typedef DWORD (WINAPI *TimeFn)(void);
typedef DWORD (WINAPI *MciFn)(LPCSTR, LPSTR, UINT, HANDLE);
typedef BOOL (WINAPI *MciErrFn)(DWORD, LPSTR, UINT);
static HMODULE proxy, real;

static void loads_from_the_build_folder(void) {
    WCHAR path[MAX_PATH], sys[MAX_PATH];
    GetFullPathNameW(L"build\\dist\\winmm.dll", MAX_PATH, path, NULL);
    proxy = LoadLibraryW(path);
    GetSystemDirectoryW(sys, MAX_PATH - 12); wcscat(sys, L"\\winmm.dll");
    real = LoadLibraryW(sys);
    CHECK(proxy != NULL); CHECK(real != NULL); CHECK(proxy != real);
}
static void exports_every_listed_function(void) {
    CHECK(PROXY_COUNT >= 192);
    for (int i = 0; i < PROXY_COUNT; i++) {
        FARPROC p = GetProcAddress(proxy, PROXY_NAMES[i]);
        if (!p) printf("  missing %s\n", PROXY_NAMES[i]);
        CHECK(p != NULL);
    }
    CHECK(GetProcAddress(proxy, (LPCSTR)2) != NULL);
}
static void system_dll_has_nothing_we_lack(void) {
    const BYTE *b = (const BYTE *)real;
    const IMAGE_NT_HEADERS32 *nt = (const void *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew);
    const IMAGE_EXPORT_DIRECTORY *ex = (const void *)(b + nt->OptionalHeader.DataDirectory[0].VirtualAddress);
    const DWORD *names = (const void *)(b + ex->AddressOfNames);
    for (DWORD i = 0; i < ex->NumberOfNames; i++) {
        const char *n = (const char *)(b + names[i]);
        if (!GetProcAddress(proxy, n)) printf("  not forwarded: %s\n", n);
        CHECK(GetProcAddress(proxy, n) != NULL);
    }
}
static void calls_reach_the_system_dll(void) {
    TimeFn a = (TimeFn)(void *)GetProcAddress(proxy, "timeGetTime"), b = (TimeFn)(void *)GetProcAddress(real, "timeGetTime");
    MciFn ma = (MciFn)(void *)GetProcAddress(proxy, "mciSendStringA"), mb = (MciFn)(void *)GetProcAddress(real, "mciSendStringA");
    MciErrFn ea = (MciErrFn)(void *)GetProcAddress(proxy, "mciGetErrorStringA");
    if (!a || !b || !ma || !mb || !ea) { CHECK(!"functions missing"); return; }
    for (int i = 0; i < 3; i++) { DWORD t = a(), u = b(); CHECK(u - t < 50); }     /* 두 번째 호출부터는 바로 뛴다 */
    DWORD err = ma("play nosuchalias", NULL, 0, NULL);
    CHECK(err != 0); CHECK_INT(err, mb("play nosuchalias", NULL, 0, NULL));
    char text[200] = "";
    CHECK(ea(err, text, sizeof text)); CHECK(text[0] != 0);                          /* 인자 세 개짜리도 스택이 맞는다 */
}
TEST_MAIN(RUN(loads_from_the_build_folder) RUN(exports_every_listed_function) RUN(system_dll_has_nothing_we_lack) RUN(calls_reach_the_system_dll))
