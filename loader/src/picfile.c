#include "picfile.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

enum { KEEP, PAINT, COPY };
typedef struct { const unsigned char *at, *end; } Reader;

static unsigned u16(const unsigned char *p) { return p[0] | p[1] << 8; }
static unsigned u32(const unsigned char *p) { return u16(p) | u16(p + 2) << 16; }
static const unsigned char *take(Reader *r, unsigned n) {
    if ((size_t)(r->end - r->at) < n) return NULL;
    r->at += n; return r->at - n;
}

/* 한 묶음. 읽을 수 없거나 네모를 벗어나면 0 */
static int next_run(const Pic *p, Reader *r, unsigned done, unsigned *n, unsigned *kind, unsigned *a, unsigned *b) {
    const unsigned char *head = take(r, 2), *more;
    if (!head) return 0;
    *n = u16(head) & 0x3FFF; *kind = u16(head) >> 14;
    if (!*n || done + *n > (unsigned)(p->w * p->h)) return 0;
    if (*kind == PAINT) { if (!(more = take(r, 1))) return 0; *a = *more; return *a < (unsigned)p->colours; }
    if (*kind == COPY) {
        if (!(more = take(r, 4))) return 0;
        *a = u16(more); *b = u16(more + 2);
        return *a + *n <= (unsigned)p->w && *b < (unsigned)p->h && done % p->w + *n <= (unsigned)p->w;
    }
    return *kind == KEEP;
}

static int read_square(Pic *p, Reader *r) {
    const unsigned char *head = take(r, 12), *more; unsigned done = 0, n, kind, a, b;
    if (!head) return 0;
    p->sheet_w = u16(head); p->sheet_h = u16(head + 2); p->w = u16(head + 4); p->h = u16(head + 6);
    p->places = head[8]; p->sums = head[9]; p->colours = head[10]; p->effect = head[11];
    if (p->effect > 1 || !p->w || !p->h || p->w > 4096 || p->h > 4096 || !(p->at = (const PicPlace *)take(r, p->places * 4)) || !(p->sum = take(r, p->sums * 4)) || !(p->colour = take(r, p->colours * 4))) return 0;
    for (int i = 0; i < p->places; i++) if (p->at[i].x + p->w > p->sheet_w || p->at[i].y + p->h > p->sheet_h) return 0;
    if (!(more = take(r, 4)) || !(p->runs = take(r, p->size = u32(more)))) return 0;
    Reader runs = {p->runs, p->runs + p->size};
    while (runs.at < runs.end) { if (!next_run(p, &runs, done, &n, &kind, &a, &b)) return 0; done += n; }
    return done == (unsigned)(p->w * p->h);
}

PicFile *picfile_parse(const void *bytes, size_t size) {
    if (!bytes || size < 8 || memcmp(bytes, "DPIC\1\0", 6)) return NULL;
    unsigned char *copy = malloc(size); if (!copy) return NULL;
    memcpy(copy, bytes, size);
    Reader r = {copy + 8, copy + size}; int count = u16(copy + 6);
    PicFile *f = calloc(1, sizeof *f + count * sizeof(Pic));
    if (f) while (f->count < count && read_square(f->pics + f->count, &r)) f->count++;
    if (f && f->count == count && r.at == r.end) return f;
    free(f); free(copy); return NULL;
}

unsigned picfile_sum(const unsigned char *pixels, int pitch, int w, int h, const unsigned char *palette) {
    static unsigned table[256]; unsigned crc = ~0u;
    if (!table[1]) for (unsigned i = 0; i < 256; i++) { unsigned v = i; for (int k = 0; k < 8; k++) v = v >> 1 ^ (v & 1 ? 0xEDB88320 : 0); table[i] = v; }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const unsigned char *c = palette + 4 * pixels[y * pitch + x];
        for (int k = 2; k >= 0; k--) crc = crc >> 8 ^ table[(crc ^ c[k]) & 255];
    }
    return ~crc;
}

int picfile_knows(const Pic *p, unsigned sum) {
    for (int i = 0; i < p->sums; i++) if (u32(p->sum + 4 * i) == sum) return 1;
    return 0;
}

/* 색표에서 가장 가까운 색. 게임은 검정을 투명하게 그리므로, 다른 색을 검정으로 바꾸지 않는다 */
static unsigned char closest(const unsigned char *rgb, const unsigned char *palette) {
    int best = INT_MAX, found = 0, clear = !rgb[0] && !rgb[1] && !rgb[2];
    for (int i = 0; i < 256; i++) {
        const unsigned char *c = palette + 4 * i; int r = c[2] - rgb[0], g = c[1] - rgb[1], b = c[0] - rgb[2], d = r * r + g * g + b * b;
        if (d < best && (clear || c[0] || c[1] || c[2])) { best = d; found = i; }
    }
    return (unsigned char)found;
}

static int exact(const unsigned char *rgb, const unsigned char *palette) {
    for (int i = 0; i < 256; i++) if (palette[4 * i] == rgb[2] && palette[4 * i + 1] == rgb[1] && palette[4 * i + 2] == rgb[0]) return i;
    return -1;
}
void picfile_colours(const Pic *p, const unsigned char *from, int pitch, unsigned char *palette) {
    char used[256] = {0}; int at[256], free = 255;
    for (int y = 0; y < p->h; y++) for (int x = 0; x < p->w; x++) used[from[y * pitch + x]] = 1;
    for (int i = 0; i < p->colours; i++) if ((at[i] = exact(p->colour + 4 * i, palette)) >= 0) used[at[i]] = 1;
    for (int i = 0; i < p->colours; i++) {
        const unsigned char *c = p->colour + 4 * i;
        if (at[i] >= 0) continue;
        while (free >= 0 && used[free]) free--;
        if (free < 0) return;
        palette[4 * free] = c[2]; palette[4 * free + 1] = c[1]; palette[4 * free + 2] = c[0]; used[free] = 1;
    }
}

void picfile_draw(const Pic *p, const unsigned char *from, int pitch, const unsigned char *palette, unsigned char *to) {
    unsigned char colours[256]; unsigned done = 0, n, kind, a, b; Reader r = {p->runs, p->runs + p->size};
    for (int i = 0; i < p->colours; i++) colours[i] = closest(p->colour + 4 * i, palette);
    for (; r.at < r.end && next_run(p, &r, done, &n, &kind, &a, &b); done += n)
        for (unsigned i = done; i < done + n; i++)
            to[i] = kind == PAINT ? colours[a] : kind == COPY ? from[b * pitch + a + i - done] : from[i / p->w * pitch + i % p->w];
}
