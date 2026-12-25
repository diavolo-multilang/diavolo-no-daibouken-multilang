#include "test.h"
#include "crypt.h"

static const unsigned char *hex(const char *text, int count) {
    static unsigned char out[4][64]; static int next;
    unsigned char *to = out[next++ % 4];
    CHECK(hex_read(text, to, count));
    return to;
}

static void reads_hex(void) {
    unsigned char out[3] = {9, 9, 9};
    CHECK(hex_read("00fFa5", out, 3)); CHECK_INT(out[0], 0); CHECK_INT(out[1], 255); CHECK_INT(out[2], 0xA5);
    CHECK(hex_read("12\n", out, 1)); CHECK_INT(out[0], 0x12);
    CHECK(!hex_read("12", out, 2)); CHECK(!hex_read("123", out, 2)); CHECK(!hex_read("1g", out, 1)); CHECK(!hex_read("", out, 1)); CHECK(!hex_read(" 12", out, 1));
}

static void known_hashes(void) {
    unsigned char got[32];
    CHECK(crypt_sha256("", 0, got)); CHECK(!memcmp(got, hex("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", 32), 32));
    CHECK(crypt_sha256("abc", 3, got)); CHECK(!memcmp(got, hex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", 32), 32));
    CHECK(crypt_md5("", 0, got)); CHECK(!memcmp(got, hex("d41d8cd98f00b204e9800998ecf8427e", 16), 16));
    CHECK(crypt_md5("abc", 3, got)); CHECK(!memcmp(got, hex("900150983cd24fb0d6963f7d28e17f72", 16), 16));
}

/* RFC 6979 A.2.5에 실린 열쇠와 서명 */
#define KEY "60fed4ba255a9d31c961eb74c6356d68c049b8923b61fa6ce669622e60f29fb67903fe1008b8bc99a41ae9e95628bc64f2f1b20c2d7e9f5177a3c294d4462299"
#define SAMPLE "efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716f7cb1c942d657c41d436c7a1b6e29f65f3e900dbb9aff4064dc4ab2f843acda8"
#define TEST "f1abb023518351cd71d881567b1ea663ed3efcf6c5132b354f28d3b0b7d38367019f4113742a2b14bd25926b49c649155f267e60d3814b4c0cc84250e46f0083"

static void accepts_the_owners_signature(void) {
    CHECK(crypt_signed("sample", 6, hex(SAMPLE, 64), hex(KEY, 64)));
    CHECK(crypt_signed("test", 4, hex(TEST, 64), hex(KEY, 64)));
}

static void refuses_anything_else(void) {
    unsigned char sign[64], key[64], text[] = "sample"; int wrong = 0;
    memcpy(sign, hex(SAMPLE, 64), 64); memcpy(key, hex(KEY, 64), 64);
    for (int i = 0; i < 48; i++) { text[i / 8] ^= 1 << i % 8; wrong += crypt_signed(text, 6, sign, key); text[i / 8] ^= 1 << i % 8; }
    for (int i = 0; i < 512; i++) { sign[i / 8] ^= 1 << i % 8; wrong += crypt_signed(text, 6, sign, key); sign[i / 8] ^= 1 << i % 8; }
    for (int i = 0; i < 512; i++) { key[i / 8] ^= 1 << i % 8; wrong += crypt_signed(text, 6, sign, key); key[i / 8] ^= 1 << i % 8; }
    CHECK_INT(wrong, 0);
    CHECK(crypt_signed(text, 6, sign, key));                                /* 되돌려 놓은 것은 다시 맞는다 */
    CHECK(!crypt_signed("sampl", 5, sign, key)); CHECK(!crypt_signed("", 0, sign, key)); CHECK(!crypt_signed("test", 4, sign, key));
    memset(sign, 0, 64); CHECK(!crypt_signed(text, 6, sign, key));          /* 0으로 채운 서명을 받아들이던 프로그램이 있었다 */
    memset(key, 0, 64); CHECK(!crypt_signed(text, 6, sign, key));
}

TEST_MAIN(RUN(reads_hex) RUN(known_hashes) RUN(accepts_the_owners_signature) RUN(refuses_anything_else))
