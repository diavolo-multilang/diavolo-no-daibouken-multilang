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

빌드와 시험 방법은 [README](README.md#만들기와-시험)에 있습니다. 코드를 고쳤으면 `python tests/run.py`를 통과해야 합니다. 화면이나 저장 파일에 영향을 주는 변경은 원본 게임이 있는 PC에서 `python tests/run.py --ingame`도 돌려 주세요.

보내 주신 코드도 [Unlicense](LICENSE)로 공개되어, 누구나 조건 없이 쓸 수 있게 됩니다.

`translations/codes.tsv`의 순서는 바꾸지 말고 뒤에 더하기만 합니다. 저장 파일의 한글 이름이 이 코드로 적혀 있어서, 순서가 바뀌면 다른 글자가 됩니다.

## 배포하기 (관리자)

1. `translations/ko.header.txt`와 `en.header.txt`의 `version`을 똑같이 올립니다. 형식은 `연도.월.번호`입니다.
2. `python tests/run.py --ingame`과 `python tests/ingame/soak.py 1 2 3`을 돌립니다.
3. `python tools/package.py`로 묶음을 만듭니다. Windows Defender 검사까지 마치고 SHA-256을 보여 줍니다.
4. 커밋하고 올린 뒤, GitHub 자동 검사의 마지막 줄에 나온 `winmm.dll`의 SHA-256이 3번에서 나온 값과 같은지 봅니다. 같은 소스에서는 같은 파일이 나와야 합니다. 다르면 배포하지 않습니다.
5. [Releases](../../releases)에 묶음을 올립니다. 바뀐 점과 SHA-256을 함께 적습니다.
