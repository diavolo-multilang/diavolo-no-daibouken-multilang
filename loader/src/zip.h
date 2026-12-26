/* 압축 파일(zip)을 메모리에서 푼다. 받은 파일이 잘렸거나 일부러 망가뜨린 것이어도 멈추거나 범위를 벗어나지 않는다.
   암호, 나눈 압축, 4GB를 넘는 형식은 읽지 않는다. */
#ifndef ZIP_H
#define ZIP_H
#include <stddef.h>

typedef struct {
    char name[80]; const unsigned char *packed;     /* 풀기 전의 내용. 받은 zip 안을 가리킨다 */
    size_t packed_size, size; unsigned crc; int deflated;
} ZipEntry;

typedef enum { ZIP_OK, ZIP_BAD, ZIP_ENCRYPTED, ZIP_UNSUPPORTED, ZIP_TOO_BIG } ZipStatus;
typedef struct {
    const char *name; size_t name_len;              /* zip 버퍼 안의 이름. NUL로 끝나지 않는다 */
    const unsigned char *packed;
    size_t packed_size, size; unsigned crc;
    unsigned short flags, method;                   /* flags & 0x800: UTF-8 이름. method: 0 또는 8 */
} ZipItem;

int inflate_raw(const unsigned char *in, size_t in_size, unsigned char *out, size_t out_size);     /* 정확히 out_size바이트가 나오면 1 */
int zip_list(const unsigned char *zip, size_t size, ZipEntry *out, int cap);                       /* 항목 수. 읽을 수 없거나 cap개를 넘으면 -1 */
unsigned char *zip_unpack(const ZipEntry *e);                                                      /* 다 쓰면 free. 끝에 0을 하나 붙인다. CRC가 다르면 NULL */
/* 일반 zip용: 80바이트보다 긴 이름, 많은 항목, 64MB를 넘는 크기를 다룬다. 암호·미지원 방식·초과를 구별한다 */
ZipStatus zip_scan(const unsigned char *zip, size_t size, ZipItem *out, int cap, int *count, size_t max_total);
int zip_extract(const ZipItem *e, unsigned char *out);                                             /* out(e->size바이트)에 풀고 CRC가 맞으면 1 */
unsigned char *zip_unpack_item(const ZipItem *e);                                                  /* 다 쓰면 free. 끝에 0을 하나 붙인다. CRC가 다르면 NULL */
#endif
