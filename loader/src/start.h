/* 게임이 시작되기 전에 창(언어 창, 버전 창, 세이브 바꾸기)이 뜨는 동안은 한 번 더 켜도 하나만 남는다.
   게임의 한 번만 켜기(DxLib)는 진입점 뒤에야 듣고, 언어가 다르면 창 클래스 이름도 달라 듣지 않는다 */
#ifndef START_H
#define START_H
#include <windows.h>

/* 같은 게임 폴더(home)의 다른 것이 이 구간에 있으면 기다린다. 그것의 창이 보이면 앞으로 가져오고 조용히 끝난다(종료 코드 0) */
void start_hold(const wchar_t *home);
void start_release(void);
extern DWORD start_limit;               /* 창 없이 기다리는 시간. 넘으면 그냥 간다 */
#endif
