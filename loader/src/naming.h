/* 이름 짓기. 게임의 글자판이 뜰 때 우리 입력창을 먼저 띄우고, 정해진 글을 게임의 글자 칸에 넣는다.
   이름을 저장하고 기록에 남기는 일은 게임의 코드가 그대로 한다. 일본어일 때는 아무것도 하지 않는다. */
#ifndef NAMING_H
#define NAMING_H
#include <wchar.h>
#include "image.h"

enum { NAME_CELLS = 20 };                                 /* 글자 칸의 수. 반각으로 센 가장 긴 폭이기도 하다 */
typedef struct { char text[NAME_CELLS][2], bytes[NAME_CELLS]; int count, width; } NameCells;
typedef enum { NAME_OK, NAME_EMPTY, NAME_TOO_LONG, NAME_UNKNOWN } NameResult;

NameResult naming_fill(const wchar_t *text, NameCells *out, wchar_t *unknown);      /* 게임에서 쓸 수 없는 글자가 있으면 그 글자를 unknown에 */
int naming_install(const Image *im);                      /* 이름 짓기 함수를 찾아 감쌌으면 1. 아니면 아무것도 바꾸지 않는다 */
#endif
