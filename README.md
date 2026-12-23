# 디아볼로의 대모험 다국어 번역

무료 게임 「ディアボロの大冒険」 0.16의 **일본어 원본을 그대로 두고**, 게임을 켠 채로 언어를 바꾸게 해 주는 번역 프로젝트입니다. 지금은 한국어와 일본어를 고를 수 있습니다. 번역 파일을 더하면 다른 언어도 나옵니다.

0.16-03과 0.16-10에서 시험했습니다. 원본 `diavo.exe`와 `data.dat`는 바꾸지 않으며, 이 저장소와 배포 파일에도 들어 있지 않습니다. 이용자용 설명은 [docs/README-player.txt](docs/README-player.txt)에 있습니다.

지금 한국어 번역의 대부분은 AI로 만든 기존 한글판에서 옮겨 왔습니다. 만든 분이 더는 이어 가기 어려워 다른 사람이 계속 개발하기를 바란다고 하셔서, 여기서 이어받아 다듬고 있습니다. 어색하거나 틀린 문장이 아직 많습니다.

아직 배포 파일을 올리지 않았습니다. 번역을 한 차례 다듬은 뒤 첫 배포판을 올릴 예정입니다. 그 전에 써 보려면 아래 [만들기](#만들기와-시험)대로 직접 만들 수 있습니다.

## 의견 보내기

어색한 번역이나 오류는 [Issues](../../issues)에 남겨 주세요. 화면 그림과 `diavo_lang\log.txt`가 있으면 찾기 쉽습니다. `log.txt`에는 폴더 경로나 사용자 이름이 들어 있지 않습니다.

## 어떻게 동작하나

`winmm.dll`을 `diavo.exe` 옆에 두면 게임이 먼저 불러옵니다. 이 DLL은 실행 파일 안의 문장을 가리키는 주소를 번역문으로 바꾸고, 한글을 그리고, F9 언어 창을 띄웁니다. 소리 기능은 Windows의 진짜 `winmm.dll`로 넘깁니다. 아는 실행 파일이 아니면 아무것도 바꾸지 않고 이유를 알려 줍니다.

자세한 설계와 확인한 결과는 [설계 문서](docs/superpowers/specs/2026-12-23-multilang-loader-design.md)에 있습니다. 만들면서 정한 것과 미뤄 둔 것은 [결정 기록](docs/decisions.md)에 있습니다.

## 폴더

| 폴더 | 내용 |
|---|---|
| `translations/` | `strings.tsv` 번역 표(일본어·한국어·영어), `codes.tsv` 한글 코드표, `ko.header.txt` 번역 버전과 글꼴 설정 |
| `loader/` | DLL 소스 (C) |
| `tools/` | 빌드, 번역 검사, 묶음 만들기 (Python) |
| `tests/` | 단위 시험, 도구 시험, 게임을 실제로 켜는 시험 |
| `assets/` | 배포에 넣는 글꼴과 라이선스 |

## 번역 고치기

1. `translations/strings.tsv`에서 문장을 찾아 `ko` 열을 고칩니다. `ja`와 `id`는 고치지 않습니다. 줄바꿈은 `\n`으로 적습니다.
2. `python tools/check.py`로 검사합니다. 칸보다 길거나 `%s`가 달라진 문장은 오류로 나오고, 고치기 전에는 배포 파일이 만들어지지 않습니다.
3. 배포할 때는 `translations/ko.header.txt`의 `version`을 올립니다. 형식은 `연도.월.번호`입니다.

`codes.tsv`의 순서는 바꾸지 않습니다. 뒤에 더하기만 합니다. 이 코드로 저장된 이름이 다른 글자가 되기 때문입니다.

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

## 라이선스

- 글꼴 `assets/hangul.otf`: 본고딕(Noto Sans CJK KR)의 일부, SIL Open Font License 1.1 (`assets/OFL.txt`)
- `loader/third_party/minhook`: MinHook, BSD 2-Clause License
- 게임과 일본어 원문의 권리는 원작자에게 있습니다.
- 이 저장소에서 만든 코드의 라이선스는 정하는 중입니다.
