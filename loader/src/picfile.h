/* 그림 글자 파일(ko.pic 등). 게임 그림의 어느 네모를 어떻게 바꾸는지만 있고 게임의 그림은 없다. tools/pictures.py가 만든다. */
#ifndef PICFILE_H
#define PICFILE_H
#include <stddef.h>

typedef struct { unsigned short x, y; } PicPlace;
typedef struct {
    int sheet_w, sheet_h, w, h;                       /* 큰 그림의 크기와 네모의 크기 */
    int effect;                                       /* 1이면 효과음, 0이면 글 */
    int places, sums, colours; unsigned size;
    const PicPlace *at;                               /* 내용이 같은 네모의 왼쪽 위 */
    const unsigned char *sum, *colour, *runs;
} Pic;
typedef struct { int count; Pic pics[]; } PicFile;

PicFile *picfile_parse(const void *bytes, size_t size);     /* 조금이라도 어긋나면 NULL. 결과는 풀지 않는다 */
/* 네모의 내용을 나타내는 값: 빨강, 초록, 파랑의 CRC32. palette는 DxLib의 색표(파랑, 초록, 빨강, 0) 256개 */
unsigned picfile_sum(const unsigned char *pixels, int pitch, int w, int h, const unsigned char *palette);
int  picfile_knows(const Pic *p, unsigned sum);
/* 색표에 없는 색을 네모가 쓰지 않는 칸에 넣는다. 남는 칸이 없으면 그대로 두고, 그릴 때 가장 가까운 색을 쓴다 */
void picfile_colours(const Pic *p, const unsigned char *from, int pitch, unsigned char *palette);
/* 원래 네모 from으로 w * h 바이트의 새 네모를 만든다 */
void picfile_draw(const Pic *p, const unsigned char *from, int pitch, const unsigned char *palette, unsigned char *to);
#endif
