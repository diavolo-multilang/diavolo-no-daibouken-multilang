#include "ui.h"
#include "hooks.h"
#include "lang.h"
#include "panel.h"
#include <windowsx.h>

#define TITLE L"언어 / 言語 / Language"
enum { TOP = 44, ROW = 28, SIDE = PANEL_SIDE, BOTTOM = 42 };

static HWND asked_from;                         /* F9를 받은 창 */
static int asked, is_open, selected, chosen;    /* selected와 chosen은 줄 번호 */
static int order[64], rows;                     /* 줄 → 언어 번호. 번역이 먼저고 일본어 원문이 마지막 */

static void draw(HDC dc, const RECT *r) {
    HBRUSH bar = CreateSolidBrush(PANEL_BAR);
    panel_say(dc, PANEL_SMALL, PANEL_PALE, SIDE, 16, TITLE);
    for (int i = 0; i < rows; i++) {
        int y = TOP + ROW * i, lang = order[i];
        if (i == selected) {
            RECT b = {10, y, r->right - 10, y + ROW}; FillRect(dc, &b, bar);
            POINT arrow[] = {{SIDE, y + 8}, {SIDE + 9, y + 14}, {SIDE, y + 20}};
            SelectObject(dc, GetStockObject(WHITE_BRUSH)); SelectObject(dc, GetStockObject(NULL_PEN)); Polygon(dc, arrow, 3);
        }
        panel_say(dc, PANEL_BIG, PANEL_WHITE, SIDE + 22, y + 3, lang_name(lang));
        panel_say(dc, PANEL_SMALL, PANEL_PALE, r->right - SIDE - panel_width(PANEL_SMALL, lang_version(lang)), y + 6, lang_version(lang));
    }
    panel_say(dc, PANEL_SMALL, PANEL_PALE, SIDE, r->bottom - BOTTOM + 12, lang_help(lang_current()));
    DeleteObject(bar);
}

static void select_row(HWND w, int row) {
    if (row == selected) return;
    selected = row; InvalidateRect(w, NULL, FALSE);
}

static int row_at(LPARAM position) {
    int y = GET_Y_LPARAM(position) - TOP;
    return y >= 0 && y < ROW * rows ? y / ROW : -1;
}

static LRESULT CALLBACK on_message(HWND w, UINT message, WPARAM wp, LPARAM lp) {
    int row, held = lp >> 30 & 1;
    switch (message) {
    case WM_KEYDOWN:
        if (wp == VK_UP) select_row(w, (selected + rows - 1) % rows);
        else if (wp == VK_DOWN) select_row(w, (selected + 1) % rows);
        else if ((wp == VK_RETURN || wp == 'Z') && !held) { chosen = selected; is_open = 0; }      /* Z와 X는 게임의 결정, 취소 키 */
        else if ((wp == VK_ESCAPE || wp == 'X' || wp == VK_F9) && !held) is_open = 0;
        return 0;
    case WM_MOUSEMOVE: if ((row = row_at(lp)) >= 0) select_row(w, row); return 0;
    case WM_LBUTTONUP: if ((row = row_at(lp)) >= 0) { chosen = row; is_open = 0; } return 0;
    case WM_CLOSE: is_open = 0; return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: panel_paint(w, draw); return 0;
    }
    return DefWindowProcW(w, message, wp, lp);
}

static void run(HWND owner) {
    rows = 0; chosen = -1; is_open = 1;
    for (int i = 1; i <= lang_count(); i++) {
        order[rows] = i % lang_count();
        if (order[rows] == lang_current()) selected = rows;
        rows++;
    }
    int cx = max(panel_width(PANEL_SMALL, TITLE), panel_width(PANEL_SMALL, lang_help(lang_current())));
    for (int i = 0; i < rows; i++) cx = max(cx, 22 + panel_width(PANEL_BIG, lang_name(order[i])) + 40 + panel_width(PANEL_SMALL, lang_version(order[i])));
    HWND w = panel_create(owner, L"DiavoLangWindow", TITLE, on_message, cx + 2 * SIDE, TOP + ROW * rows + BOTTOM);
    if (!w) return;
    panel_run(w, w, &is_open, NULL);
    if (chosen >= 0 && order[chosen] != lang_current()) lang_choose(PICK_LANGUAGE, order[chosen]);
    panel_wait_for_release();
}

static void on_key(HWND window) { asked = 1; asked_from = GetAncestor(window, GA_ROOT); }
static void on_idle(void) { if (asked) { asked = 0; run(asked_from); } }

void ui_start(void) { hooks_on_key(VK_F9, on_key); hooks_on_idle(on_idle); }
