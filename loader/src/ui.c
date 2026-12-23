#include "ui.h"
#include "hooks.h"
#include "lang.h"
#include <windows.h>
#include <windowsx.h>

#define TITLE L"언어 / 言語 / Language"
#define CLASS L"DiavoLangWindow"
enum { TOP = 44, ROW = 28, SIDE = 20, BOTTOM = 42 };
enum { BLUE = RGB(24, 24, 152), BAR = RGB(64, 64, 208), WHITE = RGB(255, 255, 255), PALE = RGB(176, 184, 240) };

static HWND asked_from;                         /* F9를 받은 창 */
static int asked, is_open, selected, chosen;    /* selected와 chosen은 줄 번호 */
static int order[64], rows;                     /* 줄 → 언어 번호. 번역이 먼저고 일본어 원문이 마지막 */
static HFONT big, small;

static int width_of(HDC dc, HFONT font, const wchar_t *s) {
    SIZE z; SelectObject(dc, font); GetTextExtentPoint32W(dc, s, lstrlenW(s), &z); return z.cx;
}

static void say(HDC dc, HFONT font, COLORREF colour, int x, int y, const wchar_t *s) {
    SelectObject(dc, font); SetTextColor(dc, colour); TextOutW(dc, x, y, s, lstrlenW(s));
}

static void paint(HWND w) {
    PAINTSTRUCT ps; RECT r; HDC screen = BeginPaint(w, &ps);
    GetClientRect(w, &r);
    HDC dc = CreateCompatibleDC(screen); HBITMAP page = CreateCompatibleBitmap(screen, r.right, r.bottom);   /* 깜박이지 않게 한 번에 옮긴다 */
    HGDIOBJ old_page = SelectObject(dc, page), old_font = GetCurrentObject(dc, OBJ_FONT);
    HBRUSH blue = CreateSolidBrush(BLUE), bar = CreateSolidBrush(BAR); HPEN line = CreatePen(PS_SOLID, 2, WHITE);
    FillRect(dc, &r, blue); SetBkMode(dc, TRANSPARENT);
    HGDIOBJ old_pen = SelectObject(dc, line), old_brush = SelectObject(dc, blue);
    RoundRect(dc, 4, 4, r.right - 3, r.bottom - 3, 10, 10);
    say(dc, small, PALE, SIDE, 16, TITLE);
    for (int i = 0; i < rows; i++) {
        int y = TOP + ROW * i, lang = order[i];
        if (i == selected) {
            RECT b = {10, y, r.right - 10, y + ROW}; FillRect(dc, &b, bar);
            POINT arrow[] = {{SIDE, y + 8}, {SIDE + 9, y + 14}, {SIDE, y + 20}};
            SelectObject(dc, GetStockObject(WHITE_BRUSH)); SelectObject(dc, GetStockObject(NULL_PEN)); Polygon(dc, arrow, 3);
        }
        say(dc, big, WHITE, SIDE + 22, y + 3, lang_name(lang));
        say(dc, small, PALE, r.right - SIDE - width_of(dc, small, lang_version(lang)), y + 6, lang_version(lang));
    }
    const wchar_t *help = lang_help(lang_current());
    say(dc, small, PALE, SIDE, r.bottom - BOTTOM + 12, help);
    BitBlt(screen, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old_pen); SelectObject(dc, old_brush); SelectObject(dc, old_font); SelectObject(dc, old_page);
    DeleteObject(blue); DeleteObject(bar); DeleteObject(line); DeleteObject(page); DeleteDC(dc);
    EndPaint(w, &ps);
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
    case WM_PAINT: paint(w); return 0;
    }
    return DefWindowProcW(w, message, wp, lp);
}

static HWND create(HWND owner) {
    static ATOM registered;
    HINSTANCE us; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(void *)on_message, &us);
    if (!registered) {
        WNDCLASSW c = {.lpfnWndProc = on_message, .hInstance = us, .hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW), .lpszClassName = CLASS};
        registered = RegisterClassW(&c);
        big = CreateFontW(-17, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"맑은 고딕");
        small = CreateFontW(-13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"맑은 고딕");
    }
    HDC dc = GetDC(NULL); HGDIOBJ old = GetCurrentObject(dc, OBJ_FONT);
    int cx = max(width_of(dc, small, TITLE), width_of(dc, small, lang_help(lang_current())));
    for (int i = 0; i < rows; i++) cx = max(cx, 22 + width_of(dc, big, lang_name(order[i])) + 40 + width_of(dc, small, lang_version(order[i])));
    SelectObject(dc, old); ReleaseDC(NULL, dc);
    cx += 2 * SIDE;
    int cy = TOP + ROW * rows + BOTTOM;
    RECT r; if (!GetClientRect(owner, &r)) GetWindowRect(GetDesktopWindow(), &r); else MapWindowPoints(owner, NULL, (POINT *)&r, 2);
    return CreateWindowExW(0, CLASS, TITLE, WS_POPUP, (r.left + r.right - cx) / 2, (r.top + r.bottom - cy) / 2, cx, cy, owner, NULL, us, NULL);
}

/* 창에서 누른 키가 게임으로 이어지지 않도록, 모두 뗄 때까지 잠깐 기다린다 */
static void wait_for_release(void) {
    static const int keys[] = {VK_RETURN, VK_ESCAPE, VK_F9, 'Z', 'X', VK_UP, VK_DOWN, VK_LBUTTON};
    for (DWORD start = GetTickCount(); GetTickCount() - start < 2000; Sleep(5)) {
        int held = 0; MSG m;
        for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++) held |= GetAsyncKeyState(keys[i]) & 0x8000;
        while (PeekMessageW(&m, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE)) {}
        if (!held) return;
    }
}

static void run(HWND owner) {
    rows = 0; chosen = -1; is_open = 1;
    for (int i = 1; i <= lang_count(); i++) {
        order[rows] = i % lang_count();
        if (order[rows] == lang_current()) selected = rows;
        rows++;
    }
    HWND w = create(owner); MSG m;
    if (!w) return;
    EnableWindow(owner, FALSE); ShowWindow(w, SW_SHOW); SetForegroundWindow(w); SetFocus(w);
    while (is_open) {
        if (GetMessageW(&m, NULL, 0, 0) <= 0) { PostQuitMessage((int)m.wParam); break; }           /* 게임이 끝나는 중 */
        TranslateMessage(&m); DispatchMessageW(&m);
    }
    EnableWindow(owner, TRUE); DestroyWindow(w); SetForegroundWindow(owner);
    if (chosen >= 0 && order[chosen] != lang_current()) lang_set(order[chosen]);
    wait_for_release();
}

static void on_key(HWND window) { asked = 1; asked_from = GetAncestor(window, GA_ROOT); }
static void on_idle(void) { if (asked) { asked = 0; run(asked_from); } }

void ui_start(void) { hooks_on_key(VK_F9, on_key); hooks_on_idle(on_idle); }
