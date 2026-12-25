# 그림 속의 글자 (5단계) 구현 계획

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** 던전 이름, 층수, 로고, 대사 그림, 외침이 고른 언어로 나온다.

**Architecture:** 게임이 그림을 만들 때 표에 있는 네모의 내용을 확인해 언어별 작은 그림을 만들어 두고, `DrawRectGraph`가 그 네모를 그릴 때 작은 그림으로 바꿔 그린다. 저장소에는 우리 글자와 메우는 자리만 둔다.

**Tech Stack:** 1단계의 로더(C11, MinHook), Python 3.13 도구, Pillow 13

**Spec:** `docs/superpowers/specs/2026-12-25-stage5-pictures-design.md`

## Global Constraints

- 게임의 그림, ASBR의 원문은 저장소에 넣지 않는다. 시험에는 직접 만든 그림을 쓴다.
- 원문을 줄이거나 바꾸지 않는다. 이름과 용어는 공식 번역을 쓴다.
- 의성어는 원래 그림 그대로 둔다.
- 일본어에서는 원본과 점 하나까지 같다.
- 시험이 다른 사람의 서버에 접속하지 않는다.
- 푸시와 배포는 사용자가 요청할 때만 한다. 각 작업의 끝은 `python tests/run.py` 전체 통과다.

## Review Focus

1. `.pic`이 잘렸거나 숫자가 범위를 벗어난다 → 게임이 죽지 않고 그 언어의 그림만 원본이다. (작업 3)
2. 게임을 하는 중에 F9로 언어를 바꾼다 → 이미 떠 있는 그림도 바로 바뀌고, 일본어로 돌아오면 원본과 같다. (작업 6)
3. 창 크기를 바꾸거나 게임을 다시 이어 한다 → 그림이 사라지거나 까맣게 되지 않는다. (작업 6)
4. 표의 글만 고치고 그림을 다시 그리지 않는다 → 검사가 막는다. (작업 5)
5. 같은 크기의 전혀 다른 그림(다른 판)이 온다 → 건드리지 않는다. (작업 4)

---

### Task 1: 표와 `.pic`

**Files:** `translations/pictures.tsv`, `tools/pictures.py`, `tests/tools/test_pictures.py`

**Interfaces (Produces):**
- `pictures.load(path=TABLE) -> list[Region]`; `Region(id, sheet, at, size, sums, base, texts, note)`, `sheet`·`size`는 `(w, h)`, `at`은 `[(x, y), …]`, `texts`는 `{'ja': …, 'ko': …}`이고 빈 칸은 `strings.tsv`에서 채운다
- `pictures.layer(lang, id) -> Image(RGBA)`, `pictures.base(region) -> {(x, y): (sx, sy)} | 'empty' | None`
- `pictures.runs(size, base, layer) -> list[tuple]`, `pictures.encode(regions, lang) -> bytes`, `pictures.decode(bytes) -> list[dict]`
- `pictures.compose(original, base, layer) -> Image`: 게임이 만들 그림과 같은 것. 시험과 미리 보기에 쓴다

- [ ] 시험: 직접 만든 작은 표와 그림으로 `decode(encode(…))`의 점이 원래와 같다. 한 줄이 넘는 가져오기는 나뉜다. 빈 칸은 `strings.tsv`의 번역이 된다.
- [ ] 만들고 통과

### Task 2: 글자 그림

**Files:** `tools/lettering.py`, `tools/erase.py`, `translations/pictures/**`, `tests/tools/test_pictures.py`

- [ ] 시험: 표의 모든 줄에 언어마다 PNG가 있고, 크기가 네모와 같고, `Title`이 표의 글과 같고, `map`인 줄은 `base` 그림이 있으며 가져오는 자리가 모두 네모 안의 지우지 않은 점이다.
- [ ] `erase.py`로 바탕을, `lettering.py`로 글자를 그린다. 원래 그림에 얹은 미리 보기를 하나씩 눈으로 보고 고친다.

### Task 3: 로더 — `.pic` 읽기와 만들기

**Files:** `loader/src/picfile.c`, `loader/src/picfile.h`, `tests/unit/test_picfile.c`

**Interfaces (Produces):**
- `PicFile *picfile_parse(const void *bytes, size_t size)`: 어긋나면 `NULL`
- `unsigned picfile_sum(const unsigned char *pixels, int pitch, int w, int h, const unsigned char *palette)`
- `int picfile_knows(const Pic *p, unsigned sum)`
- `void picfile_draw(const Pic *p, const unsigned char *from, int pitch, const unsigned char *palette, unsigned char *to)`

- [ ] 시험: 두 네모짜리 파일을 읽는다. 어느 바이트에서 잘라도, 점 수·자리·색 번호가 넘쳐도 `NULL`이다. 원래대로·칠하기·가져오기가 맞게 그려진다. 검정이 아닌 색은 투명색이 되지 않는다.
- [ ] 만들고 통과

### Task 4: 로더 — 바꿔 그리기

**Files:** `loader/src/pictures.c`, `loader/src/pictures.h`, `loader/src/patterns.h`, `loader/src/lang.c`, `loader/src/main.c`, `tools/build.py`, `tools/package.py`, `tests/unit/test_pictures.c`, `tests/tools/test_package.py`

**Interfaces (Produces):**
- `int pictures_load(int lang, const wchar_t *path)`, `int pictures_install(const Image *im)`, `void pictures_use(int lang)`

- [ ] 시험: 가짜 `create`와 `DrawRectGraph`로, 아는 내용의 네모만 작은 그림으로 그리고 자리를 옮겨 준다. 일본어, `.pic`이 없는 언어, 내용이 다른 그림, 네모에 걸치는 그리기는 그대로다. 같은 번호의 그림이 새로 만들어지면 전의 것을 쓰지 않는다.
- [ ] 만들고 통과. 묶음에 `ko.pic`과 `en.pic`이 들어간다.

### Task 5: 검사

**Files:** `tools/check.py`, `tests/tools/test_check.py`

- [ ] 시험: 표의 글과 PNG의 `Title`이 다르면 오류, 빈 글이면 오류.
- [ ] 만들고 통과

### Task 6: 게임에서 확인

**Files:** `tests/ingame/check_pictures.py`

- [ ] 두 판에서 타이틀과 던전 입장 화면을 세 언어로 찍어 계산한 그림과 견준다. F9로 돌아오면 처음과 같다. 창 크기를 바꾼 뒤에도 같다.
- [ ] 나머지 네모를 모두 그려 보고 눈으로 본다.
- [ ] 전체 게임 시험과 오래 돌리기

### Task 7: 문서

**Files:** `README.md`, `README.en.md`, `docs/README-player*.txt`, `docs/translation-guide*.md`, `docs/decisions.md`, `CONTRIBUTING.md`

- [ ] "그림 속의 글자는 일본어로 나옵니다"를 고치고, 의성어를 그대로 둔 까닭과 그림 글자를 고치는 방법, 글꼴의 출처를 적는다.
