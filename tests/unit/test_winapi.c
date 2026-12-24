#include "game_text.h"
#include "hooks.h"
#include "strings.h"
#include "winapi.h"
#include <shlwapi.h>

/* 게임 대신 이 시험 프로그램 자신의 가져오기 표를 바꿔 본다. 아래에서 부르는 …A 함수는 모두 우리 것을 지난다.
   창은 보이지 않는 데스크톱에 만든다 */
static Image self; static FARPROC (WINAPI *lookup_proc)(HMODULE, LPCSTR);
static void *dxlib(const char *name) { return (void *)lookup_proc(GetModuleHandleW(L"user32.dll"), name); }      /* DxLib은 이렇게 찾아 쓴다 */
static const wchar_t *as_dxlib(const char *bytes) {      /* DxLib이 게임 글자를 유니코드로 푼 모양. 한글은 아직 한글이 아니다 */
    static wchar_t w[256]; MultiByteToWideChar(932, 0, bytes, -1, w, 256); return w;
}
static const char *text_of(HWND h) {                     /* 창에 실제로 보이는 글 */
    static wchar_t w[4][256]; static char u[4][800]; static int at; at = (at + 1) & 3;
    w[at][0] = 0; GetWindowTextW(h, w[at], 256); WideCharToMultiByte(CP_UTF8, 0, w[at], -1, u[at], 800, NULL, NULL);
    return u[at];
}
static const char *title_of(HWND h) {                    /* 제목 줄에 보이는 글. 게임이 …A로 등록한 창은 위처럼 읽으면 이 PC의 글자로 한 번 바뀐다 */
    static wchar_t w[256]; static char u[800];
    w[0] = 0; InternalGetWindowText(h, w, 256); WideCharToMultiByte(CP_UTF8, 0, w, -1, u, sizeof u, NULL, NULL); return u;
}
static HWND make(const char *text) { return CreateWindowExA(0, "STATIC", text, WS_CHILD, 0, 0, 10, 10, HWND_MESSAGE, NULL, NULL, NULL); }

static void which_paths_the_game_made(void) {
    CHECK(winapi_is_game_path(T(L"問題")));  CHECK(winapi_is_game_path(T(L"問題\\*.btq")));
    CHECK(!winapi_is_game_path("01.dat"));   CHECK(!winapi_is_game_path("data\\a.txt"));  CHECK(!winapi_is_game_path(""));
    CHECK(!winapi_is_game_path("C:\\\xb0\xd4\xc0\xd3\\a"));     /* 이 PC의 경로는 이 PC의 글자로 적혀 있다 */
    CHECK(!winapi_is_game_path("\\\\server\\\xb0\xa1"));  CHECK(!winapi_is_game_path("\\\xb0\xa1"));  CHECK(!winapi_is_game_path("C:\xb0\xa1"));
}
static void installs(void) {
    CHECK(SetThreadDesktop(CreateDesktopW(L"diavo-winapi-test", NULL, NULL, 0, GENERIC_ALL, NULL)));
    CHECK(image_open(&self, GetModuleHandleW(NULL)) && hooks_install(&self));
    CHECK_INT(winapi_install(&self), 13);
    lookup_proc = (void *)*image_import(&self, "KERNEL32.dll", "GetProcAddress");
}
static void window_text_goes_both_ways(void) {
    HWND h = make(T(L"닉네임 日本 ｱ"));
    CHECK_STR(text_of(h), "닉네임 日本 ｱ");
    SetWindowTextA(h, T(L"채팅 창"));        CHECK_STR(text_of(h), "채팅 창");
    char b[32], lost[32]; CHECK_INT(GetWindowTextA(h, b, sizeof b), 7);  CHECK_STR(b, T(L"채팅 창"));
    sprintf(lost, "%s??%s", T(L"가"), T(L"나"));       /* 게임에 없는 글자는 하나씩 ?가 된다 */
    SetWindowTextW(h, L"가뷁\x2603나");       CHECK_INT(GetWindowTextA(h, b, sizeof b), 6);  CHECK_STR(b, lost);
    SetWindowTextW(h, L"가나다");             CHECK_INT(GetWindowTextA(h, b, 6), 4);  CHECK_STR(b, T(L"가나"));     /* 글자를 쪼개지 않는다 */
    SetWindowTextA(h, NULL);                 CHECK_STR(text_of(h), "");
    DestroyWindow(h);
}
static void a_class_given_by_number_works(void) {
    WNDCLASSEXA c = {sizeof c, 0, DefWindowProcA, 0, 0, GetModuleHandleW(NULL), NULL, NULL, NULL, NULL, "\xb0\xa1 class", NULL};
    ATOM atom = RegisterClassExA(&c);
    HWND a = CreateWindowExA(0, (LPCSTR)(size_t)atom, T(L"로그인"), WS_CHILD, 0, 0, 9, 9, HWND_MESSAGE, NULL, c.hInstance, NULL);
    HWND b = CreateWindowExA(0, c.lpszClassName, T(L"채팅"), WS_CHILD, 0, 0, 9, 9, HWND_MESSAGE, NULL, c.hInstance, NULL);
    CHECK_STR(title_of(a), "로그인");  CHECK_STR(title_of(b), "채팅");
    DestroyWindow(a); DestroyWindow(b);
}
static void titles_do_not_depend_on_the_language_of_windows(void) {      /* 한글과 반각 가나를 함께 가진 문자 코드는 없다. 어느 Windows에서나 한쪽이 ?가 되던 것 */
    WNDCLASSEXA c = {sizeof c, 0, DefWindowProcA, 0, 0, GetModuleHandleW(NULL), NULL, NULL, NULL, NULL, "title", NULL}; RegisterClassExA(&c);
    HWND h = CreateWindowExA(0, "title", T(L"통신 ｱ込"), WS_CHILD, 0, 0, 9, 9, HWND_MESSAGE, NULL, c.hInstance, NULL);
    CHECK_STR(title_of(h), "통신 ｱ込");
    SetWindowTextA(h, T(L"접속 ｲ込"));        CHECK_STR(title_of(h), "접속 ｲ込");
    SetWindowTextA(h, NULL);                 CHECK_STR(title_of(h), "");
    DestroyWindow(h);
}
static unsigned picture(int wide, const char *text, int bytes) {   /* 그린 그림의 해시 */
    static const wchar_t W[] = L"닉네임"; static unsigned px[200 * 40];
    BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), 200, -40, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {{0}}}; void *bits;
    HDC dc = CreateCompatibleDC(NULL); HBITMAP bm = CreateDIBSection(dc, &bi, 0, &bits, NULL, 0); SelectObject(dc, bm);
    if (wide) TextOutW(dc, 5, 5, W, 3); else TextOutA(dc, 5, 5, text, bytes);
    GdiFlush(); memcpy(px, bits, sizeof px); DeleteDC(dc); DeleteObject(bm);
    unsigned h = 2166136261u; for (int i = 0; i < 200 * 40; i++) h = (h ^ px[i]) * 16777619u; return h;
}
static void drawing_stops_at_the_end_of_the_text(void) {
    char room[32]; memset(room, 'X', sizeof room); strcpy(room, T(L"닉네임"));
    CHECK_INT(picture(0, room, 6), picture(1, NULL, 0));
    CHECK_INT(picture(0, room, 12), picture(1, NULL, 0));     /* 게임은 일본어의 길이(12)를 그대로 넘긴다 */
}
static char seen_text[400], seen_caption[400];
static BOOL CALLBACK read_box(HWND h, LPARAM unused) {
    HWND label = GetDlgItem(h, 0xFFFF);
    if (label) { strcpy(seen_text, text_of(label)); strcpy(seen_caption, text_of(h)); PostMessageW(h, WM_CLOSE, 0, 0); }
    return TRUE;
}
static void CALLBACK close_box(HWND h, UINT m, UINT_PTR id, DWORD t) { EnumThreadWindows(GetCurrentThreadId(), read_box, 0); }   /* 상자가 떠 있는 동안에도 불린다 */
static void message_boxes_are_readable(void) {
    UINT_PTR timer = SetTimer(NULL, 0, 20, close_box);
    MessageBoxA(NULL, T(L"연결이 끊어졌습니다. 日本"), T(L"죠타로"), MB_OK);
    CHECK_STR(seen_text, "연결이 끊어졌습니다. 日本");  CHECK_STR(seen_caption, "죠타로");
    ((int (WINAPI *)(HWND, LPCWSTR, LPCWSTR, UINT))dxlib("MessageBoxW"))(NULL, as_dxlib(T(L"끝낼까요?")), L"DxLib", MB_OK);
    CHECK_STR(seen_text, "끝낼까요?");  CHECK_STR(seen_caption, "DxLib");
    MessageBoxA(NULL, "text", NULL, MB_OK);  CHECK_STR(seen_text, "text");
    KillTimer(NULL, timer);
}

#define HINT "  [F9: 언어 / Language]"
typedef HWND (WINAPI *CreateFn)(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
static HWND open_game_window(const char *title) {
    return ((CreateFn)dxlib("CreateWindowExW"))(0, L"STATIC", as_dxlib(title), WS_POPUP | WS_CAPTION | WS_SYSMENU, 0, 0, 90, 90, NULL, NULL, NULL, NULL);
}
static void the_title_follows_the_language(void) {
    strings_add(parse("# language: ko\n大冒険 ver1\t대모험 ver1\n他\t딴것\n"));
    strings_add(parse("# language: en\n大冒険 ver1\tAdventure ver1\n"));
    HWND h = open_game_window(T(L"대모험 ver1"));
    CHECK_STR(text_of(h), "대모험 ver1" HINT);
    winapi_switch(0);  CHECK_STR(text_of(h), "大冒険 ver1" HINT);
    winapi_switch(2);  CHECK_STR(text_of(h), "Adventure ver1" HINT);
    winapi_switch(1);  CHECK_STR(text_of(h), "대모험 ver1" HINT);
    BOOL (WINAPI *set)(HWND, LPCWSTR) = dxlib("SetWindowTextW");
    set(h, as_dxlib(T(L"딴것")));   CHECK_STR(text_of(h), "딴것" HINT);
    winapi_switch(0);         CHECK_STR(text_of(h), "他" HINT);
    HWND other = make("");          set(other, as_dxlib(T(L"딴것")));  CHECK_STR(text_of(other), "딴것");    /* 게임 창에만 안내를 붙인다 */
    DestroyWindow(other); DestroyWindow(h);
    winapi_switch(1);         CHECK(1);                          /* 창이 없어도 괜찮다 */
}
static void an_unknown_title_stays(void) {
    HWND h = open_game_window(T(L"모르는 題"));
    CHECK_STR(text_of(h), "모르는 題" HINT);  winapi_switch(0);  CHECK_STR(text_of(h), "모르는 題" HINT);
    DestroyWindow(h);
}

static wchar_t home[MAX_PATH], work[MAX_PATH];
static const char *pc(const wchar_t *w) { static char b[MAX_PATH]; WideCharToMultiByte(GetACP(), 0, w, -1, b, MAX_PATH, NULL, NULL); return b; }   /* 이 PC의 글자 */
static void touch(const wchar_t *name) { CloseHandle(CreateFileW(name, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL)); }
static int found(const char *pattern, char names[8][MAX_PATH]) {
    WIN32_FIND_DATAA d; int n = 0; HANDLE h = FindFirstFileA(pattern, &d);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do strcpy(names[n++], d.cFileName); while (n < 8 && FindNextFileA(h, &d));
    FindClose(h); return n;
}
static int has(char names[8][MAX_PATH], int n, const char *name) { while (n--) if (!strcmp(names[n], name)) return 1; return 0; }
static void japanese_folder_names_are_japanese(void) {
    GetCurrentDirectoryW(MAX_PATH, home); GetTempPathW(MAX_PATH, work); wcscat(work, L"diavo-winapi-시험");
    CreateDirectoryW(work, NULL); CHECK(SetCurrentDirectoryW(work));
    CHECK(!PathIsDirectoryA(T(L"問題")));  CreateDirectoryW(L"問題", NULL);  CHECK(PathIsDirectoryA(T(L"問題")));
    CHECK(PathIsDirectoryA("."));  CHECK(!PathIsDirectoryA("no-such-folder"));
}
static void found_names_are_in_game_letters(void) {
    char names[8][MAX_PATH];
    CHECK_INT(found(T(L"問題\\*.btq"), names), 0);
    touch(L"問題\\シ問題.btq"); touch(L"問題\\한글문제.btq"); touch(L"問題\\abc.btq");
    int n = found(T(L"問題\\*.btq"), names); CHECK_INT(n, 3);
    CHECK(has(names, n, T(L"シ問題.btq")) && has(names, n, T(L"한글문제.btq")) && has(names, n, "abc.btq"));
    touch(L"보통.txt"); n = found("*.txt", names); CHECK_INT(n, 1); CHECK_STR(names[0], pc(L"보통.txt"));      /* 이 PC의 글자 그대로 */
}
static const wchar_t *long_name(void) {                         /* 게임 글자로 264바이트. 게임의 칸은 폴더 이름까지 260바이트다 */
    static wchar_t w[200] = L"問題\\"; if (!w[3]) { for (int i = 3; i < 133; i++) w[i] = L"가"[0]; wcscpy(w + 133, L".btq"); }
    return w;
}
static void only_files_the_game_can_open_are_listed(void) {     /* 목록에 있는데 열지 못하면 게임이 꺼진다 */
    char names[8][MAX_PATH], path[MAX_PATH + 8]; wchar_t w[MAX_PATH + 8];
    touch(L"問題\\뷁\x2603.btq"); touch(long_name()); CHECK(GetFileAttributesW(long_name()) != INVALID_FILE_ATTRIBUTES);
    int n = found(T(L"問題\\*.btq"), names); CHECK(n >= 3);
    for (int i = 0; i < n; i++) {
        sprintf(path, "%s%s", T(L"問題\\"), names[i]); CHECK(strlen(path) < MAX_PATH);
        MultiByteToWideChar(CP_ACP, 0, path, -1, w, MAX_PATH + 8); CHECK(GetFileAttributesW(w) != INVALID_FILE_ATTRIBUTES);
        size_t len = strlen(names[i]); CHECK(len > 4 && !_stricmp(names[i] + len - 4, ".btq"));      /* 게임은 끝의 네 글자를 떼어 낸다 */
    }
    CreateDirectoryW(L"問題\\안", NULL); touch(L"問題\\안\\\x2603\x2603\x2603.btq");
    WIN32_FIND_DATAA d; HANDLE h = FindFirstFileA(T(L"問題\\안\\*.btq"), &d);
    CHECK(h == INVALID_HANDLE_VALUE || *d.cFileName);            /* 하나도 없거나, 짧은 이름으로 나온다 */
    if (h != INVALID_HANDLE_VALUE) FindClose(h);
    DeleteFileW(L"問題\\안\\\x2603\x2603\x2603.btq"); RemoveDirectoryW(L"問題\\안");
}
static void opening_and_deleting_use_the_same_names(void) {
    wchar_t w[64]; const char *name = T(L"問題\\한글문제.btq");
    CHECK_INT(MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED | MB_ERR_INVALID_CHARS, name, -1, NULL, 0), 12);     /* 게임의 fopen이 이렇게 부른다 */
    CHECK_INT(MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED | MB_ERR_INVALID_CHARS, name, -1, w, 64), 12);  CHECK(!wcscmp(w, L"問題\\한글문제.btq"));
    CHECK_INT(MultiByteToWideChar(CP_ACP, 0, name, -1, w, 5), 0);  CHECK_INT(GetLastError(), ERROR_INSUFFICIENT_BUFFER);
    CHECK_INT(MultiByteToWideChar(949, 0, "\xb0\xa1", -1, w, 64), 2);  CHECK(!wcscmp(w, L"가"));              /* 경로가 아닌 변환은 그대로 */
    const char *here = pc(L"가"); wchar_t same[64]; int bytes = (int)strlen(here), n = MultiByteToWideChar(GetACP(), 0, here, bytes, same, 64);
    CHECK_INT(MultiByteToWideChar(CP_ACP, 0, here, bytes, w, 64), n);  CHECK(n > 0 && !memcmp(w, same, n * sizeof *w));      /* 길이를 적어 부르는 것도 그대로 */
    CHECK(DeleteFileA(name));  CHECK(GetFileAttributesW(L"問題\\한글문제.btq") == INVALID_FILE_ATTRIBUTES);
    CHECK(!DeleteFileA(name)); CHECK(GetFileAttributesW(L"問題\\シ問題.btq") != INVALID_FILE_ATTRIBUTES);
    CHECK(DeleteFileW(L"보통.txt"));
}
static const char *slurp(const wchar_t *name) {
    static char b[4][400]; static int at; at = (at + 1) & 3; DWORD n = 0; HANDLE h = CreateFileW(name, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    ReadFile(h, b[at], 399, &n, NULL); CloseHandle(h); b[at][n] = 0; return b[at];
}
/* 게임처럼 조금씩 나누어 쓴다. 2바이트 글자가 두 번에 걸쳐 나뉘기도 한다 */
static const char *write_in_pieces(const wchar_t *name, const char *text, DWORD piece) {
    HANDLE h = CreateFileW(name, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); size_t n = strlen(text);
    for (size_t i = 0; i < n; i += piece) { DWORD done = 0, part = min(piece, n - i); CHECK(WriteFile(h, text + i, part, &done, NULL)); CHECK_INT(done, part); }
    CHECK(CloseHandle(h)); return slurp(name);
}
static void the_equipment_file_opens_in_notepad(void) {
    static const char utf8[] = "\xEF\xBB\xBF" "■공격■\r\n데스 서틴 DISC+1 힝\r\n日本 ｱ\r\n"; char text[200]; strcpy(text, T(L"■공격■\r\n데스 서틴 DISC+1 힝\r\n日本 ｱ\r\n"));
    winapi_switch(1);
    for (DWORD piece = 1; piece <= 5; piece++) CHECK_STR(write_in_pieces(L"disc.txt", text, piece), utf8);
    CHECK_STR(write_in_pieces(L"other.txt", text, 3), text);                                      /* 다른 파일은 그대로 */
    winapi_switch(0); CHECK_STR(write_in_pieces(L"disc.txt", text, 3), text);                     /* 일본어일 때는 원본과 같다 */
    winapi_switch(1); CHECK(DeleteFileW(L"disc.txt")); CHECK(DeleteFileW(L"other.txt"));
}
static void cleans_up(void) {
    DeleteFileW(L"問題\\シ問題.btq"); DeleteFileW(L"問題\\한글문제.btq"); DeleteFileW(L"問題\\abc.btq"); DeleteFileW(L"問題\\뷁\x2603.btq"); DeleteFileW(long_name()); RemoveDirectoryW(L"問題"); DeleteFileW(L"보통.txt");
    SetCurrentDirectoryW(home); CHECK(RemoveDirectoryW(work));
}
TEST_MAIN(RUN(which_paths_the_game_made) RUN(installs) RUN(window_text_goes_both_ways) RUN(a_class_given_by_number_works) RUN(titles_do_not_depend_on_the_language_of_windows)
          RUN(drawing_stops_at_the_end_of_the_text) RUN(message_boxes_are_readable) RUN(the_title_follows_the_language) RUN(an_unknown_title_stays)
          RUN(japanese_folder_names_are_japanese) RUN(found_names_are_in_game_letters) RUN(only_files_the_game_can_open_are_listed) RUN(opening_and_deleting_use_the_same_names)
          RUN(the_equipment_file_opens_in_notepad) RUN(cleans_up))
