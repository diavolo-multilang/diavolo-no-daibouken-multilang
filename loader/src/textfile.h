/* 번역 파일(ko.txt 등). 머리말 "# key: value" 뒤에 "일본어<탭>번역"이 한 줄씩 온다. */
#ifndef TEXTFILE_H
#define TEXTFILE_H
#include <stddef.h>
#include <wchar.h>

typedef struct { char *ja, *text; } TextRow;                  /* 게임에서 쓰는 바이트 */
typedef struct { int line; const char *reason; } TextError;   /* "no tab", "unknown character" 등 */
/* 우리 창과 메뉴 줄에 쓰는 말. 머리말의 help, original(「원본」이라는 말), name_title, name_limit, name_help, name_unknown, menu(「언어」라는 말). 적지 않은 것은 빈 글이다 */
enum { LABEL_HELP, LABEL_ORIGINAL, LABEL_NAME_TITLE, LABEL_NAME_LIMIT, LABEL_NAME_HELP, LABEL_NAME_UNKNOWN, LABEL_MENU, LABELS };
typedef struct {
    char code[16];
    wchar_t name[64], version[32], font[64];                  /* 머리말의 name, version, font */
    wchar_t labels[LABELS][96];
    int size_percent, width_percent, shift;                   /* size, width, shift: 한글의 크기, 폭, 위로 올릴 픽셀 */
    TextRow *rows; int count;
    TextError errors[100]; int error_count;                   /* 100개까지만 적고 수는 모두 센다 */
} TextFile;

/* UTF-8, UTF-16, 949를 모두 읽는다. 머리말에 language가 없으면 NULL. 결과는 풀지 않는다 */
TextFile *textfile_parse(const void *bytes, size_t size);
#endif
