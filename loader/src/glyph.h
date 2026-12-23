/* 한글 그리기. DxLib이 GetGlyphOutlineW로 글자 모양을 얻을 때, 한글 코드면 한글 글꼴의 모양을 준다. */
#ifndef GLYPH_H
#define GLYPH_H
#include <windows.h>

typedef DWORD (WINAPI *GlyphFn)(HDC, UINT, UINT, LPGLYPHMETRICS, DWORD, LPVOID, const MAT2 *);
extern GlyphFn glyph_original;

int   glyph_load_font(const wchar_t *path);                                /* 이 프로세스에서만 연다. 못 열면 0이고 지금 글꼴(처음은 맑은 고딕)을 쓴다 */
void  glyph_set_metrics(int size_percent, int width_percent, int shift);   /* 크기, 가로 폭, 위로 올릴 픽셀. 기본 100, 100, 0 */
DWORD WINAPI glyph_outline(HDC dc, UINT ch, UINT format, LPGLYPHMETRICS gm, DWORD size, LPVOID bits, const MAT2 *matrix);
#endif
