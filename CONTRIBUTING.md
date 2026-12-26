# 함께 고치기

English: see [README.en.md](README.en.md#feedback) and the [translation guide](docs/translation-guide-en.md).

## 의견만 보내기

[Issues](../../issues/new/choose)에서 「번역 의견」이나 「오류 신고」를 골라 적어 주세요. 번역 의견은 화면 그림 한 장과 "이렇게 바꾸면 좋겠다"는 한 줄이면 충분합니다.

## 번역을 직접 고쳐 보내기

번역은 [`translations/strings.tsv`](translations/strings.tsv) 한 파일에 모두 있습니다. 프로그램을 설치하지 않고 GitHub 화면에서 바로 고칠 수 있습니다.

1. 파일을 열고 연필 단추(Edit this file)를 누릅니다.
2. Ctrl+F로 문장을 찾아 `ko` 칸(영어는 `en` 칸)을 고칩니다. 칸은 탭 문자로 나뉘어 있으니 탭을 지우지 마세요. `id`와 `ja` 칸도 그대로 둡니다.
3. 한국어를 게임에서 직접 확인한 줄은 `status` 칸을 `reviewed`로 바꿉니다.
4. 「Commit changes」를 눌러 Pull Request를 만듭니다.

Pull Request를 만들면 자동 검사가 돌아갑니다. 칸보다 길거나 화면의 상자보다 넓은 문장, `%s`가 달라진 줄이 있으면 빨간 표시와 함께 줄마다 이유가 나옵니다. 그 줄을 고치면 됩니다.

엑셀로 열어 저장하면 따옴표와 `=`로 시작하는 문장이 바뀝니다. 메모장이나 VS Code 같은 글 편집기를 써 주세요.

말투, 띄어쓰기, 조사 표시 `은(는)`, 칸의 길이는 [번역 안내서](docs/translation-guide.md)에 정리해 두었습니다. 던전 이름, 타이틀 로고, 효과음처럼 그림으로 된 글자를 바꾸는 방법도 그 문서의 9장에 있습니다.

### 보내기 전에 게임에서 보기

게임 폴더의 `diavo_lang\ko.txt`(영어는 `en.txt`)를 메모장으로 고치고 게임을 다시 켜면 바로 보입니다. 확인한 뒤 같은 내용을 `strings.tsv`에 옮기세요. 이 파일들은 `strings.tsv`에서 만들어지는 것이라 저장소에는 없습니다.

## 이름과 용어 바꾸기

이름과 용어는 [`translations/glossary.tsv`](translations/glossary.tsv)에 모아 두었습니다. 여기 있는 말을 바꾸려면 근거를 적고, 그 말이 나오는 문장도 함께 고칩니다. 어떤 문장이 남았는지는 `python tools/check.py --list term`이 알려 줍니다.

## 다른 언어 더하기

언어 하나가 `diavo_lang` 폴더의 글 파일 하나입니다. `en.txt`를 다른 이름으로 복사해 첫 두 줄의 `language`와 `name`을 바꾸고 문장을 옮기면 F9 창과 게임 안의 「언어」 줄에 나옵니다. 머리말의 `menu`에는 그 줄에 쓸 「언어」라는 말을 적습니다. 게임이 그릴 수 없는 글자가 있거나 반각 11자(한글 5자)보다 긴 이름은 「언어」 줄에 언어 코드로 나옵니다. 저장소에 넣을 때는 표에 열을 더해야 하니 먼저 Issues에 알려 주세요.

## 코드 고치기

방법은 아래의 [만들기와 시험](#만들기와-시험)에 있습니다. 코드를 고쳤으면 `python tests/run.py`를 통과해야 합니다. 화면이나 저장 파일에 영향을 주는 변경은 원본 게임이 있는 PC에서 `python tests/run.py --ingame`도 돌려 주세요.

보내 주신 코드도 [Unlicense](LICENSE)로 공개되어, 누구나 조건 없이 쓸 수 있게 됩니다.

`translations/codes.tsv`의 순서는 바꾸지 말고 뒤에 더하기만 합니다. 저장 파일의 한글 이름이 이 코드로 적혀 있어서, 순서가 바뀌면 다른 글자가 됩니다.

## 어떻게 동작하나

`winmm.dll`을 `diavo.exe` 옆에 두면 게임이 먼저 불러옵니다. 이 DLL은 실행 파일 안의 문장을 가리키는 주소를 번역문으로 바꾸고, 한글을 그리고, 타이틀 메뉴와 설정 화면에 「언어」 줄을 넣고, F9 언어 창과 이름 입력창을 띄웁니다. 업데이트 확인과 내려받기도 여기서 합니다. 소리 기능은 Windows의 진짜 `winmm.dll`로 넘깁니다. 아는 실행 파일이 아니면 아무것도 바꾸지 않고 이유를 알려 줍니다.

자세한 설계와 확인한 결과는 [1단계](docs/superpowers/specs/2026-12-23-multilang-loader-design.md), [2단계](docs/superpowers/specs/2026-12-23-stage2-korean-design.md), [3단계](docs/superpowers/specs/2026-12-25-stage3-menu-design.md), [4단계](docs/superpowers/specs/2026-12-25-stage4-english-design.md), [5단계](docs/superpowers/specs/2026-12-25-stage5-pictures-design.md), [6단계](docs/superpowers/specs/2026-12-25-stage6-options-design.md), [8단계](docs/superpowers/specs/2026-12-26-stage8-update-design.md) 설계 문서에 있습니다. 만들면서 정한 것과 미뤄 둔 것은 [결정 기록](docs/decisions.md)에 있습니다.

## 폴더

| 폴더 | 내용 |
|---|---|
| `translations/` | `strings.tsv` 번역 표(일본어·한국어·영어), `glossary.tsv` 용어표, `codes.tsv` 한글 코드표, `screen.tsv` 문장이 화면에 나오는 자리와 폭, `pictures.tsv`와 `pictures/` 그림 속의 글자와 효과음, `ko.header.txt`·`en.header.txt` 번역 버전과 언어별 설정 |
| `loader/` | DLL 소스 (C) |
| `tools/` | 빌드, 번역 검사, 묶음 만들기 (Python) |
| `tests/` | 단위 시험, 도구 시험, 게임을 실제로 켜는 시험 |
| `assets/` | 배포에 넣는 글꼴과 라이선스 |

## 만들기와 시험

```
python tools/build.py              DLL과 번역 파일   → build/dist
python tests/run.py                단위 시험과 도구 시험
python tests/run.py --ingame       게임을 실제로 켜는 시험까지 (원본 게임이 필요합니다)
python tests/ingame/soak.py 1 2 3  아무 키나 누르며 언어를 바꾸는 오래 돌리기 (번호 하나에 게임 4개를 1분)
python tools/package.py            배포 묶음        → build/diavolo-multilang-<버전>.zip
```

`package.py`는 Windows Defender로 검사해서 탐지되면 멈춥니다.

### 개발 도구 준비 (한 번만)

- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) `llvm-mingw-20261215-ucrt-x86_64.zip`을 받아 `%LOCALAPPDATA%\diavolo-dev\toolchain`에 풉니다. SHA-256: `3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797`
- Python 3.13 가상 환경을 `%LOCALAPPDATA%\diavolo-dev\venv`에 만들고 `pip install capstone==5.0.7 fonttools==4.69.1 pillow==13.0.0`을 실행합니다. 게임을 켜는 시험을 하려면 `pycaw==20260927`도 설치합니다. 소리를 끄고, 소리가 나는지 재는 데 씁니다.
- 게임을 켜는 시험은 원본을 `Downloads` 폴더에서 찾습니다. 다른 곳에 있으면 환경 변수 `DIAVO_GAMES`로 알려 줍니다. 폴더 이름은 `tools/devenv.py`에 있습니다. 원본은 읽기만 하고, 임시 폴더의 복사본을 실행합니다.

## 배포하기 (관리자)

1. `translations/ko.header.txt`와 `en.header.txt`의 `version`을 똑같이 올립니다. 형식은 `연도.월.번호`입니다. `docs/news.txt`에 같은 버전과, 게임 안에서 보일 소식을 언어마다 네 줄까지 적습니다. 한 줄은 60자까지입니다.
2. `python tests/run.py --ingame`과 `python tests/ingame/soak.py 1 2 3`을 돌립니다.
3. `python tools/package.py`로 묶음을 만듭니다. Windows Defender 검사까지 마치고 SHA-256을 보여 줍니다. 서명 열쇠가 있으면 묶음을 알리는 `build/update.txt`도 생깁니다.
4. 커밋하고 올린 뒤, GitHub 자동 검사의 마지막 줄에 나온 `winmm.dll`의 SHA-256이 3번에서 나온 값과 같은지 봅니다. 같은 소스에서는 같은 파일이 나와야 합니다. 다르면 배포하지 않습니다.
5. [Releases](../../releases)에 묶음과 `update.txt`를 함께 올립니다. 태그는 번역 버전과 똑같이 적습니다(예: `2026.12.5`). 바뀐 점과 SHA-256을 함께 적습니다. 게임은 가장 최근 배포판의 `update.txt`를 읽으므로, 이 파일을 빠뜨리면 새 번역을 알리지 못합니다.
6. `README.md`의 「바뀐 것」과 「앞으로의 계획」을 일본어, 한국어, 영어 세 곳에서 모두 고칩니다. 길어지면 `<details>`로 접습니다.
7. 지난 번역이 든 게임을 켜서 업데이트가 되는지 한 번 확인합니다.

### 서명 열쇠

게임 안 업데이트는 이 저장소의 열쇠로 서명한 것만 설치합니다. 공개 열쇠는 `loader/src/source.c`에 있고, 비밀 열쇠는 관리자의 PC에만 있습니다.

- `python tools/sign.py --new`가 열쇠를 만들고 공개 열쇠를 보여 줍니다. 한 번만 합니다.
- `python tools/sign.py --backup <파일>`로 비밀 열쇠를 따로 보관합니다. 잃어버리면 이미 나간 번역은 새 번역을 받지 못하고, 모두가 한 번 직접 덮어써야 합니다. 이 파일은 저장소에 올리거나 남에게 보내지 않습니다.

이 프로젝트를 복제해 따로 배포하려면 `loader/src/source.c`의 주소와 공개 열쇠를 자기 것으로 바꾸세요. 그대로 두면 이 저장소의 번역으로 업데이트됩니다.
