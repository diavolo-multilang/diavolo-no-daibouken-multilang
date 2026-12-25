/* 우리 파일이 어디 있는지. versions\<이름>\에 넣은 게임에서 켜지면 diavo_lang은 두 단계 위의 것을 함께 쓴다.
   돌려주는 글은 돌아가며 쓰는 자리에 있어서 한 식에서 여러 번 불러도 되지만, 오래 둘 것은 옮겨 적는다. */
#ifndef FOLDER_H
#define FOLDER_H
#include <windows.h>

void folder_find(HINSTANCE self);                  /* 우리 DLL의 자리로 정한다. 아래를 부르기 전에 한 번 */
void folder_at(const wchar_t *module);             /* module이 우리 DLL의 경로라고 보고 정한다. folder_find와 시험이 부른다 */
const wchar_t *folder_here(const wchar_t *name);   /* DLL 옆의 name */
const wchar_t *folder_home(const wchar_t *name);   /* diavo_lang 옆의 name */
const wchar_t *folder_lang(const wchar_t *name);   /* diavo_lang 안의 name */
int folder_shelved(void);                          /* versions\<이름>\에서 켜졌으면 1 */
#endif
