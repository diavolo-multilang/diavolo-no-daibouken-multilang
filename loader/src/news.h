/* 배포판을 알리는 글(update.txt)과 지금 깔린 것을 적은 글(diavo_lang/version.txt)을 읽는다 */
#ifndef NEWS_H
#define NEWS_H
#include <stddef.h>
#include <wchar.h>

typedef struct { wchar_t version[24]; char file[80]; unsigned size; unsigned char sha256[32]; wchar_t notes[4][80]; int note_count; } News;
typedef enum { NEWS_OK, NEWS_BROKEN, NEWS_OTHER_FORMAT } NewsStatus;
/* 서명이 틀리면 내용이 어떻든 NEWS_BROKEN. 서명은 맞는데 형식 번호가 1이 아니면 NEWS_OTHER_FORMAT. NEWS_OK가 아니면 out은 모두 0 */
NewsStatus news_parse(const char *text, size_t size, const unsigned char key[64], const char *language, News *out);
int version_compare(const wchar_t *a, const wchar_t *b);                   /* <0, 0, >0. 숫자끼리: 2026.12.10 > 2026.12.9. ""은 무엇보다 낮다 */

typedef struct { wchar_t version[24]; struct { char name[80]; unsigned char sha256[32]; } files[64]; int count; } Installed;
int installed_parse(const char *text, size_t size, Installed *out);         /* 하나라도 이상하면 0이고 out은 비어 있다 */
#endif
