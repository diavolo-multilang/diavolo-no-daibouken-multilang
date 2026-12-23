/* 단위 시험 도구. TEST_MAIN(RUN(시험1) RUN(시험2)) */
#ifndef TEST_H
#define TEST_H
#include <stdio.h>
#include <string.h>
#include <windows.h>

static int test_checks, test_failures;

static inline void test_int(long long a, long long b, const char *expr, const char *file, int line) {
    test_checks++;
    if (a != b) { test_failures++; printf("  FAIL %s:%d  %s  got %lld, expected %lld\n", file, line, expr, a, b); }
}
static inline void test_str(const char *a, const char *b, const char *expr, const char *file, int line) {
    test_checks++;
    if (!a || !b || strcmp(a, b)) {
        test_failures++;
        printf("  FAIL %s:%d  %s\n    got      ", file, line, expr);
        for (const char *p = a; p && *p; p++) printf("%02X ", (unsigned char)*p);
        printf("\n    expected ");
        for (const char *p = b; p && *p; p++) printf("%02X ", (unsigned char)*p);
        printf("\n");
    }
}
#define CHECK(x) do { test_checks++; if (!(x)) { test_failures++; printf("  FAIL %s:%d  %s\n", __FILE_NAME__, __LINE__, #x); } } while (0)
#define CHECK_INT(a, b) test_int((a), (b), #a, __FILE_NAME__, __LINE__)
#define CHECK_STR(a, b) test_str((a), (b), #a, __FILE_NAME__, __LINE__)
#define RUN(fn) { int before = test_failures; fn(); printf("%s %s\n", test_failures == before ? "ok  " : "FAIL", #fn); }
#define TEST_MAIN(body) int main(void) { setvbuf(stdout, NULL, _IONBF, 0); body \
    printf("%d checks, %d failures\n", test_checks, test_failures); return test_failures != 0; }
#endif
