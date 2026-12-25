# 게임 안 업데이트, 첫 실행, 세이브, 여러 버전 (8단계) 구현 계획

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** 새 번역을 게임 안에서 받아 바꾸고, 처음 켤 때 언어를 고르고, 버전이 다른 세이브를 이어 하고, 가진 옛 버전을 골라 켠다.

**Architecture:** 받기·확인·풀기·바꾸기를 게임과 상관없는 작은 모듈로 나누어 단위 시험으로 굳히고, `update.c`가 그것들을 이어 창으로 보여 준다. 첫 실행 창, 세이브 바꾸기, 버전 창은 게임의 첫 명령 전에 `loader_init`에서 끝낸다.

**Tech Stack:** 로더(C11, MinHook, WinHTTP, bcrypt), Python 3.13 도구

**Spec:** `docs/superpowers/specs/2026-12-26-stage8-update-design.md`

## Global Constraints

- 업데이트가 쓰는 것은 `winmm.dll`과 `diavo_lang/` 바로 아래의 정해진 이름뿐이다. 세이브(`0*.dat`), `settings.ini`, `log.txt`, 게임 파일은 건드리지 않는다.
- 서명이 맞지 않으면 설치하지 않고, GitHub 페이지를 열라고 권하지도 않는다.
- 플레이어가 누르지 않으면 설치하지 않는다. 「업데이트 확인」이 꺼져 있거나 첫 실행 창을 닫기 전이면 접속하지 않는다.
- 저장소와 배포 파일에 어떤 버전의 게임 파일도 넣지 않는다.
- 시험은 다른 사람의 서버와 GitHub에 접속하지 않는다. 시험 중에 이용자의 브라우저를 열지 않는다.
- 비밀 열쇠와 그 내용은 저장소, 기록, 출력 어디에도 나오지 않는다.
- 일본어에서는 원본과 점 하나까지 같다. 푸시와 배포는 사용자가 요청할 때만 한다. 각 작업의 끝은 `python tests/run.py` 전체 통과다.

## Review Focus

1. 받은 압축 파일이 잘렸거나, 이름에 `..`, `\`, `:`이 있거나, 크기를 속인다 → 아무것도 바뀌지 않는다. (작업 2, 4)
2. 파일을 바꾸는 중간에 하나가 잠겨 있다 → 앞에서 바꾼 것까지 모두 되돌아온다. (작업 4)
3. `ko.txt`를 직접 고친 사람이 업데이트한다 → 고친 파일이 `mine`에 남는다. (작업 4)
4. 인터넷이 안 되거나 서버가 대답하지 않는다 → 게임은 늦어지지 않고, 자동 확인은 조용히 넘어간다. (작업 5, 8)
5. 세이브를 바꾸다가 복사할 자리가 없다 → 세이브는 그대로다. (작업 9)

---

### Task 1: 해시와 서명

**Files:** `loader/src/crypt.c`, `loader/src/crypt.h`, `tools/sign.py`, `tests/unit/test_crypt.c`, `tests/tools/test_sign.py`

**Interfaces (Produces):**
- `int crypt_sha256(const void *data, size_t size, unsigned char out[32])`, `int crypt_md5(const void *, size_t, unsigned char out[16])`
- `int crypt_signed(const void *data, size_t size, const unsigned char sign[64], const unsigned char key[64])`: 맞으면 1
- `sign.new() -> bytes`(비밀 104바이트), `sign.public(secret) -> bytes`(64바이트), `sign.sign(secret, data) -> bytes`(64바이트), `sign.load() -> bytes | None`, `sign.save(secret)`
- 명령: `python tools/sign.py --new`(이미 있으면 거절하고 공개 열쇠만 보여 준다), `--backup <파일>`

- [ ] 시험: 빈 글과 `abc`의 SHA-256·MD5가 알려진 값과 같다. 시험용 열쇠로 서명한 글은 맞고, 글이나 서명이나 열쇠의 한 비트만 바뀌어도 틀리다. 파이썬에서 저장한 비밀 열쇠 파일에 열쇠 바이트가 그대로 들어 있지 않다.
- [ ] 만들고 통과. 진짜 열쇠를 만들어 공개 열쇠를 `loader/src/source.c`에 적는다(작업 5)

### Task 2: 압축 풀기

**Files:** `loader/src/zip.c`, `loader/src/zip.h`, `tests/unit/test_zip.c`

**Interfaces (Produces):**
- `int inflate_raw(const unsigned char *in, size_t in_size, unsigned char *out, size_t out_size)`: 정확히 `out_size`바이트가 나오면 1
- `typedef struct { char name[80]; const unsigned char *packed; size_t packed_size, size; unsigned crc; int deflated; } ZipEntry;`
- `int zip_list(const unsigned char *zip, size_t size, ZipEntry *out, int cap)`: 항목 수, 읽을 수 없으면 -1
- `unsigned char *zip_unpack(const ZipEntry *e)`: `malloc`한 것. CRC가 다르면 NULL

- [ ] 시험: 파이썬 `zlib`이 만든 세 가지 묶음(저장, 고정 허프만, 동적 허프만)이 풀린다. 지금 배포 파일 전체가 `zipfile`로 푼 것과 같다. 아무 자리나 자르거나 한 바이트를 바꾼 것 3,000가지에서 멈추거나 범위를 벗어나지 않는다. 크기를 속인 것, 암호가 걸린 것, 64비트 형식은 거절한다.
- [ ] 만들고 통과

### Task 3: update.txt와 version.txt

**Files:** `loader/src/news.c`, `loader/src/news.h`, `tests/unit/test_news.c`, `tools/package.py`, `docs/news.txt`, `tests/tools/test_package.py`

**Interfaces (Produces):**
- `typedef struct { wchar_t version[24]; char file[80]; unsigned size; unsigned char sha256[32]; wchar_t notes[4][80]; int note_count; } News;`
- `NewsStatus news_parse(const char *text, size_t size, const unsigned char key[64], const char *language, News *out)`: `NEWS_OK`, `NEWS_BROKEN`(서명이 틀린 것 포함), `NEWS_OTHER_FORMAT`
- `int version_compare(const wchar_t *a, const wchar_t *b)`: 숫자끼리. `2026.12.10 > 2026.12.9`
- `typedef struct { wchar_t version[24]; struct { char name[80]; unsigned char sha256[32]; } files[64]; int count; } Installed;`, `int installed_parse(const char *, size_t, Installed *)`
- `package.make()`가 `diavo_lang/version.txt`를 묶음에 넣고, `package.announce(zip, secret) -> bytes`가 `update.txt`의 내용을 만든다

- [ ] 시험(C): 그 언어의 소식을 넉 줄까지 읽고, 없으면 영어, 그것도 없으면 빈 채다. 서명 줄이 없거나 뒤에 글이 더 있으면 틀린 것이다. 다른 형식 번호는 서명이 맞을 때만 `NEWS_OTHER_FORMAT`이다.
- [ ] 시험(파이썬): `docs/news.txt`의 버전이 번역 버전과 다르면 묶음을 만들지 않는다. `version.txt`의 해시가 묶음 안의 파일과 맞는다. 같은 소스에서 언제나 같은 묶음이 나온다. 열쇠가 없으면 `update.txt`를 만들지 않고 알린다.
- [ ] 만들고 통과

### Task 4: 바꾸고 되돌리기

**Files:** `loader/src/install.c`, `loader/src/install.h`, `tests/unit/test_install.c`

**Interfaces (Produces):**
- `int install_name_ok(const char *name)`
- `InstallStatus install_zip(const wchar_t *home, const unsigned char *zip, size_t size, int *mine)`: `INSTALL_OK`, `INSTALL_BAD`, `INSTALL_CANNOT_WRITE`. `home`은 `\`로 끝난다. `mine`은 옮겨 둔 고친 파일의 수
- `void install_clean(const wchar_t *home)`

- [ ] 시험: 임시 폴더에서. 보통의 업데이트 뒤 세이브·`settings.ini`·`my-ko.txt`·`log.txt`는 바이트까지 그대로다. 고친 `ko.txt`는 `mine`에 있다. 옛 `version.txt`에만 있는 고치지 않은 파일은 지워지고, 고친 것은 남는다. 실행 중처럼 잡혀 있는 파일(읽기와 이름 바꾸기만 허락)도 바뀐다. 이름도 바꿀 수 없게 잡힌 파일이 있으면 전부 되돌아오고 `INSTALL_CANNOT_WRITE`다. 나쁜 이름이 하나라도 있으면 아무것도 쓰지 않는다. 같은 내용이면 손대지 않는다.
- [ ] 만들고 통과

### Task 5: 받기

**Files:** `loader/src/net.c`, `loader/src/net.h`, `loader/src/source.c`, `tests/unit/test_net.c`, `tools/build.py`

**Interfaces (Produces):**
- `typedef struct { wchar_t host[64]; unsigned short port, secure; unsigned char key[64]; wchar_t path[160]; } Source; extern const Source update_source;`
- `typedef struct { volatile LONG got, total, cancel; } NetProgress;`
- `unsigned char *net_get(const Source *from, const wchar_t *path, size_t cap, size_t *size, NetProgress *p)`: `malloc`한 것. 200이 아니거나, `cap`보다 크거나, 취소하면 NULL

- [ ] 시험: 시험 안에서 연 127.0.0.1의 작은 서버로. 그대로 받는다, 302를 따라간다, 404는 NULL, `cap`을 넘으면 NULL, 받는 중에 취소하면 1초 안에 NULL, 대답하지 않으면 정한 시간 안에 NULL.
- [ ] 만들고 통과. 진짜 GitHub의 2026.12.4 묶음을 한 번 받아 해시를 견준다(손으로)

### Task 6: 고르는 창과 말

**Files:** `loader/src/dialog.c`, `loader/src/dialog.h`, `loader/src/textfile.h`, `loader/src/textfile.c`, `loader/src/lang.c`, `translations/ko.header.txt`, `translations/en.header.txt`, `tests/unit/test_lang.c`, `tests/tools/test_translations.py`

**Interfaces (Produces):**
- `typedef struct { const wchar_t *text, *side; } DialogRow;`
- `typedef struct { const wchar_t *title, *small, *body, *foot; const DialogRow *rows; int count, selected; const wchar_t *(*tick)(int *answer); } Dialog;`
- `int dialog_run(HWND owner, const Dialog *d)`: 고른 줄, 닫으면 -1. `tick`은 0.1초마다 불러 `small`을 바꾸고, `*answer`를 정하면 창을 닫는다. 줄이 12개를 넘으면 고른 줄을 따라 움직인다
- 새 이름표 26개(`LABEL_UPDATE_…`, `LABEL_SAVES_…`, `LABEL_SHELF_…`, `LABEL_ON`, `LABEL_OFF`, `LABEL_OK`, `LABEL_LATER`, `LABEL_CANCEL`)

- [ ] 시험: 한국어와 영어 머리말에 모든 이름표가 있다. 일본어와, 머리말에 없는 언어(영어로)에서도 빈 말이 없다. 가장 긴 창이 640픽셀을 넘지 않는다.
- [ ] 만들고 통과

### Task 7: 폴더, 다시 켜기, 첫 실행 창

**Files:** `loader/src/folder.c`, `loader/src/folder.h`, `loader/src/relaunch.c`, `loader/src/relaunch.h`, `loader/src/main.c`, `loader/src/ui.c`, `loader/src/ui.h`, `loader/src/lang.c`, `loader/src/lang.h`, `tests/ingame/harness.py`, `tests/ingame/check_first.py`

**Interfaces (Produces):**
- `void folder_find(HINSTANCE self)`, `const wchar_t *folder_here(const wchar_t *name)`(DLL이 있는 폴더), `const wchar_t *folder_home(const wchar_t *name)`(`diavo_lang`이 있는 폴더), `const wchar_t *folder_lang(const wchar_t *name)`, `int folder_shelved(void)`
- `int relaunch(const wchar_t *exe)`, `void relaunch_wait(void)`
- `int lang_is_chosen(void)`, `void ui_first(void)`
- 시험 도구: `Game(..., first=False)`는 `settings.ini`에 한국어와 「업데이트 확인」 끔을 적어 두고, `first=True`는 배포한 그대로 켠다. `Game.follow()`는 다시 켜진 프로세스를 이어서 다룬다

- [ ] 시험(게임): 설정이 없으면 게임 창보다 먼저 언어 창이 뜬다. 세이브가 있어도 뜬다. 日本語를 고르면 처음 화면부터 일본어고 다시 켜면 뜨지 않는다. Esc로 닫아도 그때의 언어로 정해지고 다시 뜨지 않는다. `settings.ini`에 없는 언어가 적혀 있으면 뜬다.
- [ ] 만들고 통과

### Task 8: 업데이트 창

**Files:** `loader/src/update.c`, `loader/src/update.h`, `loader/src/menu.c`, `loader/src/menu.h`, `loader/src/ui.c`, `tests/ingame/check_update.py`, `tests/ingame/server.py`

**Interfaces (Produces):**
- `void update_start(void)`, `void update_idle(HWND window)`, `void update_ask(HWND window)`, `int update_checks(void)`, `void update_set_checks(int on)`
- `int menu_on_title(void)`: 타이틀 메뉴의 넷째 줄이 0.3초 안에 그려졌는지

- [ ] 시험(게임): 새 판이 있으면 타이틀에서 창이 뜨고, 누르면 받아 바꾸고, 다시 켜면 새 판이다. 세이브와 설정은 바이트까지 같다. 「나중에」 뒤 같은 날 다시 켜면 묻지 않는다. 끄면 서버에 접속하지 않는다. 최신이면 아무것도 뜨지 않는다. 서명이 틀리면 자동 확인은 조용하고, 「지금 확인」은 설치하지 않았다고 알린다. 서버가 없으면 자동 확인은 조용하고, 「지금 확인」은 연결하지 못했다고 알린다. 받는 중에 취소할 수 있다. 던전이나 집에서는 저절로 뜨지 않는다. -03에서도 된다.
- [ ] 만들고 통과

### Task 9: 세이브 바꾸기

**Files:** `loader/src/saves.c`, `loader/src/saves.h`, `loader/src/main.c`, `tests/unit/test_saves.c`, `tests/ingame/check_convert.py`

**Interfaces (Produces):**
- `int saves_record(unsigned built)`: 80, 76, 모르면 0
- `unsigned char *saves_convert(const unsigned char *data, size_t size, int record, size_t *out_size)`: 바꿀 것이 아니면 NULL
- `int saves_fix(const wchar_t *folder, const wchar_t *kept, int record)`: 바꾼 세이브의 수. 복사하지 못하면 바꾸지 않고 -1

- [ ] 시험(단위): -03 → -10 → -03이 처음과 같다. 표의 자리마다 맞게 간다. 255를 넘으면 255다. 다른 크기의 파일은 건드리지 않는다. 복사할 폴더를 만들 수 없으면 원래 파일이 그대로다.
- [ ] 시험(게임): -10의 던전 세이브를 -03에, -03에서 만든 것을 -10에 넣고 켜면 알림이 뜨고 이어진다. 메모리의 300칸이 원래와 같다. 같은 버전의 세이브에서는 뜨지 않는다. 바꾼 세이브로 층을 옮기고 저장해도 꺼지지 않는다.
- [ ] 만들고 통과

### Task 10: 버전 창

**Files:** `docs/versions.tsv`, `tools/gen_tables.py`, `loader/src/shelf.c`, `loader/src/shelf.h`, `loader/src/main.c`, `tests/unit/test_shelf.c`, `tests/tools/test_versions.py`, `tests/ingame/check_versions.py`

**Interfaces (Produces):**
- `typedef struct { unsigned char md5[16]; const char *version, *date; int translated; } Build; const Build *build_known(const unsigned char md5[16])`
- `typedef struct { wchar_t path[260], name[64]; const Build *build; } ShelfEntry; int shelf_list(const wchar_t *home, ShelfEntry *out, int cap)`
- `int shelf_run(void)`: 다른 버전을 켰으면 1

- [ ] 시험(단위): `versions` 안의 `diavo.exe`, `diavoH.exe`를 찾고 다른 파일은 무시한다. 같은 폴더에 둘이면 이름 뒤에 구별이 붙는다. 해시를 적어 두고 파일이 바뀌면 다시 잰다.
- [ ] 시험(도구): 표의 해시가 겹치지 않고 날짜와 크기의 모양이 맞다.
- [ ] 시험(게임): -10 폴더의 `versions`에 -03을 넣으면 창이 뜨고, 고르면 -03이 한국어로 켜지고, 세이브가 그 폴더에 생긴다. 다음에 켜면 커서가 -03에 있다. 지원하지 않는 실행 파일도 안내창 없이 켜진다. 남의 `winmm.dll`은 그대로다. `versions` 안에서 업데이트하면 두 곳의 `winmm.dll`이 모두 바뀐다.
- [ ] 만들고 통과

### Task 11: 안내와 버전

**Files:** `README.md`, `README.en.md`, `docs/README-player.txt`, `docs/README-player-en.txt`, `docs/decisions.md`, `CONTRIBUTING.md`, `translations/*.header.txt`, `loader/src/version.h`, `docs/news.txt`

- [ ] 번역 2026.12.5, 로더 0.4. 받는 법을 「최신판만」과 「여러 버전」으로 나눈다. 무엇을 언제 어디에 접속하는지와 끄는 법을 적는다. 배포하는 차례에 `update.txt`와 서명을 더한다.
- [ ] `python tools/check.py` 오류 0, `python tests/run.py --ingame` 전체 통과, `tools/package.py`의 Defender 검사 통과
- [ ] 커밋. 배포는 사용자에게 묻는다
