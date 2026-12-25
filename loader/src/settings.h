/* diavo_lang\settings.ini. 적지 못해도 고른 것이 이번에는 통하게 하는 일은 부르는 쪽이 한다 */
#ifndef SETTINGS_H
#define SETTINGS_H
#include <wchar.h>

void settings_open(const wchar_t *path);                                            /* 아래를 부르기 전에 한 번 */
void settings_read(const wchar_t *section, const wchar_t *key, wchar_t out[64]);    /* 없으면 빈 글 */
int  settings_write(const wchar_t *section, const wchar_t *key, const wchar_t *value);   /* 적었으면 1. 못 적으면 기록에 남기고 0 */
#endif
