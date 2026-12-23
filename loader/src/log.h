/* diavo_lang\log.txt. 전체 경로나 사용자 이름은 적지 않는다. */
#ifndef LOG_H
#define LOG_H
#include <wchar.h>
void log_open(const wchar_t *path);      /* 켤 때마다 새로 쓴다. 못 열면 기록하지 않을 뿐이다 */
void log_line(const char *format, ...) __attribute__((format(printf, 1, 2)));
#endif
