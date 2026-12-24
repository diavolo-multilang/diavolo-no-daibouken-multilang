/* 이름과 숫자를 끼워 문장을 만든다. 번역문의 "을(를)" 같은 표시는 앞말의 소리에 맞춰 조사 하나로 줄인다. */
#ifndef COMPOSE_H
#define COMPOSE_H
#include <stdarg.h>
#include <stddef.h>

typedef const char *(*ShownFn)(const char *name);              /* %s에 들어갈 말 → 화면에 낼 말. NULL이면 그대로 넣는다 */

int compose_format(char *dst, size_t size, const char *format, va_list args, ShownFn shown, int *cut);   /* 넣은 바이트 수. 칸이 모자라 줄이거나 잘랐으면 cut이 1 */
#endif
