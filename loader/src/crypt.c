#include "crypt.h"
#include <windows.h>
#include <bcrypt.h>
#include <string.h>

static int hash(const wchar_t *kind, const void *data, size_t size, unsigned char *out, ULONG out_size) {
    BCRYPT_ALG_HANDLE alg; BCRYPT_HASH_HANDLE h; int ok = 0;
    if (BCryptOpenAlgorithmProvider(&alg, kind, NULL, 0)) return 0;
    if (!BCryptCreateHash(alg, &h, NULL, 0, NULL, 0, 0)) {
        ok = !BCryptHashData(h, (PUCHAR)data, (ULONG)size, 0) && !BCryptFinishHash(h, out, out_size, 0);
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

int crypt_sha256(const void *data, size_t size, unsigned char out[32]) { return hash(BCRYPT_SHA256_ALGORITHM, data, size, out, 32); }
int crypt_md5(const void *data, size_t size, unsigned char out[16]) { return hash(BCRYPT_MD5_ALGORITHM, data, size, out, 16); }

int crypt_signed(const void *data, size_t size, const unsigned char sign[64], const unsigned char key[64]) {
    struct { BCRYPT_ECCKEY_BLOB head; unsigned char at[64]; } blob = {{BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32}, {0}};
    BCRYPT_ALG_HANDLE alg; BCRYPT_KEY_HANDLE owner; unsigned char sum[32]; int ok = 0;
    memcpy(blob.at, key, 64);
    if (!crypt_sha256(data, size, sum) || BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, NULL, 0)) return 0;
    if (!BCryptImportKeyPair(alg, NULL, BCRYPT_ECCPUBLIC_BLOB, &owner, (PUCHAR)&blob, sizeof blob, 0)) {
        ok = !BCryptVerifySignature(owner, NULL, sum, sizeof sum, (PUCHAR)sign, 64, 0);
        BCryptDestroyKey(owner);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

static int digit(char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }

int hex_read(const char *text, unsigned char *out, int count) {
    for (int i = 0; i < count; i++, text += 2) {
        if (digit(text[0]) < 0 || digit(text[1]) < 0) return 0;
        out[i] = (unsigned char)(digit(text[0]) << 4 | digit(text[1]));
    }
    return 1;
}
