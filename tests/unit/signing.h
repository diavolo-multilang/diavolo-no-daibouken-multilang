/* 시험에만 쓰는 서명. 그때그때 P-256 열쇠를 만들어 정해 둔 비밀 열쇠가 필요 없게 한다 */
#ifndef SIGNING_H
#define SIGNING_H
#include <windows.h>
#include <bcrypt.h>
#include <string.h>
#include "crypt.h"

typedef struct { BCRYPT_ALG_HANDLE alg; BCRYPT_KEY_HANDLE key; unsigned char open[64]; } Signer;     /* open: 로더에 넣는 공개 열쇠(X와 Y) */

static inline int signer_new(Signer *s) {
    unsigned char blob[sizeof(BCRYPT_ECCKEY_BLOB) + 64]; ULONG n = 0;
    if (BCryptOpenAlgorithmProvider(&s->alg, BCRYPT_ECDSA_P256_ALGORITHM, NULL, 0) || BCryptGenerateKeyPair(s->alg, &s->key, 256, 0)
        || BCryptFinalizeKeyPair(s->key, 0) || BCryptExportKey(s->key, NULL, BCRYPT_ECCPUBLIC_BLOB, blob, sizeof blob, &n, 0)) return 0;
    memcpy(s->open, blob + sizeof(BCRYPT_ECCKEY_BLOB), 64);
    return 1;
}
static inline int signer_sign(const Signer *s, const void *data, size_t size, unsigned char out[64]) {
    unsigned char sum[32]; ULONG n = 0;
    return crypt_sha256(data, size, sum) && !BCryptSignHash(s->key, NULL, sum, sizeof sum, out, 64, &n, 0) && n == 64;
}
#endif
