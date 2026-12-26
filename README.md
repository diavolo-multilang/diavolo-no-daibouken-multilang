# 디아볼로의 대모험 다국어 번역

**ディアボロの大冒険 多言語化プロジェクト · Diavolo no Daibouken: multi-language translation**

[日本語](#日本語) · [한국어](#한국어) · [English](#english)

## 日本語

フリーゲーム「ディアボロの大冒険」0.16 を、日本語のオリジナル版はそのままに、韓国語や英語でも遊べるようにする、ファンによる非公式プロジェクトです。

- **収益化は一切行いません。** 収益化をめぐって問題を起こしたくないので、販売も、広告も、寄付の受け付けもしません。ゲームと原作の権利は、それぞれの権利者に帰属します。
- まずは**完全な韓国語化、完全な英語化、そして遊びやすさの改善**に取り組みます。
- 多くの方に遊んでいただけるようになれば、**繁体字中国語、簡体字中国語、スペイン語、ロシア語**にも広げる計画です。

**`winmm.dll` について:** 翻訳を表示するためのファイルです。同じ名前の Windows のファイルより先にゲームが読み込み、文章を差し替え、音の機能は Windows 本来のファイルに渡します。ゲームのフォルダーの外には何も書き込みません。詳しくは[英語の説明](README.en.md#what-is-winmmdll-is-it-safe)をご覧ください。

使い方は[英語版の README](README.en.md) をご覧ください。

## 한국어

무료 게임 「디아볼로의 대모험」(ディアボロの大冒険) 0.16을 일본어 원본은 그대로 둔 채 한국어와 영어로도 즐길 수 있게 하는, 팬이 만드는 비공식 프로젝트입니다.

- **수익화는 절대 하지 않습니다.** 수익화로 문제를 일으키고 싶지 않습니다. 팔지 않고, 광고를 붙이지 않고, 후원금도 받지 않습니다. 게임과 원작의 권리는 각각의 권리자에게 있습니다.
- **완전 한글화, 완전 영문화, 편의성 개선**을 가장 먼저 합니다.
- 프로젝트가 인기를 얻으면 **중국어 번체, 중국어 간체, 스페인어, 러시아어**까지 늘릴 계획입니다.

[쓰는 방법](#쓰는-방법)과 자세한 내용은 아래에 있습니다.

## English

This is an unofficial fan project that lets you play the free game "Diavolo no Daibouken" (ディアボロの大冒険) 0.16 in Korean and English, while the original Japanese game stays as it is.

- **We will never make money from this project.** We do not want to cause any trouble over monetization, so nothing is sold, there are no ads, and we do not accept donations. The rights to the game and to the original work belong to their owners.
- Our first goals are a **complete Korean translation, a complete English translation, and a game that is easier to play**.
- If the project becomes popular, we plan to add **Traditional Chinese, Simplified Chinese, Spanish and Russian**.

How to use it and more: [English README](README.en.md).

---

## 지금 되는 것

게임을 켠 채로 한국어, 영어, 일본어를 바꿀 수 있습니다. 번역 파일을 더하면 다른 언어도 나옵니다.

0.16-03과 0.16-10에서 시험했습니다. 원본 `diavo.exe`와 `data.dat`는 바꾸지 않으며, 이 저장소와 배포 파일에도 들어 있지 않습니다.

한국어 번역은 AI로 만든 기존 한글판에서 출발했습니다. 만든 분이 더는 이어 가기 어려워 다른 사람이 계속 개발하기를 바란다고 하셔서, 여기서 이어받았습니다. 그 뒤 AI로 모든 문장을 일본어 원문과 두 번 대조해, 일본어로 남아 있던 문장을 포함해 1,699문장을 고치거나 채우고 이름과 용어를 하나로 맞췄습니다. 사람이 모두 확인한 번역은 아닙니다. 어색한 문장을 보면 알려 주세요.

영어 번역은 AI가 일본어 원문을 보고 5,315문장을 새로 옮긴 것입니다. 남은 두 문장은 일본어로 나옵니다. 이름과 용어는 「죠죠의 기묘한 모험 올스타 배틀 R」 영어판을, 거기에 없으면 [영어 죠죠 위키](https://jojowiki.com/)를 따르되, 스탠드 이름은 바꾸지 않은 원래 이름(`Killer Queen`)을 씁니다. 영어도 사람이 모두 확인하지는 않았습니다.

## 쓰는 방법

1. 게임이 없다면 [게임 받는 곳](docs/get-the-game.md)에서 0.16-10 원본을 받아 풉니다. 받을 수 있는 날이 얼마 남지 않았습니다.
2. [Releases](../../releases)에서 번역 압축 파일을 받습니다.
3. 안에 든 `winmm.dll`과 `diavo_lang` 폴더를 일본어 원본 게임의 `diavo.exe` 옆에 넣습니다.
4. 게임을 켜면 언어를 고르는 창이 뜹니다. 나중에는 타이틀 메뉴의 「언어」에서 바꾸고, 게임 중에는 A → 설정 → 시스템의 「언어」에서 바꾸거나 F9를 누릅니다.

### 업데이트

다음부터는 게임 안에서 업데이트합니다. 새 번역이 나오면 타이틀 화면에서 알려 주고, 「지금 업데이트」를 고르면 받아서 바꾼 뒤 게임을 다시 켭니다. **세이브 파일을 옮길 필요가 없습니다.** 2026.12.4 이전 번역에는 이 기능이 없으니, 이번 한 번만 위의 방법으로 덮어써 주세요.

하루에 한 번 이 저장소의 배포 페이지에 접속해 확인합니다. 보내는 정보는 없고, F9 창의 「업데이트 확인」에서 끌 수 있습니다. 서명을 확인한 파일만 설치합니다.

### 최신 버전만 쓰기, 여러 버전 쓰기

- **최신 버전만:** 위의 방법대로 하면 됩니다. 0.16-10을 권합니다.
- **여러 버전:** 게임 폴더에 `versions` 폴더를 만들고, 가지고 있는 다른 버전을 폴더째 넣으면 켤 때 고르는 창이 뜹니다. 번역되는 것은 0.16-03과 0.16-10이고, 다른 버전은 일본어 그대로 켜집니다. 0.15 이하는 시험하지 못했습니다.

**어떤 버전의 게임 본체도 이 저장소와 배포 파일에 넣지 않습니다.** 제작진이 다시 나눠 주는 것을 허락하지 않았기 때문입니다. 파일은 가진 분이 직접 넣어야 합니다. 지금까지 나온 버전은 [버전 표](docs/versions.tsv)에 정리했습니다.

0.16-03과 0.16-10의 세이브는 서로 넣으면 켤 때 맞게 바꾸고, 원래 파일을 따로 남깁니다.

### 그 밖에

기존 한글판의 `diavo.exe`에는 쓸 수 없습니다. 저장 파일 옮기기, 한글로 이름 짓기, 지우기는 [설명서](docs/README-player.txt)에 있습니다.

던전 이름이나 타이틀 로고처럼 그림으로 된 글자도 함께 바뀝니다.

한국어에서는 두 가지를 더 고를 수 있습니다. 설정 화면의 「언어」 아래와 F9 창에 있습니다.

- **글꼴**: 본고딕, 나눔스퀘어, G마켓 산스
- **효과음 글자**: 한국어로 새로 그린 것(`촤악!`, `콰지직!`)이나 원래의 일본어(`ズバッ`, `ドグシャァ`). 처음부터 영어로 된 효과음은 그대로입니다.

## winmm.dll은 무엇인가요? 안전한가요?

번역을 보여 주는 이 프로젝트의 프로그램입니다. Windows에도 소리를 맡는 같은 이름의 파일이 있는데, 게임은 자기 폴더에 있는 것을 먼저 불러옵니다. 그래서 원본 게임을 고치지 않고도 번역할 수 있습니다. 소리 기능은 Windows의 진짜 파일로 그대로 넘깁니다.

**하는 일**

- 켜져 있는 게임의 문장과 그림을 고른 언어로 바꿔 보여 줍니다.
- 다른 버전의 세이브를 이 버전에 맞게 바꾸고, 원래 파일을 `diavo_lang\saves`에 남깁니다.
- 하루에 한 번 이 저장소의 배포 페이지에서 새 번역이 있는지 확인합니다. 끌 수 있습니다.

**하지 않는 일**

- 게임 폴더 밖에 파일을 쓰지 않고, 레지스트리를 바꾸지 않고, Windows를 켤 때 저절로 시작하지 않습니다.
- 개인 정보를 모으거나 보내지 않습니다. 접속하는 곳은 GitHub뿐이고, 웹 사이트를 열 때처럼 GitHub에 IP 주소가 보입니다.
- 관리자 권한을 요구하지 않습니다.

**직접 확인하는 방법**

- 소스 코드는 모두 [`loader/src`](loader/src)에 있습니다.
- GitHub도 같은 소스로 `winmm.dll`을 만들고 그 SHA-256을 [Actions](../../actions)의 기록에 남깁니다. 배포 글에 적힌 값, 받은 파일의 값과 견주어 보세요. PowerShell에서 `Get-FileHash winmm.dll`로 볼 수 있습니다.

게임 옆에 같은 이름의 DLL을 두는 방식은 악성코드도 쓰기 때문에, 백신이 잘못 의심할 수 있습니다. 유료 인증서로 서명한 파일도 아닙니다. 배포하기 전에 Windows Defender로 검사하지만 다른 백신은 모두 확인하지 못했습니다. 경고가 뜨면 SHA-256을 먼저 견주어 보고, 값이 다르면 쓰지 마세요. 값이 같은데도 경고가 뜨면 [Issues](../../issues/new/choose)에 백신 이름을 알려 주세요.

지우려면 `winmm.dll`과 `diavo_lang` 폴더를 지우면 됩니다. `versions` 폴더에 넣은 버전에도 `winmm.dll`이 있으면 함께 지우세요.

## 의견 보내기

어색한 번역이나 오류는 [Issues](../../issues/new/choose)에 남겨 주세요. 화면 그림과 `diavo_lang\log.txt`가 있으면 찾기 쉽습니다. `log.txt`에는 폴더 경로나 사용자 이름이 들어 있지 않습니다.

번역을 직접 고쳐 보내는 방법은 [CONTRIBUTING.md](CONTRIBUTING.md)에, 말투와 표기 규칙은 [번역 안내서](docs/translation-guide.md)([영어](docs/translation-guide-en.md))에, 이름과 용어는 [용어표](translations/glossary.tsv)에 있습니다.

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

## 라이선스

- 이 저장소에서 만든 코드: [Unlicense](LICENSE). 저작권자를 두지 않습니다. 누구나 조건 없이 쓰고, 고치고, 배포할 수 있습니다.
- 글꼴(`assets/`): 본고딕(Noto Sans CJK KR)의 일부인 `hangul.otf`, 나눔스퀘어 Bold, G마켓 산스 Medium. 모두 SIL Open Font License 1.1 (`assets/OFL.txt`)
- 그림 속의 글자(`translations/pictures/`)는 G마켓 산스, 나눔스퀘어, Bebas Neue로 그렸습니다. 모두 SIL Open Font License 1.1입니다. 효과음은 글꼴을 쓰지 않고 프로그램으로 그렸습니다.
- `loader/third_party/minhook`: MinHook, BSD 2-Clause License
- 게임과 일본어 원문의 권리는 원작자에게 있습니다.
