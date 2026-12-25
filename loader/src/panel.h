/* 게임 창 위에 띄우는 파란 창의 공용 부분. 떠 있는 동안 게임은 멈춘다. */
#ifndef PANEL_H
#define PANEL_H
#include <windows.h>

enum { PANEL_SIDE = 20, PANEL_BLUE = RGB(24, 24, 152), PANEL_BAR = RGB(64, 64, 208), PANEL_WHITE = RGB(255, 255, 255), PANEL_PALE = RGB(176, 184, 240) };
typedef enum { PANEL_SMALL, PANEL_BIG } PanelFont;

HFONT panel_font(PanelFont font);
int   panel_width(PanelFont font, const wchar_t *text);                                    /* 글의 폭 */
void  panel_say(HDC dc, PanelFont font, COLORREF colour, int x, int y, const wchar_t *text);
/* 큰 글자를 글꼴 family로 쓴다. 다른 글꼴의 큰 글자와 밑줄이 맞는다. family가 비어 있으면 원래 글꼴 */
int   panel_width_in(const wchar_t *family, const wchar_t *text);
void  panel_say_in(HDC dc, const wchar_t *family, COLORREF colour, int x, int y, const wchar_t *text);
HWND  panel_create(HWND owner, const wchar_t *class_name, const wchar_t *title, WNDPROC on_message, int cx, int cy);   /* owner 가운데에. 아직 보이지 않는다 */
void  panel_paint(HWND w, void (*draw)(HDC dc, const RECT *r));                            /* WM_PAINT에서 부른다 */
void  panel_run(HWND w, HWND focus, const int *is_open, int (*take)(const MSG *m));        /* *is_open이 0이 될 때까지. take가 1을 주면 그 메시지는 창에 보내지 않는다 */
void  panel_wait_for_release(void);                                                        /* 창에서 누른 키가 게임으로, 게임에서 누른 키가 창으로 이어지지 않게 모두 뗄 때까지 잠깐 기다린다 */
#endif
