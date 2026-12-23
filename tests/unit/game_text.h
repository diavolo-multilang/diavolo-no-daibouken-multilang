/* 시험에서 게임 글자(바이트)를 적기 쉽게 한다 */
#ifndef GAME_TEXT_H
#define GAME_TEXT_H
#include "test.h"
#include "codes.h"
#include "textfile.h"
static inline const char *T(const wchar_t *w) {            /* L"가あ" → 게임 바이트. 최근 16개까지 유효하다 */
    static char ring[16][512]; static int at; char *b = ring[at++ & 15];
    if (codes_from_wide(w, b, 512) < 0) printf("  T(): 쓸 수 없는 글자\n");
    return b;
}
static inline TextFile *parse(const char *utf8) { return textfile_parse(utf8, strlen(utf8)); }
static inline const char *lookup(const TextFile *f, const wchar_t *ja) {
    for (int i = f->count; i--;) if (!strcmp(f->rows[i].ja, T(ja))) return f->rows[i].text;
    return "(없음)";
}
#endif
