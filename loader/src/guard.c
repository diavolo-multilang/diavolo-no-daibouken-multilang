#include "guard.h"
#include "MinHook.h"
#include "codes.h"
#include "compose.h"
#include "log.h"
#include "patterns.h"
#include "strings.h"
#include <windows.h>
#include <string.h>

typedef int (__cdecl *CopyFn)(char *, size_t, const char *);
typedef int (__cdecl *DrawFn)(int, int, const char *, unsigned, int, unsigned, int);
enum { FONT_AT = 47, TITLE_FONT_AT = 108 };                            /* PATTERN_FONT_…의 첫머리에서 글꼴 번호를 적는 변수의 주소까지 */
typedef struct { char *cell; int key; unsigned size; } Cell;          /* 우리 문장이 들어간 칸 */

static CopyFn real_copy, real_append;
static DrawFn real_draw;
static int language, storing;
static const int *fixed_font, *text_font, *title_font;                /* 게임이 글꼴 번호를 적어 둔 곳. 14 크기의 고정폭과 가변폭, 18 크기의 고정폭 */
static char *data, *data_end;
static DWORD main_thread;
static Cell cells[16384];                                             /* 이름표는 2,542칸이고 나머지는 문장 버퍼다 */
static int cell_count;
static unsigned short index_of[65536];                                /* 칸의 주소 → cells의 번호 + 1 */

/* ---- 잘라 넣기 ---- */
int guard_copy(char *dst, size_t size, const char *src) {
    size_t n = codes_fit(src, size - 1);
    memcpy(dst, src, n); dst[n] = 0;
    return src[n] != 0;
}

int guard_append(char *dst, size_t size, const char *src) {
    size_t used = strnlen(dst, size);
    if (used == size) { used = codes_fit(dst, size - 1); dst[used] = 0; }
    return guard_copy(dst + used, size - used, src);
}

/* 같은 문장은 한 번만 적는다 */
static void report_cut(const char *text, size_t room) {
    static unsigned told[256]; static int count;
    wchar_t w[300]; char utf8[900]; unsigned hash = 2166136261u;
    if (GetCurrentThreadId() != main_thread) return;
    for (const char *p = text; *p; p++) hash = (hash ^ (unsigned char)*p) * 16777619u;
    for (int i = 0; i < count; i++) if (told[i] == hash) return;
    if (count == 256) return;
    told[count++] = hash;
    codes_to_wide(text, (int)min(strlen(text), 290), w, 300);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, utf8, sizeof utf8, NULL, NULL);
    for (char *p = utf8; *p; p++) if (*p == '\n' || *p == '\r') *p = ' ';
    log_line("too long, cut to %u bytes: %s", (unsigned)room - 1, utf8);
}

/* ---- 이름표 칸 ---- */
static int in_data(const char *p) { return p >= data && p < data_end; }

static Cell *cell_at(char *where, int create) {
    unsigned i = (unsigned)(where - data) * 2654435761u >> 16;
    for (; index_of[i]; i = (i + 1) & 0xFFFF) if (cells[index_of[i] - 1].cell == where) return &cells[index_of[i] - 1];
    if (!create || cell_count == 16384) return NULL;
    index_of[i] = (unsigned short)(cell_count + 1);
    cells[cell_count].cell = where;
    return &cells[cell_count++];
}

static void remember(char *dst, size_t size, const char *src) {
    if (!in_data(dst) || GetCurrentThreadId() != main_thread) return;
    int key = strings_key_of(src);
    if (key < 0) return;
    Cell *c = cell_at(dst, 1);
    if (c) { c->key = key; c->size = (unsigned)size; }
}

static int holds(const Cell *c, const char *text) {
    size_t n = codes_fit(text, c->size - 1);
    return !memcmp(c->cell, text, n) && !c->cell[n];
}

void guard_store_names(int on) { storing = on; }

int guard_switch(int lang, int *filled, int *changed) {
    language = lang; *filled = *changed = 0;
    for (int i = 0; i < cell_count; i++) {
        Cell *c = &cells[i];
        if (!*c->cell) continue;
        ++*filled;
        for (int l = 0; l < strings_languages(); l++)
            if (holds(c, strings_text(l, c->key))) { guard_copy(c->cell, c->size, strings_text(lang, c->key)); ++*changed; break; }
    }
    return cell_count;
}

/* ---- 게임의 함수를 대신하는 함수 ---- */
/* 데이터 파일에서 읽은 이름은 게임의 칸에 일본어로 두고, 화면에 낼 때만 바꾼다. 그 칸이 저장 파일에 그대로 들어가기 때문이다 */
static const char *shown(const char *text) {
    static char narrow[8][64]; static int turn;                               /* 한 문장에 이름이 여럿 들어갈 수 있다 */
    if (!in_data(text)) return text;
    const char *out = strings_shown(language, text);
    if (out != text || !language || storing || GetCurrentThreadId() != main_thread) return out;
    char *b = narrow[turn & 7];                                               /* 글자판에는 전각 숫자와 영문밖에 없다. 그것으로 지은 이름을 화면에 낼 때 */
    return codes_narrow(text, b, sizeof narrow[0]) ? turn++, b : text;
}

static int __cdecl on_copy(char *dst, size_t size, const char *src) {
    if (!dst || !size || !src) return real_copy(dst, size, src);
    int r = 0;
    if (!storing) src = shown(src);
    if (strlen(src) < size) r = real_copy(dst, size, src);
    else { report_cut(src, size); guard_copy(dst, size, src); }
    remember(dst, size, src);
    return r;
}

static int __cdecl on_append(char *dst, size_t size, const char *src) {
    if (!dst || !size || !src) return real_append(dst, size, src);
    size_t used = strnlen(dst, size);
    if (used + strlen(src) < size) return real_append(dst, size, src);
    report_cut(src, size); guard_append(dst, size, src);
    return 0;
}

static int __cdecl on_format(char *dst, size_t size, const char *format, ...) {
    va_list args; int cut = 0;
    if (!dst || !size || !format) return -1;
    format = shown(format);                                                   /* 이름을 그대로 서식으로 쓰는 곳이 있다 */
    va_start(args, format); int n = compose_format(dst, size, format, args, shown, &cut); va_end(args);
    if (cut) report_cut(format, size);
    return n;
}

/* 능력 줄은 상자가 270픽셀인데 고정폭 글꼴은 영문 한 자가 8픽셀이라 33자까지만 들어간다. 바로 위 설명 줄의 글꼴로는 40자쯤 들어간다 */
int guard_font(int font) { return language && fixed_font && font == *fixed_font ? *text_font : font; }

/* 하이 스코어의 제목은 위쪽 선의 빈틈(91~256)에 놓이는데, 시작하는 자리가 일본어 이름의 폭에 맞춰져 있다. 다른 언어에서는 빈틈의 가운데로 옮긴다 */
int guard_x(int x, int y, const char *text, int font) {
    int width = 0;
    if (!language || !title_font || font != *title_font || y != 5) return x;
    for (; *text; text++) if (*text & 0x80 && text[1]) { text++; width += 18; } else width += 10;         /* 이 글꼴은 반각 10, 한글 17, 전각 19픽셀이다 */
    return 173 - width / 2;
}

static int __cdecl on_draw(int x, int y, const char *text, unsigned color, int font, unsigned edge, int vertical) {
    if (text) { text = shown(text); x = guard_x(x, y, text, font); }
    return real_draw(x, y, text, color, guard_font(font), edge, vertical);
}

static int __cdecl on_draw_format(int x, int y, unsigned color, int font, const char *format, ...) {
    char line[2048]; va_list args; int cut;                                   /* 원래 함수의 칸도 2048바이트다 */
    va_start(args, format); compose_format(line, sizeof line, shown(format), args, shown, &cut); va_end(args);
    return real_draw(x, y, line, color, guard_font(font), 0, 0);
}

int guard_install(const Image *im) {
    int a, b, c;
    void *copy = image_find(im, PATTERN_STRCPY_S, &a), *append = image_find(im, PATTERN_STRCAT_S, &b), *format = image_find(im, PATTERN_SPRINTF_S, &c);
    if (a != 1 || b != 1 || c != 1) return 0;
    void *draw = image_find(im, PATTERN_DRAW_TEXT, &a), *draw_format = image_find(im, PATTERN_DRAW_FORMAT, &b);
    main_thread = GetCurrentThreadId();
    data = (char *)im->base + im->data; data_end = data + im->data_size;
    if (MH_Initialize() != MH_OK) return 0;
    if (a != 1 || b != 1 || MH_CreateHook(draw, (void *)on_draw, (void **)&real_draw) != MH_OK || MH_CreateHook(draw_format, (void *)on_draw_format, NULL) != MH_OK)
        log_line("drawing functions not found: some names stay in Japanese");
    unsigned char *text = image_find(im, PATTERN_FONT_TEXT, &a), *fixed = image_find(im, PATTERN_FONT_FIXED, &b);
    if (a == 1 && b == 1) { text_font = *(int **)(text + FONT_AT); fixed_font = *(int **)(fixed + FONT_AT); title_font = *(int **)(fixed + TITLE_FONT_AT); }
    else log_line("fonts not found: long ability lines and titles may leave their box");
    return 1
        && MH_CreateHook(copy, (void *)on_copy, (void **)&real_copy) == MH_OK
        && MH_CreateHook(append, (void *)on_append, (void **)&real_append) == MH_OK
        && MH_CreateHook(format, (void *)on_format, NULL) == MH_OK
        && MH_EnableHook(MH_ALL_HOOKS) == MH_OK;
}
