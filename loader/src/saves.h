/* 버전이 다른 세이브 파일(01.dat~03.dat). -10과 -03 사이는 바꾸고 원래 파일을 따로 남긴다. 바꿀 수 없는 것(0.16-12)은 섞이지 않게 따로 옮긴다 */
#ifndef SAVES_H
#define SAVES_H
#include <stddef.h>
#include <wchar.h>

/* 첫 조각으로 가린 종류. OLD는 -10과 -03, RUN은 0.16-12(The Run). data는 파일의 앞 n바이트(820바이트가 있어야 가린다), size는 파일 크기 */
enum { SAVE_UNKNOWN, SAVE_OLD, SAVE_RUN };
int saves_kind(const unsigned char *data, size_t n, long long size);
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
    int (*shift)(const wchar_t *from, const wchar_t *to);                                    /* from의 이름을 to로 바꾼다. to가 있으면 실패한다 */
} SavesIo;
extern const SavesIo saves_real_io;
int saves_fix_with(const wchar_t *folder, const wchar_t *kept, int record, const SavesIo *io);

/* 게임이 세이브를 읽기 전에 한 번. built의 게임에 맞게 바꿀 것은 바꾸고, 읽으면 안 되는 칸(파일과 짝 파일)은 kept로 옮긴다.
   converted는 saves_fix의 값, moved는 옮긴 칸 수(차례가 오지 않으면 -1), stuck은 다른 버전인데 바꾸지도 옮기지도 못한 칸 수. 그 칸은 통째로 남는다 */
typedef struct { int converted, moved, stuck; } SavesDone;
SavesDone saves_settle(const wchar_t *folder, const wchar_t *kept, unsigned built, const SavesIo *io);
#endif
