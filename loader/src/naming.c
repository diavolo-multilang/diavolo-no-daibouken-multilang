#include "naming.h"
#include "MinHook.h"
#include "codes.h"
#include "guard.h"
#include "lang.h"
#include "log.h"
#include "namebox.h"
#include "patterns.h"
#include "winapi.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>

NameResult naming_fill(const wchar_t *text, NameCells *out, wchar_t *unknown) {
    size_t length = wcslen(text);
    memset(out, 0, sizeof *out);
    while (length && (text[length - 1] == L' ' || text[length - 1] == L'　')) length--;
    while (length && (*text == L' ' || *text == L'　')) { text++; length--; }
    for (size_t i = 0; i < length; i++) {
        wchar_t one[2] = {text[i] == L'%' ? L'％' : text[i], 0}; char b[4];            /* 게임이 이름을 서식으로 쓰는 곳이 있다. %s가 든 이름은 게임을 끈다 */
        int n = *one < L' ' ? 0 : codes_from_wide(one, b, sizeof b);
        if (n < 1) { *unknown = text[i]; return NAME_UNKNOWN; }
        if (out->count < NAME_CELLS) { memcpy(out->text[out->count], b, n); out->bytes[out->count++] = (char)n; }
        out->width += n;
    }
    return !length ? NAME_EMPTY : out->width > NAME_CELLS ? NAME_TOO_LONG : NAME_OK;
}

/* ---- 게임의 이름 짓기 화면 ----
   스스로 화면을 그리고 키를 읽는 반복문이다. 쓰는 변수의 주소는 모두 그 함수의 명령에서 읽는다. */
enum { GIVE_UP = 2, DECIDE = 4, KEYS = 30 };                            /* 커서가 놓이는 칸의 번호. 0은 글자판 바꾸기다 */
static struct {
    int *cursor, *keys;                                                 /* keys: 키마다 누르고 있는 동안 늘어나는 수. 방금 눌렀으면 1 */
    char *slots, *bytes, *count, *width, *history, *ok;                 /* history: 기록에서 고르는 중인지. ok: 결정 키의 번호 */
} at;
static int (__cdecl *real_naming)(void);
static int fresh;

static void ask(void) {
    NameCells name; int decided = namebox_ask(winapi_game_window(), &name);
    memset(at.keys, 0, KEYS * sizeof *at.keys);
    if (!decided) return;                                               /* 원래 글자판을 쓴다 */
    if (name.count) {
        memcpy(at.slots, name.text, sizeof name.text); memcpy(at.bytes, name.bytes, sizeof name.bytes);
        *at.count = (char)name.count; *at.width = (char)name.width;
    }
    *at.cursor = name.count ? DECIDE : GIVE_UP;                         /* 빈칸으로 정하면 이름을 지우지 않고 그만둔다 */
    at.keys[(unsigned char)*at.ok] = 1;
}

/* 키를 읽은 뒤, 게임이 그 키를 보기 전에 불린다 */
__attribute__((used)) static void on_frame(void) {
    int first = fresh; fresh = 0;
    if (lang_current() && !*at.history && (first || (!*at.cursor && at.keys[(unsigned char)*at.ok] == 1))) ask();
}
__attribute__((naked)) static void frame_stub(void) {                   /* mov al, [history] 자리에 들어간다 */
    __asm__("pushal\n call _on_frame\n popal\n movl %0, %%eax\n movb (%%eax), %%al\n ret\n" :: "m"(at.history));
}

static int __cdecl on_naming(void) {
    fresh = 1; guard_store_names(1);
    int r = real_naming();
    guard_store_names(0);
    return r;
}

int naming_install(const Image *im) {
    int found; Image inside = *im;
    unsigned char *f = image_find(im, PATTERN_NAMING, &found);
    if (found != 1) return 0;
    inside.text = (unsigned)(f - im->base); inside.text_size = 0xE00;   /* 이제부터는 이 함수 안에서만 찾는다 */
    char pattern[64]; unsigned char *history = f + 0x59, *site, *keys, *bytes;
    snprintf(pattern, sizeof pattern, "A0 %02X %02X %02X %02X 84 C0 0F 85", history[0], history[1], history[2], history[3]);
    site = image_find(&inside, pattern, &found); if (found != 1) return 0;
    keys = image_find(&inside, "0F BE 05 ?? ?? ?? ?? 8A 0D ?? ?? ?? ?? 83 3C 85 ?? ?? ?? ?? 01 0F 85", &found); if (found != 1) return 0;
    bytes = image_find(&inside, "C6 80 ?? ?? ?? ?? 02", &found); if (!found) return 0;
#define ADDRESS(where) (*(void **)(where))
    at.cursor = ADDRESS(f + 0x21); at.slots = ADDRESS(f + 0x33); at.count = ADDRESS(f + 0x39); at.width = ADDRESS(f + 0x47); at.history = ADDRESS(history);
    at.ok = ADDRESS(keys + 3); at.keys = ADDRESS(keys + 16); at.bytes = ADDRESS(bytes + 2);
    if (ADDRESS(keys + 9) != at.count) return 0;
    unsigned char call[5] = {0xE8}; int distance = (int)((unsigned char *)frame_stub - (site + 5)); memcpy(call + 1, &distance, 4);
    if (MH_CreateHook(f, (void *)on_naming, (void **)&real_naming) != MH_OK || MH_EnableHook(f) != MH_OK) return 0;
    return image_poke(site, call, sizeof call);
}
