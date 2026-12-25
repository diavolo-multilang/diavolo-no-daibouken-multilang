/* 어떤 언어가 있고 지금 무엇을 쓰는지, 그 언어에서 어떤 글꼴과 효과음 글자를 고를 수 있는지. 창이나 메뉴는 이 함수들만 부르면 된다.
   언어 번호 0은 언제나 일본어다. */
#ifndef LANG_H
#define LANG_H
#include <wchar.h>
#include "textfile.h"

int  lang_load_all(const wchar_t *folder);         /* folder의 *.txt 중 번역 파일을 모두 읽는다. 일본어를 포함한 언어 수. settings_open을 먼저 부른다 */
int  lang_first(unsigned short windows_language);  /* 처음 쓸 언어: 정해 둔 것이나 settings.ini에 적힌 것, 없으면 Windows 언어에 맞는 것 */
int  lang_is_chosen(void);                         /* 정해 두었거나 settings.ini가 읽어 들인 언어를 가리키면 1 */
void lang_decide(int i);                           /* 바꾸지는 않고 적어 둔다. 적지 못해도 이번에는 이것이다 */
void lang_use(int i);                              /* 바꾼다. 게임의 주 스레드에서만 부른다 */
int  lang_count(void);
int  lang_current(void);
const wchar_t *lang_name(int i);                   /* 한국어 */
const wchar_t *lang_version(int i);                /* 2026.12.1. 일본어는 「원본」을 지금 언어로 */
const wchar_t *lang_help(int i);                   /* 언어 창 아래에 보일 조작 설명 */
const char *lang_code(int i);                      /* ko */
const wchar_t *lang_label(int i, int label);       /* 우리 창에 쓰는 말(LABEL_…). 번역 파일에 없으면 영어 */

/* 플레이어가 고르는 것. 글꼴과 효과음 글자는 언어마다 따로 고르고, 아래 함수들은 지금 언어의 것을 말한다 */
typedef enum { PICK_LANGUAGE, PICK_FONT, PICK_EFFECTS, PICKS } Pick;
int  lang_choices(Pick what);                      /* 고를 수 있는 수. 고를 것이 없으면 1 */
int  lang_chosen(Pick what);
const wchar_t *lang_choice(Pick what, int i);      /* 한국어, 나눔스퀘어. 효과음 글자는 0이 원래 글자(日本語), 1이 지금 언어의 것 */
const wchar_t *lang_pick_label(Pick what);         /* 「언어」, 「글꼴」, 「효과음 글자」 */
const wchar_t *lang_font_family(int i);            /* i번째 글꼴의 Windows 이름. 글꼴이 없는 언어면 빈 글 */
void lang_choose(Pick what, int i);                /* 바꾸고, 다음에도 쓰도록 settings.ini에 적는다 */
void lang_next(Pick what);                         /* 다음 것으로 lang_choose. 마지막 다음은 처음이다 */

int  lang_pick_default(unsigned short windows_language, const char *const *codes, int n);
#endif
