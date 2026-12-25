/* 두 글 모두 '\n'으로 끝나는 줄만 읽는다. 인터넷에서 받는 것이므로 서명을 확인하기 전에는 아무것도 믿지 않는다 */
#include "news.h"
#include "crypt.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef struct { const char *at; size_t size; } Line;

static int next_line(const char **at, const char *end, Line *line) {
    const char *nl = memchr(*at, '\n', end - *at);
    if (!nl) return 0;
    line->at = *at; line->size = nl - *at; *at = nl + 1;
    return 1;
}
static int after(Line line, const char *head, Line *value) {       /* 줄이 head로 시작하면 그 뒤를 value에 */
    size_t n = strlen(head);
    if (line.size < n || memcmp(line.at, head, n)) return 0;
    value->at = line.at + n; value->size = line.size - n;
    return 1;
}
static int is_digit(char c) { return c >= '0' && c <= '9'; }
static int plain(char c) { return is_digit(c) || ((c | 32) >= 'a' && (c | 32) <= 'z') || c == '_' || c == '.' || c == '-'; }

static int read_version(Line v, wchar_t out[24]) {
    if (!v.size || v.size > 23 || !is_digit(v.at[0]) || !is_digit(v.at[v.size - 1])) return 0;
    for (size_t i = 0; i < v.size; i++) { if (!is_digit(v.at[i]) && v.at[i] != '.') return 0; out[i] = v.at[i]; }
    out[v.size] = 0;
    return 1;
}
static int read_file(Line v, char out[80]) {                      /* 받는 주소에 그대로 들어가므로 글자를 가린다 */
    if (v.size < 5 || v.size > 79 || memcmp(v.at + v.size - 4, ".zip", 4)) return 0;
    for (size_t i = 0; i < v.size; i++) if (!plain(v.at[i])) return 0;
    memcpy(out, v.at, v.size); out[v.size] = 0;
    return 1;
}
static int read_size(Line v, unsigned *out) {
    unsigned n = 0;
    for (size_t i = 0; i < v.size; i++) if (!is_digit(v.at[i]) || (n = n * 10 + v.at[i] - '0') > 32u << 20) return 0;
    *out = n;
    return n != 0;
}

static void add_notes(const char *at, const char *end, const char *language, News *out) {
    char head[16]; Line line, v; wchar_t wide[400];
    if (!language || !language[0] || strlen(language) > sizeof head - 3) return;      /* 잘린 머리말은 다른 줄과 맞는다 */
    snprintf(head, sizeof head, "%s: ", language);
    while (out->note_count < 4 && next_line(&at, end, &line)) {
        if (!after(line, head, &v) || !v.size) continue;
        /* 앞의 320바이트면 79자가 넘는다. 잘려서 깨지는 글자는 79자 뒤에 있다 */
        int n = MultiByteToWideChar(CP_UTF8, 0, v.at, v.size > 320 ? 320 : (int)v.size, wide, 400);
        if (n > 79) n = 79;
        if (n && wide[n - 1] >= 0xD800 && wide[n - 1] <= 0xDBFF) n--;
        memcpy(out->notes[out->note_count], wide, n * sizeof *wide); out->notes[out->note_count++][n] = 0;
    }
}

/* 서명 줄은 마지막에 하나뿐이다. 소문자만 받아, 글자를 바꿔도 같은 서명이 되는 일이 없게 한다. 서명한 부분의 길이를 돌려주고, 아니면 0 */
static size_t signed_part(const char *text, size_t size, const unsigned char key[64]) {
    unsigned char sign[64];
    if (size <= 6 + 128 + 1) return 0;
    size_t body = size - (6 + 128 + 1);
    const char *line = text + body;
    if (text[body - 1] != '\n' || memcmp(line, "sign: ", 6) || text[size - 1] != '\n') return 0;
    for (int i = 6; i < 134; i++) if (!is_digit(line[i]) && (line[i] < 'a' || line[i] > 'f')) return 0;
    return hex_read(line + 6, sign, 64) && crypt_signed(text, body, sign, key) ? body : 0;
}

static NewsStatus read_news(const char *text, size_t size, const unsigned char key[64], const char *language, News *out) {
    size_t body = signed_part(text, size, key);
    const char *at = text, *end = text + body; Line line, v; int seen = 0;
    if (!body || !next_line(&at, end, &line) || !after(line, "diavolo-multilang update ", &v) || !v.size) return NEWS_BROKEN;
    for (size_t i = 0; i < v.size; i++) if (!is_digit(v.at[i])) return NEWS_BROKEN;
    if (v.size != 1 || v.at[0] != '1') return NEWS_OTHER_FORMAT;
    const char *fields = at;
    while (next_line(&at, end, &line)) {                          /* 모르는 줄은 건너뛴다. 뒤의 판이 줄을 더해도 읽히게 */
        int field = after(line, "version: ", &v) ? 1 : after(line, "file: ", &v) ? 2 : after(line, "size: ", &v) ? 4 : after(line, "sha256: ", &v) ? 8 : 0;
        if (after(line, "sign: ", &v) || seen & field) return NEWS_BROKEN;
        if (!field) continue;
        seen |= field;
        if (!(field == 1 ? read_version(v, out->version) : field == 2 ? read_file(v, out->file) : field == 4 ? read_size(v, &out->size)
              : v.size == 64 && hex_read(v.at, out->sha256, 32))) return NEWS_BROKEN;
    }
    if (seen != 15) return NEWS_BROKEN;
    add_notes(fields, end, language, out);
    if (!out->note_count) add_notes(fields, end, "en", out);
    return NEWS_OK;
}

NewsStatus news_parse(const char *text, size_t size, const unsigned char key[64], const char *language, News *out) {
    memset(out, 0, sizeof *out);
    NewsStatus status = read_news(text, size, key, language, out);
    if (status != NEWS_OK) memset(out, 0, sizeof *out);
    return status;
}

/* 점과 점 사이의 숫자 하나. 앞의 0을 빼고 자릿수와 글자로 견주므로 길어도 넘치지 않는다 */
static const wchar_t *part(const wchar_t **at, size_t *n) {
    const wchar_t *p = *at; while (*p == L'0') p++;
    const wchar_t *from = p; while (*p >= L'0' && *p <= L'9') p++;
    *n = p - from; *at = *p ? p + 1 : p;
    return from;
}
int version_compare(const wchar_t *a, const wchar_t *b) {
    if (!*a || !*b) return !!*a - !!*b;
    while (*a || *b) {
        size_t n, m; const wchar_t *x = part(&a, &n), *y = part(&b, &m);
        int d = n != m ? (n > m ? 1 : -1) : wcsncmp(x, y, n);
        if (d) return d < 0 ? -1 : 1;
    }
    return 0;
}

static int read_installed(const char *text, size_t size, Installed *out) {
    const char *at = text, *end = text + size; Line line, v;
    if (!next_line(&at, end, &line) || !after(line, "version: ", &v) || !read_version(v, out->version)) return 0;
    while (at < end) {                                            /* <SHA-256 64자>, 빈칸 둘, 이름 */
        if (!next_line(&at, end, &line) || line.size < 67 || line.size > 66 + 79 || memcmp(line.at + 64, "  ", 2) || out->count == 64) return 0;
        if (!hex_read(line.at, out->files[out->count].sha256, 32)) return 0;
        for (size_t i = 66; i < line.size; i++) if (!plain(line.at[i]) && line.at[i] != '/') return 0;
        memcpy(out->files[out->count++].name, line.at + 66, line.size - 66);
    }
    return 1;
}
int installed_parse(const char *text, size_t size, Installed *out) {
    memset(out, 0, sizeof *out);
    if (read_installed(text, size, out)) return 1;
    memset(out, 0, sizeof *out);
    return 0;
}
