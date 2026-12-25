/* 그림 속의 글자(이름, 대사, 효과음)를 지금 언어의 것으로 바꿔 그린다. 게임이 그림을 만들 때 아는 네모마다 우리 글자를 얹은 작은 그림을 만들어 두고,
   그 네모를 그릴 때 작은 그림을 대신 준다. */
#ifndef PICTURES_H
#define PICTURES_H
#include <wchar.h>
#include "image.h"

typedef struct {                                             /* DxLib의 BASEIMAGE */
    unsigned char kind[40];                                  /* [4] 한 점의 바이트 수, [5] 비트 수 */
    unsigned char palette[1024];                             /* 파랑, 초록, 빨강, 0 */
    int w, h, pitch; unsigned char *pixels; int mipmaps, count;
} BaseImage;

int  pictures_load(int lang, const wchar_t *path);           /* 그 언어의 .pic. 없거나 깨졌으면 0이고, 그 언어에서는 원래 그림이 나온다 */
int  pictures_install(const Image *im);                      /* 게임의 함수를 찾지 못하면 0 */
int  pictures_effects(int lang);                             /* 그 언어의 .pic에 있는 효과음의 수 */
void pictures_use(int lang, int effects);                    /* effects가 0이면 효과음은 원래 그림으로 그린다 */

/* 게임의 함수를 가로챈 곳에서 부른다 */
void pictures_made(int graph, const BaseImage *im, int (*make)(const BaseImage *), int (*release)(int));      /* 그림 graph가 만들어졌다. make와 release는 그림을 만들고 없애는 함수 */
void pictures_freed(int graph, int (*release)(int));                                     /* 그림 graph가 없어진다. 그 그림에 쓰던 우리 그림도 없앤다 */
void pictures_redirect(int *graph, int *sx, int *sy, int w, int h);                      /* 그릴 그림과 네모를 우리 것으로 */
#endif
