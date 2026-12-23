# 번역 로더와 F9 언어 창 (1단계) 구현 계획

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 원본 `diavo.exe` 옆에 놓기만 하면 한국어로 나오고, F9로 한국어와 일본어를 켜 둔 채 바꿀 수 있는 번역 로더를 만든다.

**Architecture:** 게임이 정적으로 불러오는 `winmm.dll` 자리에 32비트 대리 DLL을 놓는다. DLL은 실행 파일의 진입점을 잠깐 가로채 준비를 끝내고, `.reloc` 표를 따라 문장 참조를 번역문으로 바꾼다. 한글은 DxLib이 부르는 `GetGlyphOutlineW`에서 글자 단위로 그린다. 번역은 `translations/strings.tsv` 하나에서 만들어 `ko.txt`로 배포한다.

**Tech Stack:** C11 (llvm-mingw 20261215 ucrt, i686), MinHook 1.3.4, Python 3.13 도구(capstone, fonttools, pillow), 표준 `unittest`

**Spec:** `docs/superpowers/specs/2026-12-23-multilang-loader-design.md`

## Global Constraints

- `diavo.exe`, `data.dat` 등 원본 파일은 바꾸지 않고, 저장소에도 배포 파일에도 넣지 않는다. ASBR 원문 데이터와 만화도 넣지 않는다.
- Windows 10·11, 게임은 0.16 -10과 -03을 지원한다. 파일 크기·버전 문자열·고정 주소로 판별하지 않는다.
- 로더는 저장 파일을 읽거나 쓰지 않는다. 저장 파일에 한글 코드가 들어가면 안 된다.
- 실행 파일 압축, 코드 숨기기, 자동 다운로드를 넣지 않는다.
- 기록 파일에 전체 경로를 쓰지 않는다.
- 사용자의 폴더(`Downloads/…`)는 읽기만 한다. 시험은 임시 폴더의 복사본으로 하고, 키는 게임 프로세스 안에만 넣는다.
- **커밋·푸시·공개는 사용자가 요청할 때만 한다.** 그래서 각 작업의 끝은 커밋 대신 `python tests/run.py` 전체 통과다.
- 저장소 경로에 공백과 작은따옴표가 있다. 외부 프로그램은 반드시 인자 목록(`subprocess.run([...])`)으로 부른다.

## Review Focus

설계에 직접 적혀 있지 않지만 사용자가 겪기 쉬운 것들. 괄호 안 작업에 시험을 넣는다.

1. 메모장에서 `ko.txt`를 ANSI(949)나 UTF-16으로 저장한다 → 그대로 읽혀야 한다. (작업 4)
2. `hangul.otf`가 지워졌거나 손상됐다 → □ 대신 맑은 고딕으로 나온다. (작업 3)
3. 언어 창이 열린 채 Alt+F4나 창 닫기를 누른다 → 언어 창만 닫히고 게임은 정상이다. (작업 9)
4. 번역 줄에 탭 대신 공백을 넣거나, 같은 문장을 두 번 적는다 → 잘못된 줄만 일본어로 나오고 줄 번호가 기록된다. 중복은 마지막 줄이 이긴다. (작업 4)
5. Windows 언어가 한국어도 일본어도 아니다 → 영어 파일이 있으면 영어, 없으면 일본어로 시작한다. (작업 8)

## 파일 구조

```
loader/src/
  main.c        DllMain, 진입점 가로채기, 준비 순서, 상태 판정
  image.c/.h    실행 파일 구조: 구역, .reloc, 가져오기 표, 바이트 모양 찾기
  codes.c/.h    한글 코드표와 글자 변환
  textfile.c/.h ko.txt 해석
  strings.c/.h  문장 열쇠 표와 언어별 문장
  patcher.c/.h  문장 참조와 던전 이름 칸 교체
  guard.c/.h    strcpy_s·strcat_s·sprintf_s 감싸기, 이름표 칸 기록
  glyph.c/.h    한글 그리기
  hooks.c/.h    GetProcAddress 가로채기와 가져오기 표 교체
  lang.c/.h     현재 언어, 전환, settings.ini
  ui.c/.h       F9 언어 창
  winapi.c/.h   창 제목, 대화상자, 파일 이름
  log.c/.h      log.txt
loader/proxy/winmm_exports.txt     넘겨줄 함수 목록
loader/third_party/minhook/        MinHook 1.3.4 원본 (BSD 2-Clause)
translations/   strings.tsv, codes.tsv, ko.header.txt
assets/         hangul.otf, OFL.txt
tools/          build.py, gen_proxy.py, gen_tables.py, codes.py, tsv.py, analyze.py, check.py, export.py, make_font.py, package.py
tests/          run.py, unit/*.c, tools/test_*.py, ingame/*.py
build/          만들어진 파일 (저장소에 넣지 않음)
```

개발 도구는 저장소 밖 `%LOCALAPPDATA%\diavolo-dev\`에 둔다. `DIAVO_DEV`로 바꿀 수 있다.

---

### Task 1: 개발 환경과 대리 DLL

**Files:**
- Create: `.gitignore`, `tools/build.py`, `tools/gen_proxy.py`, `loader/proxy/winmm_exports.txt`, `loader/src/main.c`, `tests/run.py`, `tests/unit/test.h`, `tests/unit/test_proxy.c`, `tests/ingame/harness.py`, `tests/ingame/check_start.py`

**Interfaces:**
- Produces: `python tools/build.py [--tests]` → `build/dist/winmm.dll`, `build/tests/*.exe`
- Produces: `python tests/run.py` → 단위 시험과 도구 시험을 모두 돌리고 실패가 있으면 1로 끝난다. `--ingame`을 주면 게임 시험도 돌린다
- Produces: `tests/unit/test.h`의 `CHECK(식)`, `CHECK_STR(a, b)`, `CHECK_INT(a, b)`, `TEST_MAIN(함수…)`
- Produces: `harness.Game(build, files=dict)` — `build`는 `'10'`/`'03'`/`'kr'`. 임시 복사본을 만들고 로더를 넣어 실행한다. 메서드 `wait_menu()`, `tap(*keys)`, `post_key(vk)`, `shot(path)`, `title()`, `read(rva, n)`, `alive()`, `exit_code()`, `close()`

- [ ] **Step 1: llvm-mingw 받기.** `llvm-mingw-20261215-ucrt-x86_64.zip`, SHA-256 `3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797`. 해시가 다르면 중단한다. `i686-w64-mingw32-clang --version`이 나오면 통과.
- [ ] **Step 2: 실패하는 시험 쓰기** (`test_proxy.c`, 32비트 실행 파일이 `build/dist/winmm.dll`을 불러온다)

```c
static void exports_are_complete(void) {   /* 목록의 이름 192개와 번호 2번이 모두 있다 */
    for (int i = 0; i < EXPORT_COUNT; i++) CHECK(GetProcAddress(proxy, EXPORT_NAMES[i]) != NULL);
    CHECK(GetProcAddress(proxy, (LPCSTR)2) != NULL);
}
static void calls_reach_the_system_dll(void) {
    DWORD a = proxy_timeGetTime(), b = system_timeGetTime();
    CHECK(b - a < 50);
    CHECK_INT(proxy_mciSendStringA("play nosuchalias", 0, 0, 0), system_mciSendStringA("play nosuchalias", 0, 0, 0));
}
```

- [ ] **Step 3: 실행해 실패 확인.** `python tests/run.py` → DLL이 없어 실패
- [ ] **Step 4: 구현.** `gen_proxy.py`가 목록에서 함수마다 `jmp dword ptr [표 + 4*i]` 한 줄짜리 껍데기와 `.def`를 만든다. 표의 처음 값은 "진짜 주소를 찾아 채우고 다시 뛰는" 공용 코드다. 진짜 DLL은 `GetSystemDirectoryW` 경로로 연다. `DllMain`에서는 아무 DLL도 열지 않는다.
- [ ] **Step 5: 통과 확인.** `python tests/run.py` → 모두 통과
- [ ] **Step 6: 게임 시험.** `check_start.py`: -10과 -03 원본 복사본에 DLL만 넣고 타이틀 메뉴까지 간다. 통과 조건은 `alive()`와 메뉴 도달, `diavo.exe`·`data.dat` 해시가 그대로인 것. 사용자의 화면과 키보드를 방해하지 않도록 창은 화면 밖이나 별도 데스크톱에 두고 소리를 끈다.

### Task 2: 한글 코드표

**Files:**
- Create: `tools/codes.py`, `tools/gen_tables.py`, `translations/codes.tsv`, `loader/src/codes.c`, `loader/src/codes.h`, `tests/unit/test_codes.c`, `tests/tools/test_codes.py`

**Interfaces:**
- Produces (Python): `codes.TABLE: dict[str, bytes]`, `codes.encode(text) -> bytes` (쓸 수 없으면 `codes.Unencodable`, `.char`에 글자), `codes.decode(data) -> str`
- Produces (C):

```c
int     codes_encode_char(wchar_t ch, unsigned char out[2]);      /* 한글이면 1 */
wchar_t codes_decode_pair(unsigned char lead, unsigned char trail);  /* 우리 코드가 아니면 0 */
wchar_t codes_hangul_from_wide(wchar_t ch);                       /* DxLib이 넘긴 글자 → 한글, 아니면 0 */
int     codes_from_wide(const wchar_t *src, char *dst, int cap);  /* 바이트 수. 쓸 수 없는 글자 -1, 칸 부족 -2 */
int     codes_to_wide(const char *src, int len, wchar_t *dst, int cap);
size_t  codes_fit(const char *src, size_t max);                   /* 글자를 쪼개지 않는 앞부분의 길이 */
```

- `codes.tsv`는 `글자<탭>코드(16진 4자리)` 2,350줄. KS X 1001 순서. 앞 1,870자는 `F040`부터, 뒤 480자는 `E040`부터 게임이 쓰지 않는 제2수준 한자 자리. 둘째 바이트 `5C`는 건너뛴다. 한 번 만든 뒤에는 뒤에 추가만 한다.

- [ ] **Step 1: 실패하는 시험 쓰기**

```python
def test_table_is_frozen(self):
    self.assertEqual(len(codes.TABLE), 2350)
    self.assertEqual(codes.TABLE['가'], b'\xf0\x40')
    self.assertEqual(len(set(codes.TABLE.values())), 2350)
    self.assertFalse([k for k, v in codes.TABLE.items() if v[1] == 0x5c])
    self.assertEqual(sha256_of_rows(codes.TABLE), FROZEN)      # 순서가 바뀌면 실패한다
def test_borrowed_kanji_never_appear_in_game_text(self):       # strings.tsv의 일본어 전체와 대조 (작업 5에서 표가 생기면 켜진다)
```

```c
CHECK_INT(codes_from_wide(L"가a힝、", buf, 32), 7);  codes_to_wide(buf, -1, w, 32);  CHECK(!wcscmp(w, L"가a힝、"));
CHECK_INT(codes_from_wide(L"뷁", buf, 32), -1);        /* 완성형에 없는 글자 */
CHECK_INT(codes_from_wide(L"가가", buf, 4), -2);        /* 끝 표시까지 5바이트가 필요하다 */
CHECK_INT((int)codes_fit("\xf0\x40\xf0\x41", 3), 2);
CHECK(codes_from_wide(L"A·B〜C", buf, 32) > 0);         /* 흔한 다른 모양의 기호는 일본어 코드의 같은 기호로 바꾼다 */
```

- [ ] **Step 2: 실패 확인 → Step 3: 구현.** 932 변환은 `MultiByteToWideChar`/`WideCharToMultiByte`를 쓴다. 기호 치환: `·`·`‧`→`・`, `〜`→`～`, `—`→`―`, `−`→`－`.
- [ ] **Step 4: 통과 확인.** `python tests/run.py`

### Task 3: 진입점, 가로채기, 한글 그리기

위험이 가장 큰 부분이라 앞에 둔다. 번역 없이도 화면으로 확인할 수 있다.

**Files:**
- Create: `loader/src/image.c/.h`, `hooks.c/.h`, `glyph.c/.h`, `log.c/.h`, `loader/third_party/minhook/*`, `tests/unit/test_image.c`, `tests/unit/test_glyph.c`, `tests/ingame/check_glyph.py`
- Modify: `loader/src/main.c`

**Interfaces:**
- Produces:

```c
typedef struct { unsigned char *base; unsigned text, text_size, rdata, rdata_size, data, data_size, reloc, reloc_size; } Image;
int    image_open(Image *im, void *module);                                /* 32비트이고 네 구역이 있으면 1 */
void  *image_find(const Image *im, const char *pattern, int *count);       /* "8B FF ?? 55" 모양. count에 찾은 수 */
void **image_import(const Image *im, const char *dll, const char *name);   /* 가져오기 표의 칸 */
int    hooks_install(const Image *im);                                     /* GetProcAddress 칸을 바꾼다 */
void   hooks_override(const char *api, void *replacement, void **original);
int    glyph_load_font(const wchar_t *otf_path, const wchar_t *family);     /* 실패하면 맑은 고딕을 쓴다 */
void   glyph_set_metrics(int size_percent, int width_percent, int shift);  /* 기본 100, 100, 0 */
void   log_line(const char *fmt, ...);
```

- [ ] **Step 1: 실패하는 시험 쓰기.** `test_image.c`는 원본 실행 파일이 있을 때만 돌고, 없으면 건너뛰었다고 출력한다.

```c
CHECK(image_open(&im, map_exe(EXE_10)));
CHECK(image_find(&im, PATTERN_STRCPY_S, &n) == im.base + 0x31f49f);  CHECK_INT(n, 1);   /* -03은 0x31ca9f */
CHECK(image_find(&im, PATTERN_STRCAT_S, &n) == im.base + 0x31fb55);  CHECK_INT(n, 1);   /* -03은 0x31d156 */
CHECK(image_find(&im, PATTERN_SPRINTF_S, &n) == im.base + 0x1060);   CHECK_INT(n, 1);   /* -03도 0x1060 */
CHECK(image_import(&im, "KERNEL32.dll", "GetProcAddress") != NULL);
```

`test_glyph.c`: 한글 글꼴이 없는 경로를 주면 `glyph_load_font`가 0을 돌려주고, 그 뒤에도 `가`의 외곽선 크기가 0보다 크다.

- [ ] **Step 2: 실패 확인 → Step 3: 구현.**
  - 진입점: `DllMain`에서 진입점 5바이트를 `jmp`로 바꾸고, 뛰어든 코드가 원래 바이트를 되돌린 뒤 `loader_init()`을 부르고 진입점으로 돌아간다.
  - `GetOEMCP`는 932를 돌려준다.
  - `GetGlyphOutlineW`: 한글 코드면 지금 글꼴의 `LOGFONTW`를 읽어 같은 굵기의 한글 글꼴을 고르고(크기별로 한 번만 만든다) 진짜 한글로 요청한 뒤 원래 글꼴로 되돌린다.
- [ ] **Step 4: 통과 확인.** `python tests/run.py`
- [ ] **Step 5: 화면 확인.** `check_glyph.py`: 시험용 환경 변수 없이, 게임 메모리의 메뉴 문장을 한글 코드로 바꿔 넣고 캡처한다. 한글과 일본어의 밑선이 맞고 줄이 겹치지 않는지 눈으로 본다. 어긋나면 `glyph_set_metrics`의 기본값을 정한다. 그래도 안 되면 설계 7.5의 "글꼴 전체 교체"로 바꾸고 설계 문서에 적는다.

### Task 4: 번역 파일 읽기

**Files:**
- Create: `loader/src/textfile.c/.h`, `loader/src/strings.c/.h`, `tests/unit/test_textfile.c`, `tests/unit/test_strings.c`

**Interfaces:**
- Consumes: `codes_from_wide`
- Produces:

```c
typedef struct { char *ja, *text; } TextRow;                  /* 게임에서 쓰는 바이트 */
typedef struct { int line; const char *reason; } TextError;   /* reason: "no tab", "unknown character", "empty japanese" */
typedef struct {
    char code[16]; wchar_t name[64], version[32], font[64], ui_help[128];
    int size_percent, width_percent, shift;
    TextRow *rows; int count; TextError errors[100]; int error_count;
} TextFile;
TextFile *textfile_parse(const void *bytes, size_t size);     /* 머리말에 language가 없으면 NULL */
int  strings_add(const TextFile *file);                       /* 언어 번호 1부터. 0은 항상 일본어 */
int  strings_count(void);
int  strings_find(const char *ja);                            /* 열쇠 번호, 없으면 -1 */
const char *strings_text(int lang, int key);                  /* 번역이 없으면 일본어 */
void strings_register(int key, const char *original);         /* 실행 파일 안의 원문 주소 */
int  strings_key_of(const char *pointer);                     /* 원문이나 번역문의 시작 주소 → 열쇠, 아니면 -1 */
enum { KIND_TEXT, KIND_PUSH, KIND_NEVER }; int strings_kind(const char *ja);
```

- 형식: 맨 앞의 `# key: value`들이 머리말. 그 뒤는 `일본어<탭>번역`. `\n` `\t` `\\`를 푼다. 빈 줄은 건너뛴다. 줄 끝은 CRLF와 LF 모두 받는다.
- 글자 방식: UTF-8(BOM 유무 모두), UTF-16LE(BOM 있음), 그 밖에 UTF-8로 풀리지 않으면 949.

- [ ] **Step 1: 실패하는 시험 쓰기**

```c
f = parse("# language: ko\n# name: 한국어\n冒険に出る\t모험 떠나기\n");      CHECK_INT(f->count, 1);
f = parse(HEAD "あ\t가\r\nい  나\n\t다\nう\t뷁\nあ\t라\n");                    /* 공백, 빈 원문, 없는 글자, 중복 */
CHECK_INT(f->error_count, 3);  CHECK_INT(f->errors[0].line, 2 + HEAD_LINES);  CHECK_TEXT(lookup(f, "あ"), "라");
CHECK(same_rows(parse(utf8_file), parse(utf8_bom_file)));  CHECK(same_rows(parse(utf8_file), parse(utf16_file)));
CHECK_TEXT(lookup(parse(cp949_file), "A"), "가나");                             /* ANSI로 저장해도 읽힌다 */
CHECK(parse("冒険に出る\t모험\n") == NULL);
CHECK_INT(strings_kind(SJIS("白")), KIND_NEVER);  CHECK_INT(strings_kind(SJIS("赤")), KIND_PUSH);
CHECK_INT(strings_kind(SJIS("話文テスト")), KIND_NEVER);  /* 앞부분 규칙 */
strings_register(k, original);  CHECK_INT(strings_key_of(original), k);  CHECK_INT(strings_key_of(strings_text(1, k)), k);
CHECK_INT(strings_key_of(strings_text(1, k) + 2), -1);
```

일본어를 ANSI(949)로 저장하면 한자 일부는 사라진다. 그런 줄은 어떤 원문과도 맞지 않아 일본어로 나오고, 맞는 줄은 그대로 쓰인다.

- [ ] **Step 2: 실패 확인 → Step 3: 구현.** `never`와 `push` 목록은 `gen_tables.py`가 `strings.tsv`에서 뽑아 만든 `rules.inc`를 쓴다. 표가 생기는 작업 5 전에는 설계 7.3의 목록으로 시작한다. `話文`·`行橙`은 앞부분 규칙으로 코드에 둔다.
- [ ] **Step 4: 통과 확인.** `python tests/run.py`

### Task 5: 번역 표와 도구

**Files:**
- Create: `tools/tsv.py`, `tools/analyze.py`, `tools/check.py`, `tools/export.py`, `translations/strings.tsv`, `translations/ko.header.txt`, `tests/tools/test_tsv.py`, `test_check.py`, `test_export.py`, `test_translations.py`
- Create (한 번 쓰고 지움): `tools/import_kr.py`

**Interfaces:**
- Consumes: `codes.encode`
- Produces: `tsv.Row(id, ja, ko, en, limit, kind, status, note)`, `tsv.load(path) -> list[Row]`, `tsv.save(path, rows)`, `tsv.make_id(ja) -> str`(UTF-8 SHA-1 앞 8자리)
- Produces: `analyze.scan(exe) -> list[Found(ja, order, limit, kind)]`, `check.run(rows) -> (errors, warnings)`(각 항목은 `(id, 이름, 설명)`), `python tools/export.py ko` → `build/dist/diavo_lang/ko.txt`

- [ ] **Step 1: 실패하는 시험 쓰기.** `check.run`의 오류 이름: `too-long`, `format`, `never`, `character`, `duplicate`. 알림 이름: `may-overflow`, `wide`, `kana`.

```python
def test_errors(self):
    self.assertEqual(names(row('開始地点', '시작 지점', limit=9)), ['too-long'])         # 10바이트가 필요하다
    self.assertEqual(names(row('%sは%dの', '%d의 %s')), ['format'])
    self.assertEqual(names(row('白', '하양', kind='never')), ['never'])
    self.assertEqual(names(row('あ', '뷁')), ['character'])
    self.assertEqual(names(row('100%', '100%')), [])                                     # 서식이 아닌 %
def test_repository_table_is_clean(self):                                                # test_translations.py
    errors, _ = check.run(tsv.load(STRINGS)); self.assertEqual(errors, [])
    self.assertEqual(sum(1 for r in rows if r.ko), 4612)
    self.assertEqual({r.ja for r in rows if r.kind == 'never'} >= NEVER, True)
```

- [ ] **Step 2: 실패 확인 → Step 3: 구현.** `analyze.py`는 원본 실행 파일에서 `.reloc` 참조를 따라 문장과 쓰임을 읽는다. `push 문장 / push 크기 / push 목적지 / call strcpy_s`면 크기가 `limit`이고, 여러 곳이면 가장 작은 값이다. `.data`의 던전 이름은 30이다. 표의 줄 순서는 원본에서의 위치 순서라서 이어지는 대사가 붙어 있다.
- [ ] **Step 4: 가져오기.** `pairs_v1.json`과 던전 이름 29개를 옮긴다. `‧`는 `・`로 바꾼다. 번역되지 않은 게임 문장은 `ko`를 비워 넣는다. `開始地点`은 `시작지점`으로 줄인다. 결과를 확인한 뒤 `import_kr.py`를 지운다.
- [ ] **Step 5: 통과 확인.** `python tests/run.py`, `python tools/check.py` → 오류 0, 알림 개수 출력

### Task 6: 문장 교체

**Files:**
- Create: `loader/src/patcher.c/.h`, `tests/unit/test_patcher.c`, `tests/ingame/check_korean.py`
- Modify: `loader/src/main.c`

**Interfaces:**
- Consumes: `Image`, `strings_*`
- Produces:

```c
typedef struct { int refs, keys_found, keys_total, slots; } ScanStats;   /* 참조 수, 가리켜진 문장 수, 전체 문장 수, .data 칸 수 */
int  patcher_scan(const Image *im, ScanStats *st);                       /* keys_found가 90% 이상이면 1 */
void patcher_apply(int lang);                                            /* 참조와 던전 이름 칸을 모두 lang으로 */
```

- [ ] **Step 1: 실패하는 시험 쓰기** (실제 실행 파일을 메모리에 펼쳐 확인한다. 게임은 켜지 않는다)

```c
CHECK(scan(EXE_10, &st));   CHECK_INT(st.slots, 29);  CHECK(st.keys_found == st.keys_total);
CHECK(scan(EXE_03, &st));   CHECK_INT(st.slots, 27);  CHECK(st.keys_found * 1000 >= st.keys_total * 990);
CHECK(!scan(EXE_KR, &st));  CHECK_INT(st.refs, 0);                         /* 기존 한글판은 거절한다 */
patcher_apply(1);  CHECK_TEXT(text_at(0x15ffc8), "모험 떠나기");  patcher_apply(0);  CHECK(image_is_original(&im));
CHECK_TEXT(text_at(CHAT_COLOUR_COMPARE), "赤");                             /* push가 아닌 참조는 그대로 */
```

- [ ] **Step 2: 실패 확인 → Step 3: 구현.** `.text`를 쓰는 동안만 쓰기 가능으로 바꾸고 `FlushInstructionCache`를 부른다.
- [ ] **Step 4: 통과 확인 후 게임에서 확인.** `check_korean.py`: 글꼴을 등록하지 않은 상태로 -10과 -03을 켜서 타이틀 메뉴가 한국어로 나오는지 캡처로 본다.

### Task 7: 넘침 막기와 이름표 기록

**Files:**
- Create: `loader/src/guard.c/.h`, `tests/unit/test_guard.c`

**Interfaces:**
- Consumes: `image_find`, `codes_fit`, `strings_key_of`, `strings_text`
- Produces:

```c
int  guard_install(const Image *im);        /* 세 함수를 정확히 하나씩 찾아 감쌌으면 1 */
void guard_switch(int lang);                /* 기록된 칸 중 어느 언어든 그 문장 그대로인 칸만 lang으로 */
int  guard_cells(int *filled, int *switched);
int  guard_copy(char *dst, size_t size, const char *src);          /* 잘렸으면 1 */
int  guard_append(char *dst, size_t size, const char *src);
int  guard_format(char *dst, size_t size, const char *fmt, va_list ap, int *cut);
```

- [ ] **Step 1: 실패하는 시험 쓰기**

```c
CHECK_INT(guard_copy(buf5, 5, KO("가나다")), 1);  CHECK_TEXT(buf5, "가나");          /* 4바이트 + 끝 표시 */
CHECK_INT(guard_copy(buf6, 6, KO("가나다")), 1);  CHECK_TEXT(buf6, "가나");          /* 반쪽 글자를 남기지 않는다 */
CHECK_INT(guard_copy(buf7, 7, KO("가나다")), 0);
CHECK_INT(guard_append(with(buf5, "a"), 5, KO("가나")), 1);  CHECK_TEXT(buf5, "a가");
CHECK_INT(format(buf8, 8, &cut, "%s!%d", KO("가나"), 12345), 7);  CHECK_INT(cut, 1);
cell(d, 40, strings_text(1, k));  guard_switch(0);  CHECK_STR(d, ja);  strcpy(d, "player");  guard_switch(1);  CHECK_STR(d, "player");
```

- [ ] **Step 2: 실패 확인 → Step 3: 구현.** 넘치지 않으면 원래 함수를 그대로 부른다. 주 스레드에서 목적지가 `.data` 안일 때만 칸을 기록한다. 잘린 문장은 문장마다 한 번만 기록한다.
- [ ] **Step 4: 통과 확인.** `python tests/run.py`

### Task 8: 언어 전환과 설정

**Files:**
- Create: `loader/src/lang.c/.h`, `tests/unit/test_lang.c`, `tests/ingame/check_switch.py`
- Modify: `loader/src/main.c`, `loader/src/hooks.c`

**Interfaces:**
- Consumes: `patcher_apply`, `guard_switch`, `textfile_parse`, `strings_add`
- Produces:

```c
int  lang_load_all(const wchar_t *dir);     /* diavo_lang\*.txt 중 머리말이 있는 것. 언어 수(일본어 포함) */
int  lang_count(void);  int lang_current(void);
const wchar_t *lang_name(int i);  const wchar_t *lang_version(int i);  const wchar_t *lang_help(int i);
int  lang_pick_default(unsigned short langid, const char *const *codes, int n);
void lang_set(int i);                       /* 주 스레드에서만. settings.ini에 저장 */
void hooks_on_idle(void (*fn)(void));       /* 메시지가 없을 때 프레임마다 */
void hooks_on_key(int vk, void (*fn)(void)); /* WM_KEYDOWN을 처음 눌렀을 때 한 번. 게임에는 넘기지 않는다 */
```

- [ ] **Step 1: 실패하는 시험 쓰기**

```c
const char *all[] = {"ja", "ko", "en"}, *two[] = {"ja", "ko"};
CHECK_INT(lang_pick_default(0x0412, all, 3), 1);  CHECK_INT(lang_pick_default(0x0411, all, 3), 0);
CHECK_INT(lang_pick_default(0x0804, all, 3), 2);  CHECK_INT(lang_pick_default(0x0804, two, 2), 0);
```

- [ ] **Step 2: 실패 확인 → Step 3: 구현.** 프레임 지점은 `PeekMessageW/A`가 "창 구분 없음, 꺼내지 않음"으로 불려 메시지가 없다고 답할 때다. F9는 `WM_KEYDOWN`이고 `lParam`의 30번 비트가 0일 때만 받는다. `settings.ini`를 쓸 수 없으면 기록만 남기고 계속한다.
- [ ] **Step 4: 게임에서 확인.** `check_switch.py`: 타이틀 메뉴에서 한국어↔일본어 전환 뒤 1초 안에 메뉴 글자가 바뀐다. 이름표 칸은 -10에서 2,536칸이 모두 양방향으로 바뀐다. 다시 켜면 마지막 언어로 시작한다. `settings.ini`를 읽기 전용으로 해도 전환된다.

### Task 9: F9 언어 창

**Files:**
- Create: `loader/src/ui.c/.h`, `tests/ingame/check_window.py`
- Modify: `loader/src/main.c`

**Interfaces:**
- Consumes: `lang_*`, `hooks_on_idle`, `hooks_on_key`
- Produces: `void ui_request(void);`(다음 프레임에 창을 연다), `HWND ui_game_window(void);`. 창 클래스 이름은 `DiavoLangWindow`

- 제목 `언어 / 言語 / Language`. 줄마다 언어 이름과 버전(일본어는 `原作`에 해당하는 표시 "원본"을 지금 언어로). 아래에 지금 언어의 안내 문구.
- ↑↓ 이동(위아래로 순환), Enter 적용, Esc·F9·창 닫기 취소, 마우스 클릭 적용. 게임의 메뉴처럼 파란 바탕에 흰 테두리로 그린다.

- [ ] **Step 1: 실패하는 게임 시험 쓰기.** `check_window.py`가 게임 창에 `WM_KEYDOWN(VK_F9)`를 보내고 창을 찾아 조작한다.
  - F9 → 창이 뜨고 첫 선택이 지금 언어다. ↓ Enter → 창이 닫히고 언어가 바뀐다.
  - Esc, F9 다시, `WM_CLOSE` → 창만 닫히고 언어는 그대로이며 게임은 살아 있다.
  - 창이 열린 동안 게임 프레임 번호가 늘지 않는다. 닫은 뒤 타이틀 상태값(`0xcb6e3c`)과 커서가 그대로다.
  - 눌린 채 반복되는 F9(30번 비트 1)로는 열리지 않는다.
- [ ] **Step 2: 실패 확인 → Step 3: 구현.** 창이 열린 동안 자체 메시지 반복문을 돈다. 닫힌 뒤에는 Enter·Esc·F9·마우스 단추가 모두 떼어질 때까지(최대 2초) 기다린다.
- [ ] **Step 4: 통과 확인.** 창 모양은 캡처로 본다.

### Task 10: 창 제목, 대화상자, 파일 이름

**Files:**
- Create: `loader/src/winapi.c/.h`, `tests/unit/test_winapi.c`, `tests/ingame/check_puzzle.py`
- Modify: `loader/src/main.c`, `loader/src/lang.c`

**Interfaces:**
- Consumes: `codes_to_wide`, `codes_from_wide`, `codes_hangul_from_wide`, `image_import`, `hooks_override`
- Produces: `int winapi_install(const Image *im);`, `void winapi_update_title(void);`, `int winapi_is_game_path(const char *path);`(상대 경로이고 ASCII가 아닌 글자가 있으면 1)

- [ ] **Step 1: 실패하는 시험 쓰기**

```c
CHECK(winapi_is_game_path(SJIS("問題\\*.btq")));  CHECK(!winapi_is_game_path("01.dat"));
CHECK(!winapi_is_game_path("C:\\\xb0\xd4\xc0\xd3\\a"));  CHECK(!winapi_is_game_path("\\\\server\\\xb0\xa1"));
```

- [ ] **Step 2: 실패 확인 → Step 3: 구현.**
  - `SetWindowTextA`, `MessageBoxA`, `CreateWindowExA`(가져오기 표), `SetWindowTextW`, `CreateWindowExW`, `MessageBoxW`(DxLib이 찾는 것)에서 글자를 바꾼다.
  - 게임 창 제목은 번역문 뒤에 `  [F9: 언어 / Language]`를 붙이고, 언어를 바꾸면 다시 쓴다.
  - `PathIsDirectoryA`, `FindFirstFileA`, `FindNextFileA`, `DeleteFileA`, 그리고 CRT가 부르는 `MultiByteToWideChar(CP_ACP)`는 `winapi_is_game_path`가 참일 때만 우리 변환을 쓴다. 찾은 파일 이름은 `codes_from_wide`로 되돌려 한글 파일 이름도 화면에 나온다.
- [ ] **Step 4: 게임에서 확인.** `check_puzzle.py`: 「마소년의 문제」에 들어가면 `問題` 폴더가 생긴다. `シ問題.btq`와 `한글문제.btq`를 넣고 다시 들어가면 둘 다 목록에 나온다. 경로에 한글이 있는 폴더에서도 게임이 켜진다.

### Task 11: 안전하게 물러서기와 기록

**Files:**
- Modify: `loader/src/main.c`, `loader/src/log.c`
- Test: `tests/ingame/check_refuse.py`

**Interfaces:**
- Produces: `typedef enum { LOADER_OK, LOADER_OLD_KOREAN_PATCH, LOADER_UNKNOWN_EXE, LOADER_NO_TRANSLATION } LoaderStatus;`

- [ ] **Step 1: 실패하는 게임 시험 쓰기.** (a) 기존 한글판 `diavo.exe` (b) `strcpy_s` 첫 바이트를 바꾼 -10 복사본 (c) `diavo_lang`이 없는 폴더. 셋 다 게임이 켜지고, 안내 대화상자가 한 번 뜨고, 문장 참조는 하나도 바뀌지 않는다. (b)와 (c)의 일본어 메뉴는 깨지지 않는다.
- [ ] **Step 2: 실패 확인 → Step 3: 구현.** 모든 검사를 먼저 끝내고 하나라도 어긋나면 아무것도 바꾸지 않는다. 안내문은 Windows 언어에 따라 한국어·일본어·영어로 나온다. (a)의 안내에는 원본 `diavo.exe`가 필요하다고 적는다.
- [ ] **Step 4: 기록 확인.** `log.txt`에 로더 버전, 번역 버전, 찾은 문장·참조·칸 수, 잘못된 줄 번호가 있고 `:\`와 사용자 폴더 이름은 없다.

### Task 12: 글꼴과 배포 묶음

**Files:**
- Create: `tools/make_font.py`, `tools/package.py`, `assets/hangul.otf`, `assets/OFL.txt`, `docs/README-player.txt`, `README.md`, `tests/tools/test_package.py`

**Interfaces:**
- Produces: `python tools/package.py` → `build/diavolo-multilang-<번역 버전>.zip`과 SHA-256 출력

- [ ] **Step 1: 실패하는 시험 쓰기.** 묶음 안의 파일 목록이 정확히 `winmm.dll`, `diavo_lang/{ko.txt,hangul.otf,README.txt,LICENSE-*.txt}`다. 실행 파일(`.exe`)과 `data.dat`가 없다. 글꼴에 코드표의 2,350자가 모두 있고 이름이 `DiavoHangul`이며 3MB보다 작다. `check.run`에 오류가 있으면 묶음을 만들지 않는다.
- [ ] **Step 2: 실패 확인 → Step 3: 구현.** 글꼴은 DioKR.otf(본고딕, OFL 1.1)에서 필요한 글자만 남겨 만든다.
- [ ] **Step 4: 안내문.** 설치, 삭제, 기존 한글판에서 옮기는 방법(원본 필요, 저장 파일 복사), 번역 고치는 방법, 시험하지 못한 것(통신 모드).

### Task 13: 완료 기준 확인

**Files:**
- Create: `tests/ingame/check_japanese.py`, `tests/ingame/check_save.py`, `tests/ingame/soak.py`

- [ ] **Step 1:** 설계 11장의 1~12번을 -10과 -03에서 돌린다. 이미 만든 시험으로 덮이지 않는 것만 새로 쓴다.
  - 3번 `check_japanese.py`: 일본어로 고른 화면과 "로더 없이 932만 고정한 원본"의 화면을 타이틀·설정·대사에서 비교한다. 다른 점은 움직이는 그림뿐이어야 한다.
  - 8번 `check_save.py`: 한국어로 저장한 파일에 코드표의 바이트 쌍이 없고, 로더 없는 원본에서 불러와진다. 원본과 기존 한글판의 저장 파일도 로더에서 불러와진다.
  - 7번 `soak.py`: 저장 파일을 불러와 무작위 키와 언어 전환을 되풀이한다. 한 번에 1분 안쪽으로 나눠 합계 20분 이상. 꺼지면 마지막 키 기록과 함께 실패로 끝난다.
- [ ] **Step 2:** 배포 묶음을 Windows Defender로 검사한다(13번).
- [ ] **Step 3:** 결과를 설계 문서의 완료 기준 옆에 적고, 확인하지 못한 것은 그대로 적는다.
