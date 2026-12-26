#include "game_exe.h"
#include "image.h"

static void finds_byte_patterns(void) {
    unsigned char mem[32] = {0x90, 0x55, 0x8B, 0xEC, 0x01, 0x5D, 0x90, 0x55, 0x8B, 0xEC, 0x02, 0x5D};
    Image im = {.base = mem, .text = 0, .text_size = 32};
    int n;
    CHECK(image_find(&im, "55 8B EC ?? 5D", &n) == mem + 1); CHECK_INT(n, 2);
    CHECK(image_find(&im, "8B EC 02", &n) == mem + 8); CHECK_INT(n, 1);
    CHECK(image_find(&im, "8B EC 03", &n) == NULL); CHECK_INT(n, 0);
}
static void opens_the_original_builds(void) {
    const char *builds[] = {"10", "03", "run"};
    for (int i = 0; i < 3; i++) {
        Image im; unsigned char *m = map_exe(builds[i]);
        if (!m) continue;
        CHECK(image_open(&im, m));
        CHECK(im.text && im.rdata && im.data && im.reloc);
        CHECK(im.data_size > 0x400000);                       /* 초기값이 없는 부분까지 포함한다 */
        CHECK(image_import(&im, "KERNEL32.dll", "GetProcAddress") != NULL);
        CHECK(image_import(&im, "kernel32.dll", "MultiByteToWideChar") != NULL);
        CHECK(image_import(&im, "USER32.dll", "NoSuchFunction") == NULL);
        CHECK(image_import(&im, "nosuch.dll", "GetProcAddress") == NULL);
    }
}
static int sites; static const char *menu; static unsigned char *base10;
static void visit(unsigned *site, void *arg) {
    sites++;
    if ((unsigned char *)site == base10 + 0x15ffc8) menu = *(const char **)site;   /* 타이틀 메뉴의 첫 줄을 그리는 코드 */
}
static void walks_relocations(void) {
    Image im;
    if (!(base10 = map_exe("10")) || !image_open(&im, base10)) return;
    image_each_reloc(&im, visit, NULL);
    CHECK(sites > 50000);
    CHECK_STR(menu, "\x96\x60\x8C\xAF\x82\xC9\x8F\x6F\x82\xE9");                    /* 冒険に出る */
}
static void rejects_other_files(void) {
    Image im;
    CHECK(!image_open(&im, NULL));
    CHECK(!image_open(&im, (void *)"not an executable, just some text that is long enough to be read safely ......"));
}
static void puts_a_call_in_place_of_an_instruction(void) {
    static unsigned char code[8]; memset(code, 0xCC, sizeof code);
    CHECK(image_call(code, 7, code + 100));
    CHECK_INT(code[0], 0xE8); CHECK_INT(*(int *)(code + 1), 95); CHECK_INT(code[5], 0x90); CHECK_INT(code[6], 0x90); CHECK_INT(code[7], 0xCC);   /* 남는 자리는 nop */
}
TEST_MAIN(RUN(finds_byte_patterns) RUN(puts_a_call_in_place_of_an_instruction) RUN(opens_the_original_builds) RUN(walks_relocations) RUN(rejects_other_files))
