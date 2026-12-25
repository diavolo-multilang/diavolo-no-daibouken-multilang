#include "log.h"
#include <windows.h>
#include <locale.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static HANDLE file = INVALID_HANDLE_VALUE;
static _locale_t utf8;                  /* %ls를 UTF-8로 적는다. 기본 로캘에서는 한글이 든 줄이 통째로 사라진다 */
static wchar_t where[1100];

static void open_file(DWORD how) {
    file = CreateFileW(where, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, how, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) SetFilePointer(file, 0, NULL, FILE_END);
}

void log_open(const wchar_t *path) {
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    lstrcpynW(where, path, 1100); open_file(CREATE_ALWAYS);
}

void log_line(const char *format, ...) {
    char line[1024] = ""; va_list args; DWORD wrote;
    if (file == INVALID_HANDLE_VALUE && *where) open_file(OPEN_ALWAYS);          /* 함께 켠 다른 것이 잡고 있었으면, 그것이 끝난 뒤에 그 뒤를 잇는다 */
    if (file == INVALID_HANDLE_VALUE) return;
    if (!utf8) utf8 = _create_locale(LC_CTYPE, ".UTF8");
    va_start(args, format); _vsnprintf_l(line, sizeof line - 3, format, utf8, args); va_end(args);
    size_t n = strlen(line);            /* 넘치면 앞부분만 남는다 */
    line[n++] = '\r'; line[n++] = '\n';
    WriteFile(file, line, n, &wrote, NULL);
}
