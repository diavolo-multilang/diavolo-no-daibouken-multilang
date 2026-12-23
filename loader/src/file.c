#include "file.h"
#include <windows.h>
#include <stdlib.h>

void *file_read(const wchar_t *path, size_t *size) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    DWORD n = GetFileSize(f, NULL), got = 0;
    char *bytes = n <= 64u << 20 ? malloc(n + 1) : NULL;
    if (bytes && (!ReadFile(f, bytes, n, &got, NULL) || got != n)) { free(bytes); bytes = NULL; }
    CloseHandle(f);
    *size = got;
    return bytes;
}
