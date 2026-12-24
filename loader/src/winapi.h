/* 게임이 Windows에 넘기는 글자(창 제목, 대화상자, 파일 이름)를 바꾼다.
   게임은 일본어 코드로 넘기지만 한국어 Windows는 한국어 코드로 읽어서, 그대로 두면 `問題` 대신 `뽦묋`이라는 폴더가 생긴다. */
#ifndef WINAPI_H
#define WINAPI_H
#include <windows.h>
#include "image.h"

int  winapi_install(const Image *im);              /* 바꾼 함수의 수. hooks_install 뒤에 부른다 */
void winapi_switch(int lang);                      /* 게임 창의 제목을 그 언어로 다시 쓴다. disc.txt를 어떤 문자 코드로 쓸지도 정한다 */
int  winapi_is_game_path(const char *path);        /* 게임이 지은 상대 경로이고 ASCII가 아닌 글자가 있으면 1 */
HWND winapi_game_window(void);                     /* 아직 없으면 NULL */
#endif
