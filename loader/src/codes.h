/* 게임이 쓰는 문자(일본어 코드 932)와 유니코드 사이의 변환.
   한글은 translations/codes.tsv가 정한 2바이트 코드를 쓴다. */
#ifndef CODES_H
#define CODES_H
#include <stddef.h>
#include <wchar.h>

int     codes_encode_char(wchar_t ch, unsigned char out[2]);         /* 표에 있는 한글이면 1 */
wchar_t codes_decode_pair(unsigned char lead, unsigned char trail);  /* 우리 코드가 아니면 0 */
wchar_t codes_hangul_from_wide(wchar_t ch);    /* DxLib이 932로 풀어 넘긴 글자 → 한글. 우리 것이 아니면 0 */
int     codes_from_wide(const wchar_t *src, char *dst, int cap);     /* 바이트 수. 쓸 수 없는 글자 -1, 칸 부족 -2 */
int     codes_to_wide(const char *src, int len, wchar_t *dst, int cap);  /* 글자 수. len이 -1이면 끝까지 */
int     codes_narrow(const char *src, char *dst, size_t size);       /* 전각 영문·숫자·부호만으로 된 글을 반각으로. 바이트 수. 그런 글이 아니면 0 */
size_t  codes_fit(const char *src, size_t max);                      /* 글자를 쪼개지 않는 앞부분의 바이트 수 */
#endif
