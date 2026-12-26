/* 압축 풀기. 본보기 조각은 파이썬의 zlib으로 만들었다 */
#include "test.h"
#include "crypt.h"
#include "file.h"
#include "zip.h"
#include <stdlib.h>

#define PLAIN "010700f8ff646961766f6c6f"                    /* 압축하지 않은 묶음 "diavolo" */
#define FIXED "4bc94c2ccbcfc9574841a501"                    /* 정해진 부호로 쓴 "diavolo diavolo diavolo" */
static const char DYNAMIC[] =                               /* 부호표가 함께 든 묶음. 풀면 text() */
    "45905b9684201043d72a766b4333e013b63fb9c139932fadaadc44a7490a68462ff446cbb2aeeb07c51853faa2fc2395526addd0812ed410a4c990c7"
    "8e37c99ab38c32d5baeffb719c32dcadf5de1dea63c790908de74ce4fb6e9d7a339de0c5344e54c02063027be751736cb53cd5aa5308afadb4d8641c"
    "bec06659c9f54299a7033db781d69b73bafed1ec6b30c5e9dc0610ab8754fa9f7dfeee5443a3e16554f7c15388699e5cce7d6ccf099ffd769ec9a618"
    "f23808c2e01807537bac1dea006f859f82e831d9cbdbcc5ba6e0d5684cb9b2f10174855a8162532727d279896c38030f4f1e00c3a245e7397e7f01";

static unsigned char packed[1024], want[600];
static size_t bytes(const char *hex) { size_t n = strlen(hex) / 2; CHECK(hex_read(hex, packed, (int)n)); return n; }
static void text(void) { for (int i = 0; i < 600; i++) want[i] = (unsigned char)(97 + (i * i / 700 + i / 5) % 23); }

/* 끝이 못 쓰는 쪽과 맞닿은 자리. 1바이트라도 넘어가면 시험이 죽는다 */
static unsigned char *edge(size_t size) {
    static unsigned char *at[2]; static int next;
    unsigned char **p = &at[next++ % 2]; DWORD old;
    if (!*p) { *p = VirtualAlloc(NULL, 0x11000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); VirtualProtect(*p + 0x10000, 0x1000, PAGE_NOACCESS, &old); }
    return *p + 0x10000 - size;
}

static void unpacks_the_three_kinds(void) {
    unsigned char out[600]; text();
    CHECK(inflate_raw(packed, bytes(PLAIN), out, 7)); CHECK(!memcmp(out, "diavolo", 7));
    CHECK(inflate_raw(packed, bytes(FIXED), out, 23)); CHECK(!memcmp(out, "diavolo diavolo diavolo", 23));
    CHECK(inflate_raw(packed, bytes(DYNAMIC), out, 600)); CHECK(!memcmp(out, want, 600));
}

static void wants_the_exact_size(void) {
    static const char *const kinds[] = {PLAIN, FIXED, DYNAMIC}; static const int sizes[] = {7, 23, 600};
    for (int i = 0; i < 3; i++) {
        size_t n = bytes(kinds[i]);
        CHECK(!inflate_raw(packed, n, edge(sizes[i] - 1), sizes[i] - 1)); CHECK(!inflate_raw(packed, n, edge(sizes[i] + 1), sizes[i] + 1));
        for (size_t cut = 0; cut + 1 < n; cut++) CHECK(!inflate_raw(memcpy(edge(cut), packed, cut), cut, edge(sizes[i]), sizes[i]));
    }
    CHECK(!inflate_raw(packed, 0, edge(0), 0));
}

/* 이름 셋이 든 압축 파일 */
static unsigned char zip[2048]; static size_t zip_size;
static void put(unsigned v, int n) { while (n--) { zip[zip_size++] = (unsigned char)v; v >>= 8; } }
static void put_text(const char *t) { while (*t) put((unsigned char)*t++, 1); }
typedef struct { const char *name, *hex; int method, size, flags; unsigned crc; } Item;
static const Item ITEMS[] = {{"winmm.dll", FIXED, 8, 23, 0, 0x3248724c}, {"diavo_lang/ko.txt", DYNAMIC, 8, 600, 0, 0x4c234f49}, {"diavo_lang/en.txt", "646961766f6c6f", 0, 7, 0, 0x70a69cd8}};
static void make(const Item *items, int count) {
    unsigned at[8]; zip_size = 0;
    for (int i = 0; i < count; i++) {
        size_t n = bytes(items[i].hex); at[i] = (unsigned)zip_size;
        put(0x04034b50, 4); put(20, 2); put(items[i].flags, 2); put(items[i].method, 2); put(0, 4); put(items[i].crc, 4); put((unsigned)n, 4); put(items[i].size, 4);
        put((unsigned)strlen(items[i].name), 2); put(3, 2); put_text(items[i].name); put_text("xyz");
        memcpy(zip + zip_size, packed, n); zip_size += n;
    }
    unsigned list = (unsigned)zip_size;
    for (int i = 0; i < count; i++) {
        put(0x02014b50, 4); put(20, 4); put(items[i].flags, 2); put(items[i].method, 2); put(0, 4); put(items[i].crc, 4); put((unsigned)strlen(items[i].hex) / 2, 4); put(items[i].size, 4);
        put((unsigned)strlen(items[i].name), 2); put(2, 2); put(1, 2); put(0, 8); put(at[i], 4); put_text(items[i].name); put_text("ab"); put_text("!");
    }
    unsigned end = (unsigned)zip_size;
    put(0x06054b50, 4); put(0, 4); put(count, 2); put(count, 2); put(end - list, 4); put(list, 4); put(5, 2); put_text("hello");
}

static void reads_the_list(void) {
    ZipEntry e[4]; unsigned char *out; text(); make(ITEMS, 3);
    CHECK_INT(zip_list(zip, zip_size, e, 4), 3);
    for (int i = 0; i < 3; i++) { CHECK_STR(e[i].name, ITEMS[i].name); CHECK_INT(e[i].size, ITEMS[i].size); }
    out = zip_unpack(e); CHECK(out && !memcmp(out, "diavolo diavolo diavolo", 23)); free(out);
    out = zip_unpack(e + 1); CHECK(out && !memcmp(out, want, 600)); free(out);
    out = zip_unpack(e + 2); CHECK(out && !memcmp(out, "diavolo", 7)); free(out);
    CHECK_INT(zip_list(zip, zip_size, e, 3), 3); CHECK_INT(zip_list(zip, zip_size, e, 2), -1);
}

static int listed(Item item) { ZipEntry e; make(&item, 1); return zip_list(zip, zip_size, &e, 1); }
static int unpacked(Item item) {
    ZipEntry e; make(&item, 1);
    if (zip_list(zip, zip_size, &e, 1) != 1) return -1;
    unsigned char *out = zip_unpack(&e); int ok = out != NULL; free(out);
    return ok;
}
static void refuses_what_it_cannot_trust(void) {
    Item good = ITEMS[0], bad; char longest[100]; ZipEntry e[2];
    CHECK_INT(unpacked(good), 1);
    bad = good; bad.crc ^= 1; CHECK_INT(unpacked(bad), 0);
    bad = good; bad.size = 22; CHECK_INT(unpacked(bad), 0);
    bad = good; bad.size = 24; CHECK_INT(unpacked(bad), 0);
    bad = good; bad.size = 0x7FFFFFFF; CHECK_INT(listed(bad), -1);                      /* 64MB가 넘는다 */
    bad = good; bad.flags = 1; CHECK_INT(listed(bad), -1);                              /* 암호 */
    bad = good; bad.method = 12; CHECK_INT(listed(bad), -1);                            /* 모르는 압축 */
    bad = ITEMS[2]; bad.size = 8; CHECK_INT(listed(bad), -1);                           /* 압축하지 않았는데 크기가 다르다 */
    bad = good; bad.name = ""; CHECK_INT(listed(bad), -1);
    memset(longest, 'a', 99); longest[99] = 0; bad = good; bad.name = longest; CHECK_INT(listed(bad), -1);
    longest[79] = 0; CHECK_INT(listed(bad), 1);
    CHECK_INT(zip_list(zip, 0, e, 2), -1); CHECK_INT(zip_list((const unsigned char *)"PK", 2, e, 2), -1);
    make(ITEMS, 0); CHECK_INT(zip_list(zip, zip_size, e, 2), 0);
}

static unsigned roll(unsigned below) { static unsigned seed = 8; seed = seed * 1103515245 + 12345; return (seed >> 8) % below; }
/* 아무 자리나 자르거나 바꾼 것. 결과는 무엇이든 좋지만 멈추거나 죽으면 안 된다 */
static void survives_damage(void) {
    static unsigned char whole[2048]; ZipEntry e[8]; int opened = 0;
    make(ITEMS, 3); size_t size = zip_size; memcpy(whole, zip, size);
    for (int i = 0; i < 3000; i++) {
        size_t n = i % 3 ? size : roll((unsigned)size); unsigned char *p = memcpy(edge(n), i % 3 ? whole : whole + roll(2) * (size - n), n);
        for (int k = i % 3; k && n; k--) p[roll((unsigned)n)] = (unsigned char)roll(256);
        int count = zip_list(p, n, e, 8);
        for (int k = 0; k < count; k++) { unsigned char *out = zip_unpack(e + k); opened += out != NULL; free(out); }
    }
    CHECK(opened > 1000);                                                               /* 시험이 첫 확인에서 모두 걸리기만 하지는 않았다 */
    size_t n = bytes(DYNAMIC); static unsigned char kept[1024]; memcpy(kept, packed, n);
    for (int i = 0; i < 20000; i++) {
        unsigned char *p = memcpy(edge(n), kept, n); p[roll(i & 1 ? 40 : (unsigned)n)] ^= 1 << roll(8);
        inflate_raw(p, n, edge(600), 600);
    }
    CHECK(1);
}

/* tests/tools/test_package.py가 배포할 압축 파일을 넘겨준다 */
static void reads_our_package(void) {
    const wchar_t *path = _wgetenv(L"DIAVO_ZIP"); size_t size; ZipEntry e[64];
    if (!path) return;
    unsigned char *data = file_read(path, &size); CHECK(data != NULL); if (!data) return;
    int count = zip_list(data, size, e, 64), opened = 0; size_t total = 0;
    for (int i = 0; i < count; i++) { unsigned char *out = zip_unpack(e + i); if (out) { opened++; total += e[i].size; } free(out); }
    CHECK_INT(opened, count); printf("package: %d files, %u bytes\n", opened, (unsigned)total);
    free(data);
}

/* zip_scan: 80바이트보다 긴 이름, 150개 넘는 항목, UTF-8/암호/미지원 방식/크기 제한·거짓 크기를 구별한다 */
static void scans_general_archives(void) {
    /* 1. 80바이트 넘는 이름 + UTF-8 플래그 + 데이터 서술자(bit 3) */
    char longname[128]; memset(longname, 'x', 110); strcpy(longname + 110, "/diavo.exe");
    Item one = {longname, FIXED, 8, 23, 0x800, 0x3248724c};
    make(&one, 1);
    ZipEntry old_e[2];
    CHECK_INT(zip_list(zip, zip_size, old_e, 2), -1);                     /* 업데이터용 zip_list는 여전히 80바이트 제한을 지킨다 */
    ZipItem item[2]; int count = -1;
    CHECK_INT(zip_scan(zip, zip_size, item, 2, &count, 1u << 20), ZIP_OK);
    CHECK_INT(count, 1); CHECK_INT(item[0].name_len, strlen(longname));
    CHECK(!memcmp(item[0].name, longname, item[0].name_len));
    CHECK_INT(item[0].flags, 0x800);
    unsigned char *out = zip_unpack_item(&item[0]);
    CHECK(out && !memcmp(out, "diavolo diavolo diavolo", 23)); free(out);

    /* 2. 암호(bit 0, AES method 99)와 미지원 방식(method 12)을 구별한다 */
    Item enc = ITEMS[0]; enc.flags = 9; make(&enc, 1);
    CHECK_INT(zip_scan(zip, zip_size, item, 2, &count, 1u << 20), ZIP_ENCRYPTED);
    Item aes = ITEMS[0]; aes.method = 99; make(&aes, 1);
    CHECK_INT(zip_scan(zip, zip_size, item, 2, &count, 1u << 20), ZIP_ENCRYPTED);
    Item bzip = ITEMS[0]; bzip.method = 12; make(&bzip, 1);
    CHECK_INT(zip_scan(zip, zip_size, item, 2, &count, 1u << 20), ZIP_UNSUPPORTED);

    /* 3. 총 크기 제한 초과(ZIP_TOO_BIG)와 로컬 헤더 거짓 크기(ZIP_BAD) */
    Item big = ITEMS[0]; make(&big, 1);
    CHECK_INT(zip_scan(zip, zip_size, item, 2, &count, 22), ZIP_TOO_BIG);
    CHECK_INT(zip_scan(zip, zip_size, item, 2, &count, 23), ZIP_OK);
    zip[22] ^= 1;                                                         /* 로컬 헤더의 uncompressed_size만 변조(bit 3 없음) */
    CHECK_INT(zip_scan(zip, zip_size, item, 2, &count, 1u << 20), ZIP_BAD);

    /* 4. 160개 항목(원본 게임은 140개 이상) */
    unsigned char *many = calloc(1, 32768); CHECK(many != NULL);
    if (many) {
        size_t pos = 0, offs[160]; char nm[32];
        for (int i = 0; i < 160; i++) {
            int nlen = snprintf(nm, sizeof nm, "game/data/%03d.mid", i); offs[i] = pos;
            unsigned char lh[30] = {0x50,0x4b,3,4, 20,0, 0,0, 0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, (unsigned char)nlen,0, 0,0};
            memcpy(many + pos, lh, 30); pos += 30; memcpy(many + pos, nm, (size_t)nlen); pos += (size_t)nlen;
        }
        size_t cd = pos;
        for (int i = 0; i < 160; i++) {
            int nlen = snprintf(nm, sizeof nm, "game/data/%03d.mid", i);
            unsigned char ch[46] = {0x50,0x4b,1,2, 20,0,20,0, 0,0, 0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0,
                (unsigned char)nlen,0, 0,0, 0,0, 0,0, 0,0, 0,0,0,0,
                (unsigned char)(offs[i]), (unsigned char)(offs[i] >> 8), (unsigned char)(offs[i] >> 16), (unsigned char)(offs[i] >> 24)};
            memcpy(many + pos, ch, 46); pos += 46; memcpy(many + pos, nm, (size_t)nlen); pos += (size_t)nlen;
        }
        size_t clen = pos - cd;
        unsigned char eocd[22] = {0x50,0x4b,5,6, 0,0,0,0, 160,0, 160,0,
            (unsigned char)clen, (unsigned char)(clen >> 8), (unsigned char)(clen >> 16), (unsigned char)(clen >> 24),
            (unsigned char)cd, (unsigned char)(cd >> 8), (unsigned char)(cd >> 16), (unsigned char)(cd >> 24), 0,0};
        memcpy(many + pos, eocd, 22); pos += 22;
        ZipItem many_items[200];
        CHECK_INT(zip_scan(many, pos, many_items, 200, &count, 1u << 20), ZIP_OK);
        CHECK_INT(count, 160);
        CHECK_INT(zip_scan(many, pos, many_items, 100, &count, 1u << 20), ZIP_TOO_BIG);
        free(many);
    }
}

TEST_MAIN(RUN(unpacks_the_three_kinds) RUN(wants_the_exact_size) RUN(reads_the_list) RUN(refuses_what_it_cannot_trust) RUN(survives_damage) RUN(reads_our_package) RUN(scans_general_archives))
