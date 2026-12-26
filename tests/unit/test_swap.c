/* patcher.c의 시험. 진짜 실행 파일을 켜지 않고 메모리에 펼쳐 놓고 바꿔 본다.
   (실행 파일 이름에 patch가 들어가면 Windows가 설치 프로그램으로 여겨 관리자 권한을 묻는다) */
#include "game_exe.h"
#include "game_text.h"
#include "patcher.h"
#include "strings.h"

static int ko;
enum { RUN_ONLY = 75 };       /* 0.16-12(The Run)에만 있는 문장. -10과 -03의 실행 파일에는 없다 */
static unsigned char *base; static Image im;

static unsigned checksum(void) {           /* 코드와 데이터 전체 */
    unsigned h = 2166136261u;
    for (unsigned i = 0; i < im.text_size; i++) h = (h ^ base[im.text + i]) * 16777619u;
    for (unsigned i = 0; i < 0x4000; i++) h = (h ^ base[im.data + i]) * 16777619u;
    return h;
}
static const char *text_at(unsigned site) { return *(const char **)(base + site); }

static int open_build(const char *build) { return (base = map_exe(build)) && image_open(&im, base); }
static void loads_the_real_translation(void) {
    static char file[2000000]; FILE *f = fopen("build/dist/diavo_lang/ko.txt", "rb"); CHECK(f != NULL); if (!f) return;
    size_t n = fread(file, 1, sizeof file, f); fclose(f);
    TextFile *t = textfile_parse(file, n); CHECK(t && t->error_count == 0); if (t) { ko = strings_add(t); CHECK_INT(t->count, strings_count()); }
}
static void rejects_the_old_korean_build(void) {
    ScanStats st; if (!open_build("KR")) return;
    unsigned before = checksum();
    CHECK(!patcher_scan(&im, &st)); CHECK(st.keys_found * 10 < st.keys_total); CHECK_INT(checksum(), before);      /* 그 번역이 빠뜨린 문장만 걸린다 */
    CHECK(st.already_translated);                              /* 일본어 원문은 파일에 남아 있는데 코드가 다른 글을 가리킨다 */
}
static void rejects_a_program_that_is_not_the_game(void) {
    ScanStats st; CHECK(image_open(&im, GetModuleHandleW(NULL))); CHECK(!patcher_scan(&im, &st)); CHECK(!st.already_translated);
}
static void finds_every_string_in_build_03(void) {
    ScanStats st; if (!open_build("03")) return;
    CHECK(patcher_scan(&im, &st)); CHECK(!st.already_translated); CHECK_INT(st.slots, 27); CHECK(st.keys_found * 1000 >= (st.keys_total - RUN_ONLY) * 990); CHECK(st.refs > 6000);
    unsigned before = checksum(); patcher_apply(ko); CHECK(checksum() != before); patcher_apply(0); CHECK_INT(checksum(), before);
}
static void switches_build_10_both_ways(void) {
    ScanStats st; if (!open_build("10")) return;
    unsigned before = checksum();
    CHECK(patcher_scan(&im, &st)); CHECK_INT(st.slots, 29); CHECK_INT(st.keys_found, st.keys_total - 1 - RUN_ONLY);  /* 하나는 -03의 창 제목 */
    CHECK_INT(checksum(), before);                                                                     /* 훑기만 할 때는 바꾸지 않는다 */
    CHECK_STR(text_at(0x15ffc8), T(L"冒険に出る"));
    patcher_apply(ko);
    CHECK_STR(text_at(0x15ffc8), strings_text(ko, strings_find(T(L"冒険に出る")))); CHECK(strcmp(text_at(0x15ffc8), T(L"冒険に出る")));
    patcher_apply(ko); CHECK(strcmp(text_at(0x15ffc8), T(L"冒険に出る")));                               /* 두 번 해도 같다 */
    patcher_apply(0); CHECK_INT(checksum(), before);
}
static void finds_every_string_in_the_run(void) {
    ScanStats st; if (!open_build("run")) return;
    unsigned before = checksum();
    CHECK(patcher_scan(&im, &st)); CHECK(!st.already_translated); CHECK_INT(st.slots, 29);
    CHECK_INT(st.keys_found, st.keys_total - 5);       /* -03·-10의 창 제목과, -12에서 바뀌거나 없어진 세 문장 */
    patcher_apply(ko);
    CHECK_STR(text_at(0x161168), strings_text(ko, strings_find(T(L"冒険に出る")))); CHECK(strcmp(text_at(0x161168), T(L"冒険に出る")));
    patcher_apply(0); CHECK_INT(checksum(), before);
}
static const char *red; static int red_push, red_other, red_pushed, red_kept;
static void count_red(unsigned *site, void *arg) {
    const char *t = *(const char **)site; unsigned char op = ((unsigned char *)site)[-1];
    if ((unsigned char *)t < base + im.rdata || (unsigned char *)t >= base + im.rdata + im.rdata_size) { if (arg && op == 0x68 && t == red) red_pushed++; return; }
    if (strcmp(t, T(L"赤"))) return;
    if (!arg) { if (op == 0x68) red_push++; else red_other++; } else if (op != 0x68) red_kept++;
}
static void colour_names_change_only_where_they_are_passed_on(void) {
    ScanStats st; if (!open_build("10") || !patcher_scan(&im, &st)) return;
    image_each_reloc(&im, count_red, NULL); CHECK(red_push > 0 && red_other > 0);
    red = strings_text(ko, strings_find(T(L"赤"))); patcher_apply(ko);
    image_each_reloc(&im, count_red, &im); CHECK_INT(red_pushed, red_push); CHECK_INT(red_kept, red_other);
    patcher_apply(0);
}
static void dungeon_names_change_in_place(void) {
    ScanStats st; if (!open_build("10") || !patcher_scan(&im, &st)) return;
    const char *ja = T(L"裏鉄獄"); char *slot = NULL;
    for (unsigned i = 1; i < im.data_size && !slot; i++) if (!base[im.data + i - 1] && !strcmp((char *)base + im.data + i, ja)) slot = (char *)base + im.data + i;
    CHECK(slot != NULL); if (!slot) return;
    patcher_apply(ko); CHECK_STR(slot, strings_text(ko, strings_find(ja))); CHECK(strcmp(slot, ja));
    patcher_apply(0); CHECK_STR(slot, ja);
}
static void a_strange_extra_file_does_not_block_the_game(void) {
    static char big[100000]; char *p = big + sprintf(big, "# language: zz\n"); ScanStats st;
    for (int i = 0; i < 3000; i++) p += sprintf(p, "no such line %d\tx\n", i);
    strings_add(parse(big)); if (!open_build("10")) return;
    CHECK(patcher_scan(&im, &st)); CHECK_INT(st.keys_found, st.keys_total - 1 - RUN_ONLY); CHECK_INT(st.slots, 29);
}
TEST_MAIN(RUN(loads_the_real_translation) RUN(rejects_the_old_korean_build) RUN(rejects_a_program_that_is_not_the_game) RUN(finds_every_string_in_build_03)
          RUN(finds_every_string_in_the_run)
          RUN(switches_build_10_both_ways) RUN(colour_names_change_only_where_they_are_passed_on) RUN(dungeon_names_change_in_place)
          RUN(a_strange_extra_file_does_not_block_the_game))
