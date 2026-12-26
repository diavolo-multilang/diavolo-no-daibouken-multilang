/* 질문·알림·목록을 보여 주고 줄을 하나 고르는 파란 창. F9 창과 같은 모양과 키를 쓴다. */
#ifndef DIALOG_H
#define DIALOG_H
#include <windows.h>

typedef struct { const wchar_t *text, *side; } DialogRow;                                                   /* side: 오른쪽의 작은 흐린 글. NULL 가능 */
typedef struct {
    const wchar_t *title, *small, *body, *foot;                                                             /* title 말고는 NULL 가능. body는 \n으로 여러 줄. small을 tick으로 채울 창은 L""로 시작한다 */
    const DialogRow *rows; int count, selected;
    const wchar_t *(*tick)(int *answer);                                                                    /* 100ms마다 부른다. 새 small 또는 유지(NULL). *answer를 적으면 그 값으로 닫힌다 */
} Dialog;

int dialog_run(HWND owner, const Dialog *d);                                                                /* 고른 줄. Esc·X로 닫거나 창을 만들지 못하면 -1 */
#endif
