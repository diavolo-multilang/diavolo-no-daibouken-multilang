/* diavo_lang\log.txt. 전체 경로나 사용자 이름은 적지 않는다. */
#ifndef LOG_H
#define LOG_H
#include <wchar.h>
void log_open(const wchar_t *path);      /* 켤 때마다 새로 쓴다. 못 열면 그 줄은 버리고 다음 줄에서 다시 열어 본다 */
void log_line(const char *format, ...) __attribute__((format(printf, 1, 2)));
#endif
