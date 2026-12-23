/* 진짜 winmm.dll로 넘겨주기. 껍데기 함수와 표는 tools/gen_proxy.py가 만든다.
   게임뿐 아니라 DxLib과 dsound.dll도 이름이 같은 이 DLL을 쓰게 되므로 모든 함수를 넘긴다. */
#include <windows.h>
#include "proxy_names.h"

extern void *proxy_table[PROXY_COUNT + 1];

/* 함수가 처음 불릴 때 껍데기가 부른다. 돌려준 주소로 뛴다. */
void *proxy_resolve(int index) {
    static HMODULE real;
    if (!real) {
        WCHAR path[MAX_PATH + 16];
        UINT n = GetSystemDirectoryW(path, MAX_PATH);
        lstrcpyW(path + n, L"\\winmm.dll");
        real = LoadLibraryW(path);
    }
    void *fn = (void *)GetProcAddress(real, index < PROXY_COUNT ? PROXY_NAMES[index] : (LPCSTR)PROXY_ORDINAL);
    if (!fn) {   /* 이 Windows에 없는 함수를 불렀다. 인자 수를 모르므로 계속할 수 없다. */
        MessageBoxW(NULL, L"winmm.dll", L"diavolo loader", MB_ICONERROR);
        ExitProcess(1);
    }
    proxy_table[index] = fn;
    return fn;
}
