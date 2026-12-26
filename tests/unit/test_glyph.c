#include "game_exe.h"
#include "codes.h"
#include "glyph.h"
#include "patterns.h"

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
static const GlyphFont MALGUN = {L"Malgun Gothic", 100, 100, 0};
static GlyphFont first = {L"", 100, 100, 0};                                 /* assets\\hangul.otf */
static const wchar_t *asset(const wchar_t *name) { static wchar_t path[MAX_PATH]; GetFullPathNameW(name, MAX_PATH, path, NULL); return path; }

static void missing_font_file_falls_back_to_malgun_gothic(void) {
    wchar_t family[LF_FACESIZE] = L"그대로"; CHECK(!glyph_open(L"C:\\no such folder\\hangul.otf", family)); CHECK(!wcscmp(family, L"그대로"));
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
    CHECK(glyph_open(asset(L"assets\\hangul.otf"), first.family)); CHECK(!wcscmp(first.family, L"DiavoHangul"));
    glyph_use(&first, &first);
    Glyph b = ours(from_dxlib(L'한'));
    CHECK(b.size > 0 && b.size != GDI_ERROR);
    HFONT f = font(L"DiavoHangul", -20); Glyph a = real(f, L'한');
    CHECK(a.size == b.size && !memcmp(a.bits, b.bits, sizeof a.bits) && !memcmp(&a.m, &b.m, sizeof a.m));
    CHECK(b.m.gmBlackBoxX > 8 && b.m.gmBlackBoxX <= 20 && b.m.gmCellIncX > 10 && b.m.gmCellIncX <= 20);
}
static void takes_any_font_file_but_not_a_broken_one(void) {
    wchar_t bad[MAX_PATH], family[LF_FACESIZE]; GetTempPathW(MAX_PATH, bad); wcscat(bad, L"diavo-bad.otf");
    FILE *f = _wfopen(bad, L"wb"); fputs("OTTO and then nothing useful at all", f); fclose(f);
    CHECK(!glyph_open(bad, family)); DeleteFileW(bad);
    CHECK(glyph_open(L"C:\\Windows\\Fonts\\malgun.ttf", family) && !wcscmp(family, L"Malgun Gothic"));
    glyph_use(&MALGUN, &MALGUN); Glyph a = real(font(L"Malgun Gothic", -20), L'한'), b = ours(from_dxlib(L'한'));
    CHECK(a.size == b.size && !memcmp(a.bits, b.bits, sizeof a.bits)); glyph_use(&first, &first);
}
static void metrics_can_be_adjusted(void) {
    Glyph a = ours(from_dxlib(L'한')); GlyphFont narrow = first, small = first; narrow.width = 80; narrow.shift = 2; small.size = 50;
    glyph_use(&narrow, &narrow); Glyph b = ours(from_dxlib(L'한'));
    CHECK(b.m.gmCellIncX < a.m.gmCellIncX && b.m.gmBlackBoxX < a.m.gmBlackBoxX);
    CHECK_INT(b.m.gmBlackBoxY, a.m.gmBlackBoxY); CHECK_INT(b.m.gmptGlyphOrigin.y, a.m.gmptGlyphOrigin.y + 2);
    glyph_use(&small, &small); Glyph c = ours(from_dxlib(L'한')); CHECK(c.m.gmBlackBoxY < a.m.gmBlackBoxY);
    glyph_use(&first, &first); Glyph d = ours(from_dxlib(L'한')); CHECK(!memcmp(&a.m, &d.m, sizeof a.m));
}
/* 글꼴을 바꿔도 글의 자리가 밀리지 않으려면, 어느 크기와 굵기에서든 한 글자의 폭이 첫 글꼴과 같아야 한다 */
static void every_font_takes_the_width_of_the_first_one(void) {
    const GlyphFont fonts[] = {MALGUN, {L"Malgun Gothic", 80, 100, 0}, {L"Malgun Gothic", 100, 130, 1}}; HGDIOBJ before = GetCurrentObject(dc, OBJ_FONT); int moved = 0;
    for (int h = 8; h <= 40; h++) for (int weight = 100; weight <= 1000; weight += 900) {
        HFONT game = CreateFontW(h, 0, 0, 0, weight, 0, 0, 0, SHIFTJIS_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"ＭＳ Ｐゴシック"); SelectObject(dc, game);
        HFONT like = CreateFontW(-h, 0, 0, 0, weight, 0, 0, 0, HANGUL_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"DiavoHangul");
        glyph_use(&first, &first); Glyph a = real(like, L'홍'), b = ours(from_dxlib(L'홍'));
        CHECK(a.size == b.size && !memcmp(&a.m, &b.m, sizeof a.m) && !memcmp(a.bits, b.bits, sizeof a.bits));          /* 첫 글꼴은 전과 점까지 같다 */
        for (int i = 0; i < 3; i++) {
            glyph_use(fonts + i, fonts + i); Glyph own = ours(from_dxlib(L'홍')); glyph_use(fonts + i, &first); Glyph c = ours(from_dxlib(L'홍'));
            CHECK_INT(c.m.gmCellIncX, a.m.gmCellIncX); CHECK_INT(c.m.gmptGlyphOrigin.x, own.m.gmptGlyphOrigin.x + (a.m.gmCellIncX - own.m.gmCellIncX) / 2);
            CHECK(c.size == own.size && !memcmp(c.bits, own.bits, sizeof c.bits)); CHECK_INT(c.m.gmptGlyphOrigin.y, own.m.gmptGlyphOrigin.y);
            moved += c.m.gmptGlyphOrigin.x != own.m.gmptGlyphOrigin.x;
        }
        CHECK(GetCurrentObject(dc, OBJ_FONT) == game); SelectObject(dc, before); DeleteObject(game); DeleteObject(like);
    }
    CHECK(moved > 50); glyph_use(&first, &first);
}
/* DxLib은 글꼴마다 그린 글자를 보관한다. +0x10이 0이 아니면 아직 만드는 중인 글꼴이다 */
static char *cleared[8]; static int clears;
static void __cdecl reset(void *handle, int argument) { CHECK_INT(argument, 0); cleared[clears++ & 7] = handle; }
static void empties_the_letters_dxlib_kept(void) {
    static char a[0x20], b[0x20], unready[0x20]; *(int *)(unready + 0x10) = 1; char *const handles[] = {a, NULL, unready, b, a};
    glyph_flush(handles, 4, reset);
    CHECK_INT(clears, 2); CHECK(cleared[0] == a && cleared[1] == b); glyph_flush(handles, 0, reset); CHECK_INT(clears, 2);
}
static void finds_the_functions_of_the_game(void) {
    const struct { const char *build; unsigned list, reset; } known[] = {{"10", 0x1bb440, 0x1bba50}, {"03", 0x1b8a30, 0x1b9040}, {"run", 0x1bfb50, 0x1c0160}};
    for (int i = 0; i < 3; i++) {
        unsigned char *m = map_exe(known[i].build); Image x; int n; if (!m || !image_open(&x, m)) continue;
        CHECK(image_find(&x, PATTERN_FONT_LIST, &n) == m + known[i].list); CHECK_INT(n, 1);
        CHECK(image_find(&x, PATTERN_FONT_RESET, &n) == m + known[i].reset); CHECK_INT(n, 1); CHECK(glyph_install(&x));
    }
    Image own; CHECK(image_open(&own, GetModuleHandleW(NULL))); CHECK(!glyph_install(&own));
}
TEST_MAIN(RUN(setup) RUN(other_characters_are_untouched) RUN(missing_font_file_falls_back_to_malgun_gothic) RUN(keeps_the_selected_font)
          RUN(loads_our_font_without_installing_it) RUN(takes_any_font_file_but_not_a_broken_one) RUN(metrics_can_be_adjusted)
          RUN(every_font_takes_the_width_of_the_first_one) RUN(empties_the_letters_dxlib_kept) RUN(finds_the_functions_of_the_game))
