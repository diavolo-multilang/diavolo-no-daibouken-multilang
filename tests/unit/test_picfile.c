#include "test.h"
#include "pic_bytes.h"
#include "picfile.h"
#include <stdlib.h>

/* 가로 4, 세로 2. 색은 빨강과 투명(검정) */
static void sign(void) {
    s(100); s(50); s(4); s(2); b(2); b(1); b(2); b(0);
    s(10); s(20); s(96); s(48); l(0x12345678);
    b(200); b(0); b(0); b(0); b(0); b(0); b(0); b(0);
    l(2 + 3 + 6 + 2 + 3);
    run(KEEP, 1, 0, 0); run(PAINT, 1, 0, 0); run(COPY, 2, 0, 1); run(KEEP, 3, 0, 0); run(PAINT, 1, 1, 0);
}
static void other(int places) {
    s(300); s(200); s(3); s(1); b(places); b(0); b(0); b(0);
    for (int i = 0; i < places; i++) { s(i * 10); s(5); }
    l(2); run(KEEP, 3, 0, 0);
}
/* 색표: 0 검정(투명), 1 밝은 회색, 2 어두운 빨강, 3 거의 검정. 게임처럼 파랑, 초록, 빨강, 0 */
static const unsigned char palette[1024] = {0, 0, 0, 0, 200, 200, 200, 0, 10, 0, 180, 0, 2, 2, 2, 0};

static void reads_the_squares(void) {
    start(2); sign(); other(1);
    PicFile *f = picfile_parse(file, size); CHECK(f != NULL); if (!f) return;
    CHECK_INT(f->count, 2);
    const Pic *p = f->pics; CHECK_INT(p->sheet_w, 100); CHECK_INT(p->sheet_h, 50); CHECK_INT(p->w, 4); CHECK_INT(p->h, 2); CHECK_INT(p->places, 2);
    CHECK_INT(p->at[0].x, 10); CHECK_INT(p->at[0].y, 20); CHECK_INT(p->at[1].x, 96); CHECK_INT(p->at[1].y, 48);
    CHECK(picfile_knows(p, 0x12345678)); CHECK(!picfile_knows(p, 0x12345679)); CHECK(!picfile_knows(p + 1, 0x12345678));
    CHECK_INT(p[1].sheet_w, 300); CHECK_INT(p[1].w, 3);
}
static void keeps_paints_and_copies(void) {
    static const unsigned char from[] = {1, 1, 1, 1, 9, 9,   3, 2, 1, 2, 9, 9};       /* 큰 그림의 한 줄은 6점 */
    unsigned char to[8];
    start(1); sign(); PicFile *f = picfile_parse(file, size); CHECK(f != NULL); if (!f) return;
    picfile_draw(f->pics, from, 6, palette, to);
    static const unsigned char expected[] = {1, 2, 3, 2,   3, 2, 1, 0};
    CHECK(!memcmp(to, expected, 8));
}
static void only_black_becomes_transparent(void) {
    static const unsigned char from[3]; unsigned char to[3];
    start(1); s(10); s(10); s(3); s(1); b(0); b(0); b(3); b(0);
    b(1); b(1); b(1); b(0);   b(0); b(0); b(0); b(0);   b(170); b(170); b(170); b(0);
    l(9); run(PAINT, 1, 0, 0); run(PAINT, 1, 1, 0); run(PAINT, 1, 2, 0);
    PicFile *f = picfile_parse(file, size); CHECK(f != NULL); if (!f) return;
    picfile_draw(f->pics, from, 3, palette, to);
    CHECK_INT(to[0], 3); CHECK_INT(to[1], 0); CHECK_INT(to[2], 1);                       /* (1, 1, 1)은 (0, 0, 0)이 더 가까워도 보이는 색으로 */
}
static void puts_missing_colours_where_the_square_uses_none(void) {
    static const unsigned char from[] = {1, 2, 1}; unsigned char own[1024], to[3];                  /* 색표의 0은 쓰지 않는 칸이지만 투명한 색이다 */
    start(1); s(10); s(10); s(3); s(1); b(0); b(0); b(3); b(0);
    b(1); b(1); b(1); b(0);   b(0); b(0); b(0); b(0);   b(200); b(200); b(200); b(0);
    l(8); run(PAINT, 1, 0, 0); run(PAINT, 1, 1, 0); run(KEEP, 1, 0, 0);
    PicFile *f = picfile_parse(file, size); CHECK(f != NULL); if (!f) return;
    memcpy(own, palette, sizeof own); picfile_colours(f->pics, from, 3, own); picfile_draw(f->pics, from, 3, own, to);
    const unsigned char *black = own + 4 * to[0], *clear = own + 4 * to[1];
    CHECK(black[0] == 1 && black[1] == 1 && black[2] == 1); CHECK(!clear[0] && !clear[1] && !clear[2]); CHECK_INT(to[2], 1);
    CHECK(!memcmp(own, palette, 3 * 4));                                                 /* 쓰는 색과 투명한 색은 그대로다 */

    unsigned char full[1024], all[256]; for (int i = 0; i < 256; i++) { all[i] = (unsigned char)i; full[4 * i] = full[4 * i + 1] = full[4 * i + 2] = (unsigned char)(i | 1); full[4 * i + 3] = 0; }
    start(1); s(256); s(1); s(256); s(1); b(0); b(0); b(1); b(0);   b(10); b(20); b(30); b(0);   l(2); run(KEEP, 256, 0, 0);
    f = picfile_parse(file, size); CHECK(f != NULL); if (!f) return;
    memcpy(own, full, sizeof own); picfile_colours(f->pics, all, 256, own); CHECK(!memcmp(own, full, sizeof own));      /* 남는 칸이 없으면 그대로 둔다 */
}
static void tells_sound_effects_from_texts(void) {
    start(2); other(1); int second = size; other(1); file[8 + 11] = 1;                      /* 네모의 넷째 바이트가 종류다 */
    PicFile *f = picfile_parse(file, size); CHECK(f != NULL); if (!f) return;
    CHECK_INT(f->pics[0].effect, 1); CHECK_INT(f->pics[1].effect, 0);
    file[second + 11] = 2; CHECK(picfile_parse(file, size) == NULL);                        /* 모르는 종류 */
}
static void refuses_a_file_cut_anywhere(void) {
    start(2); sign(); other(3); int whole = size;
    CHECK(picfile_parse(file, whole) != NULL);
    for (int n = 0; n < whole; n++) {
        unsigned char *cut = malloc(n ? n : 1); memcpy(cut, file, n);
        CHECK(picfile_parse(cut, n) == NULL); free(cut);
    }
    b(0); CHECK(picfile_parse(file, size) == NULL);                                      /* 뒤에 남는 것이 있어도 */
    CHECK(picfile_parse(NULL, 0) == NULL);
}
static int accepts(int w, int h, int kind, int n, int x, int y) {
    start(1); s(100); s(50); s(w); s(h); b(1); b(0); b(1); b(0); s(90); s(40); b(9); b(9); b(9); b(0);
    int at = size; l(0); run(kind, n, x, y); int end = size; size = at; l(end - at - 4); size = end;
    return picfile_parse(file, size) != NULL;
}
static void refuses_numbers_out_of_range(void) {
    CHECK(accepts(4, 1, KEEP, 4, 0, 0)); CHECK(!accepts(4, 1, KEEP, 3, 0, 0)); CHECK(!accepts(4, 1, KEEP, 5, 0, 0));       /* 점 수가 네모와 같아야 한다 */
    CHECK(accepts(10, 10, KEEP, 100, 0, 0)); CHECK(!accepts(11, 10, KEEP, 110, 0, 0)); CHECK(!accepts(10, 11, KEEP, 110, 0, 0));     /* 큰 그림 안에 있어야 한다 */
    CHECK(!accepts(0, 4, KEEP, 0, 0, 0)); CHECK(!accepts(4, 0, KEEP, 0, 0, 0));
    CHECK(accepts(4, 1, PAINT, 4, 0, 0)); CHECK(!accepts(4, 1, PAINT, 4, 1, 0));                                          /* 없는 색 번호 */
    CHECK(accepts(4, 1, COPY, 4, 0, 0)); CHECK(!accepts(4, 1, COPY, 4, 1, 0)); CHECK(!accepts(4, 1, COPY, 4, 0, 1)); CHECK(!accepts(4, 2, COPY, 8, 0, 0));     /* 한 줄 안에서 */
    CHECK(!accepts(4, 1, 3, 4, 0, 0));
    start(1); s(100); s(50); s(32768); s(2); b(0); b(0); b(0); b(0); l(10); for (int i = 0; i < 4; i++) run(KEEP, 16383, 0, 0); run(KEEP, 4, 0, 0);
    CHECK(picfile_parse(file, size) == NULL);                                             /* 점 수의 곱이 넘칠 만큼 큰 네모 */
    start(1); sign(); file[4] = 2; CHECK(picfile_parse(file, size) == NULL);               /* 모르는 판 */
    start(1); sign(); file[0] = 'X'; CHECK(picfile_parse(file, size) == NULL);
}
static void sums_the_colours_not_the_numbers(void) {
    static const unsigned char colours[1024] = {3, 2, 1, 0, 6, 5, 4, 0, 3, 2, 1, 0};         /* (1, 2, 3)과 (4, 5, 6), 다시 (1, 2, 3) */
    static const unsigned char a[] = {0, 1}, other_numbers[] = {2, 1}, rows[] = {0, 7, 7, 1, 7, 7};
    CHECK_INT(picfile_sum(a, 2, 2, 1, colours), 0x81F67724);
    CHECK_INT(picfile_sum(other_numbers, 2, 2, 1, colours), 0x81F67724);
    CHECK_INT(picfile_sum(rows, 3, 1, 2, colours), 0x81F67724);                            /* 줄 사이의 남는 바이트는 보지 않는다 */
}
TEST_MAIN(RUN(reads_the_squares) RUN(keeps_paints_and_copies) RUN(only_black_becomes_transparent) RUN(puts_missing_colours_where_the_square_uses_none) RUN(tells_sound_effects_from_texts) RUN(refuses_a_file_cut_anywhere)
          RUN(refuses_numbers_out_of_range) RUN(sums_the_colours_not_the_numbers))
