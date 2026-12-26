#include "dialog.h"
#include "panel.h"
#include <limits.h>
#include <wchar.h>
#include <windowsx.h>

enum { SIDE = PANEL_SIDE, MIN_W = 300, MAX_W = 600, ROW = 28, MAX_ROWS = 12, CURSOR = 22, SIDE_GAP = 24, TIMER_ID = 1 };

static const Dialog *cur;
static int is_open, chosen, count, visible, scrollable, selected, scroll;
static int cx, cy, inner, has_small;
static int title_y, title_h, small_y, small_h, body_y, body_h, rows_y, foot_y, foot_h;
static wchar_t small_text[256];
static LPARAM last_mouse;
static int pressed;                             /* 단추를 누른 줄 */

static int measure_text(PanelFont font, const wchar_t *text, int max_w, int *height) {
    if (!text || !*text) { if (height) *height = 0; return 0; }
    HDC dc = GetDC(NULL); HGDIOBJ old = SelectObject(dc, panel_font(font));
    RECT rc = {0, 0, max_w, 0};
    UINT flags = DT_CALCRECT | DT_NOPREFIX | (max_w > 0 ? DT_WORDBREAK | DT_EDITCONTROL : 0);
    DrawTextW(dc, text, -1, &rc, flags);
    SelectObject(dc, old); ReleaseDC(NULL, dc);
    if (height) *height = rc.bottom;
    return rc.right;
}

static void triangle(HDC dc, int x, int y, int across, int half) {
    POINT p[] = {{x, y - half}, {x + across, y}, {x, y + half}};
    SelectObject(dc, GetStockObject(WHITE_BRUSH)); SelectObject(dc, GetStockObject(NULL_PEN)); Polygon(dc, p, 3);
}

static void arrow_v(HDC dc, HBRUSH brush, int x, int y, int dir) {                                          /* dir: -1 위, +1 아래 */
    POINT p[] = {{x, y + dir * 5}, {x - 6, y}, {x + 6, y}};
    SelectObject(dc, brush); SelectObject(dc, GetStockObject(NULL_PEN)); Polygon(dc, p, 3);
}

static void draw_wrapped(HDC dc, PanelFont font, COLORREF colour, int y, int h, const wchar_t *text) {
    if (h <= 0 || !text || !*text) return;
    SelectObject(dc, panel_font(font)); SetTextColor(dc, colour);
    RECT rc = {SIDE, y, SIDE + inner, y + h};
    DrawTextW(dc, text, -1, &rc, DT_LEFT | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);
}

static void draw_row(HDC dc, const RECT *r, HBRUSH bar, int y, int idx) {
    if (idx == selected) { RECT b = {10, y, r->right - 10, y + ROW}; FillRect(dc, &b, bar); triangle(dc, SIDE, y + 14, 9, 6); }
    const wchar_t *text = cur->rows[idx].text ? cur->rows[idx].text : L"";
    const wchar_t *side = cur->rows[idx].side;
    int right_edge = r->right - SIDE;
    if (side && *side) {
        int sw = measure_text(PANEL_SMALL, side, 0, NULL) + 2, max_sw = inner - CURSOR - 60;
        if (max_sw < 40) max_sw = 40;
        if (sw > max_sw) sw = max_sw;
        RECT sr = {r->right - SIDE - sw, y + 6, r->right - SIDE, y + ROW};
        SelectObject(dc, panel_font(PANEL_SMALL)); SetTextColor(dc, PANEL_PALE);
        DrawTextW(dc, side, -1, &sr, DT_RIGHT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        right_edge = sr.left - 12;
    }
    RECT tr = {SIDE + CURSOR, y + 3, right_edge, y + ROW};
    SelectObject(dc, panel_font(PANEL_BIG)); SetTextColor(dc, PANEL_WHITE);
    DrawTextW(dc, text, -1, &tr, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

static void draw(HDC dc, const RECT *r) {
    HBRUSH bar = CreateSolidBrush(PANEL_BAR), pale = CreateSolidBrush(PANEL_PALE);
    draw_wrapped(dc, PANEL_BIG, PANEL_WHITE, title_y, title_h, cur->title);
    if (has_small && small_text[0]) {
        RECT sr = {SIDE, small_y, SIDE + inner, small_y + small_h};
        SelectObject(dc, panel_font(PANEL_SMALL)); SetTextColor(dc, PANEL_PALE);
        DrawTextW(dc, small_text, -1, &sr, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
    draw_wrapped(dc, PANEL_SMALL, PANEL_WHITE, body_y, body_h, cur->body);
    if (scrollable && scroll > 0) arrow_v(dc, pale, r->right / 2, rows_y - 4, -1);
    for (int i = 0; i < visible; i++) draw_row(dc, r, bar, rows_y + i * ROW, scroll + i);
    if (scrollable && scroll + visible < count) arrow_v(dc, pale, r->right / 2, rows_y + visible * ROW + 4, 1);
    draw_wrapped(dc, PANEL_SMALL, PANEL_PALE, foot_y, foot_h, cur->foot);
    DeleteObject(pale); DeleteObject(bar);
}

static void select_row(HWND w, int row) {
    if (row < 0 || row >= count || row == selected) return;
    selected = row;
    if (selected < scroll) scroll = selected;
    else if (selected >= scroll + visible) scroll = selected - visible + 1;
    InvalidateRect(w, NULL, FALSE);
}

static int row_at(LPARAM lp) {
    int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
    if (!visible || x < 10 || x >= cx - 10 || y < rows_y || y >= rows_y + visible * ROW) return -1;
    return scroll + (y - rows_y) / ROW;
}

static void close_with(HWND w, int value) {
    chosen = value; is_open = 0;
    if (cur && cur->tick) KillTimer(w, TIMER_ID);
}

static LRESULT CALLBACK on_message(HWND w, UINT message, WPARAM wp, LPARAM lp) {
    int row, held = (int)(lp >> 30 & 1);
    switch (message) {
    case WM_KEYDOWN:
        if (wp == VK_UP && count > 0) select_row(w, (selected + count - 1) % count);
        else if (wp == VK_DOWN && count > 0) select_row(w, (selected + 1) % count);
        else if ((wp == VK_RETURN || wp == 'Z') && !held && count > 0) close_with(w, selected);
        else if ((wp == VK_ESCAPE || wp == 'X') && !held) close_with(w, -1);
        return 0;
    case WM_MOUSEMOVE:                                  /* 창이 마우스 아래에 뜨면 움직이지 않아도 온다. 그것으로 커서를 옮기지 않는다 */
        if (last_mouse != (LPARAM)-1 && lp != last_mouse && (row = row_at(lp)) >= 0) select_row(w, row);
        last_mouse = lp;
        return 0;
    case WM_LBUTTONDOWN: pressed = row_at(lp); return 0;
    case WM_LBUTTONUP:                                  /* 이 창에서, 같은 줄에서 누른 것만 고른다 */
        row = pressed; pressed = -1;
        if (row >= 0 && row_at(lp) == row) close_with(w, row);
        return 0;
    case WM_MOUSEWHEEL:
        if (scrollable) {
            short delta = GET_WHEEL_DELTA_WPARAM(wp);
            int steps = delta / WHEEL_DELTA;
            if (!steps) steps = delta > 0 ? 1 : -1;
            int next = scroll - steps * 3;
            if (next < 0) next = 0;
            if (next > count - visible) next = count - visible;
            if (next != scroll) {
                scroll = next;
                if (selected < scroll) selected = scroll;
                else if (selected >= scroll + visible) selected = scroll + visible - 1;
                InvalidateRect(w, NULL, FALSE);
            }
        }
        return 0;
    case WM_TIMER:
        if (wp == TIMER_ID && cur && cur->tick && is_open) {
            int ans = INT_MIN;
            const wchar_t *next = cur->tick(&ans);
            if (ans != INT_MIN) { close_with(w, ans); return 0; }
            if (next && wcscmp(small_text, next)) {
                wcsncpy(small_text, next, 255); small_text[255] = 0;
                InvalidateRect(w, NULL, FALSE);
            }
        }
        return 0;
    case WM_CLOSE: close_with(w, -1); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: panel_paint(w, draw); return 0;
    }
    return DefWindowProcW(w, message, wp, lp);
}

static void layout(const Dialog *d) {
    int w = MIN_W - 2 * SIDE, n;
    if ((n = measure_text(PANEL_BIG, d->title, 0, NULL) + 2) > w) w = n;
    if (d->small && (n = measure_text(PANEL_SMALL, d->small, 0, NULL) + 2) > w) w = n;
    if (d->body && (n = measure_text(PANEL_SMALL, d->body, 0, NULL) + 2) > w) w = n;
    for (int i = 0; i < count; i++) {
        n = CURSOR + measure_text(PANEL_BIG, d->rows[i].text ? d->rows[i].text : L"", 0, NULL) + 2;
        if (d->rows[i].side && *d->rows[i].side) n += SIDE_GAP + measure_text(PANEL_SMALL, d->rows[i].side, 0, NULL) + 2;
        if (n > w) w = n;
    }
    if (d->foot && (n = measure_text(PANEL_SMALL, d->foot, 0, NULL) + 2) > w) w = n;
    if (w > MAX_W - 2 * SIDE) w = MAX_W - 2 * SIDE;
    inner = w; cx = inner + 2 * SIDE;

    int y = 16;
    title_y = y; measure_text(PANEL_BIG, d->title, inner, &title_h); y += title_h;
    has_small = d->small != NULL;                              /* tick이 글을 바꾸려면 처음 글이 있어야 한다 */
    small_y = small_h = 0;
    if (has_small) { y += 4; small_y = y; measure_text(PANEL_SMALL, L"Ag", inner, &small_h); y += small_h; }
    body_y = body_h = 0;
    if (d->body && *d->body) { y += has_small ? 8 : 10; body_y = y; measure_text(PANEL_SMALL, d->body, inner, &body_h); y += body_h; }
    visible = count > MAX_ROWS ? MAX_ROWS : count;
    scrollable = count > MAX_ROWS;
    rows_y = y;
    if (visible > 0) {
        y += scrollable ? 16 : 12; rows_y = y; y += visible * ROW;
        if (scrollable) y += 12;
    }
    foot_y = foot_h = 0;
    if (d->foot && *d->foot) { y += scrollable ? 4 : 12; foot_y = y; measure_text(PANEL_SMALL, d->foot, inner, &foot_h); y += foot_h; }
    cy = y + 16;
}

int dialog_run(HWND owner, const Dialog *d) {
    if (!d || !d->title) return -1;
    cur = d; is_open = 1; chosen = -1; last_mouse = (LPARAM)-1; pressed = -1;
    count = d->rows && d->count > 0 ? d->count : 0;
    selected = count ? (d->selected < 0 ? 0 : d->selected >= count ? count - 1 : d->selected) : -1;
    scroll = 0;
    if (d->small) { wcsncpy(small_text, d->small, 255); small_text[255] = 0; } else small_text[0] = 0;
    layout(d);
    if (scrollable) {
        if (selected >= visible) scroll = selected - visible + 1;
        if (scroll > count - visible) scroll = count - visible;
    }
    HWND w = panel_create(owner, L"DiavoDialogWindow", d->title, on_message, cx, cy);
    if (!w) { cur = NULL; return -1; }
    if (d->tick) SetTimer(w, TIMER_ID, 100, NULL);
    panel_run(w, w, &is_open, NULL);
    cur = NULL;
    if (owner) panel_wait_for_release();
    return chosen;
}
