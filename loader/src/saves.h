/* 세이브 파일(01.dat~03.dat)을 -10과 -03 사이에서 바꾼다. 바꾸기 전에 원래 파일을 따로 남긴다. */
#ifndef SAVES_H
#define SAVES_H
#include <stddef.h>
#include <wchar.h>

int saves_record(unsigned built);                                                                    /* 만든 시각 → 한 칸의 바이트 수(-10은 80, -03은 76). 모르면 0 */
unsigned char *saves_convert(const unsigned char *data, size_t size, int record, size_t *out_size);  /* 다 쓰면 free. 바꿀 것이 없거나 다른 버전의 세이브가 아니면 NULL */

/* 바꾼 세이브 수. 0이면 바꿀 것이 없었다. -1이면 아무것도 바꾸지 않았다. 바꾼 칸을 되돌리지도 못했을 때만 세이브가 섞일 수 있다.
   그때는 옛 파일이 kept에 남고 로그에 한 줄이 남는다. record가 80이나 76이 아니면 경로를 건드리지 않고 0을 돌려준다. */
/* kept는 호출하는 쪽이 만든 정규 경로여야 한다(.. 가 없어야 한다). 이 모듈은 그것을 따로 확인하지 않는다. */
int saves_fix(const wchar_t *folder, const wchar_t *kept, int record);

/* 시험용: 파일을 쓰는 함수와 옮기는 함수를 바꿔 끼운다. 실제 게임은 saves_fix를 쓰고 saves_real_io를 그대로 쓴다. */
typedef struct SavesIo {
    int (*write)(const wchar_t *path, const unsigned char *data, size_t size, int temp);     /* 새 파일을 쓰고 디스크에 내린다. temp이면 남은 파일을 먼저 지운다 */
    int (*move)(const wchar_t *from, const wchar_t *to);                                     /* from을 to 자리에 덮어 옮긴다 */
    unsigned wait_ms;                                                                        /* 다른 호출이 쓰는 중이면 기다리는 밀리초. 실제 게임은 10000 */
} SavesIo;
extern const SavesIo saves_real_io;
int saves_fix_with(const wchar_t *folder, const wchar_t *kept, int record, const SavesIo *io);
#endif
