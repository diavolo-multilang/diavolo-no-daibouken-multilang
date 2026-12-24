/* 실행 중인 게임 실행 파일의 구조. 위치는 모두 base에서의 거리(RVA)다. */
#ifndef IMAGE_H
#define IMAGE_H

typedef struct {
    unsigned char *base;
    unsigned text, text_size, rdata, rdata_size, data, data_size, reloc, reloc_size, entry;
    unsigned built;                                                        /* 만든 시각. 같은 0.16이라도 빌드마다 다르다 */
} Image;

int    image_open(Image *im, void *module);                                /* 32비트이고 필요한 네 구역이 있으면 1 */
void  *image_find(const Image *im, const char *pattern, int *count);       /* 코드에서 "8B FF ?? 55" 모양을 찾는다. 첫 위치와 찾은 수 */
void **image_import(const Image *im, const char *dll, const char *name);   /* 가져오기 표에서 그 함수의 칸 */
void   image_each_reloc(const Image *im, void (*fn)(unsigned *site, void *arg), void *arg);  /* 주소가 적힌 곳 전부 */
int    image_poke(void *where, const void *bytes, unsigned size);          /* 보호된 메모리에 쓴다 */
int    image_call(unsigned char *site, unsigned size, const void *to);     /* size바이트짜리 명령(5~7)을 to를 부르는 명령으로 바꾼다 */
#endif
