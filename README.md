# ディアボロの大冒険 · 디아볼로의 대모험 · Diavolo no Daibouken

**多言語化プロジェクト · 다국어 번역 · Multi-language translation**

[日本語](#日本語) · [한국어](#한국어) · [English](#english) · [Releases](../../releases)

▶ をクリックすると開きます · ▶를 누르면 펴집니다 · Click ▶ to open a section

## 日本語

フリーゲーム「ディアボロの大冒険」0.16 を、日本語のオリジナル版はそのままに、韓国語や英語でも遊べるようにする、ファンによる非公式プロジェクトです。

**収益化は一切行いません。** 収益化をめぐって問題を起こしたくないので、販売も、広告も、寄付の受け付けもしません。ゲームと原作の権利は、それぞれの権利者に帰属します。

### はじめかた

![ゲームのフォルダーを導入ツールにドロップし、「ここに入れる」を選ぶと、準備ができて起動できる](docs/images/install-ja.gif)

1. [入手先](docs/get-the-game.md)からオリジナル版をダウンロードして展開します。0.16-10 か 0.16-12「The Run」がおすすめです。アップローダーは **2027 年 1 月 20 日に終了**します。
2. [Releases](../../releases/latest) から `Diavolo-Starter.exe` をダウンロードして開きます。
3. ゲームのフォルダーをウィンドウにドロップし、「ここに入れる」を選びます。
4. 「今すぐ起動」を選び、言語を選びます。あとからタイトルメニューの「言語」でも変えられます。

<details>
<summary><b>導入ツールで使えるファイル、自分で入れる方法</b></summary>

| お持ちのもの | 対応 |
|---|---|
| 0.16-03、0.16-10、0.16-12「The Run」のオリジナル | 使えます。zip はそのまま、パスワード付きの zip、7z、rar は展開したフォルダーをドロップします。 |
| この翻訳を入れて使っていたフォルダー | 使えます。 |
| ほかの統合版の 0.16-10 と The Run | 使えます。コピーをオリジナルに戻して使います。 |
| ほかの統合版のスティール・ボール・ラン | まだ使えません。 |
| `diavo.exe` を書き換えた以前の韓国語版 | 使えません。オリジナルが必要です。セーブは移せます。 |
| 0.15 以前のオリジナル | 追加できますが、日本語のまま起動します。 |

- ドロップしたファイルは読むだけで、新しいフォルダーにコピーします。新しく入れるときは、フォルダーの中のセーブも一緒にコピーします。すでにあるゲームとセーブは上書きしません。
- 別の版をもう一度ドロップすると、起動時に選べる版として加わります。
- インターネットに接続せず、管理者権限も求めません。有料の証明書で署名していないため、開くときに Windows が警告することがあります。配布ページの SHA-256 と同じ値か確かめてから開いてください。

**自分で入れる場合：** Releases の `diavolo-multilang-….zip` をダウンロードし、中の `winmm.dll` と `diavo_lang` フォルダーを `diavo.exe` の隣に置きます。

</details>

<details>
<summary><b>これまでの変更</b></summary>

| 版 | 主な変更 |
|---|---|
| [2026.12.7](../../releases/tag/2026.12.7) | The Run のセーブが 0.16-03・0.16-10 と混ざっても失われないようにしました。起動時に見分けて `diavo_lang\saves` に移し、画面で知らせます。変換できなかったときも知らせます。 |
| [2026.12.6](../../releases/tag/2026.12.6) | 0.16-12「The Run」に対応しました。ゲームのフォルダーか zip をドロップするだけで使える `Diavolo-Starter.exe` を加えました。日本語のご意見フォームを用意し、ライセンスを変更しました。 |
| [2026.12.5](../../releases/tag/2026.12.5) | ゲームの中から翻訳を更新できるようになりました。初回起動時に言語を選ぶ画面が出ます。0.16-03 と 0.16-10 のセーブを引き継げます。`versions` フォルダーに入れた別の版を選んで起動できます。 |
| [2026.12.4](../../releases/tag/2026.12.4) · [2026.12.3](../../releases/tag/2026.12.3) · [2026.12.2](../../releases/tag/2026.12.2) | 韓国語版を初めて公開し、英語を追加しました。タイトルメニューとゲーム中の設定で言語を変えられます。画像の中の文字も切り替わります。韓国語の書体と効果音の文字を選べます。 |

</details>

<details>
<summary><b>今後の計画</b></summary>

1. **開発中**：The Run に「スティール・ボール・ラン」拡張（全 50 階のレース）を加えた版。制作者の方から許可をいただいています。いただいたご意見による翻訳の修正も並行して行います。
2. **次の版での整理**：F9 の言語画面をなくします。言語はタイトルメニューとゲーム中の設定で変えられます。
3. **さらに先**：新しいコンテンツ。多くの方に遊んでいただけるようになれば、繁体字中国語、簡体字中国語、スペイン語、ロシア語も追加します。

日程は決まっていません。順番は変わることがあります。

</details>

<details>
<summary><b>できること</b></summary>

- ゲームを起動したまま、日本語、韓国語、英語を切り替えられます。
- 画像の中の文字（タイトルロゴ、ダンジョン名、叫び声など）も切り替わります。
- 韓国語では、3 種類の書体と、効果音の文字（日本語の原画か韓国語）を選べます。
- `diavo.exe` と `data.dat` は書き換えません。
- 0.16-03、0.16-10、0.16-12「The Run」で動作を確認しています。

<img src="docs/images/language.gif" width="420" alt="タイトルメニューの「言語」を押すたびに、日本語、英語、韓国語に切り替わる">

</details>

<details>
<summary><b>更新、セーブ、ほかの版</b></summary>

- **更新：** 新しい翻訳が出ると、タイトル画面でお知らせします。ゲームの中でダウンロードして入れ替えるので、**セーブを移す必要はありません**。2026.12.4 以前をお使いの方は、一度だけ手作業で上書きしてください。
- **通信：** 1 日 1 回、このリポジトリの配布ページを確認します。個人情報は送りません。初回起動時の言語の画面で止められます。あとから止めるには、`diavo_lang\settings.ini` の `[update]` に `check=off` と書きます。署名を確認できたファイルだけを入れます。
- **セーブ：** 0.16-03 と 0.16-10 のセーブは、もう一方に入れると起動時に変換します。元のファイルは `diavo_lang\saves` に残します。The Run のセーブは形が違うため変換しません。The Run と 0.16-03・0.16-10 のセーブを入れ違えると、起動時に版の合わないセーブを `diavo_lang\saves` に移して知らせます。
- **ほかの版：** ゲームのフォルダーに `versions` フォルダーを作り、お持ちの版をフォルダーごと入れると、起動時に選べます。翻訳されるのは 0.16-03、0.16-10、0.16-12「The Run」で、ほかの版は日本語のまま起動します。0.15 以前は確認していません。
- **ゲーム本体は、どの版もここでは配布しません。** 制作者が再配布を許可していないためです。これまでの版は[一覧表](docs/versions.tsv)にまとめました。

</details>

<details>
<summary><b>winmm.dll とは？ 安全ですか？</b></summary>

翻訳を表示するための、このプロジェクトのプログラムです。Windows にも音を扱う同じ名前のファイルがありますが、ゲームは自分のフォルダーにあるものを先に読み込みます。そのため、ゲーム本体を書き換えずに翻訳できます。音の機能は Windows 本来のファイルに渡します。

**すること**

- 起動中のゲームの文章と画像を、選んだ言語で表示します。
- 別の版のセーブを変換し、元のファイルを残します。
- 1 日 1 回、このリポジトリに新しい翻訳があるか確認します。止めることもできます。

**しないこと**

- ゲームのフォルダーの外にファイルを書き込みません。レジストリを変更しません。Windows と一緒に起動しません。
- 個人情報を集めたり送ったりしません。接続先は GitHub だけです。ウェブサイトを開くときと同じく、GitHub には IP アドレスが見えます。
- 管理者権限を求めません。

**確かめ方**

- ソースコードはすべて [`loader/src`](loader/src) にあります。
- GitHub も同じソースから `winmm.dll` を作り、SHA-256 を [Actions](../../actions) の記録に残します。配布ページの値、お手元のファイルの値と比べてください。PowerShell の `Get-FileHash winmm.dll` で確認できます。

ゲームの隣に同じ名前の DLL を置く方法はマルウェアも使うため、ウイルス対策ソフトが誤って警告することがあります。有料の証明書による署名もありません。警告が出たら、まず SHA-256 を比べ、値が違えば使わないでください。値が同じなら、[Issues](../../issues/new/choose) でソフトの名前をお知らせください。

**取り除くには** `winmm.dll` と `diavo_lang` フォルダーを削除します。`versions` に入れた版に `winmm.dll` があれば、それも削除してください。

</details>

<details>
<summary><b>翻訳について</b></summary>

- 原文を忠実に訳し、内容を削ったり和らげたりしません。名前と用語は公式の翻訳に従います。
- **韓国語：** AI で作られた既存の韓国語版を引き継ぎました。作者の方が、ほかの人に開発を続けてほしいと望まれたためです。すべての文を AI で日本語の原文と 2 回照らし合わせ、1,699 文を直したり補ったりしました。
- **英語：** AI が日本語の原文から 5,317 文のうち 5,315 文を訳しました。残る 2 文は日本語で表示します。
- どちらも、人がすべてを確認した翻訳ではありません。不自然な文があれば、ぜひお知らせください。

</details>

<details>
<summary><b>ご意見、翻訳や開発への参加</b></summary>

- 不自然な翻訳や不具合は [Issues](../../issues/new/choose) へお寄せください。日本語の入力欄があります。画面の画像と `diavo_lang\log.txt` があると助かります。`log.txt` にフォルダーの場所やユーザー名は入りません。
- 翻訳の直し方、言語の追加、ビルドとテスト：[参加のしかた](CONTRIBUTING.md#日本語) · 名前と用語：[用語集](translations/glossary.tsv)

</details>

---

## 한국어

무료 게임 「디아볼로의 대모험」 0.16을 일본어 원본은 그대로 둔 채 한국어와 영어로도 즐길 수 있게 하는, 팬이 만드는 비공식 프로젝트입니다.

**수익화는 절대 하지 않습니다.** 수익화로 문제를 일으키고 싶지 않습니다. 팔지 않고, 광고를 붙이지 않고, 후원금도 받지 않습니다. 게임과 원작의 권리는 각각의 권리자에게 있습니다.

### 시작하기

![게임 폴더를 도우미 창에 끌어다 놓고 「여기에 넣기」를 고르면, 준비가 끝나고 게임을 켤 수 있다](docs/images/install-ko.gif)

1. [게임 받는 곳](docs/get-the-game.md)에서 원본을 받아 압축을 풉니다. 0.16-10이나 0.16-12 「더 런」을 권합니다. 올라와 있는 곳이 **2027년 1월 20일에 문을 닫습니다**.
2. [Releases](../../releases/latest)에서 `Diavolo-Starter.exe`를 받아 켭니다.
3. 게임 폴더를 창에 끌어다 놓고 「여기에 넣기」를 고릅니다.
4. 「지금 켜기」를 고르고 언어를 고릅니다. 나중에 타이틀 메뉴의 「언어」에서도 바꿀 수 있습니다.

<details>
<summary><b>도우미가 받는 파일, 직접 넣는 방법</b></summary>

| 가지고 있는 것 | 지원 |
|---|---|
| 0.16-03, 0.16-10, 0.16-12 「더 런」 원본 | 됩니다. zip은 그대로, 비밀번호가 걸린 zip과 7z, rar은 압축을 푼 폴더를 놓습니다. |
| 이 번역을 넣어 쓰던 폴더 | 됩니다. |
| 다른 통합판의 0.16-10과 더 런 | 됩니다. 복사본을 원본으로 되돌려 씁니다. |
| 다른 통합판의 스틸 볼 런 | 아직 안 됩니다. |
| `diavo.exe`를 고친 예전 한글판 | 안 됩니다. 원본이 필요합니다. 세이브는 옮길 수 있습니다. |
| 0.15 이하의 원본 | 더할 수 있지만 일본어 그대로 켜집니다. |

- 놓은 파일은 읽기만 하고 새 폴더에 복사합니다. 새로 넣을 때는 폴더 안의 세이브도 함께 복사합니다. 이미 있는 게임과 세이브는 덮어쓰지 않습니다.
- 다른 버전을 다시 놓으면, 켤 때 고를 수 있는 버전으로 더해집니다.
- 인터넷에 접속하지 않고 관리자 권한도 요구하지 않습니다. 유료 인증서로 서명하지 않아서 처음 켤 때 Windows가 경고할 수 있습니다. 배포 페이지의 SHA-256과 값이 같은지 확인한 뒤 켜 주세요.

**직접 넣으려면:** Releases의 `diavolo-multilang-….zip`을 받아, 안에 든 `winmm.dll`과 `diavo_lang` 폴더를 `diavo.exe` 옆에 넣습니다.

</details>

<details>
<summary><b>지금까지 바뀐 것</b></summary>

| 배포판 | 주요 변경 |
|---|---|
| [2026.12.7](../../releases/tag/2026.12.7) | 더 런의 세이브가 0.16-03, 0.16-10과 섞여도 사라지지 않게 했습니다. 켤 때 알아보고 `diavo_lang\saves`로 옮긴 뒤 창으로 알립니다. 세이브를 바꾸지 못했을 때도 알려 줍니다. |
| [2026.12.6](../../releases/tag/2026.12.6) | 0.16-12 「더 런」을 지원합니다. 게임 폴더나 zip을 끌어다 놓기만 하면 되는 `Diavolo-Starter.exe`를 더했습니다. 일본어 의견 양식을 만들고 라이선스를 바꾸었습니다. |
| [2026.12.5](../../releases/tag/2026.12.5) | 게임 안에서 번역을 업데이트할 수 있습니다. 처음 켤 때 언어를 고르는 창이 뜹니다. 0.16-03과 0.16-10의 세이브를 서로 이어 할 수 있습니다. `versions` 폴더에 넣은 다른 버전을 골라 켤 수 있습니다. |
| [2026.12.4](../../releases/tag/2026.12.4) · [2026.12.3](../../releases/tag/2026.12.3) · [2026.12.2](../../releases/tag/2026.12.2) | 한국어판을 처음 공개하고 영어를 더했습니다. 타이틀 메뉴와 게임 중 설정에서 언어를 바꿀 수 있고, 그림 속의 글자도 바뀝니다. 한국어 글꼴과 효과음 글자를 고를 수 있습니다. |

</details>

<details>
<summary><b>앞으로의 계획</b></summary>

1. **개발 중:** 더 런에 「스틸 볼 런」 확장(전 50층 레이스)을 더한 버전. 만든 분의 허락을 받았습니다. 보내 주신 의견으로 번역을 고치는 일도 함께 합니다.
2. **다음 버전에서 정리:** F9 언어 창을 없앱니다. 언어는 타이틀 메뉴와 게임 중 설정에서 바꿀 수 있습니다.
3. **더 나중:** 새로운 콘텐츠. 프로젝트가 인기를 얻으면 중국어 번체, 중국어 간체, 스페인어, 러시아어도 더합니다.

날짜는 정하지 않았고, 순서는 바뀔 수 있습니다.

</details>

<details>
<summary><b>지금 되는 것</b></summary>

- 게임을 켠 채로 한국어, 영어, 일본어를 바꿀 수 있습니다.
- 그림 속의 글자(타이틀 로고, 던전 이름, 외침 등)도 함께 바뀝니다.
- 한국어에서는 글꼴 3가지와 효과음 글자(한국어 또는 원래의 일본어)를 고를 수 있습니다.
- 원본 `diavo.exe`와 `data.dat`는 바꾸지 않습니다.
- 0.16-03, 0.16-10, 0.16-12 「더 런」에서 시험했습니다.

<img src="docs/images/language.gif" width="420" alt="타이틀 메뉴의 「언어」를 누를 때마다 일본어, 영어, 한국어로 바뀐다">

</details>

<details>
<summary><b>업데이트, 세이브, 다른 버전</b></summary>

- **업데이트:** 새 번역이 나오면 타이틀 화면에서 알려 줍니다. 게임 안에서 받아 바꾸므로 **세이브 파일을 옮길 필요가 없습니다**. 2026.12.4 이전 번역을 쓰고 있다면 한 번만 직접 덮어써 주세요.
- **통신:** 하루에 한 번 이 저장소의 배포 페이지를 확인합니다. 개인 정보는 보내지 않고, 처음 켤 때 뜨는 언어 창에서 끌 수 있습니다. 나중에 끄려면 `diavo_lang\settings.ini`의 `[update]`에 `check=off`라고 적습니다. 서명을 확인한 파일만 설치합니다.
- **세이브:** 0.16-03과 0.16-10의 세이브는 서로 넣으면 켤 때 맞게 바꿉니다. 원래 파일은 `diavo_lang\saves`에 남깁니다. 더 런의 세이브는 모양이 달라 바꾸지 못합니다. 더 런과 0.16-03·0.16-10의 세이브를 서로 넣으면, 켤 때 버전이 다른 세이브를 `diavo_lang\saves`로 옮기고 창으로 알립니다.
- **다른 버전:** 게임 폴더에 `versions` 폴더를 만들고 가지고 있는 버전을 폴더째 넣으면 켤 때 고를 수 있습니다. 번역되는 것은 0.16-03, 0.16-10, 0.16-12 「더 런」이고, 다른 버전은 일본어 그대로 켜집니다. 0.15 이하는 시험하지 못했습니다.
- **어떤 버전의 게임 본체도 여기서 나눠 주지 않습니다.** 제작진이 다시 나눠 주는 것을 허락하지 않았기 때문입니다. 지금까지 나온 버전은 [버전 표](docs/versions.tsv)에 있습니다.
- 기존 한글판의 `diavo.exe`에는 쓸 수 없습니다. 세이브 옮기기와 이름 짓기는 [설명서](docs/README-player.txt)에 있습니다.

</details>

<a id="winmmdll은-무엇인가요-안전한가요"></a>

<details>
<summary><b>winmm.dll은 무엇인가요? 안전한가요?</b></summary>

번역을 보여 주는 이 프로젝트의 프로그램입니다. Windows에도 소리를 맡는 같은 이름의 파일이 있는데, 게임은 자기 폴더에 있는 것을 먼저 불러옵니다. 그래서 원본 게임을 고치지 않고도 번역할 수 있습니다. 소리 기능은 Windows의 진짜 파일로 그대로 넘깁니다.

**하는 일**

- 켜져 있는 게임의 문장과 그림을 고른 언어로 바꿔 보여 줍니다.
- 다른 버전의 세이브를 이 버전에 맞게 바꾸고, 원래 파일을 남깁니다.
- 하루에 한 번 이 저장소에 새 번역이 있는지 확인합니다. 끌 수 있습니다.

**하지 않는 일**

- 게임 폴더 밖에 파일을 쓰지 않고, 레지스트리를 바꾸지 않고, Windows를 켤 때 저절로 시작하지 않습니다.
- 개인 정보를 모으거나 보내지 않습니다. 접속하는 곳은 GitHub뿐이고, 웹 사이트를 열 때처럼 GitHub에 IP 주소가 보입니다.
- 관리자 권한을 요구하지 않습니다.

**직접 확인하는 방법**

- 소스 코드는 모두 [`loader/src`](loader/src)에 있습니다.
- GitHub도 같은 소스로 `winmm.dll`을 만들고 SHA-256을 [Actions](../../actions)의 기록에 남깁니다. 배포 글에 적힌 값, 받은 파일의 값과 견주어 보세요. PowerShell에서 `Get-FileHash winmm.dll`로 볼 수 있습니다.

게임 옆에 같은 이름의 DLL을 두는 방식은 악성코드도 쓰기 때문에, 백신이 잘못 의심할 수 있습니다. 유료 인증서로 서명한 파일도 아닙니다. 경고가 뜨면 SHA-256을 먼저 견주어 보고, 값이 다르면 쓰지 마세요. 값이 같은데도 경고가 뜨면 [Issues](../../issues/new/choose)에 백신 이름을 알려 주세요.

**지우려면** `winmm.dll`과 `diavo_lang` 폴더를 지웁니다. `versions`에 넣은 버전에도 `winmm.dll`이 있으면 함께 지우세요.

</details>

<details>
<summary><b>번역에 대하여</b></summary>

- 원문을 그대로 지키고, 내용을 빼거나 순하게 바꾸지 않습니다. 이름과 용어는 공식 번역을 따릅니다.
- **한국어:** AI로 만든 기존 한글판을 이어받았습니다. 만든 분이 다른 사람이 계속 개발하기를 바란다고 하셨습니다. 모든 문장을 AI로 일본어 원문과 두 번 대조해 1,699문장을 고치거나 채웠습니다.
- **영어:** AI가 일본어 원문을 보고 5,317문장 중 5,315문장을 옮겼습니다. 남은 두 문장은 일본어로 나옵니다.
- 둘 다 사람이 모두 확인한 번역은 아닙니다. 어색한 문장을 보면 꼭 알려 주세요.

</details>

<details>
<summary><b>의견 보내기, 번역과 개발에 참여하기</b></summary>

- 어색한 번역이나 오류는 [Issues](../../issues/new/choose)에 남겨 주세요. 화면 그림과 `diavo_lang\log.txt`가 있으면 찾기 쉽습니다. `log.txt`에는 폴더 경로나 사용자 이름이 들어 있지 않습니다.
- 번역 고치기, 언어 더하기, 만들기와 시험: [함께 고치기](CONTRIBUTING.md#한국어) · 말투와 표기: [번역 안내서](docs/translation-guide.md) · 이름과 용어: [용어표](translations/glossary.tsv)

</details>

---

## English

This is an unofficial fan project that lets you play the free game "Diavolo no Daibouken" (ディアボロの大冒険, "Diavolo's Great Adventure") 0.16 in Korean and English, while the original Japanese game stays as it is.

**We will never make money from this project.** We do not want to cause any trouble over monetization, so nothing is sold, there are no ads, and we do not accept donations. The rights to the game and to the original work belong to their owners.

### Getting started

![Drop the game folder onto the helper, choose "Put it here", and the game is ready to start](docs/images/install-en.gif)

1. Get an original from [where to get the game](docs/get-the-game.md) and unpack it. We recommend 0.16-10 or 0.16-12 "The Run". The upload site **closes on 20 January 2027**.
2. Download `Diavolo-Starter.exe` from [Releases](../../releases/latest) and open it.
3. Drop the game folder onto the window and choose "Put it here".
4. Choose "Start now", then a language. You can change it later with "Language" on the title menu.

<details>
<summary><b>What the helper accepts, and how to do it by hand</b></summary>

| What you have | Works? |
|---|---|
| Original 0.16-03, 0.16-10 or 0.16-12 "The Run" | Yes. Drop a zip as it is; for a zip with a password, 7z or rar, drop the unpacked folder. |
| A folder that already uses this translation | Yes. |
| 0.16-10 and The Run from the other fan collection | Yes. The copy is turned back into the original. |
| Steel Ball Run from the other fan collection | Not yet. |
| An older Korean version with a changed `diavo.exe` | No, the original is needed. Your saves can be moved. |
| Originals of 0.15 and older | They can be added, but start in Japanese. |

- The files you drop are only read and copied into a new folder. For a new game, the saves in that folder are copied too. Games and saves that are already there are never overwritten.
- Drop another version later, and it is added to the versions you can choose at the start.
- The helper does not connect to the internet or ask for administrator rights. It is not signed with a paid certificate, so Windows may warn you the first time. Compare its SHA-256 with the release page before you open it.

**By hand:** download `diavolo-multilang-….zip` from Releases and put `winmm.dll` and the `diavo_lang` folder from it next to `diavo.exe`.

</details>

<details>
<summary><b>What has changed so far</b></summary>

| Release | Main changes |
|---|---|
| [2026.12.7](../../releases/tag/2026.12.7) | Saves of The Run are no longer lost when they get mixed with 0.16-03 or 0.16-10. They are recognised at the start, moved to `diavo_lang\saves`, and a window tells you. You are also told when a save could not be converted. |
| [2026.12.6](../../releases/tag/2026.12.6) | Support for 0.16-12 "The Run". `Diavolo-Starter.exe` was added: just drop your game folder or zip onto it. There are Japanese feedback forms now, and the license has changed. |
| [2026.12.5](../../releases/tag/2026.12.5) | The translation can be updated inside the game. A window asks for the language at the first start. Saves carry over between 0.16-03 and 0.16-10. Other versions in the `versions` folder can be chosen at the start. |
| [2026.12.4](../../releases/tag/2026.12.4) · [2026.12.3](../../releases/tag/2026.12.3) · [2026.12.2](../../releases/tag/2026.12.2) | First public Korean version, then English. The language can be changed on the title menu and in the in-game settings, and words inside pictures change too. Korean fonts and sound effect lettering can be chosen. |

</details>

<details>
<summary><b>What comes next</b></summary>

1. **In development:** The Run with the "Steel Ball Run" expansion, a race of 50 floors. Its author has given permission. Lines you report are fixed alongside.
2. **Tidied up in the next version:** the F9 language window goes away. The language is changed on the title menu and in the in-game settings.
3. **Later:** new content. If the project becomes popular, we also plan to add Traditional Chinese, Simplified Chinese, Spanish and Russian.

There are no fixed dates, and the order may change.

</details>

<details>
<summary><b>What it can do</b></summary>

- Switch between English, Korean and Japanese while the game is running.
- Words inside pictures (title logo, dungeon names, shouts and so on) change too.
- In Korean, you can choose between three fonts and between Korean and the original Japanese sound effect lettering.
- The original `diavo.exe` and `data.dat` are never changed.
- Tested with 0.16-03, 0.16-10 and 0.16-12 "The Run".

<img src="docs/images/language.gif" width="420" alt="Each press of the Language row on the title menu switches between Japanese, English and Korean">

</details>

<details>
<summary><b>Updates, saves and other versions</b></summary>

- **Updates:** the title screen tells you when there is a new translation. It is downloaded and replaced inside the game, so **you do not have to move your save files**. If you have 2026.12.4 or older, please copy the files over by hand once.
- **Connection:** the game checks the release page of this repository once a day. It sends no personal information, and you can turn it off in the language window at the first start. To turn it off later, write `check=off` under `[update]` in `diavo_lang\settings.ini`. Only files with our signature are installed.
- **Saves:** saves of 0.16-03 and 0.16-10 are converted when you put them into the other version and start the game. The original files are kept in `diavo_lang\saves`. Saves of The Run have a different layout and cannot be converted. If saves of The Run and of 0.16-03 or 0.16-10 end up in each other's game, the ones from the other version are moved to `diavo_lang\saves` at start, and a window tells you.
- **Other versions:** make a folder named `versions` in the game folder and put other versions you have into it, each in its own folder. You can then choose one when the game starts. 0.16-03, 0.16-10 and 0.16-12 "The Run" are translated; other versions start in Japanese. 0.15 and older are not tested.
- **We do not distribute the game itself, in any version**, because its makers do not allow others to do so. All known versions are listed in [this table](docs/versions.tsv).
- It does not work with a `diavo.exe` that was already patched. Moving saves and naming items are explained in the [player guide](docs/README-player-en.txt).

</details>

<details>
<summary><b>What is winmm.dll? Is it safe?</b></summary>

It is this project's own program, the part that shows the translation. Windows has a file of the same name that handles sound, but the game loads the one in its own folder first. That is how the game can be translated without changing its files. Sound is passed on to the real Windows file.

**What it does**

- Shows the running game's texts and pictures in the language you chose.
- Converts saves from the other version and keeps the original files.
- Looks once a day for a new translation in this repository. You can switch this off.

**What it does not do**

- It writes no files outside the game folder, does not change the registry and does not start with Windows.
- It does not collect or send personal information. It connects only to GitHub, which sees your IP address, just as when you open a website.
- It does not ask for administrator rights.

**How to check for yourself**

- All of the source code is in [`loader/src`](loader/src).
- GitHub builds `winmm.dll` from the same source and prints its SHA-256 in the [Actions](../../actions) log. Compare it with the value in the release notes and with your own file: `Get-FileHash winmm.dll` in PowerShell shows it.

Malware sometimes also places a DLL with a Windows name next to a program, so an antivirus program may suspect this file by mistake. It is not signed with a paid certificate either. If you get a warning, compare the SHA-256 first, and do not use the file if it differs. If it matches and the warning stays, please tell us the name of the antivirus program in [Issues](../../issues/new/choose).

**To remove it**, delete `winmm.dll` and the `diavo_lang` folder. If versions in your `versions` folder have a `winmm.dll` as well, delete those too.

</details>

<details>
<summary><b>About the translation</b></summary>

- We stay true to the original text and do not cut or tone down anything. Names and terms follow the official translations.
- **Korean:** we took over an existing Korean version made with AI, whose author wished for someone else to continue it. Every line was compared with the Japanese twice, using AI, and 1,699 lines were corrected or filled in.
- **English:** AI translated 5,315 of the 5,317 lines directly from the Japanese. The other two are shown in Japanese. Names follow the English version of JoJo's Bizarre Adventure: All-Star Battle R, and the [JoJo wiki](https://jojowiki.com/) for names that are not in it. Stands keep their original names (`Killer Queen`).
- No person has checked every line of either one yet, so please tell us when something reads wrong.

</details>

<details>
<summary><b>Feedback, translating and developing</b></summary>

- Please report awkward lines and errors in [Issues](../../issues/new/choose). A screenshot and `diavo_lang\log.txt` help a lot. `log.txt` does not contain folder paths or your user name.
- Fixing the translation, adding a language, building and testing: [Contributing](CONTRIBUTING.md#english) · Style: [translation guide](docs/translation-guide-en.md) · Names: [glossary](translations/glossary.tsv)

</details>

---

## ライセンス · 라이선스 · License

[LICENSE](LICENSE)

<details>
<summary><b>日本語</b></summary>

- このリポジトリで作ったコードと翻訳：[プロジェクト独自のライセンス](LICENSE)。どなたでも読んで確かめ、使い、修正を送ることができます。**許可なく別の場所で配布したり、別のプロジェクトを作ったり、収益化したりすることはできません。** 管理者の活動が 1 年止まった場合は、非営利で引き継げます。
- 2026.12.5 までのコードは Unlicense で公開したもので、そのまま Unlicense が適用されます。
- 書体（`assets/`）：Noto Sans CJK KR の一部である `hangul.otf`、NanumSquare Bold、Gmarket Sans Medium。いずれも SIL Open Font License 1.1（`assets/OFL.txt`）です。
- 画像の中の文字（`translations/pictures/`）は Gmarket Sans、NanumSquare、Bebas Neue で描きました。いずれも SIL Open Font License 1.1 です。韓国語の効果音は、書体を使わずプログラムで描きました。
- `loader/third_party/minhook`：MinHook、BSD 2-Clause License
- ゲームと日本語の原文の権利は、原作者に帰属します。

</details>

<details>
<summary><b>한국어</b></summary>

- 이 저장소에서 만든 코드와 번역: [프로젝트 자체 라이선스](LICENSE). 누구나 읽고 확인하고, 쓰고, 고친 것을 보낼 수 있습니다. **허락 없이 다른 곳에 배포하거나, 별도의 프로젝트를 만들거나, 수익화할 수는 없습니다.** 관리자의 활동이 1년 멈추면 비영리로 이어받을 수 있습니다.
- 2026.12.5까지의 코드는 Unlicense로 공개한 것이라 Unlicense가 그대로 적용됩니다.
- 글꼴(`assets/`): 본고딕(Noto Sans CJK KR)의 일부인 `hangul.otf`, 나눔스퀘어 Bold, G마켓 산스 Medium. 모두 SIL Open Font License 1.1 (`assets/OFL.txt`)
- 그림 속의 글자(`translations/pictures/`)는 G마켓 산스, 나눔스퀘어, Bebas Neue로 그렸습니다. 모두 SIL Open Font License 1.1입니다. 효과음은 글꼴을 쓰지 않고 프로그램으로 그렸습니다.
- `loader/third_party/minhook`: MinHook, BSD 2-Clause License
- 게임과 일본어 원문의 권리는 원작자에게 있습니다.

</details>

<details>
<summary><b>English</b></summary>

- Code and translations made in this repository: [our own project license](LICENSE). Anyone may read and check them, use them, and send us changes. **You may not distribute them elsewhere, make a separate project out of them or make money from them without permission.** If the maintainers are inactive for a year, others may continue the project without commercial use.
- Code up to 2026.12.5 was published under the Unlicense and stays under it.
- The fonts in `assets/`: `hangul.otf` (part of Noto Sans CJK KR), NanumSquare Bold and Gmarket Sans Medium, all under the SIL Open Font License 1.1 (`assets/OFL.txt`)
- The words drawn into the pictures (`translations/pictures/`) use Gmarket Sans, NanumSquare and Bebas Neue, all under the SIL Open Font License 1.1. The Korean sound effects are drawn by a program without a font.
- `loader/third_party/minhook`: MinHook, BSD 2-Clause License
- The game and its Japanese text belong to their authors.

</details>
