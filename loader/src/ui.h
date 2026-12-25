/* F9 언어 창과 처음 켤 때의 언어 창. 떠 있는 동안 게임은 멈춘다. */
#ifndef UI_H
#define UI_H
void ui_start(void);      /* F9를 기다리기 시작한다. hooks_install 뒤에 부른다 */
void ui_first(void);      /* 게임이 시작되기 전에 주인 없는 언어 창을 띄운다. 고르거나 닫으면 lang_decide로 정한다 */
#endif
