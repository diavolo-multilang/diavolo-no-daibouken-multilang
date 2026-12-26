#include "test.h"
#include "codes.h"
#include "glyph.h"
#include "lang.h"
#include "log.h"
#include "pic_bytes.h"
#include "picfile.h"
#include "pictures.h"
#include "settings.h"

static wchar_t folder[MAX_PATH];
enum { JA, EN, OLD_KO, KO, ALL };         /* 폴더에서 찾은 차례 */

static void write_file(const wchar_t *name, const char *text) {
    wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls%ls", folder, name);
    FILE *f = _wfopen(p, L"wb"); fputs(text, f); fclose(f);
}
static const char *read_file(const wchar_t *name) {
    static char b[4096]; wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls%ls", folder, name);
    FILE *f = _wfopen(p, L"rb"); if (!f) return ""; b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f); return b;
}
/* 윗줄이 글, 아랫줄이 효과음인 그림과, 그것을 다른 색으로 바꾸는 ko.pic */
static unsigned char dots[] = {1, 2, 2, 1};
static BaseImage sheet = {.kind = {[4] = 1, [5] = 8}, .palette = {0, 0, 0, 0, 10, 20, 30, 0, 40, 50, 60, 0}, .w = 2, .h = 2, .pitch = 2, .pixels = dots};
static void write_picture_texts(void) {
    start(2);
    for (int y = 0; y < 2; y++) { s(2); s(2); s(2); s(1); b(1); b(1); b(1); b(y); s(0); s(y); l(picfile_sum(dots + 2 * y, 2, 2, 1, sheet.palette)); b(60); b(50); b(40); b(0); l(3); run(PAINT, 2, 0, 0); }
    wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%lsko.pic", folder); FILE *f = _wfopen(p, L"wb"); fwrite(file, 1, size, f); fclose(f);
}
static int make(const BaseImage *im) { static int next = 500; return next++; }
static int release(int graph) { return 0; }
static void copy_font(const wchar_t *name) {
    wchar_t from[MAX_PATH], to[MAX_PATH]; swprintf(from, MAX_PATH, L"assets\\%ls", name); swprintf(to, MAX_PATH, L"%ls%ls", folder, name); CHECK(CopyFileW(from, to, FALSE));
}
/* 지금 '한'이 어떤 모양으로 나오는지 */
static unsigned shape(void) {
    static const MAT2 one = {{0, 1}, {0, 0}, {0, 0}, {0, 1}}; static unsigned char bits[4096]; GLYPHMETRICS gm; char code[8]; wchar_t ch; unsigned sum = 0;
    HDC dc = CreateCompatibleDC(NULL); HFONT game = CreateFontW(20, 0, 0, 0, FW_NORMAL, 0, 0, 0, SHIFTJIS_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, L"ＭＳ Ｐゴシック"); HGDIOBJ old = SelectObject(dc, game);
    codes_from_wide(L"한", code, 8); MultiByteToWideChar(932, 0, code, 2, &ch, 1); glyph_original = GetGlyphOutlineW;
    DWORD n = glyph_outline(dc, ch, GGO_GRAY4_BITMAP, &gm, sizeof bits, bits, &one); CHECK(n && n != GDI_ERROR);
    for (DWORD i = 0; i < n; i++) sum = sum * 31 + bits[i];
    SelectObject(dc, old); DeleteObject(game); DeleteDC(dc); return sum;
}
static int drawn_from(int y) { int graph = 77, x = 0; pictures_redirect(&graph, &x, &y, 2, 1); return graph; }
static void follows_the_windows_language(void) {
    const char *all[] = {"ja", "ko", "en"}, *two[] = {"ja", "ko"}, *one[] = {"ja"};
    CHECK_INT(lang_pick_default(0x0412, all, 3), 1); CHECK_INT(lang_pick_default(0x0411, all, 3), 0);
    CHECK_INT(lang_pick_default(0x0409, all, 3), 2); CHECK_INT(lang_pick_default(0x0804, all, 3), 2);     /* 맞는 것이 없으면 영어 */
    CHECK_INT(lang_pick_default(0x0804, two, 2), 0); CHECK_INT(lang_pick_default(0x0412, one, 1), 0);    /* 영어도 없으면 일본어 */
}
static void loads_only_translation_files(void) {
    GetTempPathW(MAX_PATH, folder); wcscat(folder, L"diavo-lang-시험\\"); CreateDirectoryW(folder, NULL);
    wchar_t ini[MAX_PATH]; swprintf(ini, MAX_PATH, L"%lssettings.ini", folder);
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL); DeleteFileW(ini); settings_open(ini);
    write_file(L"ko.txt", "# language: ko\n# name: 한국어\n# version: 2026.12.1\n# help: 도움말\n# original: 원본\n# name_title: 이름 짓기\n# menu: 언어\n"
               "# font: hangul.otf | 본고딕\n# font: gone.ttf | 없는 것\n# font: NanumSquareB.ttf | 나눔스퀘어\n# menu_font: 글꼴\n# menu_effects: 효과음 글자\n# saves_aside: 따로 옮김\n# saves_stuck: 못 옮김\n# saves_risk: 사라질 수 있음\nあ\t가\n나쁜 줄\nい\t뷁\n");
    write_file(L"en.txt", "# language: en\n# name: English\nあ\ta\n"); write_file(L"README.txt", "번역 안내\n일본어\t한국어\n");
    write_file(L"ko - 복사본.txt", "# language: ko\n# name: 한국어\n# version: 옛것\nあ\t나\n"); write_file(L"empty.txt", ""); write_picture_texts(); copy_font(L"hangul.otf"); copy_font(L"NanumSquareB.ttf");
    wchar_t log[MAX_PATH]; swprintf(log, MAX_PATH, L"%lslog.txt", folder); log_open(log);
    CHECK_INT(lang_load_all(folder), ALL); CHECK_INT(lang_count(), ALL); CHECK_INT(lang_current(), 0);
    CHECK(!wcscmp(lang_name(JA), L"日本語")); CHECK(!wcscmp(lang_name(EN), L"English")); CHECK(!wcscmp(lang_name(KO), L"한국어"));
    CHECK(!wcscmp(lang_version(KO), L"2026.12.1")); CHECK(!wcscmp(lang_help(KO), L"도움말")); CHECK(!wcscmp(lang_label(KO, LABEL_NAME_TITLE), L"이름 짓기"));
    for (int i = 0; i < LABELS; i++) CHECK(*lang_label(EN, i) && *lang_label(JA, i));                      /* 파일에 없는 말은 영어로 */
    CHECK(!wcscmp(lang_label(KO, LABEL_MENU), L"언어")); CHECK(!wcscmp(lang_label(EN, LABEL_MENU), L"Language")); CHECK(!wcscmp(lang_label(JA, LABEL_MENU), L"言語"));
    CHECK(!wcscmp(lang_label(KO, LABEL_SAVES_ASIDE), L"따로 옮김")); CHECK(!wcscmp(lang_label(JA, LABEL_SAVES_ASIDE), L"別のバージョンのセーブを別の場所に移しました"));
    CHECK(!wcscmp(lang_label(EN, LABEL_SAVES_ASIDE), L"Saves from another version were moved aside"));
    CHECK(!wcscmp(lang_label(KO, LABEL_SAVES_STUCK), L"못 옮김")); CHECK(!wcscmp(lang_label(KO, LABEL_SAVES_RISK), L"사라질 수 있음"));
    CHECK(!wcscmp(lang_label(JA, LABEL_SAVES_STUCK), L"別のバージョンのセーブを処理できませんでした")); CHECK(!wcscmp(lang_label(JA, LABEL_SAVES_RISK), L"その枠をロードすると元のセーブが消えることがあります"));
    CHECK(!wcscmp(lang_label(EN, LABEL_SAVES_STUCK), L"Saves from another version could not be handled")); CHECK(!wcscmp(lang_label(EN, LABEL_SAVES_RISK), L"Loading that slot may destroy the original save"));
    CHECK(!wcscmp(lang_label(JA, LABEL_UPDATE_FOUND), L"新しい翻訳があります")); CHECK(!wcscmp(lang_label(EN, LABEL_SHELF_NOTE), L"Each version keeps its own saves"));
    for (int i = LABEL_ON; i < LABELS; i++) CHECK(i == LABEL_OK || wcscmp(lang_label(JA, i), lang_label(EN, i)));     /* 일본어에도 창의 말이 모두 있다 */
    CHECK_STR(lang_code(KO), "ko"); CHECK_STR(lang_code(JA), "ja");
    CHECK(lang_version(JA)[0] && lang_help(JA)[0] && lang_help(EN)[0]);
}
static void reports_bad_lines_with_their_numbers(void) {
    const char *log = read_file(L"log.txt");
    CHECK(strstr(log, "ko.txt") && strstr(log, "line 17") && strstr(log, "line 18")); CHECK(!strstr(log, "README")); CHECK(!strstr(log, "diavo-lang"));
}
static void starts_with_the_windows_language_and_remembers_the_choice(void) {
    CHECK_INT(lang_first(0x0412), KO); CHECK_INT(lang_first(0x0411), JA); CHECK_INT(lang_first(0x0407), EN);
    lang_use(EN); CHECK_INT(lang_current(), EN); CHECK_INT(lang_first(0x0412), KO);                       /* 직접 고른 것만 적어 둔다 */
    CHECK(!wcscmp(lang_version(JA), L"original")); lang_use(KO); CHECK(!wcscmp(lang_version(JA), L"원본"));       /* 지금 언어로 보여 준다 */
    lang_choose(PICK_LANGUAGE, JA); CHECK(!wcscmp(lang_version(JA), L"オリジナル")); CHECK_INT(lang_current(), JA); CHECK_INT(lang_first(0x0412), JA);                       /* 고른 일본어가 이긴다 */
    lang_choose(PICK_LANGUAGE, KO); CHECK_INT(lang_current(), KO); CHECK_INT(lang_first(0x0411), KO); wchar_t now[64]; settings_read(L"loader", L"language", now); CHECK(!wcscmp(now, L"ko"));
    write_file(L"settings.ini", "[loader]\r\nlanguage=gone\r\n"); CHECK_INT(lang_first(0x0412), KO);     /* 지워진 언어 */
}
static void changes_the_texts_in_pictures_too(void) {
    static const int want[][2] = {[JA] = {77, 77}, [EN] = {77, 77}, [OLD_KO] = {500, 501}, [KO] = {502, 503}};      /* 그림 파일은 언어 코드로 찾는다 */
    pictures_made(77, &sheet, make, release);
    for (int i = 0; i < ALL; i++) { lang_use(i); CHECK_INT(drawn_from(0), want[i][0]); CHECK_INT(drawn_from(1), want[i][1]); }
    CHECK(strstr(read_file(L"log.txt"), "ko.pic: 2 texts in pictures, 1 of them sound effects"));
}
static void offers_only_what_can_be_chosen(void) {
    for (int i = JA; i <= EN; i++) {
        lang_use(i); CHECK_INT(lang_choices(PICK_LANGUAGE), ALL); CHECK_INT(lang_chosen(PICK_LANGUAGE), i); CHECK(!wcscmp(lang_choice(PICK_LANGUAGE, KO), L"한국어"));
        CHECK_INT(lang_choices(PICK_FONT), 1); CHECK_INT(lang_choices(PICK_EFFECTS), 1); CHECK_INT(lang_chosen(PICK_FONT), 0); CHECK_INT(lang_chosen(PICK_EFFECTS), 0);
        lang_next(PICK_FONT); lang_next(PICK_EFFECTS); lang_choose(PICK_FONT, 1); CHECK_INT(lang_chosen(PICK_FONT), 0);
    }
    lang_use(KO); CHECK_INT(lang_choices(PICK_FONT), 2); CHECK_INT(lang_chosen(PICK_FONT), 0);                /* 열리지 않는 글꼴은 빠진다 */
    CHECK(!wcscmp(lang_choice(PICK_FONT, 0), L"본고딕")); CHECK(!wcscmp(lang_choice(PICK_FONT, 1), L"나눔스퀘어")); CHECK(!wcscmp(lang_font_family(1), L"NanumSquare Bold"));
    CHECK(strstr(read_file(L"log.txt"), "font gone.ttf cannot be used"));
    CHECK_INT(lang_choices(PICK_EFFECTS), 2); CHECK_INT(lang_chosen(PICK_EFFECTS), 1); CHECK(!wcscmp(lang_choice(PICK_EFFECTS, 0), L"日本語")); CHECK(!wcscmp(lang_choice(PICK_EFFECTS, 1), L"한국어"));
    CHECK(!wcscmp(lang_pick_label(PICK_LANGUAGE), L"언어")); CHECK(!wcscmp(lang_pick_label(PICK_FONT), L"글꼴")); CHECK(!wcscmp(lang_pick_label(PICK_EFFECTS), L"효과음 글자"));
}
static void changes_the_font_at_once(void) {
    lang_use(KO); unsigned first = shape(); lang_choose(PICK_FONT, 1); unsigned second = shape(); CHECK(first != second); CHECK_INT(lang_chosen(PICK_FONT), 1);
    lang_use(JA); CHECK(shape() == second); lang_use(EN); CHECK(shape() == second);                          /* 한글로 지은 이름은 어느 언어에서나 고른 글꼴로 */
    lang_use(KO); CHECK_INT(lang_chosen(PICK_FONT), 1); CHECK(shape() == second);
    lang_next(PICK_FONT); CHECK_INT(lang_chosen(PICK_FONT), 0); CHECK(shape() == first); lang_choose(PICK_FONT, 2); lang_choose(PICK_FONT, -1); CHECK_INT(lang_chosen(PICK_FONT), 0);
}
static void changes_only_the_sound_effects(void) {
    lang_use(KO); lang_choose(PICK_EFFECTS, 0); CHECK_INT(drawn_from(0), 502); CHECK_INT(drawn_from(1), 77); CHECK_INT(lang_chosen(PICK_EFFECTS), 0);
    lang_use(EN); lang_use(KO); CHECK_INT(drawn_from(1), 77); lang_next(PICK_EFFECTS); CHECK_INT(drawn_from(1), 503); CHECK_INT(lang_chosen(PICK_EFFECTS), 1);
}
/* 게임을 다시 켠 것처럼 폴더를 다시 읽는다. 새 번호는 먼저 있던 것 뒤에 이어진다 */
static void remembers_the_font_and_the_sound_effects(void) {
    enum { MORE = ALL - 1 };
    lang_use(KO); lang_choose(PICK_FONT, 1); lang_choose(PICK_EFFECTS, 0); const char *saved = read_file(L"settings.ini"); CHECK(strstr(saved, "NanumSquareB.ttf") && strstr(saved, "[effects]"));
    CHECK_INT(lang_load_all(folder), ALL + MORE); lang_use(KO + MORE); CHECK_INT(lang_chosen(PICK_FONT), 1); CHECK_INT(lang_chosen(PICK_EFFECTS), 0);
    write_file(L"settings.ini", "[font]\r\nko=deleted.ttf\r\n[effects]\r\nko=ko\r\n");                       /* 지워진 글꼴 */
    CHECK_INT(lang_load_all(folder), ALL + 2 * MORE); lang_use(KO + 2 * MORE); CHECK_INT(lang_chosen(PICK_FONT), 0); CHECK_INT(lang_chosen(PICK_EFFECTS), 1);
}
static void works_when_the_choice_cannot_be_saved(void) {
    wchar_t ini[MAX_PATH]; swprintf(ini, MAX_PATH, L"%lssettings.ini", folder); SetFileAttributesW(ini, FILE_ATTRIBUTE_READONLY);
    lang_choose(PICK_LANGUAGE, EN); CHECK_INT(lang_current(), EN); CHECK(strstr(read_file(L"log.txt"), "settings.ini"));
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL); lang_choose(PICK_LANGUAGE, 99); CHECK_INT(lang_current(), EN); lang_choose(PICK_LANGUAGE, -1); CHECK_INT(lang_current(), EN);
}
static void goes_to_the_next_language_and_round_to_the_first(void) {
    lang_choose(PICK_LANGUAGE, EN); lang_next(PICK_LANGUAGE); CHECK_INT(lang_current(), OLD_KO); lang_next(PICK_LANGUAGE); CHECK_INT(lang_current(), KO); CHECK_INT(lang_first(0x0411), KO);
    lang_next(PICK_LANGUAGE); CHECK_INT(lang_current(), JA); CHECK_INT(lang_first(0x0412), JA); lang_next(PICK_LANGUAGE); CHECK_INT(lang_current(), EN);
}
static void knows_whether_a_language_was_chosen(void) {
    write_file(L"settings.ini", ""); CHECK(!lang_is_chosen());
    write_file(L"settings.ini", "[loader]\r\nlanguage=gone\r\n"); CHECK(!lang_is_chosen());           /* 지워진 언어는 고른 것이 아니다 */
    write_file(L"settings.ini", "[update]\r\ncheck=off\r\n"); CHECK(!lang_is_chosen());
    write_file(L"settings.ini", "[loader]\r\nlanguage=KO\r\n"); CHECK(lang_is_chosen());
    write_file(L"settings.ini", "[loader]\r\nlanguage=ja\r\n"); CHECK(lang_is_chosen());
}
static void decides_without_changing_the_screen(void) {
    lang_use(JA); write_file(L"settings.ini", "");
    lang_decide(EN); CHECK_INT(lang_current(), JA); CHECK(lang_is_chosen()); CHECK_INT(lang_first(0x0412), EN); CHECK(strstr(read_file(L"settings.ini"), "language=en"));
    lang_decide(-1); lang_decide(99); CHECK_INT(lang_first(0x0412), EN); CHECK_INT(lang_current(), JA);
}
static void keeps_the_decision_when_it_cannot_be_saved(void) {
    wchar_t ini[MAX_PATH]; swprintf(ini, MAX_PATH, L"%lssettings.ini", folder);
    write_file(L"settings.ini", "[loader]\r\nlanguage=gone\r\n"); SetFileAttributesW(ini, FILE_ATTRIBUTE_READONLY);
    lang_decide(KO); CHECK(lang_is_chosen()); CHECK_INT(lang_first(0x0409), KO);
    lang_choose(PICK_LANGUAGE, EN); CHECK_INT(lang_first(0x0409), EN);                                     /* 그 뒤에 고른 것이 이긴다 */
    SetFileAttributesW(ini, FILE_ATTRIBUTE_NORMAL);
}
/* 머리말만 남고 줄이 깨진 파일을 읽어 들인 것으로 치면, 그 언어로 정한 사람에게 첫 창도 안내도 없이 일본어만 보인다 */
static void does_not_load_a_translation_without_a_line(void) {
    wchar_t sub[MAX_PATH], keep[MAX_PATH]; wcscpy(keep, folder); swprintf(sub, MAX_PATH, L"%lsempty\\", folder); CreateDirectoryW(sub, NULL); wcscpy(folder, sub);
    write_file(L"de.txt", "# language: de\n# name: Deutsch\n"); write_file(L"ko.txt", "# language: ko\n# name: 한국어\n탭이 없는 줄\nGARBAGE\n");
    write_file(L"en.txt", "# language: en\n# name: English\nあ\ta\n");
    int before = lang_count(); CHECK_INT(lang_load_all(folder), before + 1); CHECK(!wcscmp(lang_name(before), L"English"));
    wcscpy(folder, keep);
    CHECK(strstr(read_file(L"log.txt"), "de.txt: no usable line, not loaded")); CHECK(strstr(read_file(L"log.txt"), "ko.txt: no usable line, not loaded"));
}
TEST_MAIN(RUN(follows_the_windows_language) RUN(loads_only_translation_files) RUN(reports_bad_lines_with_their_numbers)
          RUN(starts_with_the_windows_language_and_remembers_the_choice) RUN(changes_the_texts_in_pictures_too)
          RUN(offers_only_what_can_be_chosen) RUN(changes_the_font_at_once) RUN(changes_only_the_sound_effects)
          RUN(works_when_the_choice_cannot_be_saved) RUN(goes_to_the_next_language_and_round_to_the_first) RUN(remembers_the_font_and_the_sound_effects)
          RUN(knows_whether_a_language_was_chosen) RUN(decides_without_changing_the_screen) RUN(keeps_the_decision_when_it_cannot_be_saved) RUN(does_not_load_a_translation_without_a_line))
