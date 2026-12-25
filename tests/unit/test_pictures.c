#include "game_exe.h"
#include "log.h"
#include "patterns.h"
#include "pic_bytes.h"
#include "picfile.h"
#include "pictures.h"

/* 가로 8, 세로 4인 큰 그림에서 (2, 1)과 (5, 2)의 2x1 네모가 글자다 */
static unsigned char pixels[8 * 4], drawn[64]; static int made, made_w, made_h, answer;
static BaseImage sheet = {.kind = {[4] = 1, [5] = 8}, .palette = {0, 0, 0, 0, 10, 20, 30, 0, 40, 50, 60, 0}, .w = 8, .h = 4, .pitch = 8, .pixels = pixels, .count = 7};
static int make(const BaseImage *im) {
    made++; made_w = im->w; made_h = im->h; CHECK_INT(im->kind[4], 1); CHECK_INT(im->count, 7); CHECK(!memcmp(im->palette, sheet.palette, 1024));
    for (int y = 0; y < im->h; y++) memcpy(drawn + y * im->w, im->pixels + y * im->pitch, im->w);
    return answer;
}
static const wchar_t *path(const wchar_t *name) { static wchar_t p[MAX_PATH]; GetTempPathW(MAX_PATH, p); wcscat(p, name); return p; }
static void save(void) { FILE *f = _wfopen(path(L"diavo-test.pic"), L"wb"); fwrite(file, 1, size, f); fclose(f); }
static void fresh(void) {
    memset(pixels, 0, sizeof pixels); pixels[1 * 8 + 2] = pixels[2 * 8 + 5] = 1; pixels[1 * 8 + 3] = pixels[2 * 8 + 6] = 2;
    made = 0; answer = 500; sheet.kind[4] = 1;
}
static void at(int graph, int sx, int sy, int w, int h, int want_graph, int want_x, int want_y) {
    pictures_redirect(&graph, &sx, &sy, w, h);
    CHECK_INT(graph, want_graph); CHECK_INT(sx, want_x); CHECK_INT(sy, want_y);
}

static void load_file(void) {
    static const unsigned char text[] = {1, 2}; start(1);
    s(8); s(4); s(2); s(1); b(2); b(1); b(1); b(0); s(2); s(1); s(5); s(2); l(picfile_sum(text, 2, 2, 1, sheet.palette)); b(60); b(50); b(40); b(0);
    l(3 + 2); run(PAINT, 1, 0, 0); run(KEEP, 1, 0, 0);
    save(); CHECK(pictures_load(1, path(L"diavo-test.pic")));
}
static void draws_our_picture_instead(void) {
    fresh(); load_file(); pictures_made(77, &sheet, make); pictures_use(1);
    CHECK_INT(made, 1); CHECK_INT(made_w, 2); CHECK_INT(made_h, 1); CHECK_INT(drawn[0], 2); CHECK_INT(drawn[1], 2);      /* 내용이 같은 두 네모는 그림 하나로 */
    at(77, 2, 1, 2, 1, 500, 0, 0); at(77, 5, 2, 2, 1, 500, 0, 0); at(77, 6, 2, 1, 1, 500, 1, 0);
}
static void leaves_everything_else_alone(void) {
    at(77, 1, 1, 2, 1, 77, 1, 1); at(77, 2, 1, 3, 1, 77, 2, 1); at(77, 2, 0, 2, 2, 77, 2, 0); at(77, 0, 0, 8, 4, 77, 0, 0);      /* 네모를 벗어나는 그리기 */
    at(78, 2, 1, 2, 1, 78, 2, 1);
    pictures_use(0); at(77, 2, 1, 2, 1, 77, 2, 1);                                         /* 일본어 */
    pictures_use(2); at(77, 2, 1, 2, 1, 77, 2, 1);                                         /* 그림 파일이 없는 언어 */
    pictures_use(1); at(77, 2, 1, 2, 1, 500, 0, 0);
}
static void ignores_pictures_it_does_not_know(void) {
    fresh(); pixels[1 * 8 + 2] = 2; pictures_made(80, &sheet, make);
    at(80, 2, 1, 2, 1, 80, 2, 1); at(80, 5, 2, 2, 1, 500, 0, 0);                           /* 내용이 다른 네모만 그대로 */
    fresh(); sheet.w = 7; pictures_made(81, &sheet, make); sheet.w = 8; CHECK_INT(made, 0); at(81, 2, 1, 2, 1, 81, 2, 1);
    fresh(); sheet.kind[4] = 4; pictures_made(82, &sheet, make); CHECK_INT(made, 0); at(82, 2, 1, 2, 1, 82, 2, 1);
}
static void keeps_the_original_when_ours_cannot_be_made(void) {
    fresh(); answer = -1; pictures_made(83, &sheet, make); at(83, 2, 1, 2, 1, 83, 2, 1); at(83, 5, 2, 2, 1, 83, 5, 2);
}
static void forgets_a_picture_whose_number_is_used_again(void) {
    fresh(); answer = 600; pictures_made(77, &sheet, make); at(77, 2, 1, 2, 1, 600, 0, 0);
    memset(pixels, 0, sizeof pixels); pictures_made(77, &sheet, make); at(77, 2, 1, 2, 1, 77, 2, 1); at(77, 5, 2, 2, 1, 77, 5, 2);
}
static void broken_files_change_nothing(void) {
    size--; save(); CHECK(!pictures_load(3, path(L"diavo-test.pic"))); CHECK(!pictures_load(3, path(L"diavo-none.pic")));
    fresh(); pictures_made(90, &sheet, make); pictures_use(3); at(90, 2, 1, 2, 1, 90, 2, 1);
    DeleteFileW(path(L"diavo-test.pic"));
}
static void finds_the_functions_of_the_game(void) {
    const struct { const char *build; unsigned create, make, draw; } known[] = {{"10", 0x17e7d0, 0x1748b0, 0x1775d0}, {"03", 0x17bdb0, 0x171e70, 0x174b90}};
    for (int i = 0; i < 2; i++) {
        unsigned char *m = map_exe(known[i].build); Image x; int n; if (!m || !image_open(&x, m)) continue;
        CHECK(image_find(&x, PATTERN_CREATE_GRAPH, &n) == m + known[i].create); CHECK_INT(n, 1);
        CHECK(image_find(&x, PATTERN_GRAPH_FROM_IMAGE, &n) == m + known[i].make); CHECK_INT(n, 1);
        CHECK(image_find(&x, PATTERN_DRAW_RECT, &n) == m + known[i].draw); CHECK_INT(n, 1);
    }
}
TEST_MAIN(RUN(draws_our_picture_instead) RUN(leaves_everything_else_alone) RUN(ignores_pictures_it_does_not_know) RUN(keeps_the_original_when_ours_cannot_be_made)
          RUN(forgets_a_picture_whose_number_is_used_again) RUN(broken_files_change_nothing) RUN(finds_the_functions_of_the_game))
