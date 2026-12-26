/* 번역 파일(ko.txt 등). 머리말 "# key: value" 뒤에 "일본어<탭>번역"이 한 줄씩 온다. */
#ifndef TEXTFILE_H
#define TEXTFILE_H
#include <stddef.h>
#include <wchar.h>

typedef struct { char *ja, *text; } TextRow;                  /* 게임에서 쓰는 바이트 */
typedef struct { int line; const char *reason; } TextError;   /* "no tab", "unknown character" 등 */
/* 우리 창과 메뉴 줄에 쓰는 말. 머리말의 help, original(「원본」이라는 말), name_title, name_limit, name_help, name_unknown,
   menu(「언어」라는 말), menu_font(「글꼴」), menu_effects(「효과음 글자」). 적지 않은 것은 빈 글이다 */
enum { LABEL_HELP, LABEL_ORIGINAL, LABEL_NAME_TITLE, LABEL_NAME_LIMIT, LABEL_NAME_HELP, LABEL_NAME_UNKNOWN, LABEL_MENU, LABEL_MENU_FONT, LABEL_MENU_EFFECTS,
       LABEL_ON, LABEL_OFF, LABEL_OK, LABEL_LATER, LABEL_CANCEL, LABEL_UPDATE_CHECK,
       LABEL_UPDATE_ASK, LABEL_UPDATE_FOUND, LABEL_UPDATE_DO, LABEL_UPDATE_PAGE, LABEL_UPDATE_SAFE, LABEL_UPDATE_ASKING,
       LABEL_UPDATE_GETTING, LABEL_UPDATE_LATEST, LABEL_UPDATE_NO_LINE, LABEL_UPDATE_BAD, LABEL_UPDATE_BLOCKED, LABEL_UPDATE_BY_HAND,
       LABEL_UPDATE_DONE, LABEL_UPDATE_RESTART, LABEL_UPDATE_NEXT, LABEL_UPDATE_MINE, LABEL_SAVES_DONE, LABEL_SAVES_KEPT, LABEL_SAVES_ASIDE, LABEL_SAVES_STUCK, LABEL_SAVES_RISK,
       LABEL_SHELF_TITLE, LABEL_SHELF_NOTE,
       LABELS };
enum { FONTS = 8 };
typedef struct { wchar_t file[64], name[32]; int size, width, shift; } TextFont;     /* "font: 파일 | 보일 이름"과 바로 아래의 size, width(%), shift(위로 올릴 픽셀) */
typedef struct {
    char code[16];
    wchar_t name[64], version[32];                            /* 머리말의 name, version */
    wchar_t labels[LABELS][96];
    TextFont fonts[FONTS]; int font_count;                    /* 고를 수 있는 한글 글꼴. 첫 번째가 기본이고, 다른 글꼴도 그 글꼴의 폭에 맞춘다 */
    TextRow *rows; int count;
    TextError errors[100]; int error_count;                   /* 100개까지만 적고 수는 모두 센다 */
} TextFile;

/* UTF-8, UTF-16, 949를 모두 읽는다. 머리말에 language가 없으면 NULL. 결과는 풀지 않는다 */
TextFile *textfile_parse(const void *bytes, size_t size);
#endif
