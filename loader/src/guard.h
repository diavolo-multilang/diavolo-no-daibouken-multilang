/* 게임의 문장 복사·조합·그리기 함수를 감싼다. 칸보다 긴 문장은 글자를 쪼개지 않고 잘라 게임이 꺼지지 않게 하고,
   이름표(아이템·적·함정)를 채울 때 그 칸을 적어 두었다가 언어를 바꿀 때 함께 바꾼다.
   데이터 파일에서 읽은 이름(색 이름 등)은 칸에 두고 화면에 낼 때만 바꾼다. */
#ifndef GUARD_H
#define GUARD_H
#include <stddef.h>
#include "image.h"

int guard_install(const Image *im);                              /* 복사·조합 함수 셋을 정확히 하나씩 찾아 감쌌으면 1. 아니면 아무것도 바꾸지 않는다 */
int guard_switch(int lang, int *filled, int *changed);           /* 적어 둔 칸의 수. 우리가 넣은 문장 그대로인 칸만 lang으로 바꾼다 */
void guard_store_names(int on);                                 /* 켜 두는 동안은 복사할 때 데이터 파일의 이름을 바꾸지 않는다. 이름을 지으면 그 칸이 저장된다 */
int guard_font(int font);                                        /* 지금 언어로 그릴 때 쓸 글꼴 번호. 일본어가 아니면 능력 줄의 고정폭 글꼴만 바뀐다 */
int guard_x(int x, int y, const char *text, int font);           /* 지금 언어로 그릴 때의 가로 자리. 일본어가 아니면 하이 스코어의 제목만 가운데로 옮긴다 */

/* 아래는 끝을 0으로 막고, 잘렸으면 1을 준다 */
int guard_copy(char *dst, size_t size, const char *src);
int guard_append(char *dst, size_t size, const char *src);
#endif
