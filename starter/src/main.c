/* Diavolo-Starter.exe 진입점. 네트워크·레지스트리·셸 명령 없이 내장 번역 묶음만 읽어 UI를 띄운다 */
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include "resource.h"
#include "plan.h"
#include "window.h"

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    (void)prev; (void)cmd; (void)show;
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    HRSRC res = FindResourceW(inst, MAKEINTRESOURCEW(IDR_PACKAGE_ZIP), MAKEINTRESOURCEW(10));
    HGLOBAL mem = res ? LoadResource(inst, res) : NULL;
    const unsigned char *pkg = mem ? LockResource(mem) : NULL;
    size_t pkg_size = res ? SizeofResource(inst, res) : 0;

    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    const wchar_t *initial = (argv && argc >= 2 && argv[1][0]) ? argv[1] : NULL;

    StarterEnv env;
    starter_env_default(&env);
    int rc = starter_ui_run(&env, pkg, pkg_size, initial);

    if (argv) LocalFree(argv);
    if (SUCCEEDED(hr)) CoUninitialize();
    return rc;
}
