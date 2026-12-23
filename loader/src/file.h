#ifndef FILE_H
#define FILE_H
#include <stddef.h>
#include <wchar.h>
void *file_read(const wchar_t *path, size_t *size);    /* 파일 전체. 다 쓰면 free. 없거나 64MB가 넘으면 NULL */
#endif
