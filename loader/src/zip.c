#include "zip.h"
#include <stdlib.h>
#include <string.h>

/* ---- deflate 풀기 (RFC 1951) ---- */
typedef struct { const unsigned char *in, *end; unsigned held; int have, bad; } Bits;       /* bad: 모자라거나 없는 부호를 만났다 */
typedef struct { unsigned short count[16], symbol[288]; } Codes;                            /* 길이마다 부호의 수, 부호 차례로 늘어놓은 뜻 */

static unsigned take(Bits *b, int n) {
    while (b->have < n) {
        if (b->in == b->end) { b->bad = 1; return 0; }
        b->held |= (unsigned)*b->in++ << b->have; b->have += 8;
    }
    unsigned v = b->held & ((1u << n) - 1);
    b->held >>= n; b->have -= n;
    return v;
}

static int make_codes(Codes *c, const unsigned char *length, int n) {
    unsigned short at[16] = {0}; int room = 1;
    memset(c, 0, sizeof *c);
    for (int i = 0; i < n; i++) c->count[length[i]]++;
    c->count[0] = 0;
    for (int k = 1; k < 16; k++) if ((room = room * 2 - c->count[k]) < 0) return 0;         /* 부호가 겹친다 */
    for (int k = 1; k < 15; k++) at[k + 1] = at[k] + c->count[k];
    for (int i = 0; i < n; i++) if (length[i]) c->symbol[at[length[i]]++] = (unsigned short)i;
    return 1;
}

static int symbol(Bits *b, const Codes *c) {
    int code = 0, first = 0, index = 0;
    for (int k = 1; k < 16 && !b->bad; k++) {
        code |= (int)take(b, 1);
        if (code - c->count[k] < first) return c->symbol[index + code - first];
        index += c->count[k]; first = (first + c->count[k]) << 1; code <<= 1;
    }
    b->bad = 1; return 0;
}

static int read_codes(Bits *b, Codes *text, Codes *far) {
    static const unsigned char order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    unsigned char length[320] = {0}, small[19] = {0}; Codes c;
    int n = (int)take(b, 5) + 257, m = (int)take(b, 5) + 1, k = (int)take(b, 4) + 4;
    if (n > 286 || m > 30) return 0;
    for (int i = 0; i < k; i++) small[order[i]] = (unsigned char)take(b, 3);
    if (!make_codes(&c, small, 19)) return 0;
    for (int i = 0; i < n + m;) {
        int value = symbol(b, &c), times = 1;
        if (value == 16) { if (!i) return 0; value = length[i - 1]; times = 3 + (int)take(b, 2); }
        else if (value == 17) { value = 0; times = 3 + (int)take(b, 3); }
        else if (value == 18) { value = 0; times = 11 + (int)take(b, 7); }
        if (b->bad || i + times > n + m) return 0;
        while (times--) length[i++] = (unsigned char)value;
    }
    return length[256] && make_codes(text, length, n) && make_codes(far, length + n, m);
}

static void fixed_codes(Codes *text, Codes *far) {
    unsigned char length[288];
    for (int i = 0; i < 288; i++) length[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    make_codes(text, length, 288);
    memset(length, 5, 30); make_codes(far, length, 30);
}

int inflate_raw(const unsigned char *in, size_t in_size, unsigned char *out, size_t out_size) {
    static const unsigned short length_from[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const unsigned char length_more[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const unsigned short back_from[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const unsigned char back_more[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    Bits b = {in, in + in_size, 0, 0, 0}; Codes text, far; size_t at = 0; int last;
    do {
        last = (int)take(&b, 1); unsigned kind = take(&b, 2);
        if (b.bad || kind == 3) return 0;
        if (!kind) {                                                                        /* 압축하지 않은 묶음: 길이, 뒤집은 길이, 내용 */
            b.held = 0; b.have = 0;
            unsigned n = take(&b, 16), other = take(&b, 16);
            if (b.bad || (n ^ other) != 0xFFFF || n > (size_t)(b.end - b.in) || n > out_size - at) return 0;
            memcpy(out + at, b.in, n); b.in += n; at += n;
            continue;
        }
        if (kind == 1) fixed_codes(&text, &far); else if (!read_codes(&b, &text, &far)) return 0;
        for (int s; (s = symbol(&b, &text)) != 256;) {
            if (b.bad || at == out_size) return 0;
            if (s < 256) { out[at++] = (unsigned char)s; continue; }
            if ((s -= 257) >= 29) return 0;
            size_t n = length_from[s] + take(&b, length_more[s]); int d = symbol(&b, &far);
            if (b.bad || d >= 30) return 0;
            size_t back = back_from[d] + take(&b, back_more[d]);
            if (b.bad || back > at || n > out_size - at) return 0;
            for (; n--; at++) out[at] = out[at - back];
        }
    } while (!last);
    return at == out_size;
}

/* ---- zip ---- */
#define TOTAL (64u << 20)                                                                   /* 풀었을 때 모두 합쳐 이보다 크면 읽지 않는다 */
static unsigned u16(const unsigned char *p) { return p[0] | p[1] << 8; }
static unsigned u32(const unsigned char *p) { return u16(p) | u16(p + 2) << 16; }

int zip_list(const unsigned char *zip, size_t size, ZipEntry *out, int cap) {
    size_t end = size, left = TOTAL;
    if (size < 22) return -1;
    for (end = size - 22; u32(zip + end) != 0x06054b50 || end + 22 + u16(zip + end + 20) != size; end--)
        if (!end || size - end > 22 + 0xFFFF) return -1;
    int count = (int)u16(zip + end + 10);
    size_t length = u32(zip + end + 12), at = u32(zip + end + 16), list = at;
    if (u32(zip + end + 4) || u16(zip + end + 8) != (unsigned)count || count > cap || at > end || length != end - at) return -1;
    for (int i = 0; i < count; i++) {
        const unsigned char *p = zip + at; ZipEntry *e = out + i;
        if (end - at < 46 || u32(p) != 0x02014b50) return -1;
        unsigned method = u16(p + 10), name = u16(p + 28), more = name + u16(p + 30) + u16(p + 32); size_t head = u32(p + 42);
        e->crc = u32(p + 16); e->packed_size = u32(p + 20); e->size = u32(p + 24); e->deflated = method == 8;
        if (u16(p + 8) & 1 || (method && method != 8) || !name || name >= sizeof e->name || end - at - 46 < more) return -1;
        memcpy(e->name, p + 46, name); e->name[name] = 0;
        if (strlen(e->name) != name || e->size > left || (!method && e->size != e->packed_size)) return -1;
        if (list < 30 || head > list - 30 || u32(zip + head) != 0x04034b50) return -1;
        head += 30 + u16(zip + head + 26) + u16(zip + head + 28);
        if (head > list || e->packed_size > list - head) return -1;
        e->packed = zip + head; left -= e->size; at += 46 + more;
    }
    return at == end ? count : -1;
}

static unsigned crc32(const unsigned char *p, size_t n) {
    unsigned crc = ~0u;
    while (n--) { crc ^= *p++; for (int k = 0; k < 8; k++) crc = crc >> 1 ^ (0xEDB88320 & (0u - (crc & 1))); }
    return ~crc;
}

unsigned char *zip_unpack(const ZipEntry *e) {
    unsigned char *out = malloc(e->size + 1); int ok = out != NULL;
    if (ok && e->deflated) ok = inflate_raw(e->packed, e->packed_size, out, e->size);
    else if (ok) memcpy(out, e->packed, e->size);
    if (ok && crc32(out, e->size) == e->crc) { out[e->size] = 0; return out; }
    free(out); return NULL;
}
