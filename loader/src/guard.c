#include "guard.h"
#include "MinHook.h"
#include "codes.h"
#include "log.h"
#include "patterns.h"
#include "strings.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef int (__cdecl *CopyFn)(char *, size_t, const char *);
typedef struct { char *cell; int key; unsigned size; } Cell;          /* 우리 문장이 들어간 칸 */

static CopyFn real_copy, real_append;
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

int guard_format(char *dst, size_t size, const char *format, va_list args, int *cut) {
    int n = vsnprintf(dst, size, format, args);
    *cut = n >= 0 && (size_t)n >= size;
    if (!*cut) return n;
    dst[size - 1] = 0;
    n = (int)codes_fit(dst, size - 1); dst[n] = 0;
    return n;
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
static Cell *cell_at(char *where, int create) {
    unsigned i = (unsigned)(where - data) * 2654435761u >> 16;
    for (; index_of[i]; i = (i + 1) & 0xFFFF) if (cells[index_of[i] - 1].cell == where) return &cells[index_of[i] - 1];
    if (!create || cell_count == 16384) return NULL;
    index_of[i] = (unsigned short)(cell_count + 1);
    cells[cell_count].cell = where;
    return &cells[cell_count++];
}

static void remember(char *dst, size_t size, const char *src) {
    if (dst < data || dst >= data_end || GetCurrentThreadId() != main_thread) return;
    int key = strings_key_of(src);
    if (key < 0) return;
    Cell *c = cell_at(dst, 1);
    if (c) { c->key = key; c->size = (unsigned)size; }
}

static int holds(const Cell *c, const char *text) {
    size_t n = codes_fit(text, c->size - 1);
    return !memcmp(c->cell, text, n) && !c->cell[n];
}

int guard_switch(int lang, int *filled, int *changed) {
    *filled = *changed = 0;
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
static int __cdecl on_copy(char *dst, size_t size, const char *src) {
    if (!dst || !size || !src) return real_copy(dst, size, src);
    int r = 0;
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
    va_start(args, format); int n = guard_format(dst, size, format, args, &cut); va_end(args);
    if (cut) report_cut(format, size);
    return n;
}

int guard_install(const Image *im) {
    int a, b, c;
    void *copy = image_find(im, PATTERN_STRCPY_S, &a), *append = image_find(im, PATTERN_STRCAT_S, &b), *format = image_find(im, PATTERN_SPRINTF_S, &c);
    if (a != 1 || b != 1 || c != 1) return 0;
    main_thread = GetCurrentThreadId();
    data = (char *)im->base + im->data; data_end = data + im->data_size;
    return MH_Initialize() == MH_OK
        && MH_CreateHook(copy, (void *)on_copy, (void **)&real_copy) == MH_OK
        && MH_CreateHook(append, (void *)on_append, (void **)&real_append) == MH_OK
        && MH_CreateHook(format, (void *)on_format, NULL) == MH_OK
        && MH_EnableHook(MH_ALL_HOOKS) == MH_OK;
}
