#include "panel.h"

static HFONT make_font(PanelFont font, const wchar_t *family) {
    return CreateFontW(font == PANEL_BIG ? -17 : -13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, *family ? family : L"맑은 고딕");
}
HFONT panel_font(PanelFont font) {
    static HFONT fonts[2];
    if (!fonts[font]) fonts[font] = make_font(font, L"");
    return fonts[font];
}

static int width(HFONT font, const wchar_t *text) {
    HDC dc = GetDC(NULL); HGDIOBJ old = SelectObject(dc, font); SIZE z;
    GetTextExtentPoint32W(dc, text, lstrlenW(text), &z);
    SelectObject(dc, old); ReleaseDC(NULL, dc);
    return z.cx;
}
int panel_width(PanelFont font, const wchar_t *text) { return width(panel_font(font), text); }
int panel_width_in(const wchar_t *family, const wchar_t *text) { HFONT f = make_font(PANEL_BIG, family); int w = width(f, text); DeleteObject(f); return w; }

void panel_say(HDC dc, PanelFont font, COLORREF colour, int x, int y, const wchar_t *text) {
    SelectObject(dc, panel_font(font)); SetTextColor(dc, colour); TextOutW(dc, x, y, text, lstrlenW(text));
}

void panel_say_in(HDC dc, const wchar_t *family, COLORREF colour, int x, int y, const wchar_t *text) {
    HFONT f = make_font(PANEL_BIG, family); TEXTMETRICW usual, own;
    HGDIOBJ old = SelectObject(dc, panel_font(PANEL_BIG)); GetTextMetricsW(dc, &usual); SelectObject(dc, f); GetTextMetricsW(dc, &own);
    SetTextColor(dc, colour); TextOutW(dc, x, y + usual.tmAscent - own.tmAscent, text, lstrlenW(text));
    SelectObject(dc, old); DeleteObject(f);
}

HWND panel_create(HWND owner, const wchar_t *class_name, const wchar_t *title, WNDPROC on_message, int cx, int cy) {
    HINSTANCE us; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(void *)panel_create, &us);
    WNDCLASSW c = {.lpfnWndProc = on_message, .hInstance = us, .hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW), .lpszClassName = class_name};
    RegisterClassW(&c);                                                       /* 두 번째부터는 이미 있다고 실패하고, 그대로 쓰면 된다 */
    RECT r; if (!owner || IsIconic(owner) || !GetClientRect(owner, &r) || IsRectEmpty(&r)) GetWindowRect(GetDesktopWindow(), &r);   /* 최소화한 창의 자리는 화면 밖이다 */
    else MapWindowPoints(owner, NULL, (POINT *)&r, 2);
    return CreateWindowExW(0, class_name, title, WS_POPUP | WS_CLIPCHILDREN, (r.left + r.right - cx) / 2, (r.top + r.bottom - cy) / 2, cx, cy, owner, NULL, us, NULL);
}

void panel_paint(HWND w, void (*draw)(HDC dc, const RECT *r)) {
    PAINTSTRUCT ps; RECT r; HDC screen = BeginPaint(w, &ps);
    GetClientRect(w, &r);
    HDC dc = CreateCompatibleDC(screen); HBITMAP page = CreateCompatibleBitmap(screen, r.right, r.bottom);   /* 깜박이지 않게 한 번에 옮긴다 */
    HGDIOBJ old_page = SelectObject(dc, page), old_font = GetCurrentObject(dc, OBJ_FONT);
    HBRUSH blue = CreateSolidBrush(PANEL_BLUE); HPEN line = CreatePen(PS_SOLID, 2, PANEL_WHITE);
    FillRect(dc, &r, blue); SetBkMode(dc, TRANSPARENT);
    HGDIOBJ old_pen = SelectObject(dc, line), old_brush = SelectObject(dc, blue);
    RoundRect(dc, 4, 4, r.right - 3, r.bottom - 3, 10, 10);
    draw(dc, &r);
    BitBlt(screen, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old_pen); SelectObject(dc, old_brush); SelectObject(dc, old_font); SelectObject(dc, old_page);
    DeleteObject(blue); DeleteObject(line); DeleteObject(page); DeleteDC(dc);
    EndPaint(w, &ps);
}

void panel_run(HWND w, HWND focus, const int *is_open, int (*take)(const MSG *m)) {
    HWND owner = GetWindow(w, GW_OWNER); MSG m;
    EnableWindow(owner, FALSE); ShowWindow(w, SW_SHOW); SetForegroundWindow(w); SetFocus(focus);
    while (*is_open) {
        if (GetMessageW(&m, NULL, 0, 0) <= 0) { PostQuitMessage((int)m.wParam); break; }           /* 게임이 끝나는 중 */
        if (take && take(&m)) continue;
        TranslateMessage(&m); DispatchMessageW(&m);
    }
    EnableWindow(owner, TRUE); DestroyWindow(w); SetForegroundWindow(owner);
}

void panel_wait_for_release(void) {
    for (DWORD start = GetTickCount(); GetTickCount() - start < 2000; Sleep(5)) {
        int held = 0; MSG m;
        for (int key = VK_LBUTTON; key < VK_OEM_8; key++) held |= GetAsyncKeyState(key) & 0x8000;
        while (PeekMessageW(&m, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE)) {}
        if (!held) return;
    }
}
