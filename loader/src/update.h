/* 게임 안 업데이트: 새 번역이 나왔는지 하루 한 번 확인하고, 플레이어가 누르면 받아 바꾼다. 창은 게임의 스레드에서 띄우고,
   받는 일만 작업 스레드가 한다. 게임은 그 스레드를 기다리지 않는다 */
#ifndef UPDATE_H
#define UPDATE_H
#include <windows.h>
#include "news.h"

int  update_checks(void);           /* 확인하는가. [update] check=off가 아니면 1 */
void update_set_checks(int on);     /* 적어 둔다. 적지 못해도 이번에는 따른다 */

void update_start(void);            /* ui_start 뒤에. 때가 되었으면 작업 스레드에서 하루의 확인을 시작한다 */
void update_idle(HWND window);      /* 게임의 스레드에서 화면 사이에. 새 판을 알게 되었고 타이틀 메뉴가 보이면 window 위에 묻는다 */
void update_ask(HWND window);       /* F9 창의 「지금 확인」: 지금 확인하고 언제나 창으로 답한다 */

/* 아래는 창 없는 부분 */
typedef enum { UPDATE_NEWER, UPDATE_LATEST, UPDATE_NO_LINE, UPDATE_BAD, UPDATE_BY_HAND, UPDATE_BLOCKED, UPDATE_DONE } UpdateResult;
void update_installed(const wchar_t *home, wchar_t out[24]);      /* 깔린 버전: version.txt의 것, 없거나 깨졌으면 읽은 번역 머리말 가운데 가장 높은 것 */
int  update_due(const wchar_t *today);                            /* 저절로 확인할 때인가: 켜져 있고 today(yyyymmdd)에 끝까지 확인한 적이 없다 */
void update_answered(const wchar_t *today);                       /* 「최신」을 들었거나 물었으면 적는다 */
/* 받아 온 update.txt로 할 일. text가 NULL이면 받지 못한 것. NEWER와 LATEST일 때 news가 채워진다 */
UpdateResult update_judge(const unsigned char *text, size_t size, const unsigned char key[64], const char *language, const wchar_t *installed, News *news);
/* 받은 묶음이 알린 크기와 해시 그대로이고 깔린 것보다 새것일 때만 folder_home에 깐다. 버전 폴더에서 켜졌으면 그 옆의 winmm.dll도. kept: mine에 남긴 파일의 수 */
UpdateResult update_apply(const News *news, const unsigned char *zip, size_t size, int *kept);
#endif
