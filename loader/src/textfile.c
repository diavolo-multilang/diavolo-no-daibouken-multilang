#include "textfile.h"
#include "codes.h"
#include <windows.h>
#include <stdlib.h>
#include <string.h>

/* 메모장이 저장할 수 있는 방식을 모두 받아 유니코드로 바꾼다 */
static wchar_t *to_wide(const unsigned char *b, size_t size) {
    wchar_t *w = calloc(size + 1, sizeof *w);
    if (!w) return NULL;
    if (size >= 2 && ((b[0] == 0xFF && b[1] == 0xFE) || (b[0] == 0xFE && b[1] == 0xFF))) {
        int high = b[0] == 0xFE ? 0 : 1;
        for (size_t i = 1; i < size / 2; i++) w[i - 1] = (wchar_t)(b[2 * i + high] << 8 | b[2 * i + 1 - high]);
        return w;
    }
    if (size >= 3 && !memcmp(b, "\xEF\xBB\xBF", 3)) { b += 3; size -= 3; }
    if (size && !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)b, (int)size, w, (int)size))
        MultiByteToWideChar(949, 0, (const char *)b, (int)size, w, (int)size);
    return w;
}

static void unescape(wchar_t *s) {
    wchar_t *out = s;
    for (; *s; s++) {
        if (*s == L'\\' && (s[1] == L'n' || s[1] == L't' || s[1] == L'\\')) { s++; *out++ = *s == L'n' ? L'\n' : *s == L't' ? L'\t' : L'\\'; }
        else *out++ = *s;
    }
    *out = 0;
}

static void copy(wchar_t *dst, const wchar_t *src, size_t cap) { wcsncpy(dst, src, cap - 1); dst[cap - 1] = 0; }

static int number(const wchar_t *s, int low, int high, int otherwise) {
    int n = _wtoi(s);
    return n >= low && n <= high ? n : otherwise;
}

static const wchar_t *const LABEL_KEYS[LABELS] = {L"help", L"original", L"name_title", L"name_limit", L"name_help", L"name_unknown", L"menu", L"menu_font", L"menu_effects",
    L"on", L"off", L"ok", L"later", L"cancel", L"update_check", L"update_ask", L"update_found", L"update_do",
    L"update_page", L"update_safe", L"update_asking", L"update_getting", L"update_latest", L"update_no_line", L"update_bad", L"update_blocked", L"update_by_hand",
    L"update_done", L"update_restart", L"update_next", L"update_mine", L"saves_done", L"saves_kept", L"saves_aside", L"saves_stuck", L"saves_risk", L"shelf_title", L"shelf_note"};

static void trim(wchar_t *s) { for (size_t n = wcslen(s); n && s[n - 1] == L' '; n--) s[n - 1] = 0; }

/* "파일 | 보일 이름". 더 둘 곳이 없으면 fonts 밖의 자리에 적어, 이어지는 size 등이 앞 글꼴로 가지 않게 한다 */
static TextFont *add_font(TextFile *f, TextFont *spare, wchar_t *value) {
    wchar_t *name = wcschr(value, L'|');
    if (name) { *name++ = 0; while (*name == L' ') name++; trim(name); }
    trim(value);
    TextFont *t = *value && f->font_count < FONTS ? f->fonts + f->font_count++ : spare;
    copy(t->file, value, 64); copy(t->name, name && *name ? name : value, 32); t->size = t->width = 100; t->shift = 0;
    return t;
}

/* 돌려주는 것은 이다음의 size, width, shift가 들어갈 글꼴 */
static TextFont *header(TextFile *f, TextFont *font, TextFont *spare, wchar_t *line) {
    wchar_t *value = wcschr(line, L':');
    if (!value) return font;
    *value++ = 0;
    while (*value == L' ') value++;
    line++;
    while (*line == L' ') line++;
    if (!wcscmp(line, L"language")) WideCharToMultiByte(CP_ACP, 0, value, -1, f->code, sizeof f->code - 1, NULL, NULL);
    else if (!wcscmp(line, L"name")) copy(f->name, value, 64);
    else if (!wcscmp(line, L"version")) copy(f->version, value, 32);
    else if (!wcscmp(line, L"font")) return add_font(f, spare, value);
    else if (!wcscmp(line, L"size")) font->size = number(value, 50, 200, 100);
    else if (!wcscmp(line, L"width")) font->width = number(value, 50, 200, 100);
    else if (!wcscmp(line, L"shift")) font->shift = number(value, -20, 20, 0);
    else for (int i = 0; i < LABELS; i++) if (!wcscmp(line, LABEL_KEYS[i])) copy(f->labels[i], value, 96);
    return font;
}

static void error(TextFile *f, int line, const char *reason) {
    if (f->error_count < 100) f->errors[f->error_count] = (TextError){line, reason};
    f->error_count++;
}

static char *game_bytes(wchar_t *s) {
    unescape(s);
    size_t cap = wcslen(s) * 2 + 1;
    char *b = malloc(cap);
    if (b && codes_from_wide(s, b, (int)cap) < 0) { free(b); b = NULL; }
    return b;
}

/* *s 뒤의 첫 서식(%s, %02d …)으로 옮기고 길이를 돌려준다. 없으면 0 */
static size_t next_format(const char **s) {
    if (!(*s = strchr(*s, '%'))) return 0;
    size_t n = 1 + strspn(*s + 1, "-+ #.*0123456789hlLqjzt");
    return (*s)[n] ? n + 1 : n;
}
/* 서식이 원문과 순서까지 같은지. 다르면 게임이 숫자를 글의 주소로 읽어 꺼질 수 있다 */
static int same_formats(const char *a, const char *b) {
    for (;;) {
        size_t n = next_format(&a), m = next_format(&b);
        if (!n && !m) return 1;
        if (n != m || memcmp(a, b, n)) return 0;
        a += n; b += m;
    }
}

static void row(TextFile *f, int number, wchar_t *line) {
    wchar_t *text = wcschr(line, L'\t');
    if (!text) { error(f, number, "no tab"); return; }
    if (text == line) { error(f, number, "empty japanese"); return; }
    *text++ = 0;
    if (!*text) return;                                       /* 아직 번역하지 않은 줄 */
    TextRow r = {game_bytes(line), game_bytes(text)};
    const char *wrong = !r.ja || !r.text ? "unknown character" : !same_formats(r.ja, r.text) ? "%s or %d differs from the japanese" : NULL;
    if (wrong) { free(r.ja); free(r.text); error(f, number, wrong); return; }
    if (f->count % 1024 == 0) {
        TextRow *more = realloc(f->rows, (f->count + 1024) * sizeof *more);
        if (!more) return;
        f->rows = more;
    }
    f->rows[f->count++] = r;
}

TextFile *textfile_parse(const void *bytes, size_t size) {
    wchar_t *all = to_wide(bytes, size);
    TextFile *f = calloc(1, sizeof *f);
    if (!all || !f) { free(all); free(f); return NULL; }
    TextFont spare, *font = &spare;
    int n = 1, head = 1;
    for (wchar_t *line = all, *next; line; line = next, n++) {
        if ((next = wcschr(line, L'\n'))) *next++ = 0;
        size_t len = wcslen(line);
        if (len && line[len - 1] == L'\r') line[len - 1] = 0;
        if (!*line) continue;
        if (head && *line == L'#') { font = header(f, font, &spare, line); continue; }
        if (head && !*f->code) break;                          /* 머리말이 없으면 번역 파일이 아니다 */
        head = 0;
        row(f, n, line);
    }
    free(all);
    if (!*f->code) { free(f); return NULL; }
    if (!*f->name) MultiByteToWideChar(CP_ACP, 0, f->code, -1, f->name, 64);
    return f;
}
