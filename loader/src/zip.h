/* 압축 파일(zip)을 메모리에서 푼다. 받은 파일이 잘렸거나 일부러 망가뜨린 것이어도 멈추거나 범위를 벗어나지 않는다.
   암호, 나눈 압축, 4GB를 넘는 형식은 읽지 않는다. */
#ifndef ZIP_H
#define ZIP_H
#include <stddef.h>

typedef struct {
    char name[80]; const unsigned char *packed;     /* 풀기 전의 내용. 받은 zip 안을 가리킨다 */
    size_t packed_size, size; unsigned crc; int deflated;
} ZipEntry;

int inflate_raw(const unsigned char *in, size_t in_size, unsigned char *out, size_t out_size);     /* 정확히 out_size바이트가 나오면 1 */
int zip_list(const unsigned char *zip, size_t size, ZipEntry *out, int cap);                       /* 항목 수. 읽을 수 없거나 cap개를 넘으면 -1 */
unsigned char *zip_unpack(const ZipEntry *e);                                                      /* 다 쓰면 free. 끝에 0을 하나 붙인다. CRC가 다르면 NULL */
#endif
