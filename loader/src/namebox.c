#include "namebox.h"
#include "lang.h"
#include "panel.h"
#include <imm.h>
#include <stdio.h>

enum { SIDE = PANEL_SIDE, FIELD_TOP = 42, FIELD = 30, HINT_TOP = FIELD_TOP + FIELD + 10, FIELD_BLUE = RGB(8, 8, 72), RED = RGB(255, 144, 144) };

static HWND edit;
static int is_open, decided;
static NameCells *cells;
static NameResult result;
static wchar_t unknown;

static const wchar_t *label(int which) { return lang_label(lang_current(), which); }

static void read_field(void) {
    wchar_t text[128];
    GetWindowTextW(edit, text, 128);
    result = naming_fill(text, cells, &unknown);
}

static void draw(HDC dc, const RECT *r) {
    wchar_t hint[160], count[16]; int wrong = result == NAME_UNKNOWN || result == NAME_TOO_LONG;
    if (result == NAME_UNKNOWN) swprintf(hint, 160, L"%ls%lc", label(LABEL_NAME_UNKNOWN), unknown); else wcscpy(hint, label(LABEL_NAME_LIMIT));
    swprintf(count, 16, L"%d/%d", cells->width, NAME_CELLS);
    panel_say(dc, PANEL_SMALL, PANEL_PALE, SIDE, 16, label(LABEL_NAME_TITLE));
    panel_say(dc, PANEL_SMALL, wrong ? RED : PANEL_PALE, SIDE, HINT_TOP, hint);
    if (result != NAME_UNKNOWN) panel_say(dc, PANEL_SMALL, wrong ? RED : PANEL_PALE, r->right - SIDE - panel_width(PANEL_SMALL, count), HINT_TOP, count);
    panel_say(dc, PANEL_SMALL, PANEL_PALE, SIDE, HINT_TOP + 24, label(LABEL_NAME_HELP));
}

static LRESULT CALLBACK on_message(HWND w, UINT message, WPARAM wp, LPARAM lp) {
    static HBRUSH field;
    switch (message) {
    case WM_COMMAND: if (HIWORD(wp) == EN_CHANGE) { read_field(); InvalidateRect(w, NULL, FALSE); } return 0;
    case WM_CTLCOLOREDIT:
        if (!field) field = CreateSolidBrush(FIELD_BLUE);
        SetTextColor((HDC)wp, PANEL_WHITE); SetBkColor((HDC)wp, FIELD_BLUE);
        return (LRESULT)field;
    case WM_SETFOCUS: SetFocus(edit); return 0;                /* 다른 창에 다녀왔을 때 */
    case WM_CLOSE: is_open = 0; return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: panel_paint(w, draw); return 0;
    }
    return DefWindowProcW(w, message, wp, lp);
}

static int take(const MSG *m) {
    if (m->message != WM_KEYDOWN || (m->wParam != VK_RETURN && m->wParam != VK_ESCAPE)) return 0;
    if (m->lParam & 1 << 30) return 1;                           /* 누르고 있어서 되풀이된 것 */
    if (m->wParam == VK_RETURN) {
        HIMC ime = ImmGetContext(edit);
        if (ime) { ImmNotifyIME(ime, NI_COMPOSITIONSTR, CPS_COMPLETE, 0); ImmReleaseContext(edit, ime); }      /* 조합 중인 글자까지 넣는다 */
        read_field();
        if (result == NAME_UNKNOWN || result == NAME_TOO_LONG) { InvalidateRect(GetParent(edit), NULL, FALSE); return 1; }
        decided = 1;
    }
    is_open = 0;
    return 1;
}

/* DxLib은 게임 창의 스레드에서 입력기를 꺼 둔다. 입력창이 떠 있는 동안만 켠다 */
static BOOL enable_ime(HWND w, BOOL on) {
    BOOL (WINAPI *enable)(HWND, BOOL) = (void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "WINNLSEnableIME");
    return enable ? enable(w, on) : FALSE;
}

int namebox_ask(HWND owner, NameCells *name) {
    int cx = 260;
    for (int i = LABEL_NAME_TITLE; i <= LABEL_NAME_UNKNOWN; i++) cx = max(cx, panel_width(PANEL_SMALL, label(i)) + (i == LABEL_NAME_LIMIT ? 60 : 20));
    cells = name; decided = 0; is_open = 1; unknown = 0;
    result = naming_fill(L"", cells, &unknown);
    HWND w = panel_create(owner, L"DiavoNameWindow", label(LABEL_NAME_TITLE), on_message, cx + 2 * SIDE, HINT_TOP + 60);
    if (!w) return 0;
    edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, SIDE, FIELD_TOP, cx, FIELD, w, NULL, NULL, NULL);
    SendMessageW(edit, WM_SETFONT, (WPARAM)panel_font(PANEL_BIG), FALSE); SendMessageW(edit, EM_SETLIMITTEXT, 100, 0);
    panel_wait_for_release();                                    /* 「이름」을 고른 키가 글자로 들어가지 않게 */
    BOOL had_ime = enable_ime(w, TRUE); HIMC ime = ImmGetContext(edit);
    if (ime) {
        if (!strcmp(lang_code(lang_current()), "ko")) ImmSetConversionStatus(ime, IME_CMODE_NATIVE, IME_SMODE_NONE);      /* 바로 한글로 칠 수 있게 */
        ImmReleaseContext(edit, ime);
    }
    panel_run(w, edit, &is_open, take);
    enable_ime(owner, had_ime);
    panel_wait_for_release();
    return decided;
}
