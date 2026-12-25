/* update.txt와 version.txt 읽기 */
#include "test.h"
#include "file.h"
#include "news.h"
#include "signing.h"
#include <stdlib.h>

#define HEAD "diavolo-multilang update 1\n"
#define VER "version: 2026.12.5\n"
#define ZIP "file: diavolo-multilang-2026.12.5.zip\n"
#define SIZE "size: 1912345\n"
#define SUM "sha256: 000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f\n"
#define NOTES "ko: 첫 줄\nko: 둘째 줄\nen: one\nja: 一\n"

static Signer mine, other;
static char text[8192];

/* body 뒤에 s의 서명 줄을 붙인다 */
static size_t signed_by(const Signer *s, const char *body) {
    unsigned char sign[64]; size_t n = strlen(body);
    memcpy(text, body, n); CHECK(signer_sign(s, body, n, sign));
    n += sprintf(text + n, "sign: ");
    for (int i = 0; i < 64; i++) n += sprintf(text + n, "%02x", sign[i]);
    text[n++] = '\n'; text[n] = 0;
    return n;
}
static NewsStatus read_as(const char *body, const char *language, News *out) { return news_parse(text, signed_by(&mine, body), mine.open, language, out); }
static NewsStatus status(const char *body) { News n; return read_as(body, "ko", &n); }

static void reads_a_signed_file(void) {
    News n;
    CHECK_INT(read_as(HEAD VER ZIP SIZE SUM NOTES, "ko", &n), NEWS_OK);
    CHECK(!wcscmp(n.version, L"2026.12.5")); CHECK_STR(n.file, "diavolo-multilang-2026.12.5.zip"); CHECK_INT(n.size, 1912345);
    for (int i = 0; i < 32; i++) CHECK_INT(n.sha256[i], i);
    CHECK_INT(n.note_count, 2); CHECK(!wcscmp(n.notes[0], L"첫 줄")); CHECK(!wcscmp(n.notes[1], L"둘째 줄"));
}

static void takes_the_notes_of_the_language_or_english(void) {
    News n;
    CHECK_INT(read_as(HEAD VER ZIP SIZE SUM NOTES, "ja", &n), NEWS_OK); CHECK_INT(n.note_count, 1); CHECK(!wcscmp(n.notes[0], L"一"));
    CHECK_INT(read_as(HEAD VER ZIP SIZE SUM NOTES, "zh", &n), NEWS_OK); CHECK_INT(n.note_count, 1); CHECK(!wcscmp(n.notes[0], L"one"));
    CHECK_INT(read_as(HEAD VER ZIP SIZE SUM "ko: 혼자\n", "zh", &n), NEWS_OK); CHECK_INT(n.note_count, 0);
    CHECK_INT(read_as(HEAD VER ZIP SIZE SUM "ko: 1\nko: 2\nko: 3\nko: 4\nko: 5\n", "ko", &n), NEWS_OK);
    CHECK_INT(n.note_count, 4); CHECK(!wcscmp(n.notes[3], L"4"));
    CHECK_INT(read_as(HEAD VER ZIP SIZE SUM "later: 뒤에 는 줄은 건너뛴다\n" NOTES, "ko", &n), NEWS_OK); CHECK_INT(n.note_count, 2);
}

static void takes_no_notes_for_a_language_it_cannot_name(void) {
    /* 이름이 없거나 긴 말은 머리말이 잘려 다른 줄과 맞을 수 있으므로 영어를 보인다 */
    static const char *const languages[] = {"", "12345678901234567890"};
    for (int i = 0; i < 2; i++) {
        News n;
        CHECK_INT(read_as(HEAD VER ZIP SIZE SUM ": 이름 없는 줄\n12345678901234567890: 긴 이름\nen: one\n", languages[i], &n), NEWS_OK);
        CHECK_INT(n.note_count, 1); CHECK(!wcscmp(n.notes[0], L"one"));
    }
}

static void cuts_long_notes_without_splitting_a_pair(void) {
    static char body[4096]; News n; char long_a[101];
    memset(long_a, 'a', 100); long_a[100] = 0;
    snprintf(body, sizeof body, HEAD VER ZIP SIZE SUM "ko: %s\nko: %.78s\xf0\x9f\x98\x80z\nko: %.77s\xf0\x9f\x98\x80z\n", long_a, long_a, long_a);
    CHECK_INT(read_as(body, "ko", &n), NEWS_OK); CHECK_INT(n.note_count, 3);
    CHECK_INT(wcslen(n.notes[0]), 79);
    CHECK_INT(wcslen(n.notes[1]), 78);                                             /* 79번째에 쌍의 앞 절반만 남지 않는다 */
    CHECK_INT(wcslen(n.notes[2]), 79); CHECK_INT(n.notes[2][77], 0xD83D); CHECK_INT(n.notes[2][78], 0xDE00);
    static char huge[2000]; memset(huge, 'b', sizeof huge - 1);
    snprintf(body, sizeof body, HEAD VER ZIP SIZE SUM "ko: %s\n", huge);
    CHECK_INT(read_as(body, "ko", &n), NEWS_OK); CHECK_INT(wcslen(n.notes[0]), 79);
}

static void the_sign_line_is_the_last_thing(void) {
    News n; size_t size = signed_by(&mine, HEAD VER ZIP SIZE SUM);
    CHECK_INT(news_parse(text, size, mine.open, "ko", &n), NEWS_OK);
    CHECK_INT(news_parse(text, size - 1, mine.open, "ko", &n), NEWS_BROKEN);      /* 줄 끝이 없다 */
    strcpy(text + size, "x"); CHECK_INT(news_parse(text, size + 1, mine.open, "ko", &n), NEWS_BROKEN);
    strcpy(text + size, "\n"); CHECK_INT(news_parse(text, size + 1, mine.open, "ko", &n), NEWS_BROKEN);
    CHECK_INT(news_parse(HEAD VER ZIP SIZE SUM, strlen(HEAD VER ZIP SIZE SUM), mine.open, "ko", &n), NEWS_BROKEN);
    CHECK_INT(news_parse("", 0, mine.open, "ko", &n), NEWS_BROKEN);
    /* 서명 줄이 둘이면 앞의 것이 마지막이 아니다 */
    CHECK_INT(status(HEAD VER ZIP SIZE SUM "sign: 00\n"), NEWS_BROKEN);
}

static void believes_nothing_without_the_signature(void) {
    News n; size_t size = signed_by(&other, HEAD VER ZIP SIZE SUM NOTES);
    memset(&n, 0x55, sizeof n);
    CHECK_INT(news_parse(text, size, mine.open, "ko", &n), NEWS_BROKEN);
    CHECK(!n.version[0] && !n.file[0] && !n.size && !n.note_count);                /* 거절한 글에서 읽은 것을 남기지 않는다 */
}

static void leaves_nothing_of_a_file_it_refuses_halfway(void) {
    static const News none;
    News n;
    CHECK_INT(read_as(HEAD VER ZIP SIZE "sha256: 00\n", "ko", &n), NEWS_BROKEN);      /* 앞의 셋을 읽은 뒤에 틀렸다 */
    CHECK(!memcmp(&n, &none, sizeof n));
}

static void no_flipped_bit_is_accepted(void) {
    News n; static char damaged[8192]; size_t size = signed_by(&mine, HEAD VER ZIP SIZE SUM NOTES); int accepted = 0;
    CHECK_INT(news_parse(text, size, mine.open, "ko", &n), NEWS_OK);
    for (size_t at = 0; at < size; at++) for (int bit = 0; bit < 8; bit++) {
        memcpy(damaged, text, size); damaged[at] ^= (char)(1 << bit);
        if (news_parse(damaged, size, mine.open, "ko", &n) == NEWS_OK) { accepted++; printf("  byte %u bit %d\n", (unsigned)at, bit); }
    }
    CHECK_INT(accepted, 0);
}

static void another_format_is_told_apart_only_when_signed(void) {
    News n;
    CHECK_INT(status("diavolo-multilang update 2\nsomething: new\n"), NEWS_OTHER_FORMAT);
    CHECK_INT(status("diavolo-multilang update 10\n"), NEWS_OTHER_FORMAT);
    CHECK_INT(news_parse(text, signed_by(&other, "diavolo-multilang update 2\n"), mine.open, "ko", &n), NEWS_BROKEN);
    CHECK_INT(status("diavolo-multilang update \n" VER ZIP SIZE SUM), NEWS_BROKEN);
    CHECK_INT(status("diavolo-multilang update 2x\n" VER ZIP SIZE SUM), NEWS_BROKEN);
    CHECK_INT(status("somebody else 1\n" VER ZIP SIZE SUM), NEWS_BROKEN);
    CHECK_INT(status(VER ZIP SIZE SUM), NEWS_BROKEN);
    CHECK_INT(status(""), NEWS_BROKEN);
}

static void refuses_missing_or_odd_fields(void) {
    CHECK_INT(status(HEAD ZIP SIZE SUM), NEWS_BROKEN); CHECK_INT(status(HEAD VER SIZE SUM), NEWS_BROKEN);
    CHECK_INT(status(HEAD VER ZIP SUM), NEWS_BROKEN);  CHECK_INT(status(HEAD VER ZIP SIZE), NEWS_BROKEN);
    CHECK_INT(status(HEAD VER VER ZIP SIZE SUM), NEWS_BROKEN); CHECK_INT(status(HEAD VER ZIP ZIP SIZE SUM), NEWS_BROKEN);
    CHECK_INT(status(HEAD VER ZIP SIZE SIZE SUM), NEWS_BROKEN); CHECK_INT(status(HEAD VER ZIP SIZE SUM SUM), NEWS_BROKEN);
    static const char *const versions[] = {"", "1.", ".1", "1a", "1 ", "2026.12.5\r", "123456789012345678901234"};
    static const char *const files[] = {"", ".zip", "x.zi", "x.ZIP.exe", "../x.zip", "a/b.zip", "a\\b.zip", "a b.zip", "c:x.zip", "%2e.zip"};
    static const char *const sizes[] = {"", "0", "-1", "+1", "12a", "33554433", "99999999999999999999", "4294967297"};
    static const char *const sums[] = {"", "00", "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f0",
        "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1", "g00102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"};
    char body[1024];
    for (int i = 0; i < 7; i++) { snprintf(body, sizeof body, HEAD "version: %s\n" ZIP SIZE SUM, versions[i]); CHECK_INT(status(body), NEWS_BROKEN); }
    for (int i = 0; i < 10; i++) { snprintf(body, sizeof body, HEAD VER "file: %s\n" SIZE SUM, files[i]); CHECK_INT(status(body), NEWS_BROKEN); }
    for (int i = 0; i < 8; i++) { snprintf(body, sizeof body, HEAD VER ZIP "size: %s\n" SUM, sizes[i]); CHECK_INT(status(body), NEWS_BROKEN); }
    for (int i = 0; i < 5; i++) { snprintf(body, sizeof body, HEAD VER ZIP SIZE "sha256: %s\n", sums[i]); CHECK_INT(status(body), NEWS_BROKEN); }
}

static void takes_the_largest_allowed_values(void) {
    News n; char body[1024], name[96];
    memset(name, 'a', 75); strcpy(name + 75, ".zip");                              /* 79자 */
    snprintf(body, sizeof body, HEAD "version: 12345678901.34567890123\nfile: %s\nsize: 33554432\n" SUM, name);
    CHECK_INT(read_as(body, "ko", &n), NEWS_OK); CHECK_INT(wcslen(n.version), 23); CHECK_INT(strlen(n.file), 79); CHECK_INT(n.size, 32 << 20);
    memset(name, 'a', 76); strcpy(name + 76, ".zip");
    snprintf(body, sizeof body, HEAD VER "file: %s\n" SIZE SUM, name);
    CHECK_INT(status(body), NEWS_BROKEN);
}

static void compares_versions_number_by_number(void) {
    static const wchar_t *const rising[] = {L"", L"0.9", L"2026.12.4", L"2026.12.9", L"2026.12.10", L"2026.12.10.1", L"2027.1.1", L"123456789012345678901", L"123456789012345678902"};
    for (int i = 0; i < 9; i++) for (int k = 0; k < 9; k++) {
        int d = version_compare(rising[i], rising[k]);
        CHECK(i < k ? d < 0 : i > k ? d > 0 : d == 0);
    }
    CHECK_INT(version_compare(L"2026.012.05", L"2026.12.5"), 0);
}

#define A64 "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
static int installed(const char *t, Installed *out) { return installed_parse(t, strlen(t), out); }

static void reads_what_is_installed(void) {
    static Installed in;
    CHECK(installed("version: 2026.12.4\n" A64 "  winmm.dll\n" A64 "  diavo_lang/ko.txt\n", &in));
    CHECK(!wcscmp(in.version, L"2026.12.4")); CHECK_INT(in.count, 2);
    CHECK_STR(in.files[0].name, "winmm.dll"); CHECK_STR(in.files[1].name, "diavo_lang/ko.txt"); CHECK_INT(in.files[1].sha256[31], 0xaa);
    CHECK(installed("version: 1\n", &in)); CHECK_INT(in.count, 0);
}

static void refuses_a_broken_version_file(void) {
    static Installed in;
    static const char *const bad[] = {"", "version: 1", A64 "  winmm.dll\n", "version: x\n", "version: 1\n\n",
        "version: 1\n" A64 " winmm.dll\n", "version: 1\n" A64 "  \n", "version: 1\n" A64 "  a b\n", "version: 1\n" A64 "  a\\b\n",
        "version: 1\n" A64 "  winmm.dll", "version: 1\n" A64 "  winmm.dll\r\n", "version: 1\nzz  winmm.dll\n",
        "version: 1\n" A64 "  winmm.dll\n" A64 "  123456789012345678901234567890123456789012345678901234567890123456789012345678901\n"};
    for (int i = 0; i < 13; i++) { memset(&in, 0x55, sizeof in); CHECK_INT(installed(bad[i], &in), 0); CHECK_INT(in.count, 0); CHECK(!in.version[0]); }
    static char many[8192]; int n = sprintf(many, "version: 1\n");
    for (int i = 0; i < 64; i++) n += sprintf(many + n, A64 "  f%d\n", i);
    CHECK(installed(many, &in)); CHECK_INT(in.count, 64);
    sprintf(many + n, A64 "  one-too-many\n");
    CHECK_INT(installed(many, &in), 0);
}

/* tests/tools/test_package.py가 tools/package.py로 만든 update.txt를 넘겨준다: 만드는 쪽과 읽는 쪽이 맞는지 본다 */
static void reads_what_our_tool_wrote(void) {
    const wchar_t *path = _wgetenv(L"DIAVO_UPDATE"); const char *hex = getenv("DIAVO_UPDATE_KEY"); size_t size; unsigned char key[64]; News n;
    if (!path || !hex) return;
    char *data = file_read(path, &size); CHECK(data != NULL); CHECK(hex_read(hex, key, 64)); if (!data) return;
    CHECK_INT(news_parse(data, size, key, "ko", &n), NEWS_OK);
    printf("update: %ls %s %u %d notes ", n.version, n.file, n.size, n.note_count);
    for (int i = 0; i < 32; i++) printf("%02x", n.sha256[i]);
    printf("\n");
    free(data);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!signer_new(&mine) || !signer_new(&other)) { printf("FAIL no test key\n"); return 1; }
    RUN(reads_a_signed_file) RUN(takes_the_notes_of_the_language_or_english) RUN(takes_no_notes_for_a_language_it_cannot_name) RUN(cuts_long_notes_without_splitting_a_pair)
    RUN(the_sign_line_is_the_last_thing) RUN(believes_nothing_without_the_signature) RUN(leaves_nothing_of_a_file_it_refuses_halfway) RUN(no_flipped_bit_is_accepted)
    RUN(another_format_is_told_apart_only_when_signed) RUN(refuses_missing_or_odd_fields) RUN(takes_the_largest_allowed_values)
    RUN(compares_versions_number_by_number) RUN(reads_what_is_installed) RUN(refuses_a_broken_version_file) RUN(reads_what_our_tool_wrote)
    printf("%d checks, %d failures\n", test_checks, test_failures);
    return test_failures != 0;
}
