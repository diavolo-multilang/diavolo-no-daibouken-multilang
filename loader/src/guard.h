/* 게임의 문장 복사·조합 함수를 감싼다. 칸보다 긴 문장은 글자를 쪼개지 않고 잘라 게임이 꺼지지 않게 하고,
   이름표(아이템·적·함정)를 채울 때 그 칸을 적어 두었다가 언어를 바꿀 때 함께 바꾼다. */
#ifndef GUARD_H
#define GUARD_H
#include <stdarg.h>
#include <stddef.h>
#include "image.h"

int guard_install(const Image *im);                              /* 세 함수를 정확히 하나씩 찾아 감쌌으면 1. 아니면 아무것도 바꾸지 않는다 */
int guard_switch(int lang, int *filled, int *changed);           /* 적어 둔 칸의 수. 우리가 넣은 문장 그대로인 칸만 lang으로 바꾼다 */

/* 아래는 끝을 0으로 막고, 잘렸으면 1을 준다 */
int guard_copy(char *dst, size_t size, const char *src);
int guard_append(char *dst, size_t size, const char *src);
int guard_format(char *dst, size_t size, const char *format, va_list args, int *cut);   /* 넣은 바이트 수 */
#endif
