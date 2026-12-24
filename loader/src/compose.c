#include "compose.h"
#include "codes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/* ---- 조사 ---- */
typedef enum { UNKNOWN, OPEN, CLOSED, RIEUL } Sound;                  /* 앞말의 끝소리: 모름, 받침 없음, 받침 있음, ㄹ 받침 */

static const struct { const wchar_t *mark, *closed, *open; } PARTICLES[] = {
    {L"은(는)", L"은", L"는"}, {L"이(가)", L"이", L"가"}, {L"을(를)", L"을", L"를"}, {L"과(와)", L"과", L"와"}, {L"와(과)", L"과", L"와"},
    {L"아(야)", L"아", L"야"}, {L"(으)로", L"으로", L"로"}, {L"(이)었", L"이었", L"였"}, {L"(이)", L"이", L""},
};
enum { RO = 6, COUNT = sizeof PARTICLES / sizeof *PARTICLES };         /* RO: "(으)로"만 ㄹ 받침 뒤에서 받침이 없을 때와 같다 */
static struct { char mark[12], closed[8], open[8]; size_t length; } marks[COUNT];      /* 게임 글자로 바꾼 것 */

static void prepare(void) {
    if (marks[COUNT - 1].length) return;
    for (int i = 0; i < COUNT; i++) {
        codes_from_wide(PARTICLES[i].closed, marks[i].closed, sizeof marks[i].closed);
        codes_from_wide(PARTICLES[i].open, marks[i].open, sizeof marks[i].open);
        marks[i].length = codes_from_wide(PARTICLES[i].mark, marks[i].mark, sizeof marks[i].mark);
    }
}

static wchar_t plain(wchar_t ch) { return ch >= 0xFF01 && ch <= 0xFF5E ? ch - 0xFEE0 : ch; }      /* 전각 영문과 숫자 → 반각 */

static Sound sound_of(const char *text, size_t length) {
    static const Sound DIGIT[] = {CLOSED, RIEUL, OPEN, CLOSED, OPEN, OPEN, CLOSED, RIEUL, RIEUL, OPEN};
    wchar_t w[512]; int n;
    while (length > 1000) { size_t one = codes_fit(text, 2); text += one; length -= one; }
    n = codes_to_wide(text, (int)length, w, 512);
    while (n && wcschr(L" 　)]}>」』】〉》）］｝＞”’\"'!?！？…・.。,、~～★☆♪", w[n - 1])) n--;      /* 소리가 없는 글자는 건너뛴다 */
    if (!n) return UNKNOWN;
    wchar_t ch = plain(w[n - 1]);
    if (ch >= 0xAC00 && ch <= 0xD7A3) return (ch - 0xAC00) % 28 == 8 ? RIEUL : (ch - 0xAC00) % 28 ? CLOSED : OPEN;
    if (ch >= '0' && ch <= '9') return DIGIT[ch - '0'];
    if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')) {
        if (ch == 'G' && n >= 3 && plain(w[n - 2]) == 'I' && plain(w[n - 3]) == 'B') return CLOSED;       /* 빅 */
        ch &= ~32;
        return ch == 'L' || ch == 'R' ? RIEUL : ch == 'M' || ch == 'N' ? CLOSED : OPEN;
    }
    if (ch == L'ん' || ch == L'ン' || ch == L'ﾝ') return CLOSED;
    if ((ch >= 0x3041 && ch <= 0x30FC) || (ch >= 0xFF66 && ch <= 0xFF9F)) return OPEN;
    return UNKNOWN;
}

/* ---- 조합 ---- */
typedef struct { char *text; size_t size, used, name, length; int cut; } Line;       /* name, length: 끼워 넣은 이름 가운데 가장 긴 것 */

static void put(Line *l, const char *s, size_t n) {
    if (l->cut) return;
    if (l->used + n >= l->size) { n = codes_fit(s, l->size - 1 - l->used); l->cut = 1; }
    memcpy(l->text + l->used, s, n); l->used += n; l->text[l->used] = 0;
}

/* 서식 하나(%5d 등)를 넣고 그 끝을 돌려준다 */
static const char *put_value(Line *l, const char *p, va_list *args, ShownFn shown) {
    char spec[40], number[400]; size_t n = 1 + strspn(p + 1, "-+ #.*0123456789hlLqjztwI"); int stars[2] = {0}, count = 0;
    char kind = p[n];
    if (!kind || n > sizeof spec - 2) return p + strlen(p);
    memcpy(spec, p, n + 1); spec[n + 1] = 0; p += n + 1;
    if (kind == '%') { put(l, "%", 1); return p; }
    for (const char *s = spec; *s; s++) if (*s == '*' && count < 2) stars[count++] = va_arg(*args, int);
    int wide = strstr(spec, "ll") || strstr(spec, "I64") || strchr(spec, 'j');
#define PRINT(to, room, value) (count == 2 ? snprintf(to, room, spec, stars[0], stars[1], value) : count ? snprintf(to, room, spec, stars[0], value) : snprintf(to, room, spec, value))
    if (kind == 's') {
        const char *value = va_arg(*args, const char *);
        if (!value) value = "(null)";
        if (shown) value = shown(value);
        if (n == 1) {
            size_t at = l->used; put(l, value, strlen(value));
            if (l->used - at > l->length) { l->name = at; l->length = l->used - at; }
            return p;
        }
        int need = PRINT(NULL, 0, value); char *padded = need < 0 ? NULL : malloc(need + 1);
        if (padded) { PRINT(padded, need + 1, value); put(l, padded, need); free(padded); }
        return p;
    }
    if (strchr("eEfFgGaA", kind)) PRINT(number, sizeof number, va_arg(*args, double));
    else if (strchr("diouxXcp", kind)) { if (wide) PRINT(number, sizeof number, va_arg(*args, long long)); else PRINT(number, sizeof number, va_arg(*args, int)); }
    else return p;                                                        /* 게임이 쓰지 않는 서식 */
#undef PRINT
    put(l, number, strlen(number));
    return p;
}

/* 칸을 넘으면 가장 긴 이름을 줄인다. 문장의 끝이 잘리면 무슨 일이 일어났는지 알 수 없다 */
static void shorten_name(Line *l, size_t room) {
    size_t drop = l->used - room + 2, keep; char *name = l->text + l->name, *rest = name + l->length;      /* 2: 줄임표 */
    if (l->length < drop + 2) return;
    keep = codes_fit(name, l->length - drop);
    while (keep && name[keep - 1] == ' ') keep--;
    memcpy(name + keep, "\x81\x63", 2); memmove(name + keep + 2, rest, l->text + l->used + 1 - rest);
    l->used -= l->length - keep - 2;
}

int compose_format(char *dst, size_t size, const char *format, va_list args, ShownFn shown, int *cut) {
    char local[2048], *room = size <= sizeof local ? local : malloc(size);      /* dst가 넣을 말이기도 할 수 있어 따로 만든다 */
    Line l = {room, size < sizeof local ? sizeof local : size, 0, 0, 0, 0}; va_list rest; va_copy(rest, args);
    *cut = 0;
    if (!size || !room) { va_end(rest); return 0; }
    prepare(); *room = 0;
    for (const char *p = format; *p;) {
        if (*p == '%') { p = put_value(&l, p, &rest, shown); continue; }
        int m = 0; Sound sound;
        while (m < COUNT && strncmp(p, marks[m].mark, marks[m].length)) m++;
        if (m < COUNT && (sound = sound_of(room, l.used)) != UNKNOWN) {
            const char *s = sound == OPEN || (sound == RIEUL && m == RO) ? marks[m].open : marks[m].closed;
            put(&l, s, strlen(s)); p += marks[m].length;
            continue;
        }
        size_t one = codes_fit(p, 1) ? 1 : 2;                             /* 한 바이트로 끊기지 않으면 2바이트 글자다 */
        if (!p[one - 1]) break;
        put(&l, p, one); p += one;
    }
    va_end(rest);
    *cut = l.cut || l.used >= size;
    if (l.used >= size) shorten_name(&l, size - 1);
    if (l.used >= size) l.used = codes_fit(room, size - 1);
    memcpy(dst, room, l.used); dst[l.used] = 0;
    if (room != local) free(room);
    return (int)l.used;
}
