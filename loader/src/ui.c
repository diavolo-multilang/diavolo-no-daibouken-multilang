#include "ui.h"
#include "hooks.h"
#include "lang.h"
#include "panel.h"
#include <windowsx.h>

#define TITLE L"언어 / 言語 / Language"
enum { TOP = 44, ROW = 28, GAP = 13, SIDE = PANEL_SIDE, BOTTOM = 42, ARROW = 14 };

static HWND asked_from;                         /* F9를 받은 창 */
static int asked, is_open, selected, chosen;    /* selected와 chosen은 줄 번호 */
static int order[64], languages, rows;          /* 언어 줄 → 언어 번호. 번역이 먼저고 일본어 원문이 마지막 */
static Pick options[PICKS];                     /* 그 아래의 줄: 글꼴, 효과음 글자. 고를 것이 없는 줄은 없다 */

static int top_of(int row) { return TOP + ROW * row + (row >= languages ? GAP : 0); }      /* 언어와 나머지 사이에 줄을 하나 긋는다 */
static const wchar_t *family_of(Pick what, int i) { return what == PICK_FONT ? lang_font_family(i) : L""; }      /* 글꼴 이름은 그 글꼴로 쓴다 */

static void triangle(HDC dc, int x, int y, int across, int half) {      /* across가 음수면 왼쪽을 가리킨다 */
    POINT p[] = {{x, y - half}, {x + across, y}, {x, y + half}};
    SelectObject(dc, GetStockObject(WHITE_BRUSH)); SelectObject(dc, GetStockObject(NULL_PEN)); Polygon(dc, p, 3);
}

static void draw_language(HDC dc, const RECT *r, int y, int lang) {
    panel_say(dc, PANEL_BIG, PANEL_WHITE, SIDE + 22, y + 3, lang_name(lang));
    panel_say(dc, PANEL_SMALL, PANEL_PALE, r->right - SIDE - panel_width(PANEL_SMALL, lang_version(lang)), y + 6, lang_version(lang));
}
static void draw_option(HDC dc, const RECT *r, int y, Pick what) {
    int i = lang_chosen(what), right = r->right - SIDE - ARROW; const wchar_t *family = family_of(what, i), *name = lang_choice(what, i); int left = right - panel_width_in(family, name);
    panel_say(dc, PANEL_BIG, PANEL_WHITE, SIDE + 22, y + 3, lang_pick_label(what));
    panel_say_in(dc, family, PANEL_WHITE, left, y + 3, name);
    triangle(dc, left - ARROW + 7, y + 14, -7, 5); triangle(dc, right + ARROW - 7, y + 14, 7, 5);
}
static void draw(HDC dc, const RECT *r) {
    HBRUSH bar = CreateSolidBrush(PANEL_BAR);
    panel_say(dc, PANEL_SMALL, PANEL_PALE, SIDE, 16, TITLE);
    if (rows > languages) { RECT line = {SIDE, TOP + ROW * languages + GAP / 2, r->right - SIDE, TOP + ROW * languages + GAP / 2 + 1}; FillRect(dc, &line, bar); }
    for (int i = 0; i < rows; i++) {
        int y = top_of(i);
        if (i == selected) { RECT b = {10, y, r->right - 10, y + ROW}; FillRect(dc, &b, bar); triangle(dc, SIDE, y + 14, 9, 6); }
        if (i < languages) draw_language(dc, r, y, order[i]); else draw_option(dc, r, y, options[i - languages]);
    }
    panel_say(dc, PANEL_SMALL, PANEL_PALE, SIDE, r->bottom - BOTTOM + 12, lang_help(lang_current()));
    DeleteObject(bar);
}

static void select_row(HWND w, int row) {
    if (row == selected) return;
    selected = row; InvalidateRect(w, NULL, FALSE);
}
/* 언어를 고르면 창을 닫고, 나머지는 바로 바꾸고 열어 둔다 */
static void decide(HWND w, int row, int step) {
    if (row < languages) { chosen = row; is_open = 0; return; }
    Pick what = options[row - languages]; int n = lang_choices(what);
    lang_choose(what, (lang_chosen(what) + n + step) % n); InvalidateRect(w, NULL, FALSE);
}

static int row_at(LPARAM position) {
    int y = GET_Y_LPARAM(position);
    for (int i = 0; i < rows; i++) if (y >= top_of(i) && y < top_of(i) + ROW) return i;
    return -1;
}

static LRESULT CALLBACK on_message(HWND w, UINT message, WPARAM wp, LPARAM lp) {
    int row, held = lp >> 30 & 1;
    switch (message) {
    case WM_KEYDOWN:
        if (wp == VK_UP) select_row(w, (selected + rows - 1) % rows);
        else if (wp == VK_DOWN) select_row(w, (selected + 1) % rows);
        else if ((wp == VK_LEFT || wp == VK_RIGHT) && !held && selected >= languages) decide(w, selected, wp == VK_LEFT ? -1 : 1);
        else if ((wp == VK_RETURN || wp == 'Z') && !held) decide(w, selected, 1);                 /* Z와 X는 게임의 결정, 취소 키 */
        else if ((wp == VK_ESCAPE || wp == 'X' || wp == VK_F9) && !held) is_open = 0;
        return 0;
    case WM_MOUSEMOVE: if ((row = row_at(lp)) >= 0) select_row(w, row); return 0;
    case WM_LBUTTONUP: if ((row = row_at(lp)) >= 0) decide(w, row, 1); return 0;
    case WM_CLOSE: is_open = 0; return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: panel_paint(w, draw); return 0;
    }
    return DefWindowProcW(w, message, wp, lp);
}

static void run(HWND owner) {
    rows = 0; chosen = -1; is_open = 1; languages = lang_count();
    int cx = max(panel_width(PANEL_SMALL, TITLE), panel_width(PANEL_SMALL, lang_help(lang_current())));
    for (int i = 1; i <= languages; i++) {
        int lang = order[rows] = i % languages;
        if (lang == lang_current()) selected = rows;
        cx = max(cx, 22 + panel_width(PANEL_BIG, lang_name(lang)) + 40 + panel_width(PANEL_SMALL, lang_version(lang))); rows++;
    }
    for (int what = PICK_LANGUAGE + 1; what < PICKS; what++) {
        if (lang_choices(what) < 2) continue;
        options[rows++ - languages] = what;
        for (int i = 0; i < lang_choices(what); i++) cx = max(cx, 22 + panel_width(PANEL_BIG, lang_pick_label(what)) + 40 + panel_width_in(family_of(what, i), lang_choice(what, i)) + 2 * ARROW);
    }
    HWND w = panel_create(owner, L"DiavoLangWindow", TITLE, on_message, cx + 2 * SIDE, top_of(rows - 1) + ROW + BOTTOM);
    if (!w) return;
    panel_run(w, w, &is_open, NULL);
    if (chosen >= 0 && order[chosen] != lang_current()) lang_choose(PICK_LANGUAGE, order[chosen]);
    panel_wait_for_release();
}

static void on_key(HWND window) { asked = 1; asked_from = GetAncestor(window, GA_ROOT); }
static void on_idle(void) { if (asked) { asked = 0; run(asked_from); } }

void ui_start(void) { hooks_on_key(VK_F9, on_key); hooks_on_idle(on_idle); }
