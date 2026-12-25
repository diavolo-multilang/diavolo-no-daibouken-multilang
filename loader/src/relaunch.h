/* 게임 다시 켜기. 게임은 한 화면에 하나만 뜨므로, 새로 켠 것은 첫 명령 전에 앞의 것이 끝나기를 기다린다 */
#ifndef RELAUNCH_H
#define RELAUNCH_H
#include <windows.h>

extern DWORD relaunch_limit;           /* 기다리는 한도(ms). 30초. 시험에서만 줄인다 */
int  relaunch(const wchar_t *exe);     /* exe를 그 폴더에서 켜고 우리를 기다리게 한다. 못 켜면 0. 이 프로세스는 부른 쪽이 끝낸다 */
void relaunch_wait(void);              /* 새 프로세스가 맨 먼저. DIAVO_AFTER의 프로세스가 끝나기를 기다리고 그 변수를 지운다 */
#endif
