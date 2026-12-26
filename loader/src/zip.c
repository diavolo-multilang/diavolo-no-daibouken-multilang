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
            if (n) memcpy(out + at, b.in, n);
            b.in += n; at += n;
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

ZipStatus zip_scan(const unsigned char *zip, size_t size, ZipItem *out, int cap, int *out_count, size_t max_total) {
    size_t end = size, left = max_total;
    if (out_count) *out_count = 0;
    if (!zip || size < 22 || cap < 0) return ZIP_BAD;
    for (end = size - 22; u32(zip + end) != 0x06054b50 || end + 22 + u16(zip + end + 20) != size; end--)
        if (!end || size - end > 22 + 0xFFFF) return ZIP_BAD;
    unsigned ucount = u16(zip + end + 10);
    size_t length = u32(zip + end + 12), at = u32(zip + end + 16), list = at;
    if (u32(zip + end + 4) || u16(zip + end + 8) != ucount || ucount == 0xFFFFu || length == 0xFFFFFFFFu || at == 0xFFFFFFFFu) return ZIP_BAD;
    if (at > end || length != end - at) return ZIP_BAD;
    if ((int)ucount > cap) return ZIP_TOO_BIG;
    for (unsigned i = 0; i < ucount; i++) {
        const unsigned char *p = zip + at;
        if (end - at < 46 || u32(p) != 0x02014b50) return ZIP_BAD;
        unsigned flags = u16(p + 8), method = u16(p + 10);
        size_t name_len = u16(p + 28), more = name_len + u16(p + 30) + u16(p + 32);
        unsigned crc = u32(p + 16), packed_size = u32(p + 20), unpacked_size = u32(p + 24), lhead = u32(p + 42);
        if (!name_len || end - at - 46 < more || memchr(p + 46, 0, name_len)) return ZIP_BAD;
        if ((flags & 1) || (flags & 0x40) || method == 99) return ZIP_ENCRYPTED;
        if (method && method != 8) return ZIP_UNSUPPORTED;
        if (packed_size == 0xFFFFFFFFu || unpacked_size == 0xFFFFFFFFu || lhead == 0xFFFFFFFFu) return ZIP_BAD;
        if (!method && unpacked_size != packed_size) return ZIP_BAD;
        if (unpacked_size > left) return ZIP_TOO_BIG;
        if (list < 30 || lhead > list - 30 || u32(zip + lhead) != 0x04034b50) return ZIP_BAD;
        unsigned lflags = u16(zip + lhead + 6), lmethod = u16(zip + lhead + 8);
        if ((lflags & 1) || (lflags & 0x40) || lmethod == 99) return ZIP_ENCRYPTED;
        if (lmethod != method) return ZIP_BAD;
        if (!(flags & 8) && !(lflags & 8))
            if (u32(zip + lhead + 14) != crc || u32(zip + lhead + 18) != packed_size || u32(zip + lhead + 22) != unpacked_size) return ZIP_BAD;
        size_t lmore = u16(zip + lhead + 26) + u16(zip + lhead + 28);
        if (lmore > list - lhead - 30) return ZIP_BAD;
        size_t data = lhead + 30 + lmore;
        if (packed_size > list - data) return ZIP_BAD;
        if (out) out[i] = (ZipItem){(const char *)(p + 46), name_len, zip + data, packed_size, unpacked_size, crc, (unsigned short)flags, (unsigned short)method};
        left -= unpacked_size; at += 46 + more;
    }
    if (at != end) return ZIP_BAD;
    if (out_count) *out_count = (int)ucount;
    return ZIP_OK;
}

int zip_list(const unsigned char *zip, size_t size, ZipEntry *out, int cap) {
    int count = 0;
    if (cap < 0) return -1;
    ZipItem *items = cap ? malloc((size_t)cap * sizeof *items) : NULL;
    if (cap && !items) return -1;
    if (zip_scan(zip, size, items, cap, &count, TOTAL) != ZIP_OK) { free(items); return -1; }
    for (int i = 0; i < count; i++) {
        if (items[i].name_len >= sizeof out[i].name) { free(items); return -1; }
        memcpy(out[i].name, items[i].name, items[i].name_len); out[i].name[items[i].name_len] = 0;
        out[i].packed = items[i].packed; out[i].packed_size = items[i].packed_size;
        out[i].size = items[i].size; out[i].crc = items[i].crc; out[i].deflated = items[i].method == 8;
    }
    free(items);
    return count;
}

static unsigned crc32(const unsigned char *p, size_t n) {
    static const unsigned t[16] = {
        0x00000000u, 0x1db71064u, 0x3b6e20c8u, 0x26d930acu, 0x76dc4190u, 0x6b6b51f4u, 0x4db26158u, 0x5005713cu,
        0xedb88320u, 0xf00f9344u, 0xd6d6a3e8u, 0xcb61b38cu, 0x9b64c2b0u, 0x86d3d2d4u, 0xa00ae278u, 0xbdbdf21cu};
    unsigned crc = ~0u;
    while (n--) { crc ^= *p++; crc = (crc >> 4) ^ t[crc & 15]; crc = (crc >> 4) ^ t[crc & 15]; }
    return ~crc;
}

int zip_extract(const ZipItem *e, unsigned char *out) {
    int ok = 0;
    if (e->method == 8) ok = inflate_raw(e->packed, e->packed_size, out, e->size);
    else if (!e->method && e->packed_size == e->size) { if (e->size) memcpy(out, e->packed, e->size); ok = 1; }
    return ok && crc32(out, e->size) == e->crc;
}

unsigned char *zip_unpack_item(const ZipItem *e) {
    unsigned char *out = malloc(e->size + 1);
    if (out && zip_extract(e, out)) { out[e->size] = 0; return out; }
    free(out); return NULL;
}

unsigned char *zip_unpack(const ZipEntry *e) {
    ZipItem item = {NULL, 0, e->packed, e->packed_size, e->size, e->crc, 0, (unsigned short)(e->deflated ? 8 : 0)};
    return zip_unpack_item(&item);
}
