#include "ui.h"
#include "hooks.h"
#include "lang.h"
#include "panel.h"
#include "update.h"
#include <windowsx.h>

#define TITLE L"언어 / 言語 / Language"
enum { TOP = 44, ROW = 28, GAP = 13, SIDE = PANEL_SIDE, BOTTOM = 42, ARROW = 14 };
enum { CHECK_UPDATES = PICKS, ASK_UPDATE };      /* 선 아래의 줄은 Pick이거나 우리 창에만 있는 것이다. ASK_UPDATE는 「지금 확인」: 고를 값이 없다 */

static HWND asked_from;                         /* F9를 받은 창 */
static int asked, is_open, selected, chosen;    /* selected와 chosen은 줄 번호 */
static int ask_update;                          /* 「지금 확인」을 골랐다. 창을 닫은 뒤에 한다 */
static int tongue;                              /* 창에 쓰는 언어. 첫 창에서는 아직 바꾸기 전이라 지금 언어와 다르다 */
static int order[64], languages, rows;          /* 언어 줄 → 언어 번호. 번역이 먼저고 일본어 원문이 마지막 */
static int options[8];                          /* 그 아래의 줄: 글꼴, 효과음 글자, 업데이트 확인. 고를 것이 없는 줄은 없다 */
static LPARAM pointer;                          /* 마지막으로 본 마우스 자리. 아직 없으면 -1 */
static int pressed;                               /* 마우스 단추를 누른 줄. 없으면 -1 */

static int top_of(int row) { return TOP + ROW * row + (row >= languages ? GAP : 0); }      /* 언어와 나머지 사이에 줄을 하나 긋는다 */
/* 선 아래 한 줄의 이름, 고를 수 있는 수, 지금 고른 것, i번째의 이름과 글꼴(글꼴 이름은 그 글꼴로 쓴다) */
static const wchar_t *label_of(int what) {
    return what == CHECK_UPDATES ? lang_label(tongue, LABEL_UPDATE_CHECK) : what == ASK_UPDATE ? lang_label(tongue, LABEL_UPDATE_ASK) : lang_pick_label(what);
}
static int choices(int what) { return what == CHECK_UPDATES ? 2 : lang_choices(what); }
static int current_of(int what) { return what == CHECK_UPDATES ? update_checks() : lang_chosen(what); }
static const wchar_t *value_of(int what, int i) { return what == CHECK_UPDATES ? lang_label(tongue, i ? LABEL_ON : LABEL_OFF) : lang_choice(what, i); }
static const wchar_t *family_of(int what, int i) { return what == PICK_FONT ? lang_font_family(i) : L""; }
static void choose(int what, int i) { if (what == CHECK_UPDATES) update_set_checks(i); else lang_choose(what, i); }
/* 일본어의 「원본」은 아직 바꾸기 전에도 창의 말로 쓴다 */
static const wchar_t *version_of(int lang) { return lang || !tongue ? lang_version(lang) : lang_label(tongue, LABEL_ORIGINAL); }

static void triangle(HDC dc, int x, int y, int across, int half) {      /* across가 음수면 왼쪽을 가리킨다 */
    POINT p[] = {{x, y - half}, {x + across, y}, {x, y + half}};
    SelectObject(dc, GetStockObject(WHITE_BRUSH)); SelectObject(dc, GetStockObject(NULL_PEN)); Polygon(dc, p, 3);
}

static void draw_language(HDC dc, const RECT *r, int y, int lang) {
    panel_say(dc, PANEL_BIG, PANEL_WHITE, SIDE + 22, y + 3, lang_name(lang));
    panel_say(dc, PANEL_SMALL, PANEL_PALE, r->right - SIDE - panel_width(PANEL_SMALL, version_of(lang)), y + 6, version_of(lang));
}
static void draw_option(HDC dc, const RECT *r, int y, int what) {
    if (what == ASK_UPDATE) { panel_say(dc, PANEL_BIG, PANEL_WHITE, SIDE + 22, y + 3, label_of(what)); return; }
    int i = current_of(what), right = r->right - SIDE - ARROW; const wchar_t *family = family_of(what, i), *name = value_of(what, i); int left = right - panel_width_in(family, name);
    panel_say(dc, PANEL_BIG, PANEL_WHITE, SIDE + 22, y + 3, label_of(what));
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
    panel_say(dc, PANEL_SMALL, PANEL_PALE, SIDE, r->bottom - BOTTOM + 12, lang_help(tongue));
    DeleteObject(bar);
}

static void select_row(HWND w, int row) {
    if (row == selected) return;
    selected = row; InvalidateRect(w, NULL, FALSE);
}
/* 언어를 고르거나 「지금 확인」이면 창을 닫고, 나머지는 바로 바꾸고 열어 둔다 */
static void decide(HWND w, int row, int step) {
    if (row < languages) { chosen = row; is_open = 0; return; }
    if (options[row - languages] == ASK_UPDATE) { ask_update = 1; is_open = 0; return; }
    int what = options[row - languages], n = choices(what);
    choose(what, (current_of(what) + n + step) % n); InvalidateRect(w, NULL, FALSE);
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
        else if ((wp == VK_LEFT || wp == VK_RIGHT) && !held && selected >= languages && options[selected - languages] != ASK_UPDATE) decide(w, selected, wp == VK_LEFT ? -1 : 1);
        else if ((wp == VK_RETURN || wp == 'Z') && !held) decide(w, selected, 1);                 /* Z와 X는 게임의 결정, 취소 키 */
        else if ((wp == VK_ESCAPE || wp == 'X' || wp == VK_F9) && !held) is_open = 0;
        return 0;
    case WM_MOUSEMOVE:                                             /* 창이 마우스 아래에 뜨면 움직이지 않아도 온다. 그것으로 커서를 옮기지 않는다 */
        if (pointer != -1 && lp != pointer && (row = row_at(lp)) >= 0) select_row(w, row);
        pointer = lp; return 0;
    case WM_LBUTTONDOWN: pressed = row_at(lp); return 0;
    case WM_LBUTTONUP:                                             /* 누른 줄에서 놓아야 고른다. 실행 파일을 두 번 눌러 켜면 창에는 놓기만 올 수 있다 */
        if ((row = row_at(lp)) >= 0 && row == pressed) { select_row(w, row); decide(w, row, 1); }
        pressed = -1; return 0;
    case WM_CLOSE: is_open = 0; return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: panel_paint(w, draw); return 0;
    }
    return DefWindowProcW(w, message, wp, lp);
}

/* 창을 띄우고 닫힐 때까지 기다린다. first는 처음 켤 때의 창: 선 아래에 업데이트 확인만 있고, 고른 언어는 적어만 둔다 */
static void run(HWND owner, int first) {
    rows = 0; chosen = -1; is_open = 1; pointer = pressed = -1; ask_update = 0; languages = lang_count();
    tongue = first ? lang_first(GetUserDefaultUILanguage()) : lang_current();
    int cx = max(panel_width(PANEL_SMALL, TITLE), panel_width(PANEL_SMALL, lang_help(tongue)));
    for (int i = 1; i <= languages; i++) {
        int lang = order[rows] = i % languages;
        if (lang == tongue) selected = rows;
        cx = max(cx, 22 + panel_width(PANEL_BIG, lang_name(lang)) + 40 + panel_width(PANEL_SMALL, version_of(lang))); rows++;
    }
    for (int what = first ? CHECK_UPDATES : PICK_LANGUAGE + 1; what <= CHECK_UPDATES; what++) {
        if (choices(what) < 2) continue;
        options[rows++ - languages] = what;
        for (int i = 0; i < choices(what); i++) cx = max(cx, 22 + panel_width(PANEL_BIG, label_of(what)) + 40 + panel_width_in(family_of(what, i), value_of(what, i)) + 2 * ARROW);
    }
    if (!first) { options[rows++ - languages] = ASK_UPDATE; cx = max(cx, 22 + panel_width(PANEL_BIG, label_of(ASK_UPDATE))); }
    HWND w = panel_create(owner, L"DiavoLangWindow", TITLE, on_message, cx + 2 * SIDE, top_of(rows - 1) + ROW + BOTTOM);
    if (!w) return;
    panel_run(w, w, &is_open, NULL);
    int picked = chosen >= 0 ? order[chosen] : tongue;          /* 고르지 않고 닫으면 처음의 언어다 */
    if (first) lang_decide(picked); else if (picked != lang_current()) lang_choose(PICK_LANGUAGE, picked);
    panel_wait_for_release();
}

static void on_key(HWND window) { asked = 1; asked_from = GetAncestor(window, GA_ROOT); }
static BOOL CALLBACK first_shown(HWND w, LPARAM out) {
    if (!IsWindowVisible(w) || GetWindow(w, GW_OWNER)) return TRUE;
    *(HWND *)out = w; return FALSE;
}
static void on_idle(void) {
    if (asked) { asked = 0; run(asked_from, 0); if (ask_update) update_ask(asked_from); return; }
    HWND game = NULL; EnumThreadWindows(GetCurrentThreadId(), first_shown, (LPARAM)&game);
    update_idle(game);
}

void ui_start(void) { hooks_on_key(VK_F9, on_key); hooks_on_idle(on_idle); }
void ui_first(void) { run(NULL, 1); }
