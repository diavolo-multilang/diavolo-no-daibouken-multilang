#include "codes.h"
#include <windows.h>
#include "codes_table.inc"

#define COUNT(a) (int)(sizeof(a) / sizeof((a)[0]))

static int is_lead(unsigned char c) { return (c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC); }

int codes_encode_char(wchar_t ch, unsigned char out[2]) {
    unsigned code = ch >= 0xAC00 && ch <= 0xD7A3 ? CODE_OF_HANGUL[ch - 0xAC00] : 0;
    if (!code) return 0;
    out[0] = (unsigned char)(code >> 8);
    out[1] = (unsigned char)code;
    return 1;
}

wchar_t codes_decode_pair(unsigned char lead, unsigned char trail) {
    unsigned code = lead << 8 | trail;
    return code >= CODE_FIRST && code <= CODE_LAST ? HANGUL_OF_CODE[code - CODE_FIRST] : 0;
}

wchar_t codes_hangul_from_wide(wchar_t ch) {
    if (ch >= 0xE000 && ch < 0xE000 + COUNT(HANGUL_OF_USER_AREA)) return HANGUL_OF_USER_AREA[ch - 0xE000];
    if (ch < HANGUL_OF_KANJI[0][0]) return 0;
    int lo = 0, hi = COUNT(HANGUL_OF_KANJI) - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (HANGUL_OF_KANJI[mid][0] == ch) return HANGUL_OF_KANJI[mid][1];
        if (HANGUL_OF_KANJI[mid][0] < ch) lo = mid + 1; else hi = mid - 1;
    }
    return 0;
}

/* 글자 하나를 바이트로. 쓸 수 없으면 0 */
static int encode_one(wchar_t ch, unsigned char out[2]) {
    if (codes_encode_char(ch, out)) return 2;
    if (codes_hangul_from_wide(ch) || (ch >= 0xE000 && ch <= 0xF8FF)) return 0;   /* 한글 코드로 빌려 쓴 자리 */
    BOOL lost = FALSE;
    int n = WideCharToMultiByte(932, WC_NO_BEST_FIT_CHARS, &ch, 1, (char *)out, 2, NULL, &lost);
    return lost ? 0 : n;
}

int codes_from_wide(const wchar_t *src, char *dst, int cap) {
    int n = 0;
    for (; *src; src++) {
        wchar_t ch = *src;
        unsigned char b[2];
        for (int i = 0; i < COUNT(SIMILAR); i++) if (SIMILAR[i][0] == ch) { ch = SIMILAR[i][1]; break; }
        int k = encode_one(ch, b);
        if (!k) return -1;
        if (n + k >= cap) return -2;
        dst[n++] = (char)b[0];
        if (k == 2) dst[n++] = (char)b[1];
    }
    if (n >= cap) return -2;
    dst[n] = 0;
    return n;
}

int codes_to_wide(const char *src, int len, wchar_t *dst, int cap) {
    const unsigned char *s = (const unsigned char *)src;
    int n = 0;
    if (len < 0) len = lstrlenA(src);
    for (int i = 0; i < len && n + 1 < cap;) {
        int k = is_lead(s[i]) && i + 1 < len ? 2 : 1;
        wchar_t ch = k == 2 ? codes_decode_pair(s[i], s[i + 1]) : 0;
        if (!ch && !MultiByteToWideChar(932, 0, src + i, k, &ch, 1)) ch = L'?';
        dst[n++] = ch;
        i += k;
    }
    dst[n] = 0;
    return n;
}

int codes_narrow(const char *src, char *dst, size_t size) {
    char out[64]; int n = 0, letters = 0;
    for (; *src; src += 2) {
        wchar_t ch;
        if ((src[0] != '\x81' && src[0] != '\x82') || !src[1] || n + 3 > (int)sizeof out || !MultiByteToWideChar(932, 0, src, 2, &ch, 1)) return 0;
        if (ch != L'　' && (ch < L'！' || ch > L'～')) return 0;
        if (ch == L'％' || ch == L'＼') { out[n++] = src[0]; out[n++] = src[1]; continue; }      /* 반각 %는 게임이 서식으로 읽고, 반각 \는 원화 기호로 보인다 */
        out[n] = ch == L'　' ? ' ' : (char)(ch - L'！' + '!');
        letters += IsCharAlphaNumericA(out[n++]);
    }
    if (!letters || (size_t)n >= size) return 0;
    memcpy(dst, out, n); dst[n] = 0;
    return n;
}

size_t codes_fit(const char *src, size_t max) {
    size_t n = 0;
    while (src[n]) {
        size_t k = is_lead((unsigned char)src[n]) ? 2 : 1;
        if (n + k > max || (k == 2 && !src[n + 1])) break;
        n += k;
    }
    return n;
}
