/* 세이브 파일(01.dat~03.dat)을 -10과 -03 사이에서 바꾼다. 바꾸기 전에 원래 파일을 따로 남긴다. */
#ifndef SAVES_H
#define SAVES_H
#include <stddef.h>
#include <wchar.h>

int saves_record(unsigned built);                                                                    /* 만든 시각 → 한 칸의 바이트 수(-10은 80, -03은 76). 모르면 0 */
unsigned char *saves_convert(const unsigned char *data, size_t size, int record, size_t *out_size);  /* 다 쓰면 free. 바꿀 것이 없거나 다른 버전의 세이브가 아니면 NULL */
/* 바꾼 세이브 수. 0이면 바꿀 것이 없었다. -1이면 원래 파일을 남기지 못했거나 바꿀 수 없었다.
   -1일 때는 보통 아무것도 바꾸지 않았다. 바꾸는 도중에 실패하면 각 파일은 옛것이거나 새것이고, 옛것은 kept에 있다. */
int saves_fix(const wchar_t *folder, const wchar_t *kept, int record);
#endif
