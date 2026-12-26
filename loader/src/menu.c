#include "menu.h"
#include "codes.h"
#include "lang.h"
#include "log.h"
#include "patterns.h"
#include <stdio.h>
#include <string.h>
#include <windows.h>

typedef int (__cdecl *DrawFn)(int, int, const char *, unsigned, int, unsigned, int);
typedef int (__cdecl *ShowFn)(int, int, int, int);
typedef int (__cdecl *BlendFn)(int, int);

enum { OURS = 7, STEP = 20,                         /* 설정 화면에서 우리 줄의 첫 번호와 줄 사이의 픽셀 */
       LABEL_X = 0x91, VALUE_END = 0x129, ROW_Y = 0xE6,
       TITLE_ROOM = 14 };                           /* 타이틀 상자에 들어가는 바이트 수 */

/* 게임의 변수와 함수 */
static struct {
    signed char *cursor;                            /* 설정 화면의 커서 */
    const signed char *up, *down, *cancel;          /* 키 설정에 적힌 키 번호 */
    const int *keys;                                /* 키마다 누르고 있던 횟수. 1이면 방금 눌렀다 */
    const unsigned char *moved;                     /* 이동한 뒤 소리를 내고 다시 그리는 코드 */
    const unsigned char *place;                     /* 던전 종류 */
    const int *font, *panel;                        /* 글꼴, 오른쪽 장비 칸의 그림 */
    const unsigned *white;
    DrawFn draw;                                    /* DrawStringToHandle(x, y, 글, 색, 글꼴, 테두리 색, 세로쓰기) */
    ShowFn show;                                    /* DrawGraph(x, y, 그림, 투명) */
    BlendFn blend;                                  /* SetDrawBlendMode(방식, 세기). 설정 화면을 그릴 때 가장 먼저 부른다 */
    unsigned char *box[7]; int size[7];             /* 상자의 크기가 적힌 자리와 원래 값 */
} at;

static void put(const wchar_t *text, const char *instead, char *out, int cap) {
    if (codes_from_wide(text, out, cap) < 0) snprintf(out, cap, "%s", instead);
}

void menu_words(Pick what, MenuWords *w) {
    static const char *const NAMES[PICKS] = {"Language", "Font", "SFX text"}; int chosen = lang_chosen(what); char number[12];
    snprintf(number, sizeof number, "%d", chosen + 1);
    put(lang_pick_label(what), NAMES[what], w->label, sizeof w->label);
    put(lang_choice(what, chosen), what == PICK_LANGUAGE ? lang_code(chosen) : number, w->name, sizeof w->name);
    snprintf(w->title, sizeof w->title, strlen(w->label) + 2 + strlen(w->name) <= TITLE_ROOM ? "%s: %s" : "%s", w->label, w->name);
}

static Pick shown(int n) {                          /* n번째로 보일 것. 더 없으면 PICKS */
    int p = PICK_LANGUAGE;
    for (; p < PICKS; p++) if ((p == PICK_LANGUAGE || lang_choices(p) > 1) && !n--) break;
    return p;
}
int menu_rows(void) { int n = 0; while (shown(n) != PICKS) n++; return OURS + n; }
Pick menu_pick(int row) { return shown(row - OURS); }

int menu_move(int row, int rows, int up, int down) {
    if (row >= rows) row = rows - 1;                /* F9로 언어를 바꿔 줄이 줄었는데 아직 다시 그리지 않았다 */
    int to = (row + (up ? rows - 1 : down ? 1 : 0)) % rows;
    return to != row && (row >= OURS || to >= OURS) ? to : -1;
}
void menu_fit(void) {
    int rows = menu_rows();
    if (*at.cursor >= rows) *at.cursor = (signed char)(rows - 1);
    for (int i = 0; i < 7; i++) {
        int size = at.size[i] + STEP * (rows - OURS);
        if (memcmp(at.box[i], &size, 4)) image_poke(at.box[i], &size, 4);
    }
}

/* ---- 설정 화면. 게임 함수 한가운데의 명령 하나를 우리 함수를 부르는 명령으로 바꾼다.
   _stub은 그 명령이 하던 일까지 하고, 다른 레지스터는 그대로 돌려놓는다 ---- */
static int __cdecl on_settings(int mode, int strength) { menu_fit(); return at.blend(mode, strength); }      /* 상자를 그리기 직전이다 */
__attribute__((used)) static void draw_rows(unsigned color) {
    for (int row = OURS, y = ROW_Y; row < menu_rows(); row++, y += STEP) {
        MenuWords w; menu_words(menu_pick(row), &w);
        at.draw(LABEL_X, y, w.label, color, *at.font, 0, 0);
        at.draw(VALUE_END - 8 * (int)strlen(w.name), y, w.name, color, *at.font, 0, 0);
    }
}
__attribute__((naked)) static void row_stub(void) {                     /* cmp byte ptr [place], 0x63 자리. 다른 줄의 글자색이 esi에 있다 */
    __asm__("pushal\n pushl %%esi\n call _draw_rows\n popl %%esi\n popal\n pushl %%eax\n movl %0, %%eax\n cmpb $0x63, (%%eax)\n popl %%eax\n ret\n" :: "m"(at.place));
}
__attribute__((naked)) static void arrow_stub(void) {                   /* mov al, [cursor] 자리. 화살표의 y가 edi로 정해진다. 첫 줄이 0x57이고 20씩 내려간다 */
    __asm__("movl %0, %%eax\n movb (%%eax), %%al\n cmpb $7, %%al\n jb 1f\n movzbl %%al, %%edi\n imull $20, %%edi, %%edi\n addl $0x57, %%edi\n 1: ret\n" :: "m"(at.cursor));
}
__attribute__((used)) static void on_ok(void) { if (*at.cursor >= OURS && *at.cursor < menu_rows()) lang_next(menu_pick(*at.cursor)); }
__attribute__((naked)) static void ok_stub(void) {                      /* mov cl, [cursor] 자리. 게임이 결정 소리를 낸 뒤다 */
    __asm__("pushal\n call _on_ok\n popal\n movl %0, %%ecx\n movb (%%ecx), %%cl\n ret\n" :: "m"(at.cursor));
}
#define PRESSED(key) (at.keys[*at.key] == 1)
__attribute__((used)) static int on_move(void) {
    int to = PRESSED(cancel) ? -1 : menu_move(*at.cursor, menu_rows(), PRESSED(up), PRESSED(down));
    if (to >= 0) *at.cursor = (signed char)to;
    return to >= 0;
}
__attribute__((naked)) static void move_stub(void) {                    /* mov cl, [cursor] 자리. 게임이 취소와 위아래 키를 보기 직전이다 */
    __asm__("pushal\n call _on_move\n testl %%eax, %%eax\n popal\n jz 1f\n addl $4, %%esp\n jmp *%1\n 1: movl %0, %%ecx\n movb (%%ecx), %%cl\n ret\n"
            :: "m"(at.cursor), "m"(at.moved));
}

/* 게임은 메뉴가 열려 있는 동안 장비 칸을 화면에 다시 내지 않는다. 언어나 글꼴을 바꾸면 그 칸만 전 것으로 남으므로 함께 낸다 */
static int __cdecl on_show(int x, int y, int picture, int transparent) {
    at.show(340, 0, *at.panel, 0);
    return at.show(x, y, picture, transparent);
}

/* ---- 타이틀 메뉴. 게임이 넷째 줄을 그리고 고를 때 부르는 함수를 바꾼다 ---- */
static DWORD title_drawn; static int title_seen;                  /* 타이틀 메뉴를 마지막으로 그린 때 */
static const int *screen;   /* 게임이 지금 화면을 적어 두는 칸. 9가 타이틀 메뉴다. 타이틀 메뉴는 세이브를 고르거나 지우는 화면 뒤에도 그려져 그린 것만으로는 모른다 */
int menu_on_title(void) { return title_seen && GetTickCount() - title_drawn < 300 && screen && *screen == 9; }
static int __cdecl on_title_row(int x, int y, const char *text, unsigned color, int font, unsigned edge, int vertical) {
    MenuWords w; menu_words(PICK_LANGUAGE, &w); (void)text; (void)color;
    title_drawn = GetTickCount(); title_seen = 1;
    return at.draw(x, y, w.title, *at.white, font, edge, vertical);
}
static int __cdecl on_title_ok(int sound, int type, int from_start) {   /* 결정 소리는 게임이 이미 냈다 */
    (void)sound; (void)type; (void)from_start; lang_next(PICK_LANGUAGE); return 0;
}

/* ---- 자리 찾기 ---- */
static unsigned char *find(const Image *im, const unsigned char *from, unsigned size, const char *pattern) {
    Image part = *im; int found; part.text = (unsigned)(from - im->base); part.text_size = size;
    unsigned char *p = image_find(&part, pattern, &found);
    return found == 1 ? p : NULL;
}
#define ADDRESS(where) (*(void **)(where))

int menu_install(const Image *im) {
    static const struct { int size, times; } BOX[] = {{0xAD, 1}, {0xEE, 4}, {0xEF, 2}};        /* 상자의 높이, 옆 선의 끝, 아래 선의 y */
    enum { DRAWING = 0x3F0, BLEND = 8 };                                                       /* 설정 화면을 그리는 함수의 크기와, 처음 부르는 함수 */
    unsigned char *code = im->base + im->text, *box[7]; int boxes = 0; char cursor[12], pattern[96];
    unsigned char *drawing = find(im, code, im->text_size, PATTERN_SETTINGS);
    unsigned char *title_row = find(im, code, im->text_size, PATTERN_TITLE_ROW), *title_ok = find(im, code, im->text_size, PATTERN_TITLE_OK);
    unsigned char *panel = find(im, code, im->text_size, PATTERN_PANEL);
    if (!drawing || !title_row || !title_ok || !panel) return 0;
    unsigned char *number = find(im, title_ok - 0x400, 0x400, "C7 05 ?? ?? ?? ?? 09 00 00 00 C7 05");      /* mov [화면], 9 */
    screen = number ? *(const int **)(number + 2) : NULL;
    if (screen) log_line("title screen number at %08x", (unsigned)(size_t)screen);
    else log_line("title screen not found: new versions are only offered from F9");
    for (int i = 0; i < 3; i++) {
        int times = 0;
        for (unsigned char *p = drawing; p < drawing + DRAWING; p++)
            if (*p == 0x68 && !memcmp(p + 1, &BOX[i].size, 4) && ++times <= BOX[i].times) box[boxes++] = p + 1;
        if (times != BOX[i].times) return 0;
    }
    unsigned char *row = find(im, drawing, DRAWING, "80 3D ?? ?? ?? ?? 63 74 09 80 3D ?? ?? ?? ?? 00 74 06 8B 35 ?? ?? ?? ?? 6A 00 6A 00 FF 35 ?? ?? ?? ?? 56 68 ?? ?? ?? ?? 68 D2 00 00 00");
    unsigned char *arrow = find(im, drawing, DRAWING, "A0 ?? ?? ?? ?? 84 C0 75 07 BF 57 00 00 00");
    if (!row || !arrow) return 0;

    /* 키를 처리하는 쪽은 두 빌드의 모양이 달라서, 커서 변수의 주소가 든 명령으로 찾는다 */
    snprintf(cursor, sizeof cursor, "%02X %02X %02X %02X", arrow[1], arrow[2], arrow[3], arrow[4]);
#define FIND(shape) (snprintf(pattern, sizeof pattern, shape, cursor), find(im, code, im->text_size, pattern))
    unsigned char *decided = FIND("8A 0D %s 83 C4 0C 84 C9 75");
    unsigned char *moving = FIND("8A 0D %s 0F BE 05 ?? ?? ?? ?? ?? ?? 85");                    /* 이어서 cmp [키 상태 + 취소 키 * 4], 1 */
    unsigned char *last = FIND("80 F9 06 75 09 C6 05 %s 00 EB");                               /* 일곱째 줄에서 ↓를 누르면 첫 줄로. 그 뒤 moved로 간다 */
    if (!decided || !moving || !last) return 0;
    unsigned char *moved = last + 14 + (signed char)last[13];
    unsigned char *up = find(im, moving + 16, 0x20, "0F 84 ?? ?? ?? ?? 0F BE 05 ?? ?? ?? ??"), *down = find(im, last - 0x18, 0x18, "0F BE 05 ?? ?? ?? ?? ?? ?? 85");
    unsigned char *show = find(im, moving - 0x100, 0x100, "6A 00 6A 00 E8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 6A 00 E8");      /* 그린 것을 화면에 내는 곳 */
    if (!up || !down || !show || !find(im, moved, 6, "6A 01 6A 01 FF 35")) return 0;

    at.place = ADDRESS(row + 2); at.font = ADDRESS(row + 30); at.cursor = ADDRESS(arrow + 1); at.moved = moved;
    at.cancel = ADDRESS(moving + 9); at.keys = ADDRESS(moving + 16); at.up = ADDRESS(up + 9); at.down = ADDRESS(down + 3);
    at.white = ADDRESS(title_row + 50); at.draw = (DrawFn)(title_row + 38 + *(int *)(title_row + 34)); at.panel = ADDRESS(panel + 4); at.show = (ShowFn)(show + 9 + *(int *)(show + 5));
    at.blend = (BlendFn)(drawing + BLEND + 5 + *(int *)(drawing + BLEND + 1));
    for (int i = 0; i < 7; i++) { at.box[i] = box[i]; memcpy(&at.size[i], box[i], 4); }
    return image_call(drawing + BLEND, 5, (void *)on_settings) & image_call(row, 7, (void *)row_stub) & image_call(arrow, 5, (void *)arrow_stub)
        & image_call(decided, 6, (void *)ok_stub) & image_call(moving, 6, (void *)move_stub) & image_call(show + 4, 5, (void *)on_show)
        & image_call(title_row + 33, 5, (void *)on_title_row) & image_call(title_ok + 10, 5, (void *)on_title_ok);
}
