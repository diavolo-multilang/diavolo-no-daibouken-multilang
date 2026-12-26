/* 게임 화면에 넣은 줄: 설정 화면(게임 메뉴 → 설정 → 시스템)의 여덟째부터 「언어」, 「글꼴」, 「효과음 글자」와, 타이틀 메뉴의 넷째 줄 「언어」.
   결정을 누를 때마다 다음 것으로 바뀐다. 지금 언어에서 고를 것이 없는 줄은 나오지 않는다. */
#ifndef MENU_H
#define MENU_H
#include "image.h"
#include "lang.h"

int  menu_install(const Image *game);                                /* 넣을 자리를 하나라도 찾지 못하면 아무것도 바꾸지 않고 0 */
int  menu_on_title(void);                                            /* 화면 번호가 타이틀 메뉴(9)이고 그 넷째 줄을 0.3초 안에 그렸으면 1 */

typedef struct { char label[12], name[12], title[24]; } MenuWords;   /* 「언어」, 「한국어」, 「언어: 한국어」. 게임이 쓰는 바이트. 1바이트가 8픽셀이다 */
void menu_words(Pick what, MenuWords *w);                            /* 게임이 그릴 수 없거나 칸보다 길면 Language와 언어 코드, Font와 번호 등 */
int  menu_rows(void);                                                /* 설정 화면의 줄 수 */
Pick menu_pick(int row);                                             /* 일곱째 줄 뒤의 row에서 고르는 것 */
int  menu_move(int row, int rows, int up, int down);                 /* 설정 화면에서 우리가 옮길 새 줄. 게임이 할 이동이면 -1 */
void menu_fit(void);                                                 /* 설정 화면의 상자를 줄 수에 맞추고, 줄이 줄었으면 커서를 안으로 옮긴다 */
#endif
