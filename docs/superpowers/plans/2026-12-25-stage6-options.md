# 글꼴과 효과음 글자 고르기 (6단계) 구현 계획

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** 한국어로 할 때 글꼴 셋과 효과음 글자(원래, 한국어)를 게임의 설정 화면과 F9 창에서 고른다.

**Architecture:** `lang.c`가 언어, 글꼴, 효과음 글자를 같은 모양의 "고를 것"(`Pick`)으로 내놓고, 두 화면은 그것만 본다. 글꼴은 DxLib이 보관한 글자를 비워서 바로 바꾸고, 효과음은 5단계의 네모 바꿔 그리기에 표시를 하나 더해 켜고 끈다.

**Tech Stack:** 로더(C11, MinHook), Python 3.13 도구, Pillow 13, fontTools

**Spec:** `docs/superpowers/specs/2026-12-25-stage6-options-design.md`

## Global Constraints

- 원문을 줄이거나 바꾸지 않는다. 효과음의 말은 정식 한국어판을 따른다. 영어로 된 효과음은 그대로 둔다.
- 게임의 그림, ASBR의 원문은 저장소에 넣지 않는다. 시험에는 직접 만든 그림을 쓴다.
- 일본어에서는 원본과 점 하나까지 같다. 본고딕의 글자는 전과 점 하나까지 같다.
- 시험이 다른 사람의 서버에 접속하지 않는다.
- 푸시와 배포는 사용자가 요청할 때만 한다. 각 작업의 끝은 `python tests/run.py` 전체 통과다.

## Review Focus

1. 설정 화면의 열째 줄에 커서를 둔 채 F9로 일본어로 바꾼다 → 커서가 남은 줄 안으로 들어오고 게임이 멈추지 않는다. (작업 5)
2. 글꼴 파일을 지우거나 다른 파일로 바꾼 뒤 켠다 → 그 글꼴만 빠지고 나머지는 된다. (작업 4)
3. 적이 사라져 그림이 지워지고, 같은 번호의 다른 그림이 생긴다 → 엉뚱한 글자가 나오지 않고 우리 그림이 쌓이지 않는다. (작업 3)
4. 글꼴과 효과음을 수백 번 바꾼다 → 느려지거나 꺼지지 않는다. (작업 9)
5. 효과음이 화면에 나와 있는 동안 바꾼다 → 다음 그리기부터 바뀐 글자로 나온다. (작업 9)

---

### Task 1: 머리말의 글꼴 여럿

**Files:** `loader/src/textfile.c`, `loader/src/textfile.h`, `tests/unit/test_textfile.c`

**Interfaces (Produces):**
- `typedef struct { wchar_t file[64], name[32]; int size, width, shift; } TextFont;`
- `TextFile`의 `font`, `size_percent`, `width_percent`, `shift` 대신 `TextFont fonts[FONTS]; int font_count, advance;` (`FONTS`는 8, `advance`는 없으면 0)
- 새 이름표 `LABEL_MENU_FONT`(`menu_font`), `LABEL_MENU_EFFECTS`(`menu_effects`)

- [ ] 시험: `# font: a.ttf | 가` 셋을 읽고, `size`·`width`·`shift`는 바로 위 글꼴에만 들어간다. 이름이 없으면 파일 이름이다. 아홉째 글꼴은 버린다. 값이 50~200, -20~20을 벗어나면 100, 0이다. `advance`는 50~200만 받는다.
- [ ] 만들고 통과

### Task 2: 한 글자의 폭과 보관한 글자 비우기

**Files:** `loader/src/glyph.c`, `loader/src/glyph.h`, `loader/src/patterns.h`, `tests/unit/test_glyph.c`

**Interfaces (Produces):**
- `typedef struct { wchar_t family[LF_FACESIZE]; int size, width, shift, advance; } GlyphFont;`
- `int glyph_open(const wchar_t *path, wchar_t family[LF_FACESIZE])`: 이 프로세스에서만 연다. 못 열면 0
- `void glyph_use(const GlyphFont *font)`: 달라졌으면 우리 글꼴과 DxLib이 보관한 글자를 비운다
- `int glyph_install(const Image *im)`, `void glyph_flush(char *const *handles, int count, GlyphReset reset)`

- [ ] 시험: 크기 8~40에서 세 글꼴의 `gmCellIncX`가 같다. 본고딕은 `advance`를 준 것과 주지 않은 것이 모든 크기에서 점까지 같다. 글자는 폭의 가운데에 온다. `glyph_flush`는 빈 자리와 만들지 않은 글꼴(+0x10이 0이 아닌 것)을 건너뛴다. 두 판에서 모양이 한 곳이다.
- [ ] 만들고 통과

### Task 3: 효과음 네모

**Files:** `loader/src/picfile.c`, `loader/src/picfile.h`, `loader/src/pictures.c`, `loader/src/pictures.h`, `loader/src/patterns.h`, `tests/unit/test_picfile.c`, `tests/unit/test_pictures.c`

**Interfaces (Produces):**
- `Pic.effect`(0, 1), `int pictures_effects(int lang)`: 효과음 네모의 수, `void pictures_use(int lang, int effects)`
- `void pictures_freed(int graph, int (*release)(int))`

- [ ] 시험: 표시가 0, 1이 아니면 파일을 읽지 않는다. `effects`가 0이면 효과음 네모만 원래대로 그린다. 그림이 없어지면 우리 그림을 한 번씩 없애고 자리를 잊는다. 같은 번호로 다시 만들어도 전의 우리 그림을 없앤다. 두 판에서 `PATTERN_DRAW_EXTEND`와 `PATTERN_FREE_HANDLE`이 한 곳이다.
- [ ] 만들고 통과

### Task 4: 고를 것

**Files:** `loader/src/lang.c`, `loader/src/lang.h`, `tests/unit/test_lang.c`

**Interfaces (Produces):**
- `typedef enum { PICK_LANGUAGE, PICK_FONT, PICK_EFFECTS, PICKS } Pick;`
- `int lang_choices(Pick)`, `int lang_chosen(Pick)`, `const wchar_t *lang_choice(Pick, int i)`, `const wchar_t *lang_pick_label(Pick)`, `void lang_choose(Pick, int i)`, `void lang_next(Pick)`, `const GlyphFont *lang_font(int i)`

- [ ] 시험: 글꼴이 셋인 언어는 셋, 열리지 않는 글꼴은 빠진다. 효과음은 `.pic`에 효과음이 있을 때만 둘이다(0이 원래, 1이 그 언어). 일본어와 영어는 하나씩이다. 고른 것은 `settings.ini`에 남고 언어를 바꿨다가 돌아와도 그대로다. 적힌 글꼴이 없어졌으면 첫 글꼴이다.
- [ ] 만들고 통과

### Task 5: 설정 화면의 줄

**Files:** `loader/src/menu.c`, `loader/src/menu.h`, `tests/unit/test_menu.c`

**Interfaces (Produces):**
- `int menu_rows(void)`: 8 또는 그 이상, `Pick menu_pick(int row)`, `int menu_move(int row, int rows, int up, int down)`

- [ ] 시험: 줄 수에 맞춰 처음과 끝이 이어진다. 언어가 바뀌면 상자의 크기(일곱 자리)가 줄 수에 맞고, 넘친 커서는 마지막 줄로 온다. 자리 하나라도 다르면 아무것도 바꾸지 않는다.
- [ ] 만들고 통과

### Task 6: F9 창의 줄

**Files:** `loader/src/ui.c`, `loader/src/panel.c`, `loader/src/panel.h`

- [ ] 게임 시험을 먼저 고친다(`check_window.py`): 창의 높이, ↓로 글꼴 줄에 가서 → 를 누르면 `settings.ini`에 적히고 창은 열려 있다. 일본어에서는 전과 같은 크기다.
- [ ] 만들고 통과

### Task 7: 표와 도구, 묶음

**Files:** `translations/pictures.tsv`, `translations/ko.header.txt`, `translations/en.header.txt`, `tools/pictures.py`, `tools/check.py`, `tools/build.py`, `tools/package.py`, `assets/`, `tests/tools/test_pictures.py`, `tests/tools/test_font.py`, `tests/tools/test_package.py`, `tests/tools/test_export.py`

**Interfaces (Produces):**
- `Region`에 `kind`, `Region.effect -> bool`; `base`가 `r,g,b`면 그 색

- [ ] 시험: `kind`가 `text`, `effect`가 아니면 오류. 효과음의 빈 칸은 그 언어의 `.pic`에서 빠지고 PNG도 없어도 된다. 색으로 채운 바탕이 풀었을 때 같다. 번역이 쓰는 한글이 세 글꼴에 모두 있다. 묶음에 글꼴 셋과 저작권 표시 셋이 있다.
- [ ] 만들고 통과

### Task 8: 효과음 글자

**Files:** `translations/pictures.tsv`, `translations/pictures/ko/*.png`, `tools/lettering.py`, `translations/strings.tsv`

- [ ] 스펙 4장의 말을 원래 글자의 모양(기울기, 크기 변화, 테두리, 색)에 맞춰 그린다. 하나씩 원래 그림과 나란히 놓고 본다. 움직이며 작아지는 것은 원래와 같은 비율로 줄인다.
- [ ] 같은 소리가 나오는 `strings.tsv`의 줄을 그림의 말로 맞춘다. `python tools/check.py` 오류 0
- [ ] `python tests/run.py` 통과

### Task 9: 게임에서 확인

**Files:** `tests/ingame/check_menu.py`, `tests/ingame/check_window.py`, `tests/ingame/check_pictures.py`, `tests/ingame/check_glyph.py`, `tests/ingame/soak.py`

- [ ] 설정 화면의 세 줄, 글꼴이 바로 바뀌는지, 다시 켜도 그대로인지, 열째 줄에서 F9로 일본어로 바꾸기
- [ ] 효과음 네모를 모두 그려 계산한 것과 견준다. 원래 글자를 고르면 원본과 같다
- [ ] 전체 게임 시험과 오래 돌리기(글꼴과 효과음도 바꾸면서)

### Task 10: 문서

**Files:** `README.md`, `README.en.md`, `docs/README-player*.txt`, `docs/translation-guide*.md`, `docs/decisions.md`, `CONTRIBUTING.md`

- [ ] 고르는 방법, 효과음의 말을 정한 근거, 글꼴의 출처를 적고, "의성어는 원래 그림 그대로"라고 한 곳을 고친다.
