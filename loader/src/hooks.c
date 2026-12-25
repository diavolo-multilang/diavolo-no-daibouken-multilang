#include "hooks.h"
#include "glyph.h"
#include <string.h>
#include <wchar.h>

static struct { const char *api; void *replacement, **original; } table[32];
static int count;
static FARPROC (WINAPI *find)(HMODULE, LPCSTR);      /* 바꾸기 전의 GetProcAddress */

void hooks_override(const char *api, void *replacement, void **original) {
    if (count < 32) { table[count].api = api; table[count].replacement = replacement; table[count++].original = original; }
}

static FARPROC WINAPI get_proc_address(HMODULE module, LPCSTR name) {
    FARPROC real = find(module, name);
    if (real && HIWORD(name))                                     /* 이름 대신 번호로 찾을 때가 있다 */
        for (int i = 0; i < count; i++)
            if (!strcmp(table[i].api, name)) {
                if (table[i].original) *table[i].original = (void *)real;
                return (FARPROC)table[i].replacement;
            }
    return real;
}

/* 한국어 윈도우는 949를 돌려줘 게임이 일본어를 한국어로 읽는다 */
static UINT WINAPI japanese_codepage(void) { return 932; }

/* 게임은 고정폭 글꼴을 「MS ゴシック」이라고 적었는데 그런 이름은 없다(진짜 이름은 전각 ＭＳ). 없는 이름이면 윈도우가 알아서 고르고,
   한국어 윈도우는 굴림체를 준다. 그 글꼴은 줄 간격이 있어 DxLib이 한 단계 더 크게 만들고, 글이 상자 밖으로 나간다 */
typedef HFONT (WINAPI *FontFn)(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCWSTR);
static FontFn real_font;

static HFONT WINAPI create_font(int height, int width, int escapement, int orientation, int weight, DWORD italic, DWORD underline, DWORD strike,
                                DWORD charset, DWORD precision, DWORD clip, DWORD quality, DWORD pitch, LPCWSTR name) {
    if (name && !wcscmp(name, L"MS ゴシック")) name = L"ＭＳ ゴシック";
    return real_font(height, width, escapement, orientation, weight, italic, underline, strike, charset, precision, clip, quality, pitch, name);
}

/* ---- 메시지 처리 ----
   DxLib은 화면을 그릴 때마다 메시지가 있는지 엿보고, 있으면 하나씩 꺼낸다.
   엿보기가 "없다"고 답하는 순간이 게임 코드 사이의 쉬는 자리다. */
typedef BOOL (WINAPI *PeekFn)(LPMSG, HWND, UINT, UINT, UINT);
static PeekFn real_peek_w, real_peek_a;
static void (*on_idle)(void), (*on_key)(HWND);
static int watched_key, inside;

static BOOL peek(PeekFn real, LPMSG m, HWND window, UINT first, UINT last, UINT flags) {
    BOOL got = real(m, window, first, last, flags);
    if (got && flags & PM_REMOVE && m->message == WM_KEYDOWN && watched_key && m->wParam == (WPARAM)watched_key) {
        m->message = WM_NULL;                                     /* 게임은 이 키를 보지 못한다 */
        if (!(m->lParam & 1 << 30)) on_key(m->hwnd);                /* 30번 비트: 누르고 있어서 되풀이된 것 */
    }
    if (!got && !window && !(flags & PM_REMOVE) && on_idle && !inside) { inside = 1; on_idle(); inside = 0; }
    return got;
}

static BOOL WINAPI peek_w(LPMSG m, HWND w, UINT a, UINT b, UINT flags) { return peek(real_peek_w, m, w, a, b, flags); }
static BOOL WINAPI peek_a(LPMSG m, HWND w, UINT a, UINT b, UINT flags) { return peek(real_peek_a, m, w, a, b, flags); }

void hooks_on_idle(void (*fn)(void)) { on_idle = fn; }
void hooks_on_key(int vk, void (*fn)(HWND)) { on_key = fn; watched_key = vk; }

int hooks_install(const Image *im) {
    void **slot = image_import(im, "KERNEL32.dll", "GetProcAddress"), *ours = (void *)get_proc_address;
    if (!slot) return 0;
    hooks_override("GetOEMCP", (void *)japanese_codepage, NULL);
    hooks_override("CreateFontW", (void *)create_font, (void **)&real_font);
    find = *slot;
    return image_poke(slot, &ours, sizeof ours);
}
void hooks_start(void) {
    hooks_override("GetGlyphOutlineW", (void *)glyph_outline, (void **)&glyph_original);
    hooks_override("PeekMessageW", (void *)peek_w, (void **)&real_peek_w);
    hooks_override("PeekMessageA", (void *)peek_a, (void **)&real_peek_a);
}
