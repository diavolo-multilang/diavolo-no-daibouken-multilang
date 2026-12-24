/* 이름을 키보드로 치는 창. 한글 입력기를 쓸 수 있다. */
#ifndef NAMEBOX_H
#define NAMEBOX_H
#include <windows.h>
#include "naming.h"

int namebox_ask(HWND owner, NameCells *name);      /* Enter로 정했으면 1. 빈칸이면 name->count가 0이다. Esc로 닫았으면 0 */
#endif
