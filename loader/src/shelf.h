/* 알려진 버전 표(빌드 때 docs/versions.tsv에서 만든 builds.inc)와 versions 폴더의 게임 목록 */
#ifndef SHELF_H
#define SHELF_H
#include <windows.h>

typedef struct { unsigned char md5[16]; const char *version, *date; int translated; } Build;   /* date는 모르면 "" */
const Build *build_known(const unsigned char md5[16]);                                          /* 표에 없으면 NULL */
typedef struct { wchar_t path[MAX_PATH], name[64]; const Build *build; } ShelfEntry;           /* path: exe의 전체 경로. name: 창에 보이는 이름. build: 모르면 NULL */
int shelf_list(const wchar_t *home, ShelfEntry *out, int cap);                                   /* home은 \로 끝난다. 찾은 수. cap을 넘지 않는다 */
#endif
