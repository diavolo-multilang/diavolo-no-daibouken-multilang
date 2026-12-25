/* 게임 안 업데이트. 지금은 확인을 켜고 끄는 설정만 있다 */
#ifndef UPDATE_H
#define UPDATE_H

int  update_checks(void);           /* 확인하는가. [update] check=off가 아니면 1 */
void update_set_checks(int on);     /* 적어 둔다. 적지 못해도 이번에는 따른다 */
#endif
