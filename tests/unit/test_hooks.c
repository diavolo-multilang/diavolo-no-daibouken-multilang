#include "test.h"
#include "glyph.h"
#include "hooks.h"

/* 게임 대신 이 시험 프로그램 자신의 가져오기 표를 바꿔 본다 */
typedef FARPROC (WINAPI *GetProc)(HMODULE, LPCSTR);
static Image self; static void **slot; static HMODULE kernel, gdi;
static GetProc real;      /* 이 프로그램이 부르는 GetProcAddress도 같은 칸을 지나므로 미리 적어 둔다 */

static FARPROC lookup(HMODULE m, const char *name) { return ((GetProc)*slot)(m, name); }
static int WINAPI replaced(void) { return 7; }

static void installs_into_the_import_table(void) {
    kernel = GetModuleHandleW(L"kernel32.dll"); gdi = GetModuleHandleW(L"gdi32.dll");
    CHECK(image_open(&self, GetModuleHandleW(NULL)));
    slot = image_import(&self, "KERNEL32.dll", "GetProcAddress");
    CHECK(slot && *slot == (void *)GetProcAddress);
    real = (GetProc)*slot;
    CHECK(hooks_install(&self));
    CHECK(slot && *slot != (void *)real);
}
static void other_functions_are_the_real_ones(void) {
    CHECK(lookup(kernel, "GetTickCount") == real(kernel, "GetTickCount"));
    CHECK(((DWORD (WINAPI *)(void))lookup(kernel, "GetCurrentProcessId"))() == GetCurrentProcessId());
    CHECK(lookup(kernel, "NoSuchFunctionAnywhere") == NULL);
    HMODULE user = GetModuleHandleW(L"user32.dll");                                  /* 이름 대신 번호로 찾는 경우 */
    CHECK(lookup(user, (const char *)(size_t)1502) == real(user, (const char *)(size_t)1502));
}
static void the_game_thinks_the_system_is_japanese(void) {
    CHECK_INT(((UINT (WINAPI *)(void))lookup(kernel, "GetOEMCP"))(), 932);
}
/* 게임이 적어 둔 「MS ゴシック」은 없는 이름이다. 일본어 윈도우만 ＭＳ ゴシック을 주고, 다른 윈도우는 더 넓은 글꼴을 준다 */
typedef HFONT (WINAPI *CreateFn)(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCWSTR);
static const wchar_t *face(CreateFn create, const wchar_t *name) {
    static wchar_t out[2][LF_FACESIZE]; static int turn; wchar_t *got = out[turn ^= 1]; HDC dc = CreateCompatibleDC(NULL);
    HGDIOBJ old = SelectObject(dc, create(16, 0, 0, 0, 1000, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY, FIXED_PITCH, name));
    GetTextFaceW(dc, LF_FACESIZE, got); DeleteObject(SelectObject(dc, old)); DeleteDC(dc); return got;
}
static void the_game_gets_the_fixed_width_font_it_means(void) {
    CreateFn ours = (CreateFn)lookup(gdi, "CreateFontW"), theirs = (CreateFn)real(gdi, "CreateFontW");
    CHECK(!wcscmp(face(ours, L"MS ゴシック"), face(theirs, L"ＭＳ ゴシック")));
    CHECK(!wcscmp(face(ours, L"ＭＳ Ｐゴシック"), face(theirs, L"ＭＳ Ｐゴシック")));
    CHECK(!wcscmp(face(ours, L"Arial"), L"Arial"));
    CHECK(!wcscmp(face(ours, NULL), face(theirs, NULL)));
}
static void nothing_else_changes_until_we_start(void) {        /* 쓸 수 없는 실행 파일이면 여기까지만 한다 */
    CHECK(lookup(gdi, "GetGlyphOutlineW") == real(gdi, "GetGlyphOutlineW"));
    HMODULE user = LoadLibraryW(L"user32.dll"); CHECK(lookup(user, "PeekMessageW") == real(user, "PeekMessageW"));
    hooks_start();
}
static void glyphs_go_through_us(void) {
    CHECK(lookup(gdi, "GetGlyphOutlineW") == (FARPROC)glyph_outline);
    CHECK(glyph_original == GetGlyphOutlineW);
}
static void new_replacements_can_be_added(void) {
    static void *original;
    hooks_override("GetTickCount", replaced, &original);
    CHECK_INT(((int (WINAPI *)(void))lookup(kernel, "GetTickCount"))(), 7);
    CHECK(original && original != (void *)replaced);
}
/* 게임(DxLib)의 메시지 처리와 같은 순서: 엿보고, 있으면 꺼낸다 */
typedef BOOL (WINAPI *Peek)(MSG *, HWND, UINT, UINT, UINT);
static Peek peek; static int idles, keys; static MSG got;
static void idle(void) { idles++; if (idles < 5) { MSG m; peek(&m, NULL, 0, 0, PM_NOREMOVE); } }      /* 안에서 다시 불려도 겹치지 않는다 */
static void key(HWND window) { keys++; CHECK(!window); }
static int pump(void) {
    int n = 0; while (peek(&got, NULL, 0, 0, PM_NOREMOVE)) { peek(&got, NULL, 0, 0, PM_REMOVE); n++; if (got.message == WM_KEYDOWN) return -(int)got.wParam; } return n;
}
static void calls_back_once_per_frame(void) {
    HMODULE user = LoadLibraryW(L"user32.dll"); peek = (Peek)lookup(user, "PeekMessageW"); CHECK(peek != (Peek)real(user, "PeekMessageW"));
    MSG m; while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {}
    hooks_on_idle(idle); hooks_on_key(VK_F9, key);
    pump(); CHECK_INT(idles, 1); pump(); CHECK_INT(idles, 2);
    peek(&m, (HWND)-1, 0, 0, PM_REMOVE); CHECK_INT(idles, 2);
}
static void catches_its_key_on_the_first_press_only(void) {
    PostThreadMessageW(GetCurrentThreadId(), WM_KEYDOWN, VK_F9, 1); CHECK_INT(pump(), 1); CHECK_INT(keys, 1);          /* 게임은 이 키를 보지 못한다 */
    PostThreadMessageW(GetCurrentThreadId(), WM_KEYDOWN, VK_F9, 0x40000001); CHECK_INT(pump(), 1); CHECK_INT(keys, 1);  /* 누르고 있는 동안 되풀이되는 것 */
    PostThreadMessageW(GetCurrentThreadId(), WM_KEYDOWN, VK_F8, 1); CHECK_INT(pump(), -VK_F8); CHECK_INT(keys, 1);      /* 다른 키는 그대로 */
}
TEST_MAIN(RUN(installs_into_the_import_table) RUN(other_functions_are_the_real_ones) RUN(the_game_thinks_the_system_is_japanese)
          RUN(the_game_gets_the_fixed_width_font_it_means)
          RUN(nothing_else_changes_until_we_start) RUN(glyphs_go_through_us) RUN(new_replacements_can_be_added)
          RUN(calls_back_once_per_frame) RUN(catches_its_key_on_the_first_press_only))
