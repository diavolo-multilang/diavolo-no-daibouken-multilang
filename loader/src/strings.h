/* 모든 언어의 문장. 일본어 문장 하나가 열쇠 하나다. 한번 더한 문장의 주소는 게임이 꺼질 때까지 유효하다. */
#ifndef STRINGS_H
#define STRINGS_H
#include "textfile.h"

enum { KIND_TEXT, KIND_PUSH, KIND_NEVER, KIND_DATA };         /* PUSH: 함수에 넘기는 자리에서만 번역. DATA: 데이터 파일에서 읽거나 암호화되어 있는 글 */

int  strings_add(const TextFile *file);                       /* 언어 번호. 1부터이고 0은 언제나 일본어 */
int  strings_languages(void);                                 /* 일본어를 포함한 언어 수 */
int  strings_count(void);                                     /* 열쇠 수 */
int  strings_find(const char *ja);                            /* 열쇠, 없으면 -1 */
const char *strings_text(int lang, int key);                  /* 번역이 없으면 strings_text(0, key)와 같은 주소 */
void strings_register(int key, const char *original);         /* 실행 파일 안의 원문 주소 */
int  strings_key_of(const char *pointer);                     /* 원문이나 번역문의 시작 주소 → 열쇠, 아니면 -1 */
int  strings_kind(const char *ja);
const char *strings_shown(int lang, const char *text);        /* DATA이면 그 언어의 번역, 아니면 text 그대로 */
#endif
