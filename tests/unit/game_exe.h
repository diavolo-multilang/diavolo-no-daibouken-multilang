/* 진짜 게임 실행 파일을 켜지 않고 메모리에 펼쳐 본다. 파일이 없으면 NULL */
#ifndef GAME_EXE_H
#define GAME_EXE_H
#include <stdlib.h>
#include "test.h"
static inline unsigned char *map_exe(const char *build) {
    wchar_t name[32], path[600];
    swprintf(name, 32, L"DIAVO_EXE_%S", build);
    if (!GetEnvironmentVariableW(name, path, 600)) return NULL;
    HMODULE m = LoadLibraryExW(path, NULL, DONT_RESOLVE_DLL_REFERENCES);
    if (!m) printf("  건너뜀: 원본 %s 없음\n", build);
    return (unsigned char *)m;
}
#endif
