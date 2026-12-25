/* 업데이트 파일 내려받기(WinHTTP). 작업 스레드에서 부른다. */
#ifndef NET_H
#define NET_H
#include <stddef.h>
#include <wchar.h>
#include <windows.h>

typedef struct { wchar_t host[64]; unsigned short port, secure; unsigned char key[64]; wchar_t path[160]; } Source;
_Static_assert(sizeof(Source) == 516, "Source must be 516 bytes without padding");

extern const Source update_source;
typedef struct { volatile LONG got, total, cancel; } NetProgress;                                           /* total은 모를 때 0 */
extern int net_patience;                                                                                    /* 단계마다 기다릴 ms. 기본 10000 */

/* 다 쓰면 free. 끝에 0을 하나 붙인다. 연결 실패, 200이 아님, cap 초과, 중간에 끊김, 취소면 NULL */
unsigned char *net_get(const Source *from, const wchar_t *path, size_t cap, size_t *size, NetProgress *progress);
#endif
