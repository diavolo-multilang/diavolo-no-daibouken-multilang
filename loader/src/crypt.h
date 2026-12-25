/* 해시와 서명 확인. 계산은 Windows에 들어 있는 것(bcrypt.dll)을 쓴다. */
#ifndef CRYPT_H
#define CRYPT_H
#include <stddef.h>

int crypt_sha256(const void *data, size_t size, unsigned char out[32]);     /* 계산하지 못하면 0 */
int crypt_md5(const void *data, size_t size, unsigned char out[16]);
/* key(ECDSA P-256의 공개 열쇠, X와 Y)의 주인이 data에 한 서명(r과 s)이 맞으면 1 */
int crypt_signed(const void *data, size_t size, const unsigned char sign[64], const unsigned char key[64]);
int hex_read(const char *text, unsigned char *out, int count);              /* 16진수 count바이트를 읽는다. 모자라거나 다른 글자가 있으면 0 */
#endif
