#include "glyph.h"
#include "codes.h"
#include "file.h"
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

GlyphFn glyph_original;
static wchar_t family[LF_FACESIZE] = L"맑은 고딕";
static int size_percent = 100, width_percent = 100, shift;
static struct { LONG height, weight; BYTE italic, quality; HFONT font; } cache[32];      /* 게임이 쓰는 글꼴은 몇 가지뿐이다 */
static int cached;

static void forget_fonts(void) {
    while (cached) DeleteObject(cache[--cached].font);
}

/* 글꼴 파일의 name 표에서 이름을 읽는다. 숫자는 큰 자리부터 적혀 있다 */
static unsigned be(const unsigned char *p, int n) { unsigned v = 0; while (n--) v = v << 8 | *p++; return v; }

static int family_name(const unsigned char *b, size_t size, wchar_t out[LF_FACESIZE]) {
    if (size < 32) return 0;
    size_t at = !memcmp(b, "ttcf", 4) ? be(b + 12, 4) : 0, tables = at + 12;
    if (tables + 16 > size) return 0;
    for (unsigned n = be(b + at + 4, 2); n && tables + 16 <= size; n--, tables += 16) {
        if (memcmp(b + tables, "name", 4)) continue;
        size_t name = be(b + tables + 8, 4), length = be(b + tables + 12, 4);
        if (name + length > size || name + length < name || length < 6) return 0;
        size_t text = name + be(b + name + 4, 2);
        for (unsigned i = be(b + name + 2, 2), r = 0; i; i--, r++) {
            const unsigned char *rec = b + name + 6 + 12 * r;
            if (rec + 12 > b + size) return 0;
            unsigned len = be(rec + 8, 2) / 2; const unsigned char *s = b + text + be(rec + 10, 2);
            if (be(rec, 2) != 3 || be(rec + 6, 2) != 1 || !len || len >= LF_FACESIZE || s + len * 2 > b + size) continue;   /* 윈도우용 글꼴 이름 */
            for (unsigned k = 0; k < len; k++) out[k] = (wchar_t)be(s + 2 * k, 2);
            out[len] = 0;
            return 1;
        }
        return 0;
    }
    return 0;
}

int glyph_load_font(const wchar_t *path) {
    wchar_t name[LF_FACESIZE]; size_t size;
    unsigned char *bytes = file_read(path, &size);
    int ok = bytes && family_name(bytes, size, name) && AddFontResourceExW(path, FR_PRIVATE, NULL);
    free(bytes);
    if (!ok) return 0;
    forget_fonts();
    wcscpy(family, name);
    return 1;
}

void glyph_set_metrics(int size, int width, int up) {
    forget_fonts();
    size_percent = size; width_percent = width; shift = up;
}

/* 지금 글꼴과 크기, 굵기가 같은 한글 글꼴 */
static HFONT hangul_font(HDC dc) {
    TEXTMETRICW tm; LOGFONTW lf = {0};
    GetTextMetricsW(dc, &tm);
    GetObjectW(GetCurrentObject(dc, OBJ_FONT), sizeof lf, &lf);
    LONG height = -MulDiv(tm.tmHeight - tm.tmInternalLeading, size_percent, 100);
    for (int i = 0; i < cached; i++)
        if (cache[i].height == height && cache[i].weight == lf.lfWeight && cache[i].italic == lf.lfItalic && cache[i].quality == lf.lfQuality)
            return cache[i].font;
    if (cached == 32) forget_fonts();
    HFONT font = CreateFontW(height, 0, 0, 0, lf.lfWeight, lf.lfItalic, 0, 0, HANGUL_CHARSET, 0, 0, lf.lfQuality, 0, family);
    cache[cached].height = height; cache[cached].weight = lf.lfWeight; cache[cached].italic = lf.lfItalic;
    cache[cached].quality = lf.lfQuality; cache[cached++].font = font;
    return font;
}

DWORD WINAPI glyph_outline(HDC dc, UINT ch, UINT format, LPGLYPHMETRICS gm, DWORD size, LPVOID bits, const MAT2 *matrix) {
    wchar_t hangul = format & GGO_GLYPH_INDEX ? 0 : codes_hangul_from_wide((wchar_t)ch);
    if (!hangul) return glyph_original(dc, ch, format, gm, size, bits, matrix);
    MAT2 m = *matrix;
    if (width_percent != 100) {
        LONG fixed = MulDiv(m.eM11.value * 65536 + m.eM11.fract, width_percent, 100);
        m.eM11.value = (short)(fixed >> 16); m.eM11.fract = (WORD)fixed;
    }
    HGDIOBJ before = SelectObject(dc, hangul_font(dc));
    DWORD got = glyph_original(dc, hangul, format, gm, size, bits, &m);
    SelectObject(dc, before);
    if (got != GDI_ERROR) gm->gmptGlyphOrigin.y += shift;
    return got;
}
