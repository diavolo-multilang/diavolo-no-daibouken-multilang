/* 실행 파일에서 문장을 가리키는 곳을 찾아 고른 언어의 문장으로 바꾼다. 원문은 건드리지 않는다. */
#ifndef PATCHER_H
#define PATCHER_H
#include "image.h"

typedef struct {
    int refs;                       /* 바꿀 수 있는 참조 수 */
    int keys_found, keys_total;     /* 가장 잘 맞는 번역 파일에서, 코드가 가리키는 문장 수와 전체 문장 수 */
    int slots;                      /* .data에 바로 든 이름 칸 수 */
    int already_translated;         /* 원문은 파일에 있는데 코드가 가리키지 않으면 1. 이미 다른 말로 고쳐진 실행 파일이다 */
} ScanStats;

int  patcher_scan(const Image *im, ScanStats *st);   /* 문장의 90% 이상을 코드가 가리키면 1. 아무것도 바꾸지 않는다 */
void patcher_apply(int lang);                        /* 찾은 곳을 모두 lang으로 */
#endif
