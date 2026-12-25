/* 게임이 찾아 쓰는 윈도우 함수를 바꿔치기한다. DxLib은 GetProcAddress로 함수를 찾으므로 그 함수 하나를 바꾸면 된다. */
#ifndef HOOKS_H
#define HOOKS_H
#include <windows.h>
#include "image.h"

int  hooks_install(const Image *im);                                        /* 게임의 GetProcAddress 칸을 바꿔 문자 코드와 고정폭 글꼴을 일본어 윈도우와 같게 한다. 칸이 없으면 0 */
void hooks_start(void);                                                     /* 글자 그리기와 메시지 처리도 우리를 지나게 한다. 문장을 바꿀 때만 부른다 */
void hooks_override(const char *api, void *replacement, void **original);   /* 게임이 api를 찾으면 replacement를 준다 */
void hooks_on_idle(void (*fn)(void));                                       /* 처리할 메시지가 없을 때, 곧 화면을 한 번 그릴 때마다 */
void hooks_on_key(int vk, void (*fn)(HWND window));                         /* 그 키를 처음 눌렀을 때 한 번, 받은 창과 함께. 게임에는 넘기지 않는다 */
#endif
