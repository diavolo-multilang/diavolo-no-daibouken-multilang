/* 어떤 언어가 있고 지금 무엇을 쓰는지. 창이나 메뉴는 이 함수들만 부르면 된다. 번호 0은 언제나 일본어다. */
#ifndef LANG_H
#define LANG_H
#include <wchar.h>
#include "textfile.h"

int  lang_load_all(const wchar_t *folder);         /* folder의 *.txt 중 번역 파일을 모두 읽는다. 일본어를 포함한 언어 수 */
int  lang_first(unsigned short windows_language);  /* 처음 쓸 언어: settings.ini에 적힌 것, 없으면 Windows 언어에 맞는 것 */
void lang_use(int i);                              /* 바꾼다. 게임의 주 스레드에서만 부른다 */
void lang_set(int i);                              /* 바꾸고, 다음에도 쓰도록 settings.ini에 적는다 */
void lang_next(void);                              /* 다음 번호로 lang_set. 마지막 다음은 처음이다 */
int  lang_count(void);
int  lang_current(void);
const wchar_t *lang_name(int i);                   /* 한국어 */
const wchar_t *lang_version(int i);                /* 2026.12.1. 일본어는 「원본」을 지금 언어로 */
const wchar_t *lang_help(int i);                   /* 언어 창 아래에 보일 조작 설명 */
const char *lang_code(int i);                      /* ko */
const wchar_t *lang_label(int i, int label);       /* 우리 창에 쓰는 말(LABEL_…). 번역 파일에 없으면 영어 */

int  lang_pick_default(unsigned short windows_language, const char *const *codes, int n);
#endif
