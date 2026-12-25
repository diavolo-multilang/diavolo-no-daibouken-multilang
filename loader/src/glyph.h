/* 한글 그리기. DxLib이 GetGlyphOutlineW로 글자 모양을 얻을 때, 한글 코드면 한글 글꼴의 모양을 준다. */
#ifndef GLYPH_H
#define GLYPH_H
#include <windows.h>
#include "image.h"

typedef DWORD (WINAPI *GlyphFn)(HDC, UINT, UINT, LPGLYPHMETRICS, DWORD, LPVOID, const MAT2 *);
extern GlyphFn glyph_original;

typedef struct { wchar_t family[LF_FACESIZE]; int size, width, shift; } GlyphFont;      /* 글꼴 이름, 크기와 가로 폭(%), 위로 올릴 픽셀 */

int   glyph_open(const wchar_t *path, wchar_t family[LF_FACESIZE]);        /* 글꼴 파일을 이 프로세스에서만 연다. 못 열면 0 */
void  glyph_use(const GlyphFont *font, const GlyphFont *like);             /* 이제부터 font로 그리고, 한 글자가 차지하는 폭은 like의 것으로 한다. 처음은 맑은 고딕이다. 주 스레드에서만 */
DWORD WINAPI glyph_outline(HDC dc, UINT ch, UINT format, LPGLYPHMETRICS gm, DWORD size, LPVOID bits, const MAT2 *matrix);

/* DxLib은 한 번 그린 글자를 글꼴마다 보관한다. 이것이 되면 glyph_use가 보관한 글자를 비운다. 안 되면 이미 나온 글자는 게임을 다시 켤 때까지 전 글꼴로 남는다 */
int   glyph_install(const Image *game);
typedef void (__cdecl *GlyphReset)(void *handle, int);
void  glyph_flush(char *const *handles, int count, GlyphReset reset);
#endif
