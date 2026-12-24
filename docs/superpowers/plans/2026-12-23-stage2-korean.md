# 한국어판 다듬기와 이름 입력 (2단계) 구현 계획

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** 한국어를 골랐을 때 일본어와 "을(를)"이 화면에 남지 않고, 아이템 이름을 한글로 지을 수 있고, 표의 모든 문장을 원문과 대조해 고친 첫 배포판을 만든다.

**Architecture:** 문장 조합을 `compose` 한곳으로 모아 `sprintf_s`와 DxLib의 `DrawFormatString`이 함께 쓴다. 데이터 파일에서 온 이름은 화면에 낼 때만 바꾼다. 이름 입력은 게임의 이름 입력 반복문 안에서 우리 창을 띄우고, 저장은 게임의 코드에 맡긴다. 번역은 용어표를 먼저 정한 뒤 표를 나눠 차례로 고친다.

**Tech Stack:** 1단계와 같다 (C11 llvm-mingw i686, MinHook 1.3.4, Python 3.13)

**Spec:** `docs/superpowers/specs/2026-12-23-stage2-korean-design.md`

## Global Constraints

- 1단계 계획의 제약을 그대로 따른다: 원본 파일을 바꾸거나 넣지 않는다, 고정 주소를 쓰지 않는다, 로더는 저장 파일을 읽거나 쓰지 않는다, 기록에 전체 경로를 쓰지 않는다, 사용자의 폴더는 읽기만 한다.
- 일본어를 고르면 원본과 같아야 한다. 새 기능은 모두 언어가 일본어일 때 아무 일도 하지 않는다.
- 저장 파일에 한글 코드가 들어가는 것은 이용자가 직접 지은 이름뿐이다.
- 새 기능의 함수를 찾지 못하면 그 기능만 끄고 기록에 남긴다. 게임은 켜져야 한다.
- 커밋, 푸시, 배포는 사용자가 요청할 때만 한다. 각 작업의 끝은 `python tests/run.py` 전체 통과다.
- ASBR 원문과 만화는 저장소에 넣지 않는다.

## Review Focus

1. 이름 안에 `%`나 조사 표시처럼 생긴 글자가 들어 있다 → 그대로 나온다. (작업 1)
2. 이름 입력창에서 조합 중인 글자를 확정하지 않고 Enter를 누른다 → 글자가 빠지지 않는다. (작업 3)
3. 입력창이 떠 있을 때 F9, Alt+F4, 다른 창으로 옮기기 → 게임이 멈추거나 꺼지지 않는다. (작업 3)
4. 한글 이름이 든 저장 파일을 일본어로 바꿔 불러온다 → 꺼지지 않고 한글로 보인다. (작업 3)
5. 이용자가 지은 이름이 색 이름과 우연히 같다 → 꺼지지 않는다. (작업 2)

---

### Task 1: 문장 조합과 조사

**Files:** Create `loader/src/compose.c/.h`, `tests/unit/test_compose.c` · Modify `loader/src/guard.c`, `loader/src/patterns.h`, `tools/check.py`, `tests/tools/test_check.py`

**Interfaces — Produces:**
- `int compose_format(char *dst, size_t size, const char *format, va_list args, int *cut)`: 쓴 바이트 수. `guard_format`을 대신한다.
- `size_t compose_particles(char *text)`: 조사 표시를 제자리에서 줄이고 새 길이를 돌려준다.

- [ ] 시험: 받침 있는/없는 한글, ㄹ 받침 + `(으)로`, 숫자 0~9, `DISC`·`DIO`·`BIG`·`ACT3`, `」`와 빈칸 건너뛰기, 가나, 한자는 그대로, 표시가 둘 이상인 문장, 이름 안의 `%`, 표시처럼 생긴 이름, 넘침(표시가 줄어든 뒤 칸에 맞으면 자르지 않는다)
- [ ] 실패를 본 뒤 만든다. `sprintf_s` 훅을 옮기고 `PATTERN_DRAW_FORMAT`을 더해 `DrawFormatStringToHandle`도 감싼다. 찾지 못하면 기록만 남긴다.
- [ ] `check.py`: `%`가 없는 원문에 조사 표시가 있으면 오류 `particle`
- [ ] `python tests/run.py` 통과

### Task 2: 데이터 파일에서 온 이름

**Files:** Modify `translations/strings.tsv`(169줄), `tools/tsv.py`, `tools/gen_tables.py`, `tools/export.py`, `loader/src/strings.c/.h`, `loader/src/patcher.c`, `loader/src/guard.c`, `loader/src/compose.c` · Test `tests/unit/test_strings.c`, `test_compose.c`, `tests/tools/test_export.py`, `tests/ingame/check_names.py`

**Interfaces — Produces:** `const char *strings_shown(const char *text)`: `data` 종류의 문장이면 지금 언어의 번역문, 아니면 `text` 그대로.

- [ ] 시험: 내용이 같으면 바뀐다, 다른 종류는 바뀌지 않는다, 일본어면 그대로, 90% 셈에서 빠진다
- [ ] 게임 시험: 색 이름 칸에 든 글이 문장에 한국어로 나온다. 저장 파일의 조각 45·46은 일본어 그대로다. F9로 바꾸면 따라 바뀐다.

### Task 3: 이름 입력창

**Files:** Create `loader/src/naming.c/.h`, `tests/unit/test_naming.c`, `tests/ingame/check_naming.py` · Modify `loader/src/main.c`, `ui.c`(창 그리기 공용 부분), `patterns.h`, `translations/ko.header.txt`, `loader/src/textfile.c`

**Interfaces — Produces:**
- `int naming_fill(const wchar_t *text, NameSlots *out, wchar_t *bad)`: 글자 칸을 채운다. 쓸 수 없는 글자가 있으면 0
- `int naming_install(const Image *im)`

- [ ] 시험: 20칸에 맞는 글자 수, 반각과 전각 섞기, 쓸 수 없는 글자 알리기, 앞뒤 빈칸 지우기
- [ ] 게임 시험(-10, -03): 한글 이름 짓기 → 아이템 이름과 저장 파일, Esc → 글자판 → 「직접 입력」, 빈칸, 일본어일 때 원본과 같은 화면, 창이 떠 있을 때 F9·닫기

### Task 4: disc.txt

**Files:** Modify `loader/src/winapi.c` · Test `tests/unit/test_winapi.c`, `tests/ingame/check_disc.py`

- [ ] 시험: 2바이트 글자가 쓰기 두 번에 걸쳐 나뉘어도 바르다. 일본어면 원본과 같은 바이트다.

### Task 5: 용어표와 번역 규칙

**Files:** Create `translations/glossary.tsv`, `docs/translation-guide.md` · Modify `tools/check.py`, `tests/tools/test_check.py`

- [ ] 용어표 한 줄: `ja`(전각 가타카나), `ko`, `en`, `source`(`ASBR`, `원작`, `관례`). 비교할 때 반각 가타카나와 가운뎃점은 같은 것으로 본다.
- [ ] 알림 `term`: 원문에 용어가 있는데 번역문에 정한 번역이 없다.

### Task 6: 표 전체 고치기

**Files:** Modify `translations/strings.tsv`

- [ ] 빈 문장 157개를 채운다.
- [ ] 표를 240줄씩 21묶음으로 나눠 원문과 대조해 고친다. 묶음마다 `tools/check.py` 오류 0개. 진행은 기록장에 적는다.
- [ ] 알림 `term`, `kana`를 0으로 하거나 이유를 `note`에 적는다. `may-overflow`는 짧게 고친다.
- [ ] 메뉴, 설정, 목록, 설명 화면을 실제로 띄워 넘치는 곳을 고친다.

### Task 7: 의견 접수와 배포

**Files:** Create `.github/ISSUE_TEMPLATE/*.yml`, `.github/workflows/check.yml`, `CONTRIBUTING.md` · Modify `README.md`, `docs/README-player.txt`, `translations/ko.header.txt`

- [ ] 양식 두 개, 고치는 방법, 배포 순서, 자동 검사(번역 검사와 단위 시험)
- [ ] 버전을 올리고 `python tools/package.py`

### Task 8: 마무리 확인

- [ ] `python tests/run.py --ingame` 전체, `soak.py`, 저장 파일 검사
- [ ] 설계 6장의 기준마다 결과를 적는다. `docs/decisions.md`에 정한 것을 옮긴다.
