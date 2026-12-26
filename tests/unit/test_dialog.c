/* 고르는 창(dialog_run) 시험. 보이지 않는 데스크톱에서 키·마우스·스크롤·tick·세 언어 폭을 확인하고 그림 4장을 남긴다. */
#include "test.h"
#include "dialog.h"
#include "lang.h"
#include <stdio.h>
#include <stdlib.h>

static HDESK hidden_desk;
static int lang_ja, lang_en, lang_ko;

/* ---- PNG 저장 (외부 라이브러리 없이 비압축 deflate 묶음으로 쓴다) ---- */
static void put_be32(FILE *f, unsigned v) {
    unsigned char b[4] = {(unsigned char)(v >> 24), (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v};
    fwrite(b, 1, 4, f);
}
static unsigned png_crc(const unsigned char *p, size_t n) {
    unsigned c = ~0u;
    while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1))); }
    return ~c;
}
static void png_chunk(FILE *f, const char tag[4], const unsigned char *data, size_t len) {
    put_be32(f, (unsigned)len);
    unsigned char *tmp = malloc(4 + len);
    memcpy(tmp, tag, 4); if (len) memcpy(tmp + 4, data, len);
    fwrite(tmp, 1, 4 + len, f);
    put_be32(f, png_crc(tmp, 4 + len));
    free(tmp);
}
static void write_png(const wchar_t *path, int w, int h, const unsigned char *bgra) {
    size_t row = 1 + (size_t)w * 3, raw_len = row * (size_t)h;
    /* zlib 머리(2) + 줄마다 저장 묶음(5 + row) + adler32(4) */
    size_t zcap = 2 + (size_t)h * (5 + row) + 4;
    unsigned char *z = malloc(zcap); size_t zp = 0;
    z[zp++] = 0x78; z[zp++] = 0x01;
    unsigned s1 = 1, s2 = 0;
    for (int y = 0; y < h; y++) {
        int last = y == h - 1;
        z[zp++] = (unsigned char)last;
        z[zp++] = (unsigned char)(row & 0xFF); z[zp++] = (unsigned char)(row >> 8);
        z[zp++] = (unsigned char)((~row) & 0xFF); z[zp++] = (unsigned char)((~row) >> 8);
        z[zp++] = 0;                                                                        /* filter: None */
        s1 = (s1 + 0) % 65521; s2 = (s2 + s1) % 65521;
        const unsigned char *src = bgra + (size_t)y * (size_t)w * 4;
        for (int x = 0; x < w; x++) {
            unsigned char rgb[3] = {src[x * 4 + 2], src[x * 4 + 1], src[x * 4 + 0]};
            for (int c = 0; c < 3; c++) { z[zp++] = rgb[c]; s1 = (s1 + rgb[c]) % 65521; s2 = (s2 + s1) % 65521; }
        }
    }
    unsigned adler = s2 << 16 | s1;
    z[zp++] = (unsigned char)(adler >> 24); z[zp++] = (unsigned char)(adler >> 16); z[zp++] = (unsigned char)(adler >> 8); z[zp++] = (unsigned char)adler;
    FILE *f = _wfopen(path, L"wb"); CHECK(f != NULL);
    if (f) {
        static const unsigned char sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
        unsigned char ihdr[13] = {(unsigned char)(w >> 24), (unsigned char)(w >> 16), (unsigned char)(w >> 8), (unsigned char)w,
                                  (unsigned char)(h >> 24), (unsigned char)(h >> 16), (unsigned char)(h >> 8), (unsigned char)h, 8, 2, 0, 0, 0};
        fwrite(sig, 1, 8, f);
        png_chunk(f, "IHDR", ihdr, 13);
        png_chunk(f, "IDAT", z, zp);
        png_chunk(f, "IEND", NULL, 0);
        fclose(f);
    }
    (void)raw_len;
    free(z);
}

static unsigned capture_window(HWND w, const wchar_t *save_path, RECT *out_rect) {
    RECT r = {0}; GetClientRect(w, &r);
    if (out_rect) *out_rect = r;
    int cw = r.right, ch = r.bottom;
    if (cw <= 0 || ch <= 0) return 0;
    BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), cw, -ch, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0}}};
    void *bits = NULL;
    HDC dc = CreateCompatibleDC(NULL); HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ old = SelectObject(dc, bm);
    PrintWindow(w, dc, 0); GdiFlush();
    if (save_path) write_png(save_path, cw, ch, bits);
    unsigned h = 2166136261u; const unsigned char *p = bits;
    for (int i = 0; i < cw * ch * 4; i++) h = (h ^ p[i]) * 16777619u;
    SelectObject(dc, old); DeleteObject(bm); DeleteDC(dc);
    return h;
}

/* ---- 다른 스레드에서 창을 찾아 조작하는 도구 ---- */
typedef struct {
    void (*act)(HWND w, void *ctx);
    void *ctx;
    volatile LONG done;
    int found;
    RECT rect;
    RECT win_rect;
} Driver;

static HWND find_dialog_window(void) {
    HWND w = FindWindowW(L"DiavoDialogWindow", NULL);
    return w && IsWindowVisible(w) ? w : NULL;
}

static DWORD WINAPI driver_thread(void *arg) {
    Driver *dr = arg;
    SetThreadDesktop(hidden_desk);
    HWND w = NULL;
    for (DWORD t0 = GetTickCount(); !InterlockedCompareExchange(&dr->done, 0, 0) && GetTickCount() - t0 < 10000; Sleep(10)) {
        if ((w = find_dialog_window()) != NULL) break;
    }
    if (!w) return 0;
    dr->found = 1;
    GetClientRect(w, &dr->rect); GetWindowRect(w, &dr->win_rect);
    Sleep(20);
    if (dr->act) dr->act(w, dr->ctx);
    return 0;
}

static int run_driven(HWND owner, const Dialog *d, void (*act)(HWND, void *), void *ctx, Driver *out) {
    Driver dr = {.act = act, .ctx = ctx};
    HANDLE t = CreateThread(NULL, 0, driver_thread, &dr, 0, NULL); CHECK(t != NULL);
    int res = dialog_run(owner, d);
    InterlockedExchange(&dr.done, 1);
    if (t) { WaitForSingleObject(t, 12000); CloseHandle(t); }
    if (out) *out = dr;
    return res;
}

static void key(HWND w, WPARAM vk, int held) { PostMessageW(w, WM_KEYDOWN, vk, held ? (1 << 30) : 0); Sleep(15); }
static void release_at(HWND w, int x, int y) { PostMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(x, y)); Sleep(15); }
static void click_at(HWND w, int x, int y) { PostMessageW(w, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y)); release_at(w, x, y); }
static void move_to(HWND w, int x, int y) { PostMessageW(w, WM_MOUSEMOVE, 0, MAKELPARAM(x, y)); Sleep(15); }
static void wheel(HWND w, int delta) { PostMessageW(w, WM_MOUSEWHEEL, MAKEWPARAM(0, (short)delta), 0); Sleep(15); }

/* 글이 한 줄도 없는 번역 파일은 읽지 않으므로 머리말 뒤에 한 줄을 붙인다 */
static int with_a_line(const wchar_t *from, const wchar_t *to) {
    if (!CopyFileW(from, to, FALSE)) return 0;
    FILE *f = _wfopen(to, L"ab");
    return f && fputs("\nはい\tOK\n", f) >= 0 && !fclose(f);
}
static void setup(void) {
    wchar_t dname[64]; swprintf(dname, 64, L"diavo-dialog-%lu", GetCurrentProcessId());
    hidden_desk = CreateDesktopW(dname, NULL, NULL, 0, GENERIC_ALL, NULL);
    CHECK(hidden_desk != NULL && SetThreadDesktop(hidden_desk));

    /* 세 언어의 실제 이름표를 번역 머리말에서 읽어 온다 */
    wchar_t dir[MAX_PATH], dst[MAX_PATH];
    GetTempPathW(MAX_PATH, dir); wcscat(dir, L"diavo-dialog-lang\\"); CreateDirectoryW(dir, NULL);
    swprintf(dst, MAX_PATH, L"%lsko.txt", dir); CHECK(with_a_line(L"translations\\ko.header.txt", dst));
    swprintf(dst, MAX_PATH, L"%lsen.txt", dir); CHECK(with_a_line(L"translations\\en.header.txt", dst));
    int n = lang_load_all(dir); CHECK(n >= 3);
    lang_ja = 0; lang_en = lang_ko = 0;
    for (int i = 1; i < n; i++) {
        if (!strcmp(lang_code(i), "en")) lang_en = i;
        else if (!strcmp(lang_code(i), "ko")) lang_ko = i;
    }
    CHECK(lang_en > 0 && lang_ko > 0);
}

/* ---- 키와 마우스, 되풀이 무시, 경계 밖 클릭 ---- */
static void act_down_enter(HWND w, void *ctx) { (void)ctx; key(w, VK_DOWN, 0); key(w, VK_RETURN, 0); }
static void act_wrap_up_z(HWND w, void *ctx) { (void)ctx; key(w, VK_UP, 0); key(w, 'Z', 0); }
static void act_wrap_down_enter(HWND w, void *ctx) { (void)ctx; key(w, VK_DOWN, 0); key(w, VK_DOWN, 0); key(w, VK_DOWN, 0); key(w, VK_RETURN, 0); }
static void act_esc(HWND w, void *ctx) { (void)ctx; key(w, VK_ESCAPE, 0); }
static void act_x(HWND w, void *ctx) { (void)ctx; key(w, 'X', 0); }
static void act_wm_close(HWND w, void *ctx) { (void)ctx; PostMessageW(w, WM_CLOSE, 0, 0); }

static void act_held_then_real(HWND w, void *ctx) {
    int *still_open = ctx;
    key(w, VK_RETURN, 1); key(w, 'Z', 1); key(w, VK_ESCAPE, 1); key(w, 'X', 1);
    Sleep(40);
    *still_open = IsWindow(w) && IsWindowVisible(w);
    key(w, VK_DOWN, 0); key(w, VK_RETURN, 0);
}

static void act_mouse_paths(HWND w, void *ctx) {
    int *stayed_open = ctx; RECT r; GetClientRect(w, &r);
    int rows_top = r.bottom - 16 - 3 * 28;
    /* 제목·줄 위아래 여백·바닥·테두리 밖을 눌러도 닫히지 않아야 한다 */
    click_at(w, r.right / 2, 10);
    click_at(w, r.right / 2, rows_top - 4);
    click_at(w, r.right / 2, r.bottom - 10);
    click_at(w, 2, rows_top + 14);
    click_at(w, r.right - 2, rows_top + 14);
    Sleep(30);
    *stayed_open = IsWindow(w) && IsWindowVisible(w);
    /* 셋째 줄 위로 마우스를 옮겨 선택한 뒤 Enter로 고른다 */
    int row2_y = r.bottom - 16 - 14;
    move_to(w, r.right / 2, 10); move_to(w, r.right / 2, row2_y);
    key(w, VK_RETURN, 0);
}
/* 창이 마우스 아래에 떴다: 움직이지 않은 마우스와, 다른 곳에서 누르고 여기서 뗀 단추로는 고르지 않는다 */
static void act_opened_under_the_mouse(HWND w, void *ctx) {
    int *stayed_open = ctx; RECT r; GetClientRect(w, &r);
    int last = r.bottom - 16 - 14, x = r.right / 2;
    move_to(w, x, last); move_to(w, x, last);
    release_at(w, x, last);
    PostMessageW(w, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, last - 28)); release_at(w, x, last);
    release_at(w, x, last - 28);
    Sleep(30);
    *stayed_open = IsWindow(w) && IsWindowVisible(w);
    key(w, VK_RETURN, 0);
}

static void act_click_middle_row(HWND w, void *ctx) {
    (void)ctx; RECT r; GetClientRect(w, &r);
    int row1_y = r.bottom - 16 - 28 - 14;
    click_at(w, r.right / 2, row1_y);
}

static void keys_and_mouse(void) {
    DialogRow rows[3] = {{L"첫째", L"왼쪽"}, {L"둘째", NULL}, {L"셋째", L"끝"}};
    Dialog d = {.title = L"고르기", .rows = rows, .count = 3, .selected = 0};
    Driver dr;
    CHECK_INT(run_driven(NULL, &d, act_down_enter, NULL, &dr), 1); CHECK(dr.found);
    CHECK_INT(run_driven(NULL, &d, act_wrap_up_z, NULL, NULL), 2);
    CHECK_INT(run_driven(NULL, &d, act_wrap_down_enter, NULL, NULL), 0);
    CHECK_INT(run_driven(NULL, &d, act_esc, NULL, NULL), -1);
    CHECK_INT(run_driven(NULL, &d, act_x, NULL, NULL), -1);
    CHECK_INT(run_driven(NULL, &d, act_wm_close, NULL, NULL), -1);

    int still_open = 0;
    CHECK_INT(run_driven(NULL, &d, act_held_then_real, &still_open, NULL), 1);
    CHECK(still_open);

    int stayed_open = 0;
    CHECK_INT(run_driven(NULL, &d, act_mouse_paths, &stayed_open, NULL), 2);
    CHECK(stayed_open);
    CHECK_INT(run_driven(NULL, &d, act_click_middle_row, NULL, NULL), 1);
    stayed_open = 0;
    CHECK_INT(run_driven(NULL, &d, act_opened_under_the_mouse, &stayed_open, NULL), 0);
    CHECK(stayed_open);
}

/* ---- 0줄, WM_QUIT, owner 창 ---- */
static void act_zero_rows(HWND w, void *ctx) {
    int *stayed_after_enter = ctx; RECT r; GetClientRect(w, &r);
    key(w, VK_UP, 0); key(w, VK_DOWN, 0); key(w, VK_RETURN, 0); key(w, 'Z', 0);
    click_at(w, r.right / 2, r.bottom / 2);
    Sleep(40);
    *stayed_after_enter = IsWindow(w) && IsWindowVisible(w);
    key(w, VK_ESCAPE, 0);
}
static void act_post_quit(HWND w, void *ctx) {
    DWORD tid = *(DWORD *)ctx; (void)w;
    PostThreadMessageW(tid, WM_QUIT, 42, 0);
}
static void zero_rows_quit_and_owner(void) {
    Dialog empty = {.title = L"알림", .body = L"확인할 내용입니다."};
    int stayed = 0;
    CHECK_INT(run_driven(NULL, &empty, act_zero_rows, &stayed, NULL), -1);
    CHECK(stayed);

    DWORD tid = GetCurrentThreadId();
    DialogRow one = {L"확인", NULL};
    Dialog d = {.title = L"종료 시험", .rows = &one, .count = 1};
    CHECK_INT(run_driven(NULL, &d, act_post_quit, &tid, NULL), -1);
    MSG m = {0}; CHECK(PeekMessageW(&m, NULL, WM_QUIT, WM_QUIT, PM_REMOVE));
    CHECK_INT((long long)m.wParam, 42);

    /* owner가 있을 때 그 창 가운데에 뜨고 닫힌 뒤 다시 활성화되는지 */
    WNDCLASSW wc = {.lpfnWndProc = DefWindowProcW, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"DiavoTestOwner"};
    RegisterClassW(&wc);
    HWND owner = CreateWindowExW(0, wc.lpszClassName, L"owner", WS_POPUP | WS_VISIBLE, 100, 80, 640, 480, NULL, NULL, wc.hInstance, NULL);
    CHECK(owner != NULL);
    Driver dr;
    CHECK_INT(run_driven(owner, &d, act_esc, NULL, &dr), -1);
    CHECK(dr.found && IsWindowEnabled(owner));
    int ox = 100 + 320, oy = 80 + 240;
    int cx = (dr.win_rect.left + dr.win_rect.right) / 2, cy = (dr.win_rect.top + dr.win_rect.bottom) / 2;
    CHECK(abs(cx - ox) <= 2 && abs(cy - oy) <= 2);
    DestroyWindow(owner);
}

/* 게임이 최소화되어 있으면 창의 자리가 화면 밖이다. 그때와 크기가 없는 창이 주인이면 바탕 화면 가운데에 띄운다 */
static void centres_on_the_desktop_when_the_owner_has_no_place(void) {
    DialogRow one = {L"확인", NULL};
    Dialog d = {.title = L"주인 없는 자리", .rows = &one, .count = 1};
    RECT desk; GetWindowRect(GetDesktopWindow(), &desk);
    for (int minimised = 1; minimised >= 0; minimised--) {
        HWND owner = CreateWindowExW(0, L"DiavoTestOwner", L"owner", WS_POPUP | WS_VISIBLE, 100, 80, minimised ? 640 : 0, minimised ? 480 : 0, NULL, NULL, GetModuleHandleW(NULL), NULL);
        CHECK(owner != NULL);
        if (minimised) { ShowWindow(owner, SW_MINIMIZE); CHECK(IsIconic(owner)); }
        Driver dr;
        CHECK_INT(run_driven(owner, &d, act_esc, NULL, &dr), -1);
        int cx = (dr.win_rect.left + dr.win_rect.right) / 2, cy = (dr.win_rect.top + dr.win_rect.bottom) / 2;
        CHECK(dr.found && abs(cx - (desk.left + desk.right) / 2) <= 2 && abs(cy - (desk.top + desk.bottom) / 2) <= 2);
        DestroyWindow(owner);
    }
}

/* ---- 30줄 스크롤과 마우스 휠 ---- */
static void act_scroll_down_15(HWND w, void *ctx) {
    (void)ctx;
    for (int i = 0; i < 15; i++) key(w, VK_DOWN, 0);
    key(w, VK_RETURN, 0);
}
static void act_key_down_click_bottom(HWND w, void *ctx) {
    (void)ctx; RECT r; GetClientRect(w, &r);
    for (int i = 0; i < 15; i++) key(w, VK_DOWN, 0);
    /* 12줄을 넘어 내려가면 15번 줄이 보이는 마지막 칸에 와야 한다 */
    click_at(w, r.right / 2, r.bottom - 16 - 12 - 14);
}
static void act_key_up_click_top(HWND w, void *ctx) {
    (void)ctx; RECT r; GetClientRect(w, &r);
    for (int i = 0; i < 15; i++) key(w, VK_UP, 0);
    /* 보이는 맨 윗줄보다 위로 올라가면 10번 줄이 보이는 첫 칸에 와야 한다 */
    click_at(w, r.right / 2, r.bottom - 16 - 12 - 12 * 28 + 14);
}
static void act_scroll_wrap_last(HWND w, void *ctx) { (void)ctx; key(w, VK_UP, 0); key(w, VK_RETURN, 0); }
static void act_wheel_then_click_top(HWND w, void *ctx) {
    unsigned *hashes = ctx; RECT r;
    hashes[0] = capture_window(w, NULL, &r);
    wheel(w, -WHEEL_DELTA);                                                                 /* 아래로 한 칸(3줄) 스크롤 */
    Sleep(30);
    hashes[1] = capture_window(w, NULL, NULL);
    /* 보이는 12줄 중 맨 위 줄을 클릭한다. 바닥 여백 16 + 아래 표식 12 + 12*28 위로 올라간다 */
    int top_row_y = r.bottom - 16 - 12 - 12 * 28 + 14;
    click_at(w, r.right / 2, top_row_y);
}
static void act_wheel_down_and_up(HWND w, void *ctx) {
    (void)ctx; RECT r; GetClientRect(w, &r);
    wheel(w, -WHEEL_DELTA); wheel(w, -WHEEL_DELTA);                                         /* 6줄 아래로 */
    wheel(w, WHEEL_DELTA);                                                                  /* 3줄 위로 → 맨 위가 3번 */
    int top_row_y = r.bottom - 16 - 12 - 12 * 28 + 14;
    click_at(w, r.right / 2, top_row_y);
}
static void act_click_bottom_visible(HWND w, void *ctx) {
    (void)ctx; RECT r; GetClientRect(w, &r);
    int bot_row_y = r.bottom - 16 - 12 - 14;
    click_at(w, r.right / 2, bot_row_y);
}
static void scrolls_thirty_rows(void) {
    wchar_t names[30][24]; DialogRow rows[30];
    for (int i = 0; i < 30; i++) { swprintf(names[i], 24, L"항목 %02d", i); rows[i] = (DialogRow){names[i], L"설명"}; }
    Dialog d = {.title = L"긴 목록", .rows = rows, .count = 30, .selected = 0};
    Driver dr;
    CreateDirectoryW(L"build", NULL); CreateDirectoryW(L"build\\shots", NULL);
    CHECK_INT(run_driven(NULL, &d, act_scroll_down_15, NULL, &dr), 15);
    CHECK(dr.rect.right >= 300 && dr.rect.right <= 600 && dr.rect.bottom <= 480);
    CHECK_INT(run_driven(NULL, &d, act_key_down_click_bottom, NULL, NULL), 15);
    CHECK_INT(run_driven(NULL, &d, act_scroll_wrap_last, NULL, NULL), 29);

    unsigned hashes[2] = {0};
    int picked = run_driven(NULL, &d, act_wheel_then_click_top, hashes, NULL);
    CHECK_INT(picked, 3);
    CHECK(hashes[0] != 0 && hashes[1] != 0 && hashes[0] != hashes[1]);
    CHECK_INT(run_driven(NULL, &d, act_wheel_down_and_up, NULL, NULL), 3);

    d.selected = 25;
    CHECK_INT(run_driven(NULL, &d, act_click_bottom_visible, NULL, NULL), 25);
    CHECK_INT(run_driven(NULL, &d, act_key_up_click_top, NULL, NULL), 10);
}

/* ---- tick으로 small을 바꾸고 창이 뛰지 않으며 *answer로 닫힌다 ---- */
static int tick_step;
static RECT tick_r0;
static unsigned tick_h[4];
static int tick_same_rect = 1;
static const wchar_t *sample_tick(int *answer) {
    static wchar_t buf[32];
    HWND w = find_dialog_window();
    RECT r = {0}; if (w) GetWindowRect(w, &r);
    tick_step++;
    if (tick_step == 1) {
        tick_r0 = r; tick_h[0] = w ? capture_window(w, NULL, NULL) : 0;
        swprintf(buf, 32, L"34%%"); return buf;                                             /* 같은 버퍼에 덮어쓰는 호출자도 동작해야 한다 */
    }
    if (memcmp(&r, &tick_r0, sizeof r)) tick_same_rect = 0;
    if (tick_step == 2) { tick_h[1] = w ? capture_window(w, NULL, NULL) : 0; return NULL; } /* NULL이면 유지 */
    if (tick_step == 3) { tick_h[2] = w ? capture_window(w, NULL, NULL) : 0; swprintf(buf, 32, L"100%%"); return buf; }
    tick_h[3] = w ? capture_window(w, NULL, NULL) : 0;
    *answer = 0;
    return NULL;
}
static const wchar_t *close_neg_tick(int *answer) { *answer = -1; return NULL; }

static void tick_updates_and_closes(void) {
    DialogRow row = {L"취소", NULL};
    Dialog d = {.title = L"받는 중…", .small = L"0%", .rows = &row, .count = 1, .tick = sample_tick};
    tick_step = 0; tick_same_rect = 1; memset(tick_h, 0, sizeof tick_h);
    DWORD t0 = GetTickCount();
    int res = dialog_run(NULL, &d);
    DWORD dt = GetTickCount() - t0;
    CHECK_INT(res, 0);
    CHECK_INT(tick_step, 4);
    CHECK(tick_same_rect);
    CHECK(tick_h[0] && tick_h[1] && tick_h[2] && tick_h[3]);
    CHECK(tick_h[0] != tick_h[1]);                                                          /* 0% → 34% */
    CHECK(tick_h[1] == tick_h[2]);                                                          /* NULL로 유지 */
    CHECK(tick_h[2] != tick_h[3]);                                                          /* 34% → 100% */
    CHECK(dt >= 250 && dt < 10000);                                                         /* 100ms 간격 × 4. 위쪽은 PC가 바쁠 때를 봐 준다 */

    Dialog d2 = {.title = L"닫기", .rows = &row, .count = 1, .tick = close_neg_tick};
    CHECK_INT(dialog_run(NULL, &d2), -1);

    /* small이 L""이면 줄을 비워 두어, tick으로 채울 때 창이 뛰지 않는다 */
    Dialog d3 = {.title = L"받는 중…", .small = L"", .rows = &row, .count = 1, .tick = sample_tick};
    tick_step = 0; tick_same_rect = 1; memset(tick_h, 0, sizeof tick_h);
    CHECK_INT(dialog_run(NULL, &d3), 0); RECT with = tick_r0;
    CHECK(tick_same_rect && tick_h[0] != tick_h[1] && tick_h[1] == tick_h[2] && tick_h[2] != tick_h[3]);
    /* NULL이면 줄이 없다 */
    d3.small = NULL; tick_step = 0;
    CHECK_INT(dialog_run(NULL, &d3), 0); CHECK(tick_r0.bottom - tick_r0.top < with.bottom - with.top);
}

/* ---- 폭 300~600, 줄바꿈, 세 언어 조합과 4장 그림 저장 ---- */
static void act_shot_and_esc(HWND w, void *ctx) {
    const wchar_t *path = ctx;
    if (path) capture_window(w, path, NULL);
    key(w, VK_ESCAPE, 0);
}

static void layout_wrapping_and_shots(void) {
    DialogRow short_row = {L"예", NULL};
    Dialog narrow = {.title = L"짧음", .body = L"한 줄", .rows = &short_row, .count = 1};
    Driver dr_short;
    CHECK_INT(run_driven(NULL, &narrow, act_esc, NULL, &dr_short), -1);
    CHECK_INT(dr_short.rect.right, 300);

    DialogRow wide_row = {L"아주 긴 선택지 문장이 창 너비를 넘어가면 끝이 줄임표로 잘려야 합니다 — very long row label exceeding 600px", L"오른쪽 설명"};
    Dialog wide = {
        .title = L"아주 긴 제목이 창 최대 폭인 600픽셀을 넘어가면 자연스럽게 다음 줄로 넘어가야 합니다",
        .body = L"· 아주 긴 본문 문장도 창의 안쪽 너비에 맞추어 여러 줄로 자동으로 줄바꿈되어 테두리 밖으로 삐져나가지 않아야 합니다.\n· 둘째 줄입니다.",
        .foot = L"바닥글 역시 매우 길어서 한 줄에 다 들어가지 않으면 다음 줄로 넘어가야 합니다. 바닥글 끝.",
        .rows = &wide_row, .count = 1,
    };
    Driver dr_wide;
    CHECK_INT(run_driven(NULL, &wide, act_esc, NULL, &dr_wide), -1);
    CHECK_INT(dr_wide.rect.right, 600);
    CHECK(dr_wide.rect.bottom > dr_short.rect.bottom + 40);                                 /* 줄바꿈으로 높이가 늘었다 */

    CreateDirectoryW(L"build", NULL); CreateDirectoryW(L"build\\shots", NULL);
    int langs[3] = {lang_ko, lang_en, lang_ja};
    for (int li = 0; li < 3; li++) {
        int L = langs[li]; int is_ko = L == lang_ko;
        Driver dr;
        /* 1. 새 번역 발견 */
        DialogRow r1[3] = {{lang_label(L, LABEL_UPDATE_DO), NULL}, {lang_label(L, LABEL_LATER), NULL}, {lang_label(L, LABEL_UPDATE_PAGE), NULL}};
        const wchar_t *body1 = is_ko
            ? L"· 게임 안에서 새 번역을 받아 바로 바꿀 수 있습니다\n· 다른 버전의 세이브를 자동으로 맞춰 이어 할 수 있습니다\n· versions 폴더에 옛 버전을 넣어 골라 켤 수 있습니다"
            : L == lang_en
            ? L"· Update translations directly inside the game\n· Automatically convert saves between 0.16-03 and 0.16-10\n· Choose older game versions placed in the versions folder"
            : L"· ゲームの中で新しい翻訳を更新できます\n· バージョン間のセーブデータを自動で変換します\n· versions フォルダの旧バージョンを選んで起動できます";
        Dialog d1 = {.title = lang_label(L, LABEL_UPDATE_FOUND), .small = L"2026.12.5 → 2026.12.6   1.9MB", .body = body1, .foot = lang_label(L, LABEL_UPDATE_SAFE), .rows = r1, .count = 3};
        CHECK_INT(run_driven(NULL, &d1, act_shot_and_esc, is_ko ? L"build\\shots\\dialog_1_update_found.png" : NULL, &dr), -1);
        CHECK(dr.found && dr.rect.right >= 300 && dr.rect.right <= 600 && dr.rect.bottom <= 480);

        /* 2. 받는 중 */
        DialogRow r2[1] = {{lang_label(L, LABEL_CANCEL), NULL}};
        Dialog d2 = {.title = lang_label(L, LABEL_UPDATE_GETTING), .small = L"34%", .rows = r2, .count = 1};
        CHECK_INT(run_driven(NULL, &d2, act_shot_and_esc, is_ko ? L"build\\shots\\dialog_2_update_getting.png" : NULL, &dr), -1);
        CHECK(dr.found && dr.rect.right >= 300 && dr.rect.right <= 600 && dr.rect.bottom <= 480);

        /* 3. 업데이트 완료 */
        DialogRow r3[2] = {{lang_label(L, LABEL_UPDATE_RESTART), NULL}, {lang_label(L, LABEL_LATER), NULL}};
        Dialog d3 = {.title = lang_label(L, LABEL_UPDATE_DONE), .body = lang_label(L, LABEL_UPDATE_MINE), .rows = r3, .count = 2};
        CHECK_INT(run_driven(NULL, &d3, act_shot_and_esc, is_ko ? L"build\\shots\\dialog_3_update_done.png" : NULL, &dr), -1);
        CHECK(dr.found && dr.rect.right >= 300 && dr.rect.right <= 600 && dr.rect.bottom <= 480);

        /* 4. 버전 고르기 */
        DialogRow r4[4] = {{L"0.16-10", L"한국어"}, {L"0.16-03", L"한국어"}, {L"0.15", L"2015-11-21 日本語"}, {L"내가 받은 0.13", L"2008-08-31 日本語"}};
        Dialog d4 = {.title = lang_label(L, LABEL_SHELF_TITLE), .foot = lang_label(L, LABEL_SHELF_NOTE), .rows = r4, .count = 4};
        CHECK_INT(run_driven(NULL, &d4, act_shot_and_esc, is_ko ? L"build\\shots\\dialog_4_shelf.png" : NULL, &dr), -1);
        CHECK(dr.found && dr.rect.right >= 300 && dr.rect.right <= 600 && dr.rect.bottom <= 480);

        /* 나머지 긴 안내 문구들도 600px 안에 들어오는지 */
        DialogRow ok_row[1] = {{lang_label(L, LABEL_OK), NULL}};
        int msgs[] = {LABEL_UPDATE_BAD, LABEL_UPDATE_BLOCKED, LABEL_UPDATE_BY_HAND, LABEL_UPDATE_NO_LINE, LABEL_UPDATE_LATEST, LABEL_SAVES_DONE, LABEL_SAVES_ASIDE, LABEL_SAVES_STUCK};
        for (int k = 0; k < 8; k++) {
            Dialog dm = {.title = lang_label(L, msgs[k]), .body = msgs[k] == LABEL_SAVES_DONE || msgs[k] == LABEL_SAVES_ASIDE ? lang_label(L, LABEL_SAVES_KEPT) : msgs[k] == LABEL_SAVES_STUCK ? lang_label(L, LABEL_SAVES_RISK) : NULL, .rows = ok_row, .count = 1};
            CHECK_INT(run_driven(NULL, &dm, act_esc, NULL, &dr), -1);
            CHECK(dr.found && dr.rect.right >= 300 && dr.rect.right <= 600 && dr.rect.bottom <= 480);
        }
    }
}

TEST_MAIN(
    setup();
    RUN(keys_and_mouse)
    RUN(zero_rows_quit_and_owner)
    RUN(centres_on_the_desktop_when_the_owner_has_no_place)
    RUN(scrolls_thirty_rows)
    RUN(tick_updates_and_closes)
    RUN(layout_wrapping_and_shots)
)
