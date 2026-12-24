#include "test.h"
#include "codes.h"
#include "glyph.h"

static const MAT2 ONE = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
static HDC dc; static HFONT pgothic;
typedef struct { DWORD size; GLYPHMETRICS m; unsigned char bits[4096]; } Glyph;

static HFONT font(const wchar_t *name, int height) {
    return CreateFontW(height, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, name);
}
static Glyph real(HFONT f, wchar_t ch) {
    Glyph g = {0}; HGDIOBJ old = SelectObject(dc, f);
    g.size = GetGlyphOutlineW(dc, ch, GGO_GRAY4_BITMAP, &g.m, sizeof g.bits, g.bits, &ONE); SelectObject(dc, old); return g;
}
static Glyph ours(wchar_t ch) {
    Glyph g = {0}; g.size = glyph_outline(dc, ch, GGO_GRAY4_BITMAP, &g.m, sizeof g.bits, g.bits, &ONE); return g;
}
static wchar_t from_dxlib(wchar_t hangul) {      /* 한글 → 게임 코드 → DxLib이 932로 푼 글자 */
    char b[8]; wchar_t s[2] = {hangul, 0}, w[2];
    codes_from_wide(s, b, 8); MultiByteToWideChar(932, 0, b, 2, w, 1); return w[0];
}
static void setup(void) {
    dc = CreateCompatibleDC(NULL); pgothic = font(L"ＭＳ Ｐゴシック", 20); SelectObject(dc, pgothic);
    glyph_original = GetGlyphOutlineW; CHECK(dc && pgothic);
}
static void other_characters_are_untouched(void) {
    const wchar_t *s = L"A冒あ、";
    for (; *s; s++) {
        Glyph a = real(pgothic, *s), b = ours(*s);
        CHECK(a.size == b.size && a.size != GDI_ERROR && !memcmp(&a.m, &b.m, sizeof a.m) && !memcmp(a.bits, b.bits, sizeof a.bits));
    }
}
static void missing_font_file_falls_back_to_malgun_gothic(void) {
    CHECK(!glyph_load_font(L"C:\\no such folder\\hangul.otf"));
    HFONT malgun = font(L"Malgun Gothic", -20);
    Glyph a = real(malgun, L'가'), b = ours(from_dxlib(L'가'));
    CHECK(b.size > 0 && b.size != GDI_ERROR);
    CHECK(a.size == b.size && !memcmp(a.bits, b.bits, sizeof a.bits));
    Glyph c = ours(from_dxlib(L'힝'));                                      /* 한자 자리를 빌려 쓴 글자 */
    CHECK(c.size > 0 && c.size != GDI_ERROR && memcmp(b.bits, c.bits, sizeof b.bits));
}
static void keeps_the_selected_font(void) {
    ours(from_dxlib(L'가')); CHECK(GetCurrentObject(dc, OBJ_FONT) == pgothic);
}
static void loads_our_font_without_installing_it(void) {
    wchar_t path[MAX_PATH]; GetFullPathNameW(L"assets\\hangul.otf", MAX_PATH, path, NULL);
    CHECK(glyph_load_font(path));
    Glyph b = ours(from_dxlib(L'한')); LOGFONTW lf = {0};
    CHECK(b.size > 0 && b.size != GDI_ERROR);
    HFONT f = font(L"DiavoHangul", -20); Glyph a = real(f, L'한'); GetObjectW(f, sizeof lf, &lf);
    CHECK(a.size == b.size && !memcmp(a.bits, b.bits, sizeof a.bits));
    CHECK(b.m.gmBlackBoxX > 8 && b.m.gmBlackBoxX <= 20 && b.m.gmCellIncX > 10 && b.m.gmCellIncX <= 20);
}
static void takes_any_font_file_but_not_a_broken_one(void) {
    wchar_t bad[MAX_PATH]; GetTempPathW(MAX_PATH, bad); wcscat(bad, L"diavo-bad.otf"); Glyph before = ours(from_dxlib(L'한'));
    FILE *f = _wfopen(bad, L"wb"); fputs("OTTO and then nothing useful at all", f); fclose(f);
    CHECK(!glyph_load_font(bad)); DeleteFileW(bad); Glyph after = ours(from_dxlib(L'한')); CHECK(!memcmp(&before, &after, sizeof before));
    CHECK(glyph_load_font(L"C:\\Windows\\Fonts\\malgun.ttf")); HFONT m = font(L"Malgun Gothic", -20);
    Glyph a = real(m, L'한'), b = ours(from_dxlib(L'한')); CHECK(a.size == b.size && !memcmp(a.bits, b.bits, sizeof a.bits));
    wchar_t path[MAX_PATH]; GetFullPathNameW(L"assets\\hangul.otf", MAX_PATH, path, NULL); CHECK(glyph_load_font(path));
}
static void metrics_can_be_adjusted(void) {
    Glyph a = ours(from_dxlib(L'한'));
    glyph_set_metrics(100, 80, 2); Glyph b = ours(from_dxlib(L'한'));
    CHECK(b.m.gmCellIncX < a.m.gmCellIncX && b.m.gmBlackBoxX < a.m.gmBlackBoxX);
    CHECK_INT(b.m.gmBlackBoxY, a.m.gmBlackBoxY); CHECK_INT(b.m.gmptGlyphOrigin.y, a.m.gmptGlyphOrigin.y + 2);
    glyph_set_metrics(50, 100, 0); Glyph c = ours(from_dxlib(L'한')); CHECK(c.m.gmBlackBoxY < a.m.gmBlackBoxY);
    glyph_set_metrics(100, 100, 0); Glyph d = ours(from_dxlib(L'한')); CHECK(!memcmp(&a.m, &d.m, sizeof a.m));
}
TEST_MAIN(RUN(setup) RUN(other_characters_are_untouched) RUN(missing_font_file_falls_back_to_malgun_gothic) RUN(keeps_the_selected_font)
          RUN(loads_our_font_without_installing_it) RUN(takes_any_font_file_but_not_a_broken_one) RUN(metrics_can_be_adjusted))
