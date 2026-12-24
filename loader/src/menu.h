/* 게임 화면에 넣은 「언어」 줄: 설정 화면(게임 메뉴 → 설정 → 시스템)의 여덟째 줄과 타이틀 메뉴의 넷째 줄.
   결정을 누를 때마다 다음 언어로 바뀐다. */
#ifndef MENU_H
#define MENU_H
#include "image.h"

int  menu_install(const Image *game);                                /* 넣을 자리를 하나라도 찾지 못하면 아무것도 바꾸지 않고 0 */

typedef struct { char label[12], name[12], title[24]; } MenuWords;   /* 「언어」, 「한국어」, 「언어: 한국어」. 게임이 쓰는 바이트. 1바이트가 8픽셀이다 */
void menu_words(int lang, MenuWords *w);                             /* 게임이 그릴 수 없거나 칸보다 길면 Language와 언어 코드 */
int  menu_move(int row, int up, int down);                           /* 설정 화면에서 우리가 옮길 새 줄. 게임이 할 이동이면 -1 */
#endif
