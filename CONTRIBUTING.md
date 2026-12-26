# 参加のしかた · 함께 고치기 · Contributing

[日本語](#日本語) · [한국어](#한국어) · [English](#english) · [README](README.md)

▶ をクリックすると開きます · ▶를 누르면 펴집니다 · Click ▶ to open a section

## 日本語

<details>
<summary><b>ご意見だけを送る</b></summary>

[Issues](../../issues/new/choose) から、翻訳の意見か不具合の報告を選んで書いてください。入力欄の説明は韓国語と英語ですが、日本語で書いてかまいません。翻訳については、画面の画像 1 枚と「こう直すとよい」という一言があれば十分です。

</details>

<details>
<summary><b>翻訳を自分で直して送る</b></summary>

翻訳はすべて [`translations/strings.tsv`](translations/strings.tsv) という 1 つのファイルにあります。何もインストールせずに、GitHub の画面で直せます。

1. ファイルを開き、鉛筆のボタン（Edit this file）を押します。
2. Ctrl+F で文を探し、`ko` 列（英語は `en` 列）を直します。列はタブ文字で区切られているので、タブを消さないでください。`id` と `ja` の列はそのままにします。
3. 韓国語をゲームの中で確かめた行は、`status` 列を `reviewed` に変えます。
4. 「Commit changes」を押して Pull Request を作ります。

Pull Request を作ると自動の検査が動きます。欄より長い文、画面の枠より幅の広い文、`%s` が変わった行があれば、赤い印と理由が行ごとに出ます。その行を直してください。

Excel で保存すると、引用符や `=` で始まる文が変わってしまいます。メモ帳や VS Code などのテキストエディターをお使いください。

文体、分かち書き、長さの決まりは[翻訳の手引き](docs/translation-guide.md)（韓国語、[英語版](docs/translation-guide-en.md)）にあります。ダンジョン名、タイトルロゴ、効果音のように画像になっている文字の直し方も、韓国語版の 9 章にあります。

#### 送る前にゲームで見る

ゲームのフォルダーの `diavo_lang\ko.txt`（英語は `en.txt`）をメモ帳で直し、ゲームを起動し直すとすぐに見られます。確かめたら、同じ内容を `strings.tsv` に書き写してください。これらのファイルは `strings.tsv` から作られるので、リポジトリにはありません。

</details>

<details>
<summary><b>名前と用語を変える</b></summary>

名前と用語は [`translations/glossary.tsv`](translations/glossary.tsv) にまとめています。ここにある言葉を変えるときは、根拠を書き、その言葉が出てくる文も一緒に直します。まだ直していない文は `python tools/check.py --list term` で分かります。

</details>

<details>
<summary><b>ほかの言語を加える</b></summary>

1 つの言語は、`diavo_lang` フォルダーの 1 つのテキストファイルです。`en.txt` を別の名前でコピーし、最初の 2 行の `language` と `name` を変えて文を訳すと、F9 の画面とゲーム内の言語の行に出ます。ファイルの先頭にある `menu` には、その行に使う「言語」という言葉を書きます。ゲームが描けない文字を含む名前や、半角 11 文字より長い名前は、言語コードで表示します。リポジトリに加えるには表に列を足す必要があるので、先に Issues でお知らせください。

</details>

<details>
<summary><b>コードを直す</b></summary>

作り方は下の「ビルドとテスト」にあります。コードを直したら `python tests/run.py` に合格する必要があります。画面やセーブに影響する変更は、オリジナルのゲームがある PC で `python tests/run.py --ingame` も実行してください。

送っていただいたコードと翻訳は、このプロジェクトの[ライセンス](LICENSE)で使われ、配布されます。Pull Request を送ると、これに同意したことになります。

`translations/codes.tsv` は順番を変えず、後ろに足すだけにしてください。セーブの中のハングルの名前がこの番号で書かれているため、順番が変わると別の文字になります。

</details>

<details>
<summary><b>動くしくみ</b></summary>

`winmm.dll` を `diavo.exe` の隣に置くと、ゲームが先に読み込みます。この DLL は、実行ファイルの中で文章を指しているアドレスを訳文に変え、ハングルを描き、タイトルメニューと設定画面に言語の行を加え、F9 の言語画面と名前の入力画面を出します。更新の確認とダウンロードもここで行います。音の機能は Windows 本来の `winmm.dll` に渡します。知らない実行ファイルなら、何も変えずに理由を知らせます。

詳しい設計と確かめた結果は [`docs/superpowers/specs`](docs/superpowers/specs) に、作りながら決めたことと後回しにしたことは[決定の記録](docs/decisions.md)にあります（どちらも韓国語）。

</details>

<details>
<summary><b>フォルダー</b></summary>

| フォルダー | 内容 |
|---|---|
| `translations/` | `strings.tsv` 翻訳の表（日本語・韓国語・英語）、`glossary.tsv` 用語集、`codes.tsv` ハングルの番号表、`screen.tsv` 文が画面に出る場所と幅、`pictures.tsv` と `pictures/` 画像の中の文字と効果音、`ko.header.txt`・`en.header.txt` 翻訳の版と言語ごとの設定 |
| `loader/` | DLL のソース（C） |
| `tools/` | ビルド、翻訳の検査、配布ファイルの作成（Python） |
| `tests/` | 単体テスト、ツールのテスト、ゲームを実際に起動するテスト |
| `assets/` | 配布に入れる書体とライセンス |

</details>

<details>
<summary><b>ビルドとテスト</b></summary>

```
python tools/build.py              DLL と翻訳ファイル → build/dist
python tests/run.py                単体テストとツールのテスト
python tests/run.py --ingame       ゲームを起動するテストまで（オリジナルのゲームが必要です）
python tests/ingame/soak.py 1 2 3  キーをでたらめに押しながら言語を変える長時間テスト（番号 1 つにつきゲーム 4 つを 1 分）
python tools/package.py            配布ファイル → build/diavolo-multilang-<版>.zip
```

`package.py` は Windows Defender で検査し、検出されれば止まります。

#### 開発環境の準備（一度だけ）

- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) の `llvm-mingw-20261215-ucrt-x86_64.zip` をダウンロードし、`%LOCALAPPDATA%\diavolo-dev\toolchain` に展開します。SHA-256: `3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797`
- Python 3.13 の仮想環境を `%LOCALAPPDATA%\diavolo-dev\venv` に作り、`pip install capstone==5.0.7 fonttools==4.69.1 pillow==13.0.0` を実行します。ゲームを起動するテストには `pycaw==20260927` も入れます。音を消し、音が出ているかを測るのに使います。
- ゲームを起動するテストは、オリジナルを `Downloads` フォルダーから探します。別の場所にあるときは、環境変数 `DIAVO_GAMES` で知らせます。フォルダー名は `tools/devenv.py` にあります。オリジナルは読むだけで、一時フォルダーのコピーを起動します。

</details>

<details>
<summary><b>配布する（管理者向け）</b></summary>

1. `translations/ko.header.txt` と `en.header.txt` の `version` を同じ値に上げます。形式は `年.月.番号` です。`docs/news.txt` に同じ版と、ゲームの中で見せるお知らせを言語ごとに 4 行まで書きます。1 行は 60 文字までです。
2. `python tests/run.py --ingame` と `python tests/ingame/soak.py 1 2 3` を実行します。
3. `python tools/package.py` で配布ファイルを作ります。Windows Defender の検査まで済ませ、SHA-256 を表示します。署名の鍵があれば、更新を知らせる `build/update.txt` もできます。
4. コミットして push したあと、GitHub の自動検査の最後の行に出る `winmm.dll` の SHA-256 が 3 の値と同じか確かめます。同じソースからは同じファイルができるはずです。違えば配布しません。
5. [Releases](../../releases) に配布ファイルと `update.txt` を一緒に載せます。タグは翻訳の版と同じにします（例：`2026.12.5`）。変更点と SHA-256 も書きます。ゲームは最新の配布の `update.txt` を読むので、これを忘れると新しい翻訳を知らせられません。
6. `README.md` の「これまでの変更」と「今後の計画」を、日本語、韓国語、英語の 3 か所とも直します。長くなれば `<details>` で折りたたみます。
7. 前の翻訳が入ったゲームを起動し、更新できるか一度確かめます。

#### 署名の鍵

ゲームの中の更新は、このリポジトリの鍵で署名したものだけを入れます。公開鍵は `loader/src/source.c` にあり、秘密鍵は管理者の PC にだけあります。

- `python tools/sign.py --new` が鍵を作り、公開鍵を表示します。一度だけ行います。
- `python tools/sign.py --backup <ファイル>` で秘密鍵を別に保管します。失うと、すでに配布した翻訳は新しい翻訳を受け取れず、全員が一度手作業で上書きすることになります。このファイルはリポジトリに載せたり、人に送ったりしません。

許可を得て、または[ライセンス](LICENSE)の 10 にしたがって別に配布するときは、`loader/src/source.c` のアドレスと公開鍵を自分のものに変えてください。そのままにすると、このリポジトリの翻訳に更新されます。

</details>

---

## 한국어

<details>
<summary><b>의견만 보내기</b></summary>

[Issues](../../issues/new/choose)에서 「번역 의견」이나 「오류 신고」를 골라 적어 주세요. 번역 의견은 화면 그림 한 장과 "이렇게 바꾸면 좋겠다"는 한 줄이면 충분합니다.

</details>

<details>
<summary><b>번역을 직접 고쳐 보내기</b></summary>

번역은 [`translations/strings.tsv`](translations/strings.tsv) 한 파일에 모두 있습니다. 프로그램을 설치하지 않고 GitHub 화면에서 바로 고칠 수 있습니다.

1. 파일을 열고 연필 단추(Edit this file)를 누릅니다.
2. Ctrl+F로 문장을 찾아 `ko` 칸(영어는 `en` 칸)을 고칩니다. 칸은 탭 문자로 나뉘어 있으니 탭을 지우지 마세요. `id`와 `ja` 칸도 그대로 둡니다.
3. 한국어를 게임에서 직접 확인한 줄은 `status` 칸을 `reviewed`로 바꿉니다.
4. 「Commit changes」를 눌러 Pull Request를 만듭니다.

Pull Request를 만들면 자동 검사가 돌아갑니다. 칸보다 길거나 화면의 상자보다 넓은 문장, `%s`가 달라진 줄이 있으면 빨간 표시와 함께 줄마다 이유가 나옵니다. 그 줄을 고치면 됩니다.

엑셀로 열어 저장하면 따옴표와 `=`로 시작하는 문장이 바뀝니다. 메모장이나 VS Code 같은 글 편집기를 써 주세요.

말투, 띄어쓰기, 조사 표시 `은(는)`, 칸의 길이는 [번역 안내서](docs/translation-guide.md)에 정리해 두었습니다. 던전 이름, 타이틀 로고, 효과음처럼 그림으로 된 글자를 바꾸는 방법도 그 문서의 9장에 있습니다.

#### 보내기 전에 게임에서 보기

게임 폴더의 `diavo_lang\ko.txt`(영어는 `en.txt`)를 메모장으로 고치고 게임을 다시 켜면 바로 보입니다. 확인한 뒤 같은 내용을 `strings.tsv`에 옮기세요. 이 파일들은 `strings.tsv`에서 만들어지는 것이라 저장소에는 없습니다.

</details>

<details>
<summary><b>이름과 용어 바꾸기</b></summary>

이름과 용어는 [`translations/glossary.tsv`](translations/glossary.tsv)에 모아 두었습니다. 여기 있는 말을 바꾸려면 근거를 적고, 그 말이 나오는 문장도 함께 고칩니다. 어떤 문장이 남았는지는 `python tools/check.py --list term`이 알려 줍니다.

</details>

<details>
<summary><b>다른 언어 더하기</b></summary>

언어 하나가 `diavo_lang` 폴더의 글 파일 하나입니다. `en.txt`를 다른 이름으로 복사해 첫 두 줄의 `language`와 `name`을 바꾸고 문장을 옮기면 F9 창과 게임 안의 「언어」 줄에 나옵니다. 머리말의 `menu`에는 그 줄에 쓸 「언어」라는 말을 적습니다. 게임이 그릴 수 없는 글자가 있거나 반각 11자(한글 5자)보다 긴 이름은 「언어」 줄에 언어 코드로 나옵니다. 저장소에 넣을 때는 표에 열을 더해야 하니 먼저 Issues에 알려 주세요.

</details>

<details>
<summary><b>코드 고치기</b></summary>

방법은 아래의 「만들기와 시험」에 있습니다. 코드를 고쳤으면 `python tests/run.py`를 통과해야 합니다. 화면이나 저장 파일에 영향을 주는 변경은 원본 게임이 있는 PC에서 `python tests/run.py --ingame`도 돌려 주세요.

보내 주신 코드와 번역은 이 프로젝트의 [라이선스](LICENSE)로 쓰이고 배포됩니다. Pull Request를 보내면 여기에 동의하는 것입니다.

`translations/codes.tsv`의 순서는 바꾸지 말고 뒤에 더하기만 합니다. 저장 파일의 한글 이름이 이 코드로 적혀 있어서, 순서가 바뀌면 다른 글자가 됩니다.

</details>

<details>
<summary><b>어떻게 동작하나</b></summary>

`winmm.dll`을 `diavo.exe` 옆에 두면 게임이 먼저 불러옵니다. 이 DLL은 실행 파일 안의 문장을 가리키는 주소를 번역문으로 바꾸고, 한글을 그리고, 타이틀 메뉴와 설정 화면에 「언어」 줄을 넣고, F9 언어 창과 이름 입력창을 띄웁니다. 업데이트 확인과 내려받기도 여기서 합니다. 소리 기능은 Windows의 진짜 `winmm.dll`로 넘깁니다. 아는 실행 파일이 아니면 아무것도 바꾸지 않고 이유를 알려 줍니다.

자세한 설계와 확인한 결과는 [1단계](docs/superpowers/specs/2026-12-23-multilang-loader-design.md), [2단계](docs/superpowers/specs/2026-12-23-stage2-korean-design.md), [3단계](docs/superpowers/specs/2026-12-25-stage3-menu-design.md), [4단계](docs/superpowers/specs/2026-12-25-stage4-english-design.md), [5단계](docs/superpowers/specs/2026-12-25-stage5-pictures-design.md), [6단계](docs/superpowers/specs/2026-12-25-stage6-options-design.md), [8단계](docs/superpowers/specs/2026-12-26-stage8-update-design.md) 설계 문서에 있습니다. 만들면서 정한 것과 미뤄 둔 것은 [결정 기록](docs/decisions.md)에 있습니다.

</details>

<details>
<summary><b>폴더</b></summary>

| 폴더 | 내용 |
|---|---|
| `translations/` | `strings.tsv` 번역 표(일본어·한국어·영어), `glossary.tsv` 용어표, `codes.tsv` 한글 코드표, `screen.tsv` 문장이 화면에 나오는 자리와 폭, `pictures.tsv`와 `pictures/` 그림 속의 글자와 효과음, `ko.header.txt`·`en.header.txt` 번역 버전과 언어별 설정 |
| `loader/` | DLL 소스 (C) |
| `tools/` | 빌드, 번역 검사, 묶음 만들기 (Python) |
| `tests/` | 단위 시험, 도구 시험, 게임을 실제로 켜는 시험 |
| `assets/` | 배포에 넣는 글꼴과 라이선스 |

</details>

<details>
<summary><b>만들기와 시험</b></summary>

```
python tools/build.py              DLL과 번역 파일   → build/dist
python tests/run.py                단위 시험과 도구 시험
python tests/run.py --ingame       게임을 실제로 켜는 시험까지 (원본 게임이 필요합니다)
python tests/ingame/soak.py 1 2 3  아무 키나 누르며 언어를 바꾸는 오래 돌리기 (번호 하나에 게임 4개를 1분)
python tools/package.py            배포 묶음        → build/diavolo-multilang-<버전>.zip
```

`package.py`는 Windows Defender로 검사해서 탐지되면 멈춥니다.

#### 개발 도구 준비 (한 번만)

- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) `llvm-mingw-20261215-ucrt-x86_64.zip`을 받아 `%LOCALAPPDATA%\diavolo-dev\toolchain`에 풉니다. SHA-256: `3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797`
- Python 3.13 가상 환경을 `%LOCALAPPDATA%\diavolo-dev\venv`에 만들고 `pip install capstone==5.0.7 fonttools==4.69.1 pillow==13.0.0`을 실행합니다. 게임을 켜는 시험을 하려면 `pycaw==20260927`도 설치합니다. 소리를 끄고, 소리가 나는지 재는 데 씁니다.
- 게임을 켜는 시험은 원본을 `Downloads` 폴더에서 찾습니다. 다른 곳에 있으면 환경 변수 `DIAVO_GAMES`로 알려 줍니다. 폴더 이름은 `tools/devenv.py`에 있습니다. 원본은 읽기만 하고, 임시 폴더의 복사본을 실행합니다.

</details>

<details>
<summary><b>배포하기 (관리자)</b></summary>

1. `translations/ko.header.txt`와 `en.header.txt`의 `version`을 똑같이 올립니다. 형식은 `연도.월.번호`입니다. `docs/news.txt`에 같은 버전과, 게임 안에서 보일 소식을 언어마다 네 줄까지 적습니다. 한 줄은 60자까지입니다.
2. `python tests/run.py --ingame`과 `python tests/ingame/soak.py 1 2 3`을 돌립니다.
3. `python tools/package.py`로 묶음을 만듭니다. Windows Defender 검사까지 마치고 SHA-256을 보여 줍니다. 서명 열쇠가 있으면 묶음을 알리는 `build/update.txt`도 생깁니다.
4. 커밋하고 올린 뒤, GitHub 자동 검사의 마지막 줄에 나온 `winmm.dll`의 SHA-256이 3번에서 나온 값과 같은지 봅니다. 같은 소스에서는 같은 파일이 나와야 합니다. 다르면 배포하지 않습니다.
5. [Releases](../../releases)에 묶음과 `update.txt`를 함께 올립니다. 태그는 번역 버전과 똑같이 적습니다(예: `2026.12.5`). 바뀐 점과 SHA-256을 함께 적습니다. 게임은 가장 최근 배포판의 `update.txt`를 읽으므로, 이 파일을 빠뜨리면 새 번역을 알리지 못합니다.
6. `README.md`의 「바뀐 것」과 「앞으로의 계획」을 일본어, 한국어, 영어 세 곳에서 모두 고칩니다. 길어지면 `<details>`로 접습니다.
7. 지난 번역이 든 게임을 켜서 업데이트가 되는지 한 번 확인합니다.

#### 서명 열쇠

게임 안 업데이트는 이 저장소의 열쇠로 서명한 것만 설치합니다. 공개 열쇠는 `loader/src/source.c`에 있고, 비밀 열쇠는 관리자의 PC에만 있습니다.

- `python tools/sign.py --new`가 열쇠를 만들고 공개 열쇠를 보여 줍니다. 한 번만 합니다.
- `python tools/sign.py --backup <파일>`로 비밀 열쇠를 따로 보관합니다. 잃어버리면 이미 나간 번역은 새 번역을 받지 못하고, 모두가 한 번 직접 덮어써야 합니다. 이 파일은 저장소에 올리거나 남에게 보내지 않습니다.

허락을 받거나 [라이선스](LICENSE) 10항에 따라 따로 배포할 때는 `loader/src/source.c`의 주소와 공개 열쇠를 자기 것으로 바꾸세요. 그대로 두면 이 저장소의 번역으로 업데이트됩니다.

</details>

---

## English

<details>
<summary><b>Only sending feedback</b></summary>

Choose "Translation feedback" or "Bug report" in [Issues](../../issues/new/choose). For the translation, one screenshot and one line saying how it should read are enough. For errors, the contents of `diavo_lang\log.txt` help a lot; it does not contain folder paths or your user name.

</details>

<details>
<summary><b>Fixing the translation yourself</b></summary>

All text is in one file, [`translations/strings.tsv`](translations/strings.tsv). You can edit it on GitHub without installing anything.

1. Open the file and press the pencil button (Edit this file).
2. Find the line with Ctrl+F and change the `en` column (`ko` for Korean). The columns are separated by tab characters, so do not delete the tabs. Leave `id` and `ja` as they are.
3. If you checked a Korean line in the game itself, change its `status` column to `reviewed`.
4. Press "Commit changes" to make a pull request.

A pull request is checked automatically. If a line is too long for its place, wider than its box on the screen, or has a changed `%s`, you get a red mark and the reason for each line. Fix those lines.

Do not save the file with Excel; it changes quotation marks and lines that start with `=`. Use a text editor such as Notepad or VS Code.

The rules for style, length and names are in the [translation guide](docs/translation-guide-en.md). How to change words that are drawn into pictures, such as dungeon names, the title logo and sound effects, is in chapter 9 of the [Korean guide](docs/translation-guide.md).

#### Seeing it in the game first

Edit `diavo_lang\en.txt` (`ko.txt` for Korean) in your game folder with Notepad and start the game again. Then make the same change in `strings.tsv`. These files are made from `strings.tsv`, so they are not in the repository.

</details>

<details>
<summary><b>Changing names and terms</b></summary>

Names and terms are collected in [`translations/glossary.tsv`](translations/glossary.tsv). To change one, please give your source and also fix the lines that use it. `python tools/check.py --list term` shows which lines are left.

</details>

<details>
<summary><b>Adding another language</b></summary>

A language is one text file in the `diavo_lang` folder. Copy `en.txt` under another name, change `language` and `name` in its first two lines, and translate the lines. It then appears in the F9 window and in the game's "Language" row. `menu` at the top of the file is the word for "Language" in that row. A name with letters the game cannot draw, or longer than 11 half-width characters, is shown as its language code. Letters such as `é` or `ü` do not work in the text yet. To add a language to this repository, please open an issue first, because the table needs a new column.

</details>

<details>
<summary><b>Changing the code</b></summary>

See "Building and testing" below. Changed code has to pass `python tests/run.py`. If the change affects the screen or save files, please also run `python tests/run.py --ingame` on a PC that has the original game.

Code and translations you send are used and distributed under this project's [license](LICENSE). By sending a pull request you agree to this.

Never change the order in `translations/codes.tsv`; only add to its end. Korean names in save files are written with these codes, so a different order would turn them into other letters.

</details>

<details>
<summary><b>How it works</b></summary>

The game loads `winmm.dll` from its own folder first. This DLL points the game to the translated lines, draws Korean letters, adds the "Language" rows to the title menu and the settings, and shows the F9 window and the window for naming items. It also checks for and downloads updates. Sound still goes to the real `winmm.dll` of Windows. If it does not know the `diavo.exe` it finds, it changes nothing and tells you why.

The detailed designs and test results are in [`docs/superpowers/specs`](docs/superpowers/specs), and what was decided or put off along the way is in the [decision log](docs/decisions.md) (both in Korean).

</details>

<details>
<summary><b>Folders</b></summary>

| Folder | Contents |
|---|---|
| `translations/` | `strings.tsv` translation table (Japanese, Korean, English), `glossary.tsv` glossary, `codes.tsv` codes of the Korean letters, `screen.tsv` where each line appears and how wide it may be, `pictures.tsv` and `pictures/` words and sound effects inside pictures, `ko.header.txt` and `en.header.txt` translation version and settings of each language |
| `loader/` | source of the DLL (C) |
| `tools/` | building, checking the translation, packaging (Python) |
| `tests/` | unit tests, tool tests, tests that start the real game |
| `assets/` | fonts in the release and their licenses |

</details>

<details>
<summary><b>Building and testing</b></summary>

```
python tools/build.py              DLL and translation files → build/dist
python tests/run.py                unit tests and tool tests
python tests/run.py --ingame       also the tests that start the game (needs the original game)
python tests/ingame/soak.py 1 2 3  long run: random keys while switching languages (4 games for 1 minute per number)
python tools/package.py            release file → build/diavolo-multilang-<version>.zip
```

`package.py` scans the result with Windows Defender and stops if anything is detected.

#### Setting up the tools (once)

- Download `llvm-mingw-20261215-ucrt-x86_64.zip` from [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) and unpack it into `%LOCALAPPDATA%\diavolo-dev\toolchain`. SHA-256: `3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797`
- Make a Python 3.13 virtual environment in `%LOCALAPPDATA%\diavolo-dev\venv` and run `pip install capstone==5.0.7 fonttools==4.69.1 pillow==13.0.0`. The tests that start the game also need `pycaw==20260927`, which mutes the game and measures whether it makes a sound.
- The tests that start the game look for the original in your `Downloads` folder. If it is somewhere else, set the environment variable `DIAVO_GAMES`. The folder names are in `tools/devenv.py`. The original is only read; a copy in a temporary folder is started.

</details>

<details>
<summary><b>Making a release (maintainers)</b></summary>

1. Raise `version` in `translations/ko.header.txt` and `en.header.txt` to the same value, in the form `year.month.number`. Write the same version into `docs/news.txt`, with up to four lines of news per language to be shown in the game, 60 characters per line at most.
2. Run `python tests/run.py --ingame` and `python tests/ingame/soak.py 1 2 3`.
3. Make the release file with `python tools/package.py`. It also runs the Windows Defender scan and shows the SHA-256. If you have the signing key, it makes `build/update.txt`, which announces the update, too.
4. Commit and push, then compare the SHA-256 of `winmm.dll` in the last line of GitHub's automatic check with the value from step 3. The same source must give the same file. If they differ, do not release.
5. Upload the release file and `update.txt` together in [Releases](../../releases). The tag is the translation version (for example `2026.12.5`). Write down the changes and the SHA-256. The game reads `update.txt` of the latest release, so without it nobody hears about the new translation.
6. Update "What has changed so far" and "What comes next" in `README.md` in all three languages: Japanese, Korean and English. Fold long parts with `<details>`.
7. Start a game that has the previous translation and check once that it updates.

#### The signing key

Updates inside the game are only installed if they are signed with this repository's key. The public key is in `loader/src/source.c`; the private key is only on the maintainer's PC.

- `python tools/sign.py --new` makes the key and shows the public key. This is done once.
- `python tools/sign.py --backup <file>` keeps a separate copy of the private key. If it is lost, translations that are already out can no longer receive new ones, and everybody has to copy the files over by hand once. Never upload this file or send it to anyone.

If you release your own version with permission or under section 10 of the [license](LICENSE), change the address and the public key in `loader/src/source.c` to your own. Otherwise it will update to the translation of this repository.

</details>
