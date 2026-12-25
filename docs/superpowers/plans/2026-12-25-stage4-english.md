# 영어 (4단계) 구현 계획

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** 게임의 글을 모두 영어로도 즐길 수 있게 한다.

**Architecture:** 로더는 이미 `diavo_lang`의 글 파일을 언어로 읽는다. 번역 표의 `en` 열을 채우고, 검사와 묶음과 안내를 영어까지 넓힌다. 로더는 시험에서 문제가 나올 때만 고친다.

**Tech Stack:** Python 3.13 도구, 1단계의 로더

**Spec:** `docs/superpowers/specs/2026-12-25-stage4-english-design.md`

## Global Constraints

- 원문(`ja`)과 한국어(`ko`)는 바꾸지 않는다.
- 게임 파일과 ASBR의 원문은 저장소에 넣지 않는다.
- 시험이 다른 사람의 서버에 접속하지 않는다.
- 커밋, 푸시, 배포는 사용자가 요청할 때만 한다. 각 작업의 끝은 `python tests/run.py` 전체 통과다.

## Review Focus

1. 여러 곳에서 쓰는 한 줄을 한 문맥에만 맞게 옮긴다 → 다른 곳에서도 말이 되어야 한다. (작업 2)
2. 이름을 게임이 견주는 줄(`never`)을 영어로 옮긴다 → 검사가 막아야 한다. (작업 1)
3. 메뉴의 좁은 자리에 긴 영어가 들어간다 → 상자 안에 있어야 한다. (작업 4)
4. 영어 Windows에서 처음 켠다 → 영어로 켜진다. `ko`만 있던 폴더에 덮어쓰면 전에 고른 언어 그대로다. (작업 3)
5. 영어로 지은 이름을 한국어나 일본어로 바꿔 본다 → 그대로 보인다. (작업 4)

---

### Task 1: 검사와 용어표

**Files:** `translations/glossary.tsv`, `tools/tsv.py`, `tools/check.py`, `tests/tools/test_check.py`

- `tsv.glossary(lang)`은 그 언어의 말이 적힌 줄만 돌려준다.
- `en`에 쓸 수 있는 글자는 ASCII `0x20~0x7E`(역슬래시 제외)와 정해 둔 기호다. 아니면 `character` 오류.
- 영어 용어는 대소문자를 가리지 않고 견준다.

- [ ] 시험을 먼저 쓰고 실패를 본다.
- [ ] 만들고 `python tests/run.py` 통과

### Task 2: 번역

**Files:** `translations/strings.tsv`의 `en` 열

- [ ] 코드 순서로 나눈 묶음마다 옮기고, 검사(칸 크기, `%`의 개수와 순서, 글자)를 통과한 것만 표에 넣는다.
- [ ] 5,296줄이 모두 차고 오류 0, 용어 알림은 하나씩 본다.
- [ ] 처음부터 끝까지 한 번 더 읽는다.

### Task 3: 묶음

**Files:** `translations/en.header.txt`, `docs/README-player-en.txt`, `tools/package.py`, `tests/tools/test_package.py`

- [ ] 묶음에 `diavo_lang/en.txt`와 `diavo_lang/README-en.txt`가 들어가고, 시험이 그것을 확인한다.

### Task 4: 게임에서 확인

**Files:** `tests/ingame/check_english.py`

- [ ] 두 판에서 영어로 켜 타이틀, 도입부, 게임 메뉴와 그 안의 화면, 설정, 이름 짓기, 던전을 돌며 그려진 글을 모은다. 일본어와 한국어가 없고 상자 안에 있다.
- [ ] 화면을 눈으로 보고 고친다.
- [ ] `python tests/run.py --ingame` 통과, 오래 돌리기

### Task 5: 문서

- [ ] `docs/translation-guide-en.md`, `README.en.md`, 의견 양식, 버전을 고치고 묶음을 만들어 검사한다.
